// telemetria.cpp
// Saída de texto e entrada de comandos pela USB e, com USAR_WIFI 1, também pelo WiFi.
//
// O WiFi usa só as bibliotecas que já vêm no core do ESP32. A escolha foi Server-Sent Events em
// vez de WebSocket porque o navegador reconecta sozinho, nenhuma biblioteca extra precisa ser
// instalada na IDE e o código funciona igual nos cores 2.x e 3.x. Os comandos do painel chegam
// por /cmd, em uma requisição curta.
//
// Com USAR_WIFI 0 tudo que é do rádio fica fora da compilação (#if USAR_WIFI): o binário é o mesmo
// da versão só com USB. Para manter o tempo real sem travar o robô, quatro cuidados foram tomados:
//   WiFi.setSleep(false) deixa o rádio sempre acordado (dormir soma uns 100 ms de atraso);
//   setNoDelay faz cada linha sair na hora, sem esperar para juntar pacotes;
//   o envio usa MSG_DONTWAIT, então com a rede cheia a linha de dados é descartada em vez de
//   segurar o loop (a telemetria perde um quadro, mas o robô nunca espera);
//   o aceite de conexões e a leitura de requisições rodam no máximo a cada WIFI_PASSO_MS (e sem esperar enquanto uma
//   requisição está chegando, para o comando do controle remoto não perder tempo).
// Com o "Wi-Fi leve" (ajuste leve, config.h) só o essencial vai para o rádio: a linha D sai a cada WIFI_LEVE_D_MS, a Q e a A
// a cada WIFI_LEVE_QA_MS e o mapa M a cada WIFI_LEVE_M_MS (0 tira o mapa). Menos bytes no ar deixam buffers e rádio livres para os comandos do /cmd.
// A USB não é afetada. O ponto de acesso trabalha com canal de 20 MHz (HT20), mais estável que o de 40 MHz numa sala cheia
// de redes de 2,4 GHz.
// Com OTA_WIFI 1 (config.h), o firmware também pode ser gravado pelo Wi-Fi (ArduinoOTA): só em ESPERA, com os motores
// parados durante a gravação, senha OTA_SENHA, e só se a tabela de partições tiver lugar para o firmware novo.
// Com WIFI_SERVE_PAINEL 1, o endereço / entrega o painel (src/painel_gz.h, gzip): o navegador abre http://192.168.4.1 e a
// página conversa com o robô no mesmo endereço. Desde 09/11 a página vem sem o three.js (uns 50 KB em vez de 204 KB, para a
// rede não engasgar na abertura) e a vista 3D (/3d.js, uns 155 KB) só vem quando o botão da página pede.
// A gravação do firmware também vai pelo navegador: o painel manda o .bin exportado pela Arduino IDE num POST /ota, sem
// precisar da porta de rede da IDE (que nem sempre aparece no Windows).

#include "telemetria.h"
#include "config.h"
#include "estados.h"

Saida Log;

// Saída por linha inteira.
// O texto fica acumulado até o '\n' e só então sai inteiro pela USB e pelo WiFi. As linhas de
// dados (D, Q, A, M, J e Z) são descartadas na USB quando o buffer de envio está cheio, já que a
// 115200 baud cabem só uns 11 KB/s. O buffer de 4 KB da serial é criado no sumo_esp32.ino,
// antes do Serial.begin.
static char     lbuf[1024];          // tamanho suficiente para a linha do mapa (até uns 800 caracteres)
static uint16_t lN = 0;              // quantidade de caracteres na linha atual
static uint32_t descartesUsb = 0;
static void enviaPaineis(const char* s, uint16_t n, bool dado);

// Envio da linha acumulada. Linhas de texto comum sempre saem na USB; linhas de dados só saem
// quando cabem no buffer da serial. Para o painel pelo WiFi a regra é a da rede (enviaPaineis).
static void fechaLinha() {
  bool dado = lN >= 2 && lbuf[1] == ',' && (lbuf[0] == 'D' || lbuf[0] == 'Q' || lbuf[0] == 'A' || lbuf[0] == 'M' || lbuf[0] == 'J' || lbuf[0] == 'Z');
  if (!dado || Serial.availableForWrite() > (int)lN + 2) {
    Serial.write((const uint8_t*)lbuf, lN);
    Serial.write('\n');
  } else descartesUsb++;
  enviaPaineis(lbuf, lN, dado);
  lN = 0;
}

