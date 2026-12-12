// teste_wifi.cpp
// Teste do servidor WiFi do telemetria.cpp (USAR_WIFI 1), no computador. O WiFi.h de mentira
// (teste/unidade/stub_wifi) usa sockets de verdade, então o código do firmware conversa aqui com
// um cliente TCP real: /ping, /cmd, OPTIONS, o /stream em Server-Sent Events, a rede cheia (linha
// de dados descartada, linha de texto guardada e entregue depois, quadros sempre inteiros) e o
// desligamento do rádio quando a luta começa sem nenhum painel conectado. Também a gravação pelo Wi-Fi (OTA): só com a
// partição certa, só em ESPERA, motores parados no começo da gravação e no erro, progresso e desligamento junto com o rádio.
// Uso (uma linha só):
//   g++ -std=c++11 -Wall -Wextra -DUSAR_WIFI=1 -I teste/unidade/stub_wifi -I teste/unidade/stub -I firmware/sumo_esp32 teste/unidade/teste_wifi.cpp firmware/sumo_esp32/telemetria.cpp -o t
//   ./t
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <chrono>
#include <cstring>
#include "WiFi.h"
#include "esp_wifi.h"
#include "ESPmDNS.h"
#include "ArduinoOTA.h"
#include "Update.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include "config.h"
#include "telemetria.h"
#include "estados.h"
#if WIFI_SERVE_PAINEL
#include "src/painel_gz.h"
#endif

#if !USAR_WIFI
#error "este teste precisa de -DUSAR_WIFI=1"
#endif

uint32_t relogio_us = 1000000;
int g_wifi_if_largura = -1, g_wifi_largura = -1;
int g_envio_max = 0;                          // limite de bytes por send() do firmware (lwip/sockets.h de mentira)
WiFiFalso WiFi;
MDNSFalso MDNS;
ArduinoOTAFalso ArduinoOTA;
UpdateFalso Update;
int g_reinicios = 0;
bool g_particao_ota = true;
static bool aparelhoAvisado = false;          // o que o telemetria.cpp avisou à máquina de estados
void estados_aparelho_na_rede(bool sim) { aparelhoAvisado = sim; }
// mapa do rastreador sob demanda (oponente.cpp): aqui o pedido é atendido na hora
static bool mapaAtivo = true;
static int  mapaPedidos = 0;
void tof_mapa(bool ligado) { mapaAtivo = ligado; mapaPedidos++; }
bool tof_mapa_ativo() { return mapaAtivo; }
static Estado estadoFalso = ESPERA;
Estado estado_atual() { return estadoFalso; }
static bool testeAtivo = false, alinhaAtivo = false;
bool estados_teste_ativo() { return testeAtivo; }
bool estados_alinha_ativo() { return alinhaAtivo; }
// motivo da queda da rede (desde 12/12): de onde veio a largada e se o ESP32 reiniciou por falha
static const char* origemFalsa = "";
const char* estados_origem_largada() { return origemFalsa; }
bool estados_reinicio_por_falha() { return false; }
const char* estados_motivo_reinicio() { return "computador"; }
static int motoresParados = 0;
void motores_para() { motoresParados++; }

// O que sai pela "USB" (Serial de mentira) fica guardado para o teste conferir.
static std::string usb;
size_t SerialFalso::write(uint8_t c) { usb.push_back((char)c); return 1; }
SerialFalso Serial;