// Cada caractere escrito no Log passa por aqui (o print e o printf da classe Print chamam write).
size_t Saida::write(uint8_t c) {
  if (c == '\r') return 1;                       // o '\r' é ignorado, só o '\n' fecha a linha
  if (c == '\n') { fechaLinha(); return 1; }
  if (lN >= sizeof(lbuf) - 1) fechaLinha();      // linha grande demais: o que já existe é enviado
  lbuf[lN++] = c;
  return 1;
}
size_t Saida::write(const uint8_t* b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
uint32_t telemetria_descartes_usb() { return descartesUsb; }

// Entrada de comandos.
// Os comandos do painel pelo WiFi entram em um buffer circular (anel), e o debug.cpp lê tudo pela
// entrada_le() como se fosse a serial. A USB tem prioridade sobre o anel.
static char     anel[256];
static uint16_t anelIni = 0, anelFim = 0;
static void __attribute__((unused)) anelPoe(char c) {
  uint16_t prox = (anelFim + 1) % sizeof(anel);
  if (prox != anelIni) { anel[anelFim] = c; anelFim = prox; }   // com o anel cheio o caractere é perdido
}
int entrada_le() {
  if (Serial.available()) return Serial.read();
  if (anelIni != anelFim) { char c = anel[anelIni]; anelIni = (anelIni + 1) % sizeof(anel); return (uint8_t)c; }
  return -1;
}

#if USAR_WIFI
#include <WiFi.h>
#include <esp_wifi.h>
#ifdef ARDUINO_ARCH_ESP32
#include <esp_heap_caps.h>
#endif
#include <ESPmDNS.h>
#include <lwip/sockets.h>
#include <errno.h>
#include <strings.h>
#if WIFI_SERVE_PAINEL
#include "src/painel_gz.h"
#endif
#if OTA_WIFI
#include <ArduinoOTA.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "motores.h"
#endif

#define MAX_PAINEIS   2
#define WIFI_PASSO_MS 3                  // intervalo mínimo entre duas atendidas da rede

// Um painel conectado no /stream. Se a rede aceita só parte de uma linha, o resto fica em "resto" e
// sai primeiro na próxima chamada; sem isso o quadro seguinte começaria no meio de outro.
struct Painel {
  WiFiClient c;
  uint16_t   nResto;
  char       resto[sizeof(lbuf) + 16];
};
static WiFiServer srv(80);
static Painel     painel[MAX_PAINEIS];
// Requisições sendo lidas, várias ao mesmo tempo: o navegador abre conexões de reserva e às vezes não manda nada por
// elas, e uma conexão parada não pode segurar as outras (antes era uma por vez, e um comando podia chegar segundos depois).
#define MAX_REQ 4
struct Req {
  WiFiClient c;
  char       linha[200];                 // primeira linha da requisição HTTP
  uint8_t    n;
  bool       linha1Ok, linhaVazia;
  uint32_t   t0;                         // momento em que a conexão chegou
  char       cab[32];                    // começo do cabeçalho sendo lido (só o Content-Length interessa)
  uint8_t    nc;
  uint32_t   tam;                        // Content-Length (corpo do POST /ota)
};
static Req        reqs[MAX_REQ];
static bool algumaReq() { for (uint8_t k = 0; k < MAX_REQ; k++) if (reqs[k].c) return true; return false; }
static uint32_t   descartes = 0;         // linhas de dados descartadas no WiFi por causa da rede cheia
static uint32_t   tPasso = 0;
static bool       ligado = false;        // rádio ligado
static bool       desligouNaLuta = false; // rádio desligado pela luta (volta na ESPERA)
static uint32_t   tVoltaEspera = 0;      // começo da ESPERA depois da luta
static bool       modoSta = false;       // true quando entrou no roteador, false na rede própria
static uint32_t   tNovaTentativa = 0;    // rede própria que não subiu: nova tentativa neste instante (0 = nenhuma)
static int        nEstacoes = 0;         // aparelhos na rede própria na última conferida
#if WIFI_SERVE_PAINEL
static WiFiClient     pag;               // navegador recebendo o painel ou a vista 3D (um de cada vez)
static const uint8_t* pagDados = nullptr;
static uint32_t       pagN = 0;          // tamanho do arquivo sendo entregue
static uint32_t       pagOff = 0;        // bytes já entregues
static uint32_t       pagT0 = 0;         // começo da entrega
#endif

uint32_t telemetria_descartes_wifi() { return descartes; }
bool     telemetria_wifi_ligado() { return ligado; }
uint8_t  telemetria_paineis() {
  uint8_t n = 0;
  for (uint8_t k = 0; k < MAX_PAINEIS; k++) if (painel[k].c) n++;
  return n;
}

// Tenta mandar "n" bytes sem esperar. Devolve quantos saíram (pode ser 0) ou -1 se o painel caiu.
static int manda(Painel& p, const char* b, int n) {
  int r = send(p.c.fd(), b, n, MSG_DONTWAIT);        // send do lwip direto no socket, sem bloquear
  if (r >= 0) return r;
  if (errno == EAGAIN || errno == EWOULDBLOCK) return 0;
  return -1;
}

// Saída para os painéis.
// A linha ganha o formato do SSE ("data: ...\n\n") e vai para cada painel sem esperar. Linha de
// dados que não cabe agora é descartada; linha de texto (resultado de comando, aviso) que só coube
// em parte guarda o resto para a próxima volta, porque perder o meio de uma linha embaralharia o painel.
// Wi-Fi leve: true quando a linha de dados deste tipo não vai para o rádio agora. A D sai no máximo uma vez por WIFI_LEVE_D_MS,
// a Q e a A uma vez por WIFI_LEVE_QA_MS e o mapa (M) uma vez por WIFI_LEVE_M_MS (0 = nunca). As outras linhas de dados (Z do alinhamento e J da
// calibração da pista, que só aparecem quando o painel pede) passam como antes.
static bool leveCorta(char tipo) {
  if (!ajustes().wifi_leve) return false;
  static uint32_t ultD = 0, ultQ = 0, ultA = 0, ultM = 0;
  uint32_t t = millis();
  if (tipo == 'M') {
    if (WIFI_LEVE_M_MS <= 0 || t - ultM < (uint32_t)WIFI_LEVE_M_MS) return true;
    ultM = t; return false;
  }
  if (tipo == 'D') { if (t - ultD < WIFI_LEVE_D_MS) return true; ultD = t; return false; }
  if (tipo == 'Q') { if (t - ultQ < WIFI_LEVE_QA_MS) return true; ultQ = t; return false; }
  if (tipo == 'A') { if (t - ultA < WIFI_LEVE_QA_MS) return true; ultA = t; return false; }
  return false;
}

static void enviaPaineis(const char* s, uint16_t n, bool dado) {
  if (!ligado) return;
  bool temPainel = false;
  for (uint8_t k = 0; k < MAX_PAINEIS; k++) if (painel[k].c) temPainel = true;
  if (!temPainel) return;
  if (dado && leveCorta(s[0])) return;
  static char msg[sizeof(lbuf) + 10];
  if (n > sizeof(lbuf)) n = sizeof(lbuf);
  memcpy(msg, "data: ", 6);
  memcpy(msg + 6, s, n);
  msg[6 + n] = '\n'; msg[7 + n] = '\n';
  int tot = 8 + n;
  for (uint8_t k = 0; k < MAX_PAINEIS; k++) {
    Painel& p = painel[k];
    if (!p.c) continue;
    if (p.nResto) { descartes++; continue; }         // ainda devendo parte da linha anterior: esta fica de fora
    int r = manda(p, msg, tot);
    if (r < 0) { p.c.stop(); continue; }             // painel desconectado
    if (r == tot) continue;
    if (dado && r == 0) { descartes++; continue; }   // rede cheia e linha de dados: descartada inteira
    memcpy(p.resto, msg + r, tot - r);               // coube só parte (ou é texto importante): guarda o resto
    p.nResto = tot - r;
  }
}

// Envio do que ficou pendente de uma linha anterior.
static void descarrega() {
  for (uint8_t k = 0; k < MAX_PAINEIS; k++) {
    Painel& p = painel[k];
    if (!p.c || !p.nResto) continue;
    int r = manda(p, p.resto, p.nResto);
    if (r < 0) { p.c.stop(); p.nResto = 0; continue; }
    if (r > 0) { memmove(p.resto, p.resto + r, p.nResto - r); p.nResto -= r; }
  }
}

// Servidor HTTP mínimo, só com o necessário para o painel. O navegador abre o painel_sumo.html
// do disco (origem diferente do robô), então toda resposta libera o CORS.
static void responde(WiFiClient& c, const char* status, const char* tipo, const char* corpo) {
  c.printf("HTTP/1.1 %s\r\nContent-Type: %s\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Private-Network: true\r\n"
           "Cache-Control: no-cache\r\nConnection: close\r\nContent-Length: %u\r\n\r\n%s",
           status, tipo, (unsigned)strlen(corpo), corpo);
}

// conversão de um dígito hexadecimal em número, usada para decodificar o %XX da URL
static int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; }

// Ordem e atraso dos comandos do painel pelo Wi-Fi. Cada /cmd do painel leva a sessão (número sorteado ao abrir a página),
// a sequência (1, 2, 3...) e o instante em que o comando foi dado (ms desde que a página abriu). O robô descarta o comando
// fora de ordem (sequência que não é maior que a última da sessão: um "go" que chega depois do "stop", por exemplo) e o
// comando de movimento ou de largada (go, mov, pwm, alinha on) que chega mais de CMD_ATRASO_MAX_MS atrasado. O atraso é
// medido contra o menor (relógio do robô - instante do painel) já visto da sessão, então não depende de os dois relógios
// estarem acertados. Comando sem esses campos (painel antigo, USB) vale como antes.
#define CMD_SESSOES       4
#define CMD_ATRASO_MAX_MS 1000
struct SessaoCmd { uint32_t id, n, uso; int32_t desvio; };
static SessaoCmd sessoes[CMD_SESSOES];
static bool cmdMovimento(const char* c) {
  return !strcmp(c, "go") || !strncmp(c, "mov ", 4) || !strncmp(c, "pwm ", 4) || !strncmp(c, "alinha on", 9);
}
static bool cmdConfere(const char* c, uint32_t id, uint32_t n, int32_t t, uint32_t agora) {
  if (!id || !n || t < 0) return true;
  SessaoCmd* e = nullptr;
  for (uint8_t k = 0; k < CMD_SESSOES && !e; k++) if (sessoes[k].id == id) e = &sessoes[k];
  if (!e) {                                     // sessão nova: ocupa a vaga usada há mais tempo
    e = &sessoes[0];
    for (uint8_t k = 1; k < CMD_SESSOES; k++) if (sessoes[k].uso < e->uso) e = &sessoes[k];
    *e = SessaoCmd{id, 0, agora, (int32_t)(agora - (uint32_t)t)};
  }
  e->uso = agora;
  const bool continuo = !strncmp(c, "mov ", 4) || !strncmp(c, "pwm ", 4);   // o controle remoto manda um a cada 120 ms
  if (n <= e->n) {
    if (!continuo) Log.printf("! comando \"%s\" chegou fora de ordem pelo Wi-Fi: ignorado\n", c);
    return false;
  }
  e->n = n;
  int32_t d = (int32_t)(agora - (uint32_t)t);
  if (d < e->desvio) e->desvio = d;
  int32_t atraso = d - e->desvio;
  if (atraso > CMD_ATRASO_MAX_MS && cmdMovimento(c)) {
    if (!continuo) Log.printf("! comando \"%s\" chegou %ld ms atrasado pelo Wi-Fi: ignorado por seguranca (mande de novo)\n", c, (long)atraso);
    return false;
  }
  return true;
}
// valor do parâmetro "nome" na consulta (depois do ?), ou nullptr
static const char* parametro(const char* q, const char* nome) {
  size_t n = strlen(nome);
  for (const char* p = q; p && *p; ) {
    if (!strncmp(p, nome, n) && p[n] == '=') return p + n + 1;
    p = strchr(p, '&');
    if (p) p++;
  }
  return nullptr;
}