static int falhas = 0;
static void confere(bool ok, const char* oque, double valor = 0) {
  printf("%s  %-72s %9.1f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}

// Avança o relógio em passos de 1 ms, atendendo a rede a cada passo.
static void bombeia(int ms) { for (int i = 0; i < ms; i++) { relogio_us += 1000; telemetria_passo(); } }

// Cliente TCP do teste (o "navegador").
struct Cliente {
  int fd = -1;
  std::string rx;
  bool abre() {
    fd = socket(AF_INET, SOCK_STREAM, 0);
    int pequeno = 2048; setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &pequeno, sizeof(pequeno));
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(8080);
    if (connect(fd, (sockaddr*)&a, sizeof(a)) != 0) { perror("connect"); close(fd); fd = -1; return false; }
    return true;
  }
  void manda(const std::string& t) { if (send(fd, t.data(), t.size(), MSG_NOSIGNAL) < 0) perror("send"); }
  void le() {
    char b[4096];
    for (;;) { ssize_t r = recv(fd, b, sizeof(b), MSG_DONTWAIT); if (r <= 0) break; rx.append(b, (size_t)r); }
  }
  bool fechado() { char c; return recv(fd, &c, 1, MSG_PEEK | MSG_DONTWAIT) == 0; }
  void fecha() { if (fd >= 0) close(fd); fd = -1; }
  bool tem(const char* t) const { return rx.find(t) != std::string::npos; }
};

// Lê tudo o que o robô mandou até a rede ficar quieta.
static void drena(Cliente& c, int ms = 400) { for (int i = 0; i < ms; i++) { bombeia(1); c.le(); } }

static std::string lidoDoAnel() { std::string s; int ch; while ((ch = entrada_le()) >= 0) s.push_back((char)ch); return s; }

// Separa os eventos do /stream (depois do "retry: 1000") e confere o formato de cada um.
static bool quadrosInteiros(const std::string& rx, std::vector<std::string>& linhas) {
  size_t ini = rx.find("retry: 1000\n\n");
  if (ini == std::string::npos) return false;
  size_t pos = ini + strlen("retry: 1000\n\n");
  while (pos < rx.size()) {
    size_t fim = rx.find("\n\n", pos);
    if (fim == std::string::npos) return pos == rx.size();      // sobrou só a ponta do último quadro, ainda por chegar
    std::string ev = rx.substr(pos, fim - pos);
    if (ev.compare(0, 6, "data: ") != 0) return false;
    if (ev.find("data: ", 6) != std::string::npos) return false; // dois quadros misturados
    if (ev.find('\n') != std::string::npos) return false;
    linhas.push_back(ev.substr(6));
    pos = fim + 2;
  }
  return true;
}

// Conta as linhas que começam com a letra dada ("D,", "Q,"...) nos quadros do /stream.
static int contaLinhas(const std::string& rx, char tipo) {
  std::vector<std::string> linhas;
  quadrosInteiros(rx.compare(0, 6, "retry:") == 0 ? rx : "retry: 1000\n\n" + rx, linhas);   // rx pode ter perdido o começo (rx.clear())
  int n = 0;
  for (size_t i = 0; i < linhas.size(); i++) if (linhas[i].size() > 1 && linhas[i][0] == tipo && linhas[i][1] == ',') n++;
  return n;
}
static int contaUsb(char tipo) {
  int n = 0; size_t pos = 0; std::string pad; pad.push_back('\n'); pad.push_back(tipo); pad.push_back(',');
  std::string u = "\n" + usb;
  while ((pos = u.find(pad, pos)) != std::string::npos) { n++; pos += 3; }
  return n;
}
// Um segundo de telemetria completa (D, Q, A e J a 20 ms, M a 250 ms, Z a 100 ms), como o stream do firmware manda.
static void umSegundoDeTelemetria(Cliente& p) {
  for (int ms = 0; ms < 1000; ms++) {
    relogio_us += 1000;
    if (ms % 20 == 0) { Log.printf("D,%d,x\n", ms); Log.printf("Q,%d,x\n", ms); Log.printf("A,%d,x\n", ms); Log.printf("J,%d,x\n", ms); }
    if (ms % 250 == 0) Log.printf("M,%d,x\n", ms);
    if (ms % 100 == 0) Log.printf("Z,%d,x\n", ms);
    telemetria_passo(); p.le();
  }
  drena(p, 30);
}

int main() {
  ajustes().wifi_leve = false;                      // os testes abaixo são do stream completo; o Wi-Fi leve tem a seção dele
  telemetria_init();
  confere(telemetria_wifi_ligado(), "telemetria_init liga o WiFi");
  confere(g_wifi_if_largura == WIFI_IF_AP && g_wifi_largura == WIFI_BW_HT20, "o ponto de acesso trabalha em 20 MHz (HT20)");
  confere(usb.find("conecte na rede \"SUMO-ROBO\"") != std::string::npos, "USB mostra a rede e o endereco");
  confere(WiFi.apConfigs >= 1, "endereço e DHCP da rede própria configurados de forma explícita", WiFi.apConfigs);

  // ---- /ping e cabeçalhos CORS (o painel abre do disco, origem diferente do robô)
  Cliente c;
  c.abre(); c.manda("GET /ping HTTP/1.1\r\nHost: x\r\n\r\n"); drena(c, 40);
  confere(c.tem("200 OK") && c.tem("Content-Length: 4\r\n\r\npong"), "/ping responde so pong (o painel confere o texto exato)");
  confere(c.tem("Access-Control-Allow-Origin: *"), "/ping libera o CORS");
  // desde 02/12 o /ping e o /cmd mantêm a conexão (keep-alive): o controle remoto manda tudo pela mesma conexão
  confere(c.tem("Connection: keep-alive") && !c.fechado(), "/ping mantem a conexao (keep-alive)");
  c.rx.clear(); c.manda("GET /ping?r=1 HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(c.tem("\r\n\r\npong 0"), "/ping?r=1 (controle remoto): pong e a forca do sinal (0 sem medida no computador)");
  c.rx.clear(); c.manda("GET /cmd?c=um HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(c.tem("Content-Length: 2\r\n\r\nok"), "/cmd sem r=1: resposta ok de sempre");
  c.rx.clear(); c.manda("GET /cmd?c=dois HTTP/1.1\r\n\r\nGET /cmd?c=tres HTTP/1.1\r\n\r\n"); drena(c, 60);
  confere(lidoDoAnel() == "um\ndois\ntres\n", "/cmd pela mesma conexao, um atras do outro e dois juntos: os tres chegam na ordem");
  {
    auto respostas = [&]() { size_t n = 0, p = 0; while ((p = c.rx.find("HTTP/1.1 200", p)) != std::string::npos) { n++; p++; } return n; };
    for (int i = 0; i < 40 && respostas() < 2; i++) { usleep(5000); bombeia(1); c.le(); }   // a segunda resposta, no tempo de verdade
    confere(respostas() == 2, "e cada um tem a sua resposta", (double)respostas());
  }
  bombeia(WIFI_VIVO_MS + 50); c.le();
  confere(c.fechado(), "conexao mantida parada por mais de WIFI_VIVO_MS: o robo fecha");
  c.fecha();
  // vagas cheias de conexões mantidas e paradas: a conexão nova é atendida (a parada há mais tempo cede a vaga)
  {
    Cliente v[6];
    for (int i = 0; i < 4; i++) { v[i].abre(); v[i].manda("GET /ping HTTP/1.1\r\n\r\n"); drena(v[i], 30); }
    Cliente n; n.abre(); n.manda("GET /cmd?c=nova HTTP/1.1\r\n\r\n"); drena(n, 200);
    confere(n.tem("200 OK") && lidoDoAnel() == "nova\n", "vagas cheias de conexoes paradas: a conexao nova e atendida");
    for (int i = 0; i < 4; i++) v[i].fecha();
    n.fecha();
    bombeia(50);
  }
  // o navegador fecha a conexão mantida: a vaga sai na hora
  { Cliente f; f.abre(); f.manda("GET /ping HTTP/1.1\r\n\r\n"); drena(f, 30); f.fecha(); bombeia(20);
    Cliente g; g.abre(); g.manda("GET /cmd?c=depois HTTP/1.1\r\n\r\n"); drena(g, 60);
    confere(lidoDoAnel() == "depois\n", "conexao mantida fechada pelo navegador: o servidor segue atendendo"); g.fecha(); }

  // ---- /cmd entra no anel e sai pela entrada_le() como texto digitado
  c = Cliente(); c.abre(); c.manda("GET /cmd?c=mov%20100%200%20250%201 HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(c.tem("200 OK"), "/cmd responde 200");
  confere(lidoDoAnel() == "mov 100 0 250 1\n", "/cmd decodifica %20 e entrega o comando inteiro");
  c.fecha();
  c = Cliente(); c.abre(); c.manda("GET /cmd?c=pwm+30+30+250&x=1 HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(lidoDoAnel() == "pwm 30 30 250\n", "/cmd aceita + como espaco e para no &");
  c.fecha();
  c = Cliente(); c.abre(); c.manda("GET /cmd?c= HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(lidoDoAnel() == "\n", "/cmd vazio vale um ENTER");
  c.fecha();

  // ---- conexão parada (o navegador abre conexões de reserva sem mandar nada): não segura as outras requisições
  {
    Cliente parado; parado.abre();                    // conecta e não manda nada
    bombeia(5);
    Cliente rapido; rapido.abre(); rapido.manda("GET /ping HTTP/1.1\r\n\r\n");
    int ms = 0; while (ms < 1400 && !rapido.tem("pong")) { bombeia(1); rapido.le(); ms++; }
    confere(rapido.tem("pong"), "com uma conexão parada aberta, o /ping é atendido na hora (ms)", ms);
    confere(ms < 50, "sem esperar a conexão parada expirar", ms);
    bombeia(1600);
    confere(parado.fechado(), "a conexão parada é encerrada depois de 1,5 s");
    parado.fecha(); rapido.fecha();
  }

  // ---- ordem e atraso dos comandos do painel (sessão s, sequência n, instante t em ms desde que a página abriu)
  {
    auto cmd = [&](const char* q) { Cliente k; k.abre(); std::string r = std::string("GET /cmd?") + q + " HTTP/1.1\r\n\r\n"; k.manda(r); drena(k, 30); k.fecha(); };
    usb.clear();
    uint32_t base = (uint32_t)(relogio_us / 1000);    // a página "abriu" agora: t = ms desde então
    char q[160];
    snprintf(q, sizeof(q), "c=s1&s=77&n=1&t=%u", 0u); cmd(q);
    confere(lidoDoAnel() == "s1\n", "comando com sessão, sequência e instante entra normalmente");
    uint32_t agora = (uint32_t)(relogio_us / 1000) - base;
    snprintf(q, sizeof(q), "c=stop&s=77&n=3&t=%u", agora); cmd(q);
    snprintf(q, sizeof(q), "c=go&s=77&n=2&t=%u", agora > 50 ? agora - 50 : 0); cmd(q);    // o go foi dado antes do stop e chegou depois
    confere(lidoDoAnel() == "stop\n", "um go que chega depois do stop (sequência menor) é ignorado");
    confere(usb.find("fora de ordem") != std::string::npos, "e o terminal avisa");
    snprintf(q, sizeof(q), "c=stop&s=77&n=3&t=%u", agora); cmd(q);
    confere(lidoDoAnel().empty(), "o mesmo comando repetido (mesma sequência) também é ignorado");
    bombeia(3000);                                    // 3 s depois de a página abrir
    agora = (uint32_t)(relogio_us / 1000) - base;
    snprintf(q, sizeof(q), "c=go&s=77&n=4&t=%u", agora - 2500); cmd(q);  // dado há 2,5 s
    confere(lidoDoAnel().empty() && usb.find("atrasado") != std::string::npos, "um go que chega 2,5 s atrasado é ignorado por segurança");
    snprintf(q, sizeof(q), "c=mov+300+0+250+3&s=77&n=5&t=%u", agora - 2500); cmd(q);
    confere(lidoDoAnel().empty(), "um mov atrasado também é ignorado");
    snprintf(q, sizeof(q), "c=stop&s=77&n=6&t=%u", agora - 2500); cmd(q);
    confere(lidoDoAnel() == "stop\n", "o stop atrasado vale (parar nunca é perigoso)");
    agora = (uint32_t)(relogio_us / 1000) - base;
    snprintf(q, sizeof(q), "c=go&s=77&n=7&t=%u", agora); cmd(q);
    confere(lidoDoAnel() == "go\n", "o go na hora vale");
    snprintf(q, sizeof(q), "c=go&s=99&n=1&t=5"); cmd(q);
    confere(lidoDoAnel() == "go\n", "outra página (sessão nova) começa a própria sequência");
    cmd("c=go");
    confere(lidoDoAnel() == "go\n", "comando sem sessão (painel antigo) vale como antes");
  }

  // ---- OPTIONS (consulta prévia do navegador), caminho inexistente e método errado
  c = Cliente(); c.abre(); c.manda("OPTIONS /cmd HTTP/1.1\r\nOrigin: null\r\n\r\n"); drena(c, 40);
  confere(c.tem("204") && c.tem("Access-Control-Allow-Private-Network: true"), "OPTIONS responde 204 com permissao da rede local");
  c.fecha();
  c = Cliente(); c.abre(); c.manda("GET /nada HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(c.tem("404"), "caminho desconhecido: 404");
  c.fecha();
  c = Cliente(); c.abre(); c.manda("POST /cmd HTTP/1.1\r\n\r\n"); drena(c, 40);
  confere(c.tem("405"), "POST: 405");
  c.fecha();
  confere(lidoDoAnel().empty(), "as requisições recusadas não deixam comando no anel");

#if WIFI_SERVE_PAINEL
  // ---- "/" entrega o painel inteiro comprimido (src/painel_gz.h), aos poucos e sem segurar o loop, só em ESPERA
  {
    Cliente g; g.abre(); g.manda("GET / HTTP/1.1\r\nHost: 192.168.4.1\r\nAccept-Encoding: gzip\r\n\r\n");
    double piorPasso = 0; int voltas = 0;
    Cliente q;                                        // no meio da entrega, um /ping em outra conexão
    bool pingNoMeio = false;
    for (int i = 0; i < 20000 && !g.fechado(); i++) {
      auto t0 = std::chrono::steady_clock::now();
      bombeia(1);
      double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
      if (us > piorPasso) piorPasso = us;
      voltas++;
      if (i % 3 == 0) g.le();                         // o navegador lê mais devagar que o robô manda
      if (i == 2) { q.abre(); q.manda("GET /ping HTTP/1.1\r\n\r\n"); }
      if (i > 2 && q.fd >= 0) { q.le(); if (q.tem("pong")) { pingNoMeio = true; q.fecha(); } }
    }
    g.le();
    size_t fimCab = g.rx.find("\r\n\r\n");
    std::string cab = fimCab == std::string::npos ? "" : g.rx.substr(0, fimCab);
    std::string corpo = fimCab == std::string::npos ? "" : g.rx.substr(fimCab + 4);
    char tam[64]; snprintf(tam, sizeof(tam), "Content-Length: %u", (unsigned)PAINEL_GZ_N);
    confere(cab.find("200 OK") != std::string::npos && cab.find("Content-Encoding: gzip") != std::string::npos &&
            cab.find("text/html") != std::string::npos && cab.find(tam) != std::string::npos, "/ entrega o painel em gzip, com o tamanho certo");
    confere(corpo.size() == PAINEL_GZ_N && memcmp(corpo.data(), PAINEL_GZ, PAINEL_GZ_N) == 0, "o painel chega inteiro e igual ao do firmware (bytes)", (double)corpo.size());
    confere(g.fechado(), "e a conexão fecha no fim (Connection: close)");
    confere(piorPasso < 5000, "o loop nunca espera a rede: pior volta durante a entrega (us)", piorPasso);
    confere(pingNoMeio, "no meio da entrega, outra requisição (/ping) é atendida");
    printf("       %u bytes em %d voltas do loop\n", (unsigned)PAINEL_GZ_N, voltas);
    g.fecha();
    // /index.html também serve, e fora da ESPERA o robô não entrega a página
    Cliente h; h.abre(); h.manda("GET /index.html HTTP/1.1\r\n\r\n"); drena(h, 60);
    confere(h.tem("200 OK") && h.tem("Content-Encoding: gzip"), "/index.html também entrega o painel");
    h.fecha(); bombeia(5);
    // a página vem sem o three.js; a vista 3D sai em /3d.js só quando a página pede
    confere(PAINEL_GZ_N < 70000, "a página do painel vem leve, sem o three.js (bytes comprimidos)", (double)PAINEL_GZ_N);
    {
      Cliente j; j.abre(); j.manda("GET /3d.js HTTP/1.1\r\n\r\n");
      for (int i = 0; i < 20000 && !j.fechado(); i++) { bombeia(1); j.le(); }
      j.le();
      size_t fc = j.rx.find("\r\n\r\n");
      std::string cab3 = fc == std::string::npos ? "" : j.rx.substr(0, fc), corpo3 = fc == std::string::npos ? "" : j.rx.substr(fc + 4);
      confere(cab3.find("application/javascript") != std::string::npos && cab3.find("Content-Encoding: gzip") != std::string::npos &&
              corpo3.size() == PAINEL3D_GZ_N && memcmp(corpo3.data(), PAINEL3D_GZ, PAINEL3D_GZ_N) == 0,
              "/3d.js entrega a vista 3D (three.js) inteira, em gzip", (double)corpo3.size());
      j.fecha(); bombeia(5);
    }
#if WIFI_NA_LUTA
    ajustes().wifi_luta = true;                       // na luta, com o rádio mantido de propósito
    estadoFalso = BUSCA;
    Cliente l; l.abre(); l.manda("GET / HTTP/1.1\r\n\r\n"); drena(l, 60);
    confere(l.tem("503") && !l.tem("Content-Encoding: gzip"), "na luta (fora da ESPERA) o painel não é entregue: 503");
    l.fecha();
    estadoFalso = ESPERA; ajustes().wifi_luta = false; bombeia(5);
    confere(telemetria_wifi_ligado(), "e o rádio continua ligado");
#elif WIFI_DESLIGA_ANTES_MS < T_CONTAGEM_MS
    estadoFalso = CONTAGEM;
    Cliente l; l.abre(); l.manda("GET / HTTP/1.1\r\n\r\n"); drena(l, 60);
    confere(l.tem("503") && !l.tem("Content-Encoding: gzip"), "na contagem (fora da ESPERA) o painel não é entregue: 503");
    l.fecha();
    estadoFalso = ESPERA; bombeia(5);
    confere(telemetria_wifi_ligado(), "e o rádio continua ligado");
#endif
    // (com o rádio saindo no aperto do botão, fora da ESPERA não existe rede para pedir o painel)
  }
#endif

  // ---- /stream: cada linha do Log vira um evento "data: ..."
  Cliente p; p.abre(); p.manda("GET /stream HTTP/1.1\r\nAccept: text/event-stream\r\n\r\n"); drena(p, 40);
  confere(p.tem("text/event-stream") && p.tem("retry: 1000"), "/stream abre o fluxo de eventos");
  confere(telemetria_paineis() == 1, "um painel conectado", telemetria_paineis());
  Log.println("D,1,2,3"); Log.println("# ola"); drena(p, 20);
  confere(p.tem("data: D,1,2,3\n\n") && p.tem("data: # ola\n\n"), "as linhas do Log chegam como eventos SSE");

  // ---- rede cheia: o painel não lê, o robô nunca espera
  {
    uint32_t desc0 = telemetria_descartes_wifi();
    srand(7);
    int enviadas = 0;
    for (int i = 0; i < 4000 && telemetria_descartes_wifi() == desc0; i++) {
      char l[500]; int n = 20 + rand() % 400;
      int k = snprintf(l, sizeof(l), "D,%d,", i);
      for (; k < n; k++) l[k] = 'a' + (k % 26);
      l[k] = 0;
      Log.println(l); enviadas++;
    }
    confere(telemetria_descartes_wifi() > desc0, "rede cheia: linha de dados descartada em vez de travar", telemetria_descartes_wifi() - desc0);
    // o socket está cheio agora: uma linha de texto não pode se perder
    Log.println("# importante");
    for (int i = 0; i < 50; i++) { Log.println("D,999999,descartavel"); }   // enquanto deve o resto, o painel não recebe linha nova no meio
    drena(p, 800);
    std::vector<std::string> linhas;
    confere(quadrosInteiros(p.rx, linhas), "depois de encher e drenar, todos os quadros estão inteiros");
    bool achou = false; int ant = -1; bool cresce = true;
    for (size_t i = 0; i < linhas.size(); i++) {
      if (linhas[i] == "# importante") achou = true;
      if (linhas[i].compare(0, 2, "D,") == 0 && linhas[i] != "D,1,2,3") { int n = atoi(linhas[i].c_str() + 2); if (n != 999999) { if (n <= ant) cresce = false; ant = n; } }
    }
    confere(achou, "a linha de texto que não coube na hora foi entregue depois");
    confere(cresce, "as linhas de dados chegam em ordem (só faltam as descartadas)");
    (void)enviadas;
    // a rede se recupera: a linha seguinte chega normal
    Log.println("# depois"); drena(p, 40);
    confere(p.tem("data: # depois\n\n"), "passada a rede cheia, o fluxo volta ao normal");
  }

  // ---- envio parcial: a rede aceita só alguns bytes por vez e o resto da linha sai nas voltas seguintes
  {
    p.rx.clear();
    p.manda("");                                         // nada a enviar, só garante o socket vivo
    g_envio_max = 7;
    Log.println("# parcial um dois tres quatro cinco seis sete");
    drena(p, 200);
    confere(p.tem("data: # parcial um dois tres quatro cinco seis sete\n\n"), "envio parcial: a linha de texto chega inteira, 7 bytes por volta");
    Log.println("D,77,parcial"); drena(p, 100);
    Log.println("# fim do parcial"); drena(p, 100);
    g_envio_max = 0;
    std::vector<std::string> linhas;
    confere(quadrosInteiros("retry: 1000\n\n" + p.rx, linhas), "envio parcial: nenhum quadro cortado ou misturado");
    confere(p.tem("data: # fim do parcial\n\n"), "envio parcial: o fluxo continua depois");
  }

  // ---- rajada de texto (o cabeçalho do s1) com a rede devagar: nenhuma linha some. Até 10/11 só a primeira linha que
  // coube em parte era guardada e as seguintes eram descartadas; o G do último ToF (TD) se perdia e o painel ficava com
  // "ToF 6/6" até o robô reiniciar
  {
    p.rx.clear();
    g_envio_max = 7;
    for (int i = 0; i < 7; i++) {
      Log.printf("G,%d,S%d,10,20,30,18.7,0\n", i, i);
      Log.printf("I,%d,1\n", i);
      Log.printf("C,%d,1.0000,0.00,0,0,0,0.00,0\n", i);
      Log.println("D,1,dado no meio do cabecalho");                // dado pode faltar; texto não
    }
    Log.println("F,1,1,0,1,7,0,1,0,0,0,0,0,0");
    drena(p, 3000);
    g_envio_max = 0;
    std::vector<std::string> linhas;
    bool inteiros = quadrosInteiros("retry: 1000\n\n" + p.rx, linhas);
    confere(inteiros, "rajada com envio parcial: quadros inteiros");
    std::string ordem;
    for (auto& l : linhas) if (l[0] == 'G' || l[0] == 'I' || l[0] == 'C' || l[0] == 'F') ordem += l.substr(0, 3) + " ";
    confere(ordem == "G,0 I,0 C,0 G,1 I,1 C,1 G,2 I,2 C,2 G,3 I,3 C,3 G,4 I,4 C,4 G,5 I,5 C,5 G,6 I,6 C,6 F,1 ",
            "rajada com envio parcial: todas as linhas de texto chegam, na ordem (o G,6 do TD inclusive)");
    if (ordem.size() < 80) printf("    chegou: %s\n", ordem.c_str());
  }
  {
    // a mesma rajada com o socket cheio de dados antes (o stream completo a 20 ms rodando quando o painel pede o s1)
    p.rx.clear();
    uint32_t desc0 = telemetria_descartes_wifi();
    for (int i = 0; i < 4000 && telemetria_descartes_wifi() == desc0; i++) {
      char l[500]; int k = snprintf(l, sizeof(l), "D,%d,", i);
      for (; k < 380; k++) l[k] = 'a' + (k % 26);
      l[k] = 0; Log.println(l);
    }
    for (int i = 0; i < 7; i++) {
      Log.printf("G,%d,S%d,10,20,30,18.7,0\n", i, i);
      Log.printf("I,%d,1\n", i);
      Log.printf("C,%d,1.0000,0.00,0,0,0,0.00,0\n", i);
    }
    Log.println("F,1,1,0,1,7,0,1,0,0,0,0,0,0");
    drena(p, 3000);
    std::vector<std::string> linhas;
    confere(quadrosInteiros("retry: 1000\n\n" + p.rx.substr(p.rx.find("data: ")), linhas), "rajada com socket cheio: quadros inteiros");
    int g = 0, ii = 0, c = 0, f = 0;
    for (auto& l : linhas) { g += l[0] == 'G'; ii += l[0] == 'I'; c += l[0] == 'C'; f += l[0] == 'F'; }
    confere(g == 7 && ii == 7 && c == 7 && f == 1, "rajada com socket cheio: os 7 G, 7 I, 7 C e o F chegam", g * 1000 + ii * 100 + c * 10 + f);
  }

  // ---- controle remoto (/stream?c=1): só o texto e a linha U, que não vai para o painel completo nem para a USB
  {
    p.fecha(); bombeia(20);
    Cliente pc; pc.abre(); pc.manda("GET /stream?c=1 HTTP/1.1\r\n\r\n"); drena(pc, 40);
    Cliente pp; pp.abre(); pp.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(pp, 40);
    confere(telemetria_controles() == 1 && telemetria_paineis() == 2, "controle remoto e painel conectados juntos", telemetria_controles());
    pc.rx.clear(); pp.rx.clear(); usb.clear();
    Log.println("D,9,9,9"); Log.println("A,1,2,3"); Log.println("# texto para todos");
    telemetria_envia_controle("U,0,1,0,0,-1,0,0,0,-1,0,0,0,0,2,1");
    drena(pc, 30); pp.le();
    confere(pc.tem("data: # texto para todos") && !pc.tem("data: D,") && !pc.tem("data: A,"), "o controle recebe o texto e nao as linhas de dados");
    confere(pc.tem("data: U,0,1,0"), "o controle recebe a linha U");
    confere(pp.tem("data: D,9,9,9") && !pp.tem("data: U,"), "o painel completo recebe os dados e nao a linha U");
    confere(usb.find("U,0,1") == std::string::npos, "a linha U nao sai pela USB");
    // alcance maior do controle (wifi alcance 1): 15 dBm com o controle conectado, de volta a 8,5 dBm sem ele por 8 s
    confere(WiFi.txPower == WIFI_POWER_8_5dBm, "rede propria na potencia de fabrica (8,5 dBm)", WiFi.txPower);
    confere(telemetria_alcance(true) && WiFi.txPower == WIFI_POWER_15dBm && telemetria_alcance_maior(), "wifi alcance 1: 15 dBm", WiFi.txPower);
    bombeia(WIFI_ALCANCE_SOLTA_MS + 500);
    confere(telemetria_alcance_maior() && WiFi.txPower == WIFI_POWER_15dBm, "com o controle conectado o alcance maior continua", WiFi.txPower);
    pc.fecha(); bombeia(20);
    confere(telemetria_controles() == 0, "controle desconectado", telemetria_controles());
    bombeia(WIFI_ALCANCE_SOLTA_MS - 1000);
    confere(telemetria_alcance_maior(), "sem o controle ha menos de 8 s: alcance maior ainda", WiFi.txPower);
    bombeia(1500);
    confere(!telemetria_alcance_maior() && WiFi.txPower == WIFI_POWER_8_5dBm, "sem o controle por 8 s: de volta a 8,5 dBm sozinho", WiFi.txPower);
    confere(!telemetria_alcance(false) && WiFi.txPower == WIFI_POWER_8_5dBm, "wifi alcance 0: potencia de fabrica", WiFi.txPower);
    pp.fecha(); bombeia(20);
    p = Cliente(); p.abre(); p.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(p, 40);
  }

  // ---- desligar o rádio fecha tudo
  usb.clear();
  telemetria_wifi_desliga("teste");
  confere(!telemetria_wifi_ligado(), "wifi off desliga o radio");
  confere(usb.find("WiFi desligado: teste") != std::string::npos, "o motivo do desligamento aparece na USB");
  drena(p, 10);
  confere(p.fechado(), "o painel conectado é desconectado");
  p.fecha();
  Log.println("D,5,5,5");                                  // sem rádio, o Log continua só na USB
  confere(usb.find("D,5,5,5") != std::string::npos, "sem rádio o Log segue funcionando pela USB");

  // ---- WIFI_DESLIGA_SEM_PAINEL: a luta começa e ninguém está conectado
  usb.clear(); estadoFalso = ESPERA;
  telemetria_init();
  bombeia(10);
  confere(telemetria_wifi_ligado(), "na ESPERA o radio fica ligado mesmo sem painel");
  origemFalsa = "botao de inicio";                  // largada pelo botão (de verdade ou ruído dos motores no fio)
  estadoFalso = CONTAGEM; bombeia(5);
#if !WIFI_NA_LUTA && WIFI_DESLIGA_ANTES_MS >= T_CONTAGEM_MS
  // desde 09/11: o rádio sai no aperto do botão, com os 5 s inteiros de folga até a largada
  confere(!telemetria_wifi_ligado(), "aperto do botao (comeco da contagem): radio desligado na hora, 5 s antes da largada");
  confere(usb.find("contagem da luta") != std::string::npos && usb.find("radio parado em") != std::string::npos,
          "o desligamento explica o motivo e mostra quanto segurou o loop");
  confere(usb.find("largada pelo botao de inicio; se ninguem apertou, foi ruido dos motores") != std::string::npos,
          "o desligamento diz que a largada veio do botao (ruido dos motores, se ninguem apertou)");
  estadoFalso = BUSCA; bombeia(5);
  confere(!telemetria_wifi_ligado(), "na luta o radio continua desligado");
#else
  confere(telemetria_wifi_ligado(), "na contagem de 5 s o radio continua ligado (o modo autonomo conta logo depois de ligar)");
#endif
#if WIFI_NA_LUTA
  estadoFalso = BUSCA; bombeia(5);
  confere(!telemetria_wifi_ligado(), "luta iniciada sem painel: radio desligado sozinho");
  confere(usb.find("luta iniciada") != std::string::npos, "o desligamento automatico explica o motivo");
#elif WIFI_DESLIGA_ANTES_MS < T_CONTAGEM_MS
  // o rádio sai WIFI_DESLIGA_ANTES_MS antes do fim da contagem, com o robô parado, e não na largada
  bombeia(T_CONTAGEM_MS - WIFI_DESLIGA_ANTES_MS - 100);
  confere(telemetria_wifi_ligado(), "contagem antes de WIFI_DESLIGA_ANTES_MS do fim: radio ligado");
  bombeia(150);
  confere(!telemetria_wifi_ligado(), "WIFI_DESLIGA_ANTES_MS antes do fim da contagem: radio desligado, com o robo parado");
  confere(usb.find("contagem da luta") != std::string::npos && usb.find("radio parado em") != std::string::npos,
          "o desligamento explica o motivo e mostra quanto segurou o loop");
  estadoFalso = BUSCA; bombeia(5);
  confere(!telemetria_wifi_ligado(), "na luta o radio continua desligado");
#endif
#if WIFI_VOLTA_NA_ESPERA
  // de volta na ESPERA, o rádio volta sozinho depois de 1 s (para calibrar e gravar pelo Wi-Fi sem reiniciar)
  estadoFalso = ESPERA; bombeia(500);
  confere(!telemetria_wifi_ligado(), "ESPERA ha 0,5 s depois da luta: radio ainda desligado");
  bombeia(600);
  confere(telemetria_wifi_ligado(), "ESPERA ha mais de 1 s depois da luta: radio religado sozinho");
  confere(usb.find("WiFi religado") != std::string::npos, "a volta do radio aparece no terminal");
  telemetria_wifi_desliga("wifi off do terminal"); bombeia(1500);
  confere(!telemetria_wifi_ligado(), "o wifi off do terminal nao volta sozinho na ESPERA");
#endif

  // ---- com painel conectado
  usb.clear(); estadoFalso = ESPERA;
  telemetria_init();
  p = Cliente(); p.abre(); p.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(p, 40);
  confere(telemetria_paineis() == 1, "painel reconectado depois de religar o radio", telemetria_paineis());
  // a rede tinha caído (o rádio desligou na luta ou pelo wifi off): o painel que volta recebe o motivo, uma vez só
  confere(usb.find("! a rede caiu ha ") != std::string::npos && usb.find("o radio do robo desligou (") != std::string::npos,
          "o painel que conecta depois da queda recebe o motivo num aviso");
  {
    const size_t antes = usb.size();
    Cliente p2; p2.abre(); p2.manda("GET /stream?c=1 HTTP/1.1\r\n\r\n"); drena(p2, 40);
    confere(usb.find("! a rede caiu ha ", antes) == std::string::npos, "o motivo da queda sai uma vez so (o controle que conecta depois nao repete)");
    p2.fecha(); bombeia(20);
  }
#if WIFI_NA_LUTA
  // WIFI_NA_LUTA 1 (demonstração): a luta não desliga o rádio com o painel conectado; o painel sair desliga
  estadoFalso = BUSCA; bombeia(20);
  confere(telemetria_wifi_ligado(), "luta com painel conectado: radio continua ligado");
  p.fecha(); bombeia(20);
  confere(!telemetria_wifi_ligado(), "o painel saiu durante a luta: radio desligado");
#else
  // de fábrica, o rádio sai na luta mesmo com o painel conectado e com o "ajuste wifi 1" gravado
  ajustes().wifi_luta = true;
  estadoFalso = BUSCA; bombeia(20);
  confere(!telemetria_wifi_ligado(), "luta com painel conectado e ajuste wifi 1: radio desligado mesmo assim");
  ajustes().wifi_luta = false; p.fecha();
#endif

  // ---- Wi-Fi leve: pelo rádio só o essencial, a USB segue completa
  usb.clear(); estadoFalso = ESPERA; ajustes().wifi_leve = false;       // a rede cheia a seguir é do stream completo
  telemetria_init();
  p = Cliente(); p.abre(); p.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(p, 40);
  // ---- a linha A (50 Hz) é dado: com a rede cheia é descartada, não guardada como se fosse texto importante
  {
    uint32_t desc0 = telemetria_descartes_wifi();
    for (int i = 0; i < 4000 && telemetria_descartes_wifi() == desc0; i++) {
      char l[400]; int k = snprintf(l, sizeof(l), "A,%d,", i);
      for (; k < 300; k++) l[k] = 'z';
      l[k] = 0; Log.println(l);
    }
    confere(telemetria_descartes_wifi() > desc0, "rede cheia: linha A descartada como dado", telemetria_descartes_wifi() - desc0);
    p.fecha(); bombeia(20);                              // o painel cheio sai; o próximo conecta limpo
    p = Cliente(); p.abre(); p.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(p, 40);
  }
  p.rx.clear(); usb.clear(); ajustes().wifi_leve = true;
  umSegundoDeTelemetria(p);
  int nD = contaLinhas(p.rx, 'D'), nQ = contaLinhas(p.rx, 'Q'), nM = contaLinhas(p.rx, 'M'), nZ = contaLinhas(p.rx, 'Z'), nJ = contaLinhas(p.rx, 'J');
  confere(nD >= 9 && nD <= 11, "leve: D a cada 100 ms no rádio (10 por segundo)", nD);
  confere(nQ >= 3 && nQ <= 5, "leve: Q a cada 250 ms no rádio (4 por segundo)", nQ);
  int nA = contaLinhas(p.rx, 'A');
  confere(nA >= 3 && nA <= 5, "leve: A a cada 250 ms no rádio (4 por segundo)", nA);
  confere(nM >= 1 && nM <= 3, "leve: o mapa M vai para o rádio a cada WIFI_LEVE_M_MS (2 por segundo, metade do completo)", nM);
  confere(WIFI_LEVE_M_MS > 0 && nM < contaUsb('M'), "leve: o mapa vai com menos frequência que na USB", nM);
  confere(nZ == 10, "leve: a Z do alinhamento passa inteira", nZ);
  confere(nJ == 50, "leve: a J da calibração da pista passa inteira", nJ);
  confere(contaUsb('D') == 50 && contaUsb('Q') == 50 && contaUsb('A') == 50 && contaUsb('M') == 4, "leve: a USB continua completa (D, Q, A e M)", contaUsb('D'));
  Log.println("# texto comum"); Log.println("F,1,1,0,1,5,0,1,0,0,0,1"); drena(p, 20);
  confere(p.tem("data: # texto comum\n\n") && p.tem("data: F,1,1,0,1,5,0,1,0,0,0,1\n\n"), "leve: textos e linhas do cabeçalho passam sem corte");
  p.manda("GET /cmd?c=mov%20100%200%20250%203 HTTP/1.1\r\n\r\n"); drena(p, 5);
  { Cliente c2; c2.abre(); c2.manda("GET /cmd?c=mov%20100%200%20250%203 HTTP/1.1\r\nHost: x\r\n\r\n"); drena(c2, 20);
    confere(c2.tem("200 OK") && lidoDoAnel().find("mov 100 0 250 3\n") != std::string::npos, "leve: o comando do controle remoto chega ao anel"); c2.fecha(); }
  confere(contaLinhas(p.rx, 'D') >= 9, "leve: o painel continua recebendo dados");

  // voltando ao completo, o stream sai inteiro de novo
  ajustes().wifi_leve = false;
  usb.clear(); p.rx.clear();
  umSegundoDeTelemetria(p);
  confere(contaLinhas(p.rx, 'D') >= 45 && contaLinhas(p.rx, 'M') == 4, "completo: D a 50 Hz e o mapa voltam", contaLinhas(p.rx, 'D'));
  p.fecha(); bombeia(20);

  // ---- gravação pelo Wi-Fi (OTA)
  {
    const size_t npos = std::string::npos;
    estadoFalso = ESPERA; ajustes().wifi_leve = false;
    // partição sem lugar para o firmware novo (Huge APP): avisa no boot e segue sem OTA
    telemetria_wifi_desliga("teste"); bombeia(5);
    g_particao_ota = false; usb.clear();
    int b0 = ArduinoOTA.begins;
    telemetria_init(); bombeia(5);
    confere(ArduinoOTA.begins == b0 && usb.find("! OTA: a tabela de particoes") != npos, "OTA: partição sem OTA avisa no boot e não liga a gravação");
    int h0 = ArduinoOTA.handles; bombeia(50);
    confere(ArduinoOTA.handles == h0, "OTA: sem a partição, nenhum pedido de gravação é lido", ArduinoOTA.handles - h0);
    // com a partição certa
    telemetria_wifi_desliga("teste"); bombeia(5);
    g_particao_ota = true; usb.clear();
    telemetria_init(); bombeia(5);
    confere(ArduinoOTA.begins == b0 + 1 && ArduinoOTA.hostname == WIFI_NOME_MDNS && ArduinoOTA.porta == OTA_PORTA &&
            ArduinoOTA.senha == OTA_SENHA && !ArduinoOTA.mdns, "OTA: ligada com o nome, a porta e a senha do config.h");
    confere(MDNS.arduinoPorta == OTA_PORTA && MDNS.arduinoSenha, "OTA: a porta da IDE é anunciada no mDNS, com senha", MDNS.arduinoPorta);
    confere(usb.find("# OTA: gravacao pelo Wi-Fi pronta") != npos, "OTA: o boot avisa que a gravação pelo Wi-Fi está pronta");
    h0 = ArduinoOTA.handles; bombeia(100);
    confere(ArduinoOTA.handles - h0 >= 100, "OTA: em ESPERA o pedido de gravação é lido em toda volta", ArduinoOTA.handles - h0);
    testeAtivo = true; h0 = ArduinoOTA.handles; bombeia(50); testeAtivo = false;
    confere(ArduinoOTA.handles == h0, "OTA: com teste mov ou pwm rodando, nenhum pedido é lido", ArduinoOTA.handles - h0);
    alinhaAtivo = true; h0 = ArduinoOTA.handles; bombeia(50); alinhaAtivo = false;
    confere(ArduinoOTA.handles == h0, "OTA: com o alinhamento rodando, nenhum pedido é lido", ArduinoOTA.handles - h0);
    Cliente po; po.abre(); po.manda("GET /stream HTTP/1.1\r\n\r\n"); drena(po, 40);
#if WIFI_NA_LUTA
    // painel conectado: o rádio fica na luta
    estadoFalso = BUSCA; h0 = ArduinoOTA.handles; bombeia(50);
    confere(telemetria_wifi_ligado() && ArduinoOTA.handles == h0, "OTA: em luta (rádio ligado pelo painel), nenhum pedido é lido", ArduinoOTA.handles - h0);
    estadoFalso = ESPERA;
#else
    // na luta o rádio sai, com ele a OTA; de volta na ESPERA, os dois voltam sozinhos
    estadoFalso = BUSCA; h0 = ArduinoOTA.handles; bombeia(50);
    confere(!telemetria_wifi_ligado() && ArduinoOTA.handles == h0, "OTA: em luta o radio e a gravacao saem, nenhum pedido e lido", ArduinoOTA.handles - h0);
    po.fecha(); estadoFalso = ESPERA; bombeia(1100);
    confere(telemetria_wifi_ligado() && ArduinoOTA.begins == b0 + 2, "OTA: de volta na ESPERA, o radio e a gravacao voltam", ArduinoOTA.begins - b0);
#endif
    // uma gravação: motores param no começo, progresso a cada 25%, aviso no fim
    usb.clear(); int m0 = motoresParados;
    ArduinoOTA.inicio();
    for (unsigned i = 0; i <= 100; i += 5) ArduinoOTA.progresso(i * 1000, 100000);
    ArduinoOTA.fim();
    confere(motoresParados == m0 + 1 && usb.find("# OTA: gravando o firmware novo") != npos, "OTA: no começo da gravação os motores param e o terminal avisa");
    int nPct = 0; for (const char* pc : {"# OTA: 25%", "# OTA: 50%", "# OTA: 75%", "# OTA: 100%"}) if (usb.find(pc) != npos) nPct++;
    confere(nPct == 4 && usb.find("# OTA: 5%") == npos, "OTA: progresso no terminal a cada 25%", nPct);
    confere(usb.find("firmware novo gravado e conferido") != npos, "OTA: o fim da gravação é avisado");
    // erro no meio: motores parados de novo e aviso de que o firmware antigo continua
    usb.clear(); m0 = motoresParados;
    ArduinoOTA.erro(OTA_RECEIVE_ERROR);
    confere(motoresParados == m0 + 1 && usb.find("! OTA: erro 3") != npos && usb.find("firmware antigo continua") != npos,
            "OTA: erro na gravação para os motores e avisa que o firmware antigo continua");
    // ---- gravação pelo navegador (POST /ota com o .bin no corpo)
    {
      auto post = [&](const std::string& corpo, size_t declarado, bool fechaNoMeio) {
        Cliente o; o.abre();
        char cab[160]; snprintf(cab, sizeof(cab), "POST /ota HTTP/1.1\r\nHost: 192.168.4.1\r\nContent-Type: application/octet-stream\r\n"
                                                  "Content-Length: %u\r\n\r\n", (unsigned)declarado);
        o.manda(cab); o.manda(corpo);
        if (fechaNoMeio) shutdown(o.fd, SHUT_WR);
        for (int i = 0; i < 400 && !o.fechado(); i++) { bombeia(1); o.le(); }
        o.le(); o.fecha();
        return o.rx;
      };
      std::string fw(200000, '\0');
      for (size_t i = 0; i < fw.size(); i++) fw[i] = (char)(i * 131 + 7);
      fw[0] = (char)0xE9;
      usb.clear(); int m0 = motoresParados, r0 = g_reinicios;
      std::string rx = post(fw, fw.size(), false);
      confere(rx.find("200 OK") != npos && Update.gravado == fw && Update.fimOk && g_reinicios == r0 + 1,
              "OTA pelo navegador: o .bin chega inteiro, é conferido e o robô reinicia", (double)Update.gravado.size());
      confere(motoresParados > m0 && usb.find("# OTA pelo navegador: recebendo 200000 bytes") != npos && usb.find("# OTA pelo navegador: 100%") != npos,
              "OTA pelo navegador: motores parados antes, progresso no terminal");
      // arquivo errado (sem o byte mágico do ESP32): nada gravado, o firmware antigo continua
      std::string ruim = fw; ruim[0] = 'P';
      usb.clear(); r0 = g_reinicios; int a0 = Update.aborts;
      rx = post(ruim, ruim.size(), false);
      confere(rx.find("400") != npos && Update.aborts == a0 + 1 && g_reinicios == r0 && usb.find("firmware antigo continua") != npos,
              "OTA pelo navegador: arquivo que não é firmware do ESP32 é recusado");
      // conexão que cai no meio
      usb.clear(); a0 = Update.aborts;
      rx = post(fw.substr(0, 50000), fw.size(), true);
      confere(Update.aborts == a0 + 1 && g_reinicios == r0 && usb.find("fechou a conexao no meio") != npos,
              "OTA pelo navegador: conexão caída no meio descarta o que chegou");
      // fora da ESPERA e sem a partição: recusado sem tocar na flash
      int b0u = Update.begins;
      testeAtivo = true; rx = post(fw, fw.size(), false); testeAtivo = false;   // robô andando num teste mov ou pwm
      confere(rx.find("503") != npos && Update.begins == b0u, "OTA pelo navegador: com o robô andando (teste), recusado");
      g_particao_ota = false; rx = post(fw, fw.size(), false); g_particao_ota = true;
      confere(rx.find("507") != npos && Update.begins == b0u, "OTA pelo navegador: sem a partição de OTA, recusado com a explicação");
      // OPTIONS (painel aberto do disco): o POST é liberado
      Cliente op; op.abre(); op.manda("OPTIONS /ota HTTP/1.1\r\n\r\n"); drena(op, 30);
      confere(op.tem("Access-Control-Allow-Methods: GET, POST, OPTIONS"), "OPTIONS libera o POST do painel aberto do disco");
      op.fecha(); bombeia(5);
    }
    // "wifi": mostra o estado da OTA
    usb.clear(); telemetria_wifi_info();
    confere(usb.find("servidor DHCP ligado") != npos, "\"wifi\" mostra os aparelhos na rede e o servidor DHCP");
    confere(usb.find("# OTA: pronta") != npos, "OTA: o comando wifi mostra a gravação pronta");
    // rádio desligado: a OTA sai junto
    int e0 = ArduinoOTA.ends;
    telemetria_wifi_desliga("teste"); h0 = ArduinoOTA.handles; bombeia(20);
    confere(ArduinoOTA.ends == e0 + 1 && ArduinoOTA.handles == h0, "OTA: com o rádio desligado a gravação também é desligada");
    po.fecha();
  }

#if WIFI_DNS_PORTAL
  // ---- portal da rede: o DNS responde todo nome com o IP do robô, e o teste de internet do celular vira o painel
  {
    const size_t npos = std::string::npos;
    estadoFalso = ESPERA;
    if (!telemetria_wifi_ligado()) { telemetria_init(); bombeia(5); }
    int u = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in rob; memset(&rob, 0, sizeof(rob));
    rob.sin_family = AF_INET; rob.sin_port = htons(WIFI_DNS_PORTA); rob.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    auto pergunta = [&](const char* nome, uint8_t tipo, uint8_t* resp) {
      uint8_t q[300] = {0x12, 0x34, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 1};   // RD, uma pergunta e um registro EDNS
      int n = 12;
      const char* p = nome;
      while (*p) { const char* f = strchr(p, '.'); int l = f ? (int)(f - p) : (int)strlen(p); q[n++] = l; memcpy(q + n, p, l); n += l; p += l + (f ? 1 : 0); }
      q[n++] = 0; q[n++] = 0; q[n++] = tipo; q[n++] = 0; q[n++] = 1;
      const uint8_t opt[11] = {0, 0, 41, 0x10, 0, 0, 0, 0, 0, 0, 0}; memcpy(q + n, opt, 11); n += 11;
      sendto(u, q, n, 0, (struct sockaddr*)&rob, sizeof(rob));
      int r = -1;
      for (int i = 0; i < 50 && r < 0; i++) { bombeia(1); r = (int)recv(u, resp, 300, MSG_DONTWAIT); }
      return r;
    };
    uint8_t resp[300];
    int n = pergunta("connectivitycheck.gstatic.com", 1, resp);
    confere(n >= 16 && resp[0] == 0x12 && resp[1] == 0x34 && (resp[2] & 0x80) && resp[7] == 1 &&
            resp[n - 4] == 192 && resp[n - 3] == 168 && resp[n - 2] == 4 && resp[n - 1] == 1,
            "DNS do portal: o nome do teste de internet aponta para o robô (192.168.4.1)", n);
    n = pergunta("sumo.robo", 1, resp);
    confere(n >= 16 && resp[7] == 1 && resp[n - 1] == 1, "DNS do portal: sumo.robo também aponta para o robô", n);
    n = pergunta("connectivitycheck.gstatic.com", 28, resp);
    confere(n > 12 && (resp[2] & 0x80) && resp[7] == 0, "DNS do portal: pergunta AAAA recebe resposta sem endereço", n);
    close(u);
    // o teste de internet do Android chega pelo nome e é redirecionado para o painel
    usb.clear();
    Cliente t; t.abre(); t.manda("GET /generate_204 HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\n\r\n"); drena(t, 40);
    confere(t.tem("302 Found") && t.tem("Location: http://192.168.4.1/") && usb.find("teste de internet de 192.168.4.2") != npos,
            "teste de internet do celular: redirecionado para o painel, com aviso no terminal");
    t.fecha(); bombeia(5);
    Cliente ip; ip.abre(); ip.manda("GET /hotspot-detect.html HTTP/1.1\r\nHost: captive.apple.com\r\n\r\n"); drena(ip, 40);
    confere(ip.tem("302 Found"), "teste de internet do iPhone: redirecionado para o painel");
    ip.fecha(); bombeia(5);
    // os endereços do painel valem com qualquer nome no Host, e a página aparece no terminal com o fim da entrega
    usb.clear();
    Cliente pg; pg.abre(); pg.manda("GET / HTTP/1.1\r\nHost: sumo.robo\r\n\r\n");
    for (int i = 0; i < 20000 && !pg.fechado(); i++) { bombeia(1); pg.le(); }
    confere(pg.tem("200 OK") && pg.tem("Content-Encoding: gzip") && usb.find("# WiFi: pedido GET / de 192.168.4.2") != npos &&
            usb.find("# WiFi: painel entregue") != npos, "http://sumo.robo entrega o painel, com o pedido e a entrega no terminal");
    pg.fecha(); bombeia(5);
    Cliente pi; pi.abre(); pi.manda("GET /ping HTTP/1.1\r\nHost: connectivitycheck.gstatic.com\r\n\r\n"); drena(pi, 40);
    confere(pi.tem("pong"), "o /ping do painel responde com qualquer nome no Host");
    pi.fecha(); bombeia(5);
  }
#endif
  // ---- endereço entregue pelo DHCP: linha no terminal (aparelho na rede sem ela não fala com o robô)
  {
    if (!telemetria_wifi_ligado()) { telemetria_init(); bombeia(5); }
    usb.clear();
    arduino_event_info_t inf; inf.wifi_ap_staipassigned.ip.addr = 192u | (168u << 8) | (4u << 16) | (2u << 24);
    confere(WiFi.evento != nullptr, "o evento do DHCP da rede própria é registrado");
    if (WiFi.evento) WiFi.evento(ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED, inf);
    bombeia(5);
    confere(usb.find("# WiFi: aparelho recebeu o endereco 192.168.4.2 do robo (DHCP)") != std::string::npos,
            "endereço entregue pelo DHCP aparece no terminal");
  }
#if WIFI_LIBERA_MAPA
  // ---- mapa do rastreador sob demanda: guardado com o rádio ligado, montado com ele desligado
  {
    estadoFalso = ESPERA;
    if (!telemetria_wifi_ligado()) { telemetria_init(); bombeia(5); }
    confere(!mapaAtivo, "rádio ligado: o mapa do rastreador sai da memória antes da rede");
    telemetria_wifi_desliga("teste do mapa"); bombeia(5);
    confere(mapaAtivo, "rádio desligado: o mapa do rastreador volta");
    // "wifi on" na luta espera a ESPERA; parado, o rádio volta e o mapa sai de novo
    estadoFalso = CONTAGEM; usb.clear();
    telemetria_wifi_liga(); bombeia(50);
    confere(!telemetria_wifi_ligado() && mapaAtivo, "wifi on fora da ESPERA espera o robô parar");
    estadoFalso = ESPERA; bombeia(50);
    confere(telemetria_wifi_ligado() && !mapaAtivo, "wifi on com o robô parado: rádio ligado e mapa guardado");
    usb.clear(); telemetria_wifi_info();
    confere(usb.find("mapa do rastreador guardado") != std::string::npos, "\"wifi\" mostra o mapa guardado");
  }
#endif
  // ---- aparelhos na rede: a máquina de estados fica sabendo (a partida automática espera)
  {
    estadoFalso = ESPERA; telemetria_init(); bombeia(5);
    WiFi.estacoes = 1; bombeia(600);
    confere(aparelhoAvisado, "aparelho entrou na rede: a máquina de estados fica sabendo");
    WiFi.estacoes = 0; bombeia(600);
    confere(!aparelhoAvisado, "aparelho saiu da rede: a máquina de estados fica sabendo");
    WiFi.estacoes = 1; bombeia(600);
    telemetria_wifi_desliga("teste"); bombeia(5);
    confere(!aparelhoAvisado, "rádio desligado: nenhum aparelho na rede");
    WiFi.estacoes = 0;
  }
  // ---- rede própria que não sobe: o robô segue sem ela e tenta de novo em 3 s, parado
  {
    const size_t npos = std::string::npos;
    usb.clear(); WiFi.apFalha = true; int ap0 = WiFi.aps;
    telemetria_init(); bombeia(5);
    confere(!telemetria_wifi_ligado() && usb.find("nao subiu") != npos, "rede que não sobe: avisa no terminal e fica desligada");
    bombeia(2000);
    confere(WiFi.aps == ap0 + 1, "rede que não sobe: espera 3 s antes de tentar de novo", WiFi.aps - ap0);
    WiFi.apFalha = false; bombeia(1100);
    confere(telemetria_wifi_ligado() && WiFi.aps == ap0 + 2, "rede que não subiu: a nova tentativa liga a rede", WiFi.aps - ap0);
  }

  printf("\n%s: %d falha(s)\n", falhas ? "ERRO" : "OK", falhas);
  return falhas ? 1 : 0;
}