#if WIFI_SERVE_PAINEL
// Começo da entrega de um arquivo comprimido (painel ou vista 3D): o cabeçalho sai agora e o corpo aos poucos, no
// enviaPainel(), a cada volta do loop. Um arquivo de cada vez: um pedido novo encerra o anterior.
static void entregaArquivo(Req& r, const uint8_t* dados, uint32_t n, const char* tipo, const char* cache) {
  if (pag) pag.stop();
  r.c.setNoDelay(true);
  r.c.printf("HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Encoding: gzip\r\nContent-Length: %u\r\n"
             "Cache-Control: %s\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n", tipo, (unsigned)n, cache);
  pag = r.c;
  pagDados = dados; pagN = n; pagOff = 0;
  pagT0 = millis();
  r.c = WiFiClient();
}
#endif

#if OTA_WIFI
// Gravação pelo navegador (POST /ota com o .bin no corpo). Só com o robô parado de verdade (ESPERA, sem teste e sem o
// alinhamento) e com a partição de OTA. A gravação segura o loop (uns 15 s para 1,3 MB): os motores param antes, e nada
// mais comanda as rodas até o robô reiniciar com o firmware novo. Erro no meio (arquivo errado, conexão caída, 10 s sem
// dados) descarta o que chegou e o firmware antigo continua.
static void otaNavegador(WiFiClient& cli, uint32_t tam) {
  const char* txt = "text/plain; charset=utf-8";
  if (estado_atual() != ESPERA || estados_teste_ativo() || estados_alinha_ativo()) {
    responde(cli, "503 Service Unavailable", txt, "o robo so grava parado (ESPERA, sem teste e sem o alinhamento): mande stop");
    return;
  }
  if (esp_ota_get_next_update_partition(NULL) == NULL) {
    responde(cli, "507 Insufficient Storage", txt, "a tabela de particoes nao tem lugar para gravar pelo Wi-Fi: grave uma vez pela USB com "
             "Partition Scheme \"Minimal SPIFFS (1.9MB APP with OTA)\"");
    return;
  }
  if (tam < 1024) { responde(cli, "411 Length Required", txt, "o pedido chegou sem o arquivo (Content-Length)"); return; }
  motores_para();
  Log.printf("# OTA pelo navegador: recebendo %u bytes; motores parados, nao desligue o robo\n", (unsigned)tam);
  if (!Update.begin(tam, U_FLASH)) {
    Log.printf("! OTA pelo navegador: o firmware nao cabe (%s)\n", Update.errorString());
    responde(cli, "507 Insufficient Storage", txt, "o firmware novo nao cabe na particao de OTA");
    return;
  }
  static uint8_t buf[1436];
  uint32_t feito = 0, tUlt = millis();
  uint8_t pct = 0;
  const char* erro = nullptr;
  while (feito < tam && !erro) {
    int n = cli.available();
    if (n <= 0) {
      if (!cli.connected()) erro = "o navegador fechou a conexao no meio";
      else if (millis() - tUlt > 10000) erro = "10 s sem dados do navegador";
      else delay(1);
      continue;
    }
    uint32_t q = (uint32_t)n < sizeof(buf) ? (uint32_t)n : sizeof(buf);
    if (q > tam - feito) q = tam - feito;
    int lido = cli.read(buf, q);
    if (lido <= 0) continue;
    if (feito == 0 && buf[0] != 0xE9) { erro = "o arquivo nao e um firmware do ESP32 (use o .bin do \"Exportar binario compilado\")"; break; }
    if (Update.write(buf, (size_t)lido) != (size_t)lido) { erro = Update.errorString(); break; }
    feito += (uint32_t)lido; tUlt = millis();
    uint8_t p = (uint8_t)((uint64_t)feito * 100 / tam);
    if (p >= pct + 25) { pct = p - p % 25; Log.printf("# OTA pelo navegador: %u%%\n", (unsigned)pct); }
  }
  if (!erro && !Update.end(true)) erro = Update.errorString();
  if (erro) {
    Update.abort();
    motores_para();
    Log.printf("! OTA pelo navegador: %s; o firmware antigo continua\n", erro);
    char msg[200]; snprintf(msg, sizeof(msg), "erro: %s; o firmware antigo continua", erro);
    responde(cli, "400 Bad Request", txt, msg);
    return;
  }
  Log.println(F("# OTA pelo navegador: firmware novo gravado e conferido; o robo reinicia agora"));
  responde(cli, "200 OK", txt, "ok: firmware novo gravado e conferido; o robo reinicia agora");
  cli.stop();
  delay(300);                                  // a resposta sai antes de o rádio cair
  esp_restart();
}
#endif

// Tratamento de uma requisição completa. A primeira linha tem o formato "GET /caminho?consulta HTTP/1.1".
static void atende(Req& r) {
  WiFiClient& cli = r.c;
  char* req = r.linha;
  // OPTIONS é a consulta prévia (preflight) que alguns navegadores fazem antes de falar com um endereço da rede local
  if (strncmp(req, "OPTIONS ", 8) == 0) {
    cli.print("HTTP/1.1 204 No Content\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Private-Network: true\r\n"
              "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\nAccess-Control-Allow-Headers: *\r\nConnection: close\r\n\r\n");
    cli.stop();
    return;
  }
#if OTA_WIFI
  // "POST /ota": firmware novo pelo navegador (o corpo é o .bin exportado pela Arduino IDE)
  if (strncmp(req, "POST /ota", 9) == 0 && (req[9] == ' ' || req[9] == '?' || req[9] == 0)) { otaNavegador(cli, r.tam); cli.stop(); return; }
#endif
  if (strncmp(req, "GET ", 4) != 0) { responde(cli, "405 Method Not Allowed", "text/plain", "so GET (e POST /ota)"); cli.stop(); return; }
  char* caminho = req + 4;
  char* fim = strchr(caminho, ' ');
  if (fim) *fim = 0;
  char* consulta = strchr(caminho, '?');
  if (consulta) *consulta++ = 0;               // separação entre o caminho e a consulta

  // "/stream" mantém a conexão aberta e passa a receber todas as linhas do Log
  if (!strcmp(caminho, "/stream")) {
    cli.setNoDelay(true);
    cli.print("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\n"
              "Connection: keep-alive\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Private-Network: true\r\n\r\nretry: 1000\n\n");
    uint8_t k = 0;
    while (k < MAX_PAINEIS && painel[k].c) k++;                    // busca de uma vaga livre
    if (k == MAX_PAINEIS) { painel[0].c.stop(); k = 0; }           // sem vaga: o painel mais antigo sai
    painel[k].c = cli;
    painel[k].nResto = 0;
    r.c = WiFiClient();
    return;
  }
  // "/cmd?c=..." decodifica o comando e coloca no anel, como se tivesse sido digitado
  if (!strcmp(caminho, "/cmd")) {
    // c vazio equivale a apertar ENTER
    char cmd[100]; uint8_t nc = 0;
    const char* p = consulta ? parametro(consulta, "c") : nullptr;
    if (p) {
      while (*p && *p != '&') {
        char ch = *p++;
        if (ch == '+') ch = ' ';
        else if (ch == '%' && p[0] && p[1]) { ch = (char)(hex(p[0]) * 16 + hex(p[1])); p += 2; }
        if (ch != '\n' && ch != '\r' && nc < sizeof(cmd) - 1) cmd[nc++] = ch;
      }
    }
    cmd[nc] = 0;
    const char* ps = consulta ? parametro(consulta, "s") : nullptr;
    const char* pn = consulta ? parametro(consulta, "n") : nullptr;
    const char* pt = consulta ? parametro(consulta, "t") : nullptr;
    bool vale = cmdConfere(cmd, ps ? (uint32_t)strtoul(ps, nullptr, 10) : 0, pn ? (uint32_t)strtoul(pn, nullptr, 10) : 0,
                           pt ? (int32_t)strtol(pt, nullptr, 10) : -1, millis());
    if (vale) { for (uint8_t i = 0; i < nc; i++) anelPoe(cmd[i]); anelPoe('\n'); }
    responde(cli, "200 OK", "text/plain", vale ? "ok" : "ignorado");
    cli.stop();
    return;
  }
  if (!strcmp(caminho, "/ping")) { responde(cli, "200 OK", "text/plain", "pong"); cli.stop(); return; }
#if WIFI_SERVE_PAINEL
  // "/" entrega o painel comprimido. Só com o robô parado (ESPERA): o envio é aos poucos, sem segurar o loop, mas na luta
  // o rádio fica para o que importa. Um envio de cada vez; o resto sai no enviaPainel(), a cada volta.
  if (!strcmp(caminho, "/") || !strcmp(caminho, "/index.html")) {
    if (estado_atual() != ESPERA) {
      responde(cli, "503 Service Unavailable", "text/plain; charset=utf-8", "o robo so entrega o painel parado (ESPERA): mande stop");
      cli.stop();
      return;
    }
    entregaArquivo(r, PAINEL_GZ, PAINEL_GZ_N, "text/html; charset=utf-8", "no-cache");
    return;
  }
  // "/3d.js": three.js e OrbitControls, só quando a página pede a vista 3D (o mesmo arquivo em toda gravação: o navegador
  // guarda por um dia)
  if (!strcmp(caminho, "/3d.js")) {
    if (estado_atual() != ESPERA) {
      responde(cli, "503 Service Unavailable", "text/plain; charset=utf-8", "o robo so entrega a vista 3D parado (ESPERA): mande stop");
      cli.stop();
      return;
    }
    entregaArquivo(r, PAINEL3D_GZ, PAINEL3D_GZ_N, "application/javascript; charset=utf-8", "max-age=86400");
    return;
  }
#endif
  responde(cli, "404 Not Found", "text/plain", "nao existe");
  cli.stop();
}

#if WIFI_SERVE_PAINEL
// Entrega do painel aos poucos: a cada volta, o que couber no socket sem esperar (MSG_DONTWAIT). O lwIP copia os bytes
// da flash para os próprios buffers. Navegador que sumiu ou demorou mais de 30 s perde a conexão.
static void enviaPainel() {
  if (!pag) return;
  if (millis() - pagT0 > 30000) { pag.stop(); return; }
#ifdef ARDUINO_ARCH_ESP32
  // memória curta (o mapa do rastreador e a localização ocupam uns 97 KB): o envio espera a pilha do Wi-Fi devolver
  // buffers, para a rede não ficar sem memória no meio e parar de aceitar conexão
  if (ESP.getFreeHeap() < WIFI_HEAP_MIN) return;
#endif
  for (uint8_t k = 0; k < WIFI_PAINEL_PEDACOS && pagOff < pagN; k++) {
    uint32_t falta = pagN - pagOff;
    int r = send(pag.fd(), pagDados + pagOff, falta > 1436 ? 1436 : falta, MSG_DONTWAIT);
    if (r > 0) { pagOff += (uint32_t)r; continue; }
    if (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK) { pag.stop(); return; }
    return;                                   // socket cheio: o resto sai na próxima volta
  }
  if (pagOff >= pagN) pag.stop();             // tudo na fila do lwIP: o fechamento espera a entrega
}
#endif

#if OTA_WIFI
// Gravação pelo Wi-Fi. O ArduinoOTA.handle() bloqueia o loop durante a gravação (uns 20 s), então os motores param no
// onStart: nada mais comanda as rodas até o robô reiniciar com o firmware novo (ou voltar ao antigo depois de um erro).
static bool    otaPronto = false;
static uint8_t otaPct = 0;
static void otaInicia() {
  if (esp_ota_get_next_update_partition(NULL) == NULL) {
    Log.println(F("! OTA: a tabela de particoes nao tem lugar para gravar pelo Wi-Fi (Partition Scheme sem OTA, como o Huge APP)."));
    Log.println(F("! OTA: grave uma vez pela USB com Partition Scheme \"Minimal SPIFFS (1.9MB APP with OTA)\"; a USB continua valendo."));
    return;
  }
  ArduinoOTA.setHostname(WIFI_NOME_MDNS);
  ArduinoOTA.setPort(OTA_PORTA);
  ArduinoOTA.setPassword(OTA_SENHA);
  ArduinoOTA.setMdnsEnabled(false);           // o mDNS já foi ligado no telemetria_init; ele só anuncia a porta para a IDE
  ArduinoOTA.onStart([]() {
    motores_para();
    otaPct = 0;
    Log.println(F("# OTA: gravando o firmware novo pelo Wi-Fi; motores parados, nao desligue o robo"));
  });
  ArduinoOTA.onProgress([](unsigned int feito, unsigned int total) {
    uint8_t p = total ? (uint8_t)((uint64_t)feito * 100 / total) : 0;
    if (p >= otaPct + 25) { otaPct = p - p % 25; Log.printf("# OTA: %u%%\n", (unsigned)otaPct); }
  });
  ArduinoOTA.onEnd([]() { Log.println(F("# OTA: firmware novo gravado e conferido; o robo reinicia agora")); });
  ArduinoOTA.onError([](ota_error_t e) {
    motores_para();
    Log.printf("! OTA: erro %u na gravacao; o firmware antigo continua (tente de novo, perto do robo)\n", (unsigned)e);
  });
  ArduinoOTA.begin();
  MDNS.enableArduino(OTA_PORTA, true);        // a IDE acha a porta de rede por aqui; sem mDNS, vale o IP
  otaPronto = true;
  Log.printf("# OTA: gravacao pelo Wi-Fi pronta (porta de rede \"%s\" na IDE, porta %u, senha OTA_SENHA; so com o robo em ESPERA)\n",
             WIFI_NOME_MDNS, (unsigned)OTA_PORTA);
}
// O pedido de gravação só é lido com o robô parado de verdade: em ESPERA, sem teste mov/pwm e sem o alinhamento.
static void otaPasso() {
  if (otaPronto && estado_atual() == ESPERA && !estados_teste_ativo() && !estados_alinha_ativo()) ArduinoOTA.handle();
}
#endif

// memória livre (no computador, nos testes, 0)
static uint32_t memLivre() {
#ifdef ARDUINO_ARCH_ESP32
  return ESP.getFreeHeap();
#else
  return 0;
#endif
}

// Inicialização do WiFi. Com WIFI_STA_SSID preenchido, o ESP32 tenta o roteador por até 8 s;
// sem conexão, ele cria a rede própria (modo AP).
void telemetria_init() {
  tNovaTentativa = 0;
  desligouNaLuta = false; tVoltaEspera = 0;   // quem liga o rádio encerra a volta pendente depois da luta
  WiFi.persistent(false);                     // a configuração do WiFi não vai para a flash
  bool sta = false;
  if (strlen(WIFI_STA_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_STA_SSID, WIFI_STA_SENHA);
    Log.printf("# WiFi: entrando na rede \"%s\"", WIFI_STA_SSID);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 8000) { delay(250); Log.print("."); }
    Log.println();
    sta = WiFi.status() == WL_CONNECTED;
    if (!sta) Log.println(F("! nao conectou no roteador: criando a rede propria"));
  }
  if (!sta) {
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(WIFI_AP_SSID, WIFI_AP_SENHA, WIFI_AP_CANAL, 0, MAX_PAINEIS + 1)) {
      // a rede não subiu (memória curta, rádio sem resposta): o robô segue sem ela e tenta de novo em 3 s, parado
      Log.printf("! WiFi: a rede propria \"%s\" nao subiu (memoria livre %u bytes); nova tentativa em 3 s\n", WIFI_AP_SSID,
                 (unsigned)memLivre());
      WiFi.mode(WIFI_OFF);
      tNovaTentativa = millis() + 3000;
      if (!tNovaTentativa) tNovaTentativa = 1;
      return;
    }
  }
  esp_wifi_set_bandwidth(sta ? WIFI_IF_STA : WIFI_IF_AP, WIFI_BW_HT20);   // canal de 20 MHz: mais estável que o de 40 MHz em 2,4 GHz
  WiFi.setSleep(false);                       // sem economia de energia = menor atraso
  if (!sta) WiFi.setTxPower(WIFI_TX_POTENCIA); // menos corrente nos picos do rádio (config.h)
  if (MDNS.begin(WIFI_NOME_MDNS)) MDNS.addService("http", "tcp", 80);
  srv.begin();
  srv.setNoDelay(true);
  ligado = true; modoSta = sta;
  IPAddress ip = sta ? WiFi.localIP() : WiFi.softAPIP();
  if (sta) Log.printf("# WiFi OK (roteador). Painel: IP %s ou %s.local\n", ip.toString().c_str(), WIFI_NOME_MDNS);
  else     Log.printf("# WiFi OK: conecte na rede \"%s\" (senha %s) e use o endereco %s no painel\n", WIFI_AP_SSID, WIFI_AP_SENHA, ip.toString().c_str());
#if WIFI_SERVE_PAINEL
  Log.printf("# Painel pelo navegador (PC ou celular, na rede do robo): http://%s\n", ip.toString().c_str());
#endif
#if OTA_WIFI
  otaInicia();
#endif
#ifdef ARDUINO_ARCH_ESP32
  Log.printf("# WiFi: memoria livre %u bytes com o radio ligado (maior bloco %u)\n", (unsigned)memLivre(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#endif
}

void telemetria_wifi_desliga(const char* motivo) {
  if (!ligado) return;
  Log.printf("# WiFi desligado: %s\n", motivo);   // a linha sai antes de cortar a conexão dos painéis
  uint32_t t0 = millis();
  ligado = false;
  nEstacoes = 0;
  estados_aparelho_na_rede(false);
#if OTA_WIFI
  if (otaPronto) { ArduinoOTA.end(); otaPronto = false; }
#endif
  for (uint8_t k = 0; k < MAX_PAINEIS; k++) { painel[k].c.stop(); painel[k].nResto = 0; }
  for (uint8_t k = 0; k < MAX_REQ; k++) reqs[k].c.stop();
#if WIFI_SERVE_PAINEL
  pag.stop();
#endif
  srv.end();
  MDNS.end();
  if (!modoSta) WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Log.printf("# radio parado em %lu ms\n", (unsigned long)(millis() - t0));
}

void telemetria_wifi_info() {
  if (!ligado) { Log.println(F("# WiFi desligado (USAR_WIFI 1, mas o radio foi desligado; reinicie o ESP32 para ligar de novo)")); return; }
  IPAddress ip = modoSta ? WiFi.localIP() : WiFi.softAPIP();
  Log.printf("# WiFi: %s | rede \"%s\" | IP %s | %u painel(is) conectado(s) | %s | linhas descartadas %lu\n",
             modoSta ? "roteador" : "rede propria (AP)", modoSta ? WIFI_STA_SSID : WIFI_AP_SSID, ip.toString().c_str(),
             telemetria_paineis(), ajustes().wifi_leve ? "Wi-Fi leve (D a 100 ms, Q e A a 250 ms, mapa a 500 ms)" : "stream completo a 20 ms",
             (unsigned long)descartes);
#if OTA_WIFI
#ifdef ARDUINO_ARCH_ESP32
  Log.printf("# memoria livre %u bytes (menor desde o boot %u, maior bloco %u)\n", (unsigned)ESP.getFreeHeap(),
             (unsigned)ESP.getMinFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#endif
  if (otaPronto) Log.printf("# OTA: pronta (porta de rede \"%s\", porta %u; so em ESPERA)\n", WIFI_NOME_MDNS, (unsigned)OTA_PORTA);
  else           Log.println(F("# OTA: indisponivel (particao sem OTA ou radio desligado)"));
#endif
}

// O loop do sumo_esp32.ino chama esta função em toda volta. O servidor aceita no máximo uma
// requisição por vez e lê só o que já chegou, guardando a primeira linha e pulando os cabeçalhos.
void telemetria_passo() {
  if (!ligado) {
    // rede própria que não subiu: nova tentativa, só com o robô parado
    if (tNovaTentativa && (int32_t)(millis() - tNovaTentativa) >= 0 && estado_atual() == ESPERA) { telemetria_init(); return; }
#if WIFI_VOLTA_NA_ESPERA
    // o rádio que a luta desligou volta 1 s depois de o robô voltar para a ESPERA (o "wifi off" do terminal não volta)
    if (desligouNaLuta && estado_atual() == ESPERA) {
      if (!tVoltaEspera) tVoltaEspera = marca_ms(millis());
      else if (millis() - tVoltaEspera >= 1000) {
        desligouNaLuta = false; tVoltaEspera = 0;
        Log.println(F("# WiFi religado: robo de volta na ESPERA"));
        telemetria_init();
      }
    } else tVoltaEspera = 0;
#endif
    return;
  }
#if WIFI_DESLIGA_SEM_PAINEL
  // A luta começou (fim da contagem): o rádio sai, para não dividir o núcleo 0 com os ToF e o rastreador. Só depois da
  // contagem: no modo autônomo ela começa sozinha logo depois de ligar, e até 05/11 a rede sumia antes de dar tempo de
  // conectar. Com WIFI_NA_LUTA 1 (demonstração), o painel conectado ou o "ajuste wifi 1" mantêm o rádio na luta.
  // na contagem, o rádio sai WIFI_DESLIGA_ANTES_MS antes do fim, com o robô parado: o desligamento segura o loop por
  // alguns milissegundos, e na largada esse atraso iria para a arrancada
  static Estado estAnt = ESPERA;
  static uint32_t tContagem = 0;
  Estado e = estado_atual();
  if (e == CONTAGEM && estAnt != CONTAGEM) tContagem = millis();
  estAnt = e;
  bool luta = e != ESPERA && (e != CONTAGEM || millis() - tContagem >= (uint32_t)(T_CONTAGEM_MS - WIFI_DESLIGA_ANTES_MS));
#if WIFI_NA_LUTA
  if (luta && telemetria_paineis() == 0 && !ajustes().wifi_luta) {
    telemetria_wifi_desliga("luta iniciada sem painel conectado");
    desligouNaLuta = true;
    return;
  }
#else
  if (luta) {
    telemetria_wifi_desliga("fim da contagem, a luta vai comecar (o radio volta quando o robo voltar para a ESPERA)");
    desligouNaLuta = true;
    return;
  }
#endif
#endif
#if OTA_WIFI
  otaPasso();
#endif
  uint32_t agora = millis();
  // aparelhos na rede do robô: diz no terminal se o celular ou o computador conseguiu entrar (senha e sinal certos)
  static uint32_t tEst = 0;
  if (!modoSta && agora - tEst >= 500) {
    tEst = agora;
    int n = WiFi.softAPgetStationNum();
    if (n != nEstacoes) {
      Log.printf("# WiFi: %d aparelho(s) na rede %s%s\n", n, WIFI_AP_SSID, n > nEstacoes ? " (entrou um)" : " (saiu um)");
      nEstacoes = n;
      estados_aparelho_na_rede(n > 0);     // com aparelho na rede, a partida automática espera (estados.cpp)
    }
  }
  descarrega();
#if WIFI_SERVE_PAINEL
  enviaPainel();
#endif
  if (!algumaReq() && agora - tPasso < WIFI_PASSO_MS) return;   // com uma requisição chegando, lê sem esperar o intervalo
  tPasso = agora;
  // conexões novas: todas as que couberem nas vagas (as outras esperam na fila do lwIP)
  for (uint8_t k = 0; k < MAX_REQ; k++) {
    if (reqs[k].c) continue;
    WiFiClient c = srv.accept();
    if (!c) break;
    Req& r = reqs[k];
    r.c = c; r.n = 0; r.linha1Ok = false; r.linhaVazia = false; r.t0 = agora; r.nc = 0; r.tam = 0;
  }
  // cada conexão lê só o que já chegou; a primeira linha fica guardada e os cabeçalhos são pulados até a linha vazia
  for (uint8_t k = 0; k < MAX_REQ; k++) {
    Req& r = reqs[k];
    if (!r.c) continue;
    while (r.c && r.c.available()) {
      char ch = r.c.read();
      if (!r.linha1Ok) {
        if (ch == '\n') { r.linha[r.n] = 0; r.linha1Ok = true; r.linhaVazia = true; }
        else if (ch != '\r' && r.n < sizeof(r.linha) - 1) r.linha[r.n++] = ch;
      } else {
        if (ch == '\n') {
          if (r.linhaVazia) { atende(r); break; }
          r.cab[r.nc] = 0;                    // fim de um cabeçalho: só o Content-Length (do POST /ota) é guardado
          if (!strncasecmp(r.cab, "content-length:", 15)) r.tam = (uint32_t)strtoul(r.cab + 15, nullptr, 10);
          r.nc = 0; r.linhaVazia = true;
        }
        else if (ch != '\r') { r.linhaVazia = false; if (r.nc < sizeof(r.cab) - 1) r.cab[r.nc++] = ch; }
      }
    }
    if (r.c && agora - r.t0 > 1500) r.c.stop();   // conexão parada ou requisição incompleta: encerrada sem segurar as outras
  }
}

#else
// Versão sem WiFi: as mesmas funções existem, mas não fazem nada e nada do rádio entra no binário.
static void enviaPaineis(const char*, uint16_t, bool) {}
void     telemetria_init() {
  Log.println(F("# WiFi desligado no firmware (USAR_WIFI 0 em config.h): a rede SUMO-ROBO nao existe neste firmware"));
}
void     telemetria_passo() {}
uint8_t  telemetria_paineis() { return 0; }
bool     telemetria_wifi_ligado() { return false; }
void     telemetria_wifi_desliga(const char*) {}
void     telemetria_wifi_info() { Log.println(F("# WiFi desligado no firmware (USAR_WIFI 0 em config.h)")); }
uint32_t telemetria_descartes_wifi() { return 0; }
#endif
