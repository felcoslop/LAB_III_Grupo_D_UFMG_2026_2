// debug.cpp
// Comandos de teste, calibração e o stream de dados para o painel. Os comandos chegam pela
// entrada_le() do telemetria.cpp (Monitor Serial pela USB, painel pela USB ou pelo WiFi) e o
// comando help mostra a lista completa.
// Este é o único módulo que conversa com todos os outros, porque precisa mostrar tudo.
#include "debug.h"
#include "config.h"
#include "telemetria.h"
#include "percepcao.h"
#include "oponente.h"
#include "borda.h"
#include "motores.h"
#include "cinematica.h"
#include "estados.h"
#include "rastreador.h"
#include "arena.h"
#include "chave.h"
#include "antitrava.h"   // ANTI_TRAVA
#include "ajustes.h"
#include <Wire.h>
#include <strings.h>   // strcasecmp
#include <Preferences.h>
#include <math.h>
#include <stdlib.h>
// sinal a partir do qual uma leitura dentro da faixa do fundo vale como objeto (oponente.cpp, fundoForte)
static float fundoLimite(uint8_t i) {
  float l = FUNDO_SINAL_FATOR * tof_fundo_sinal(i);
  return l > FUNDO_SINAL_MIN_MCPS ? l : FUNDO_SINAL_MIN_MCPS;
}
// Escala do giro (comando "giro") e do zigue-zague do Fan out (comando "zig"): gravadas na NVS, valem desde o boot
static void giroCarrega() {
  Preferences pr;
  if (pr.begin("cinem", true)) {
    if (pr.isKey("giro")) cinematica_giro_escala(pr.getFloat("giro", GIRO_ESCALA));
    if (pr.isKey("zig")) estados_zig_escala(pr.getFloat("zig", ZIG4_ESCALA));
    pr.end();
  }
}
static void zigGrava(float e) {
  estados_zig_escala(e);
  Preferences pr;
  if (pr.begin("cinem", false)) { pr.putFloat("zig", estados_zig_escala_atual()); pr.end(); }
  Log.printf("# zig: escala %.2f gravada (nas pernas do zigue-zague, o robo anda %.2f vezes o que o modelo das rodas calcula)\n",
             estados_zig_escala_atual(), estados_zig_escala_atual());
}
static void giroGrava(float e) {
  cinematica_giro_escala(e);
  Preferences pr;
  if (pr.begin("cinem", false)) { pr.putFloat("giro", cinematica_giro_escala_atual()); pr.end(); }
  Log.printf("# giro: escala %.2f gravada (o robo gira %.0f%% do que o modelo das rodas calcula)\n", cinematica_giro_escala_atual(),
             100.0f * cinematica_giro_escala_atual());
}


static char     linha[48];          // comando que está sendo digitado
static uint8_t  nLinha = 0;
// modos contínuos ligados e desligados pelos comandos, cada um com o horário da última impressão
static bool     modoVer = false, modoId = false, modoBorda = false, modoStream = false;
static uint32_t tVer = 0, tId = 0, tBorda = 0, tStream = 0, tMapa = 0;
static uint16_t cobertoAnt = 0;     // sensores cobertos na leitura anterior do modo id

static void streamCabecalho();
static void tcLinha();
static void streamDados();
static void streamMapa();

// Lista de comandos (help).
static void ajuda() {
  Log.println(F("# ================= COMANDOS ================="));
  Log.println(F("# lista              sensores configurados e status"));
  Log.println(F("# id                 liga/desliga: cubra um sensor e veja o NOME dele"));
  Log.println(F("# ver                liga/desliga leitura continua (sensores + estado)"));
  Log.println(F("# scan               enderecos I2C presentes no barramento"));
  Log.println(F("# cal NOME [P1 P2]   calibra 2 pontos (padrao 50 e 300 mm), grava no ESP32"));
  Log.println(F("# calver             mostra ganho/offset de cada sensor"));
  Log.println(F("# calzera NOME|todos apaga a calibracao gravada"));
  Log.println(F("# tofcal             calibracao dos ToF no dojo, passo a passo (robo com o centro no centro do dojo): mostra os passos"));
  Log.println(F("# tofcal vazio       passo 1: 3 s sem ninguem no dojo; o que cada ToF ve dentro do dojo vira fundo ou sinal minimo"));
  Log.println(F("# tofcal perto NOME  passo 2: adversario de frente para o sensor, a 5 cm do chip, centralizado (2 s)"));
  Log.println(F("# tofcal longe NOME  passo 3: adversario na mesma direcao, com a face de fora onde comeca a faixa branca (2 s)"));
  Log.println(F("# tofcal vazio NOME  passo 1 de um sensor so: os outros ficam como estavam"));
  Log.println(F("# tofcal recomeca [NOME]  rodada nova de todos os sensores (ou so do NOME); o progresso fica gravado no robo"));
  Log.println(F("# tofcal pula NOME [vazio|perto|longe]  pula o sensor na rodada (ou so esse passo dele)"));
  Log.println(F("# fundo | fundo zera aprende com nada na frente sem estar no centro (3 s, nada a menos de 1 m) / apaga tudo o aprendido"));
  Log.println(F("# tofdiag            3 s de diagnostico dos ToF: o que cada filtro jogou fora, sinal e luz ambiente"));
  Log.println(F("# tofiltro [0|1]     filtro de leitura falsa dos ToF (status, sinal, confirmacao): mostra / desliga / liga"));
  Log.println(F("# medir NOME MM      confere: media, ruido e erro com alvo a MM"));
  Log.println(F("# borda              liga/desliga leitura dos sensores de borda (mV, limiar)"));
  Log.println(F("# calborda           diagnostico + calibracao da borda: ar, preto e branco"));
  Log.println(F("# bordazera          apaga a calibracao da borda"));
  Log.println(F("# calpista on|off    janelas de minimo/maximo da borda para a calibracao de pista do painel"));
  Log.println(F("# bordalim NOME LIM [PRETO BRANCO]  grava o limiar da borda (mV) calculado pelo painel"));
  Log.println(F("# init               tenta religar sensores que falharam (robo parado)"));
  Log.println(F("# tempo              duracao do ciclo, tempos dos ToF e do mapa (robo parado e ultima luta)"));
  Log.println(F("# i2c [400|100]      velocidade do I2C dos ToF: 400 testa e liga o modo rapido, 100 volta (gravado no robo)"));
  Log.println(F("# cin                modelo das rodas: velocidade, giro, feed-forward e parada"));
  Log.println(F("# mov V W MS [F]     teste parado: V mm/s e W graus/s por MS ms (ate 3000); F: 1 ignora a linha, 2 sem texto, 3 os dois"));
  Log.println(F("# giro | giro real G escala do giro: depois de mov 0 360 1000, G = graus que o robo girou de verdade (grava)"));
  Log.println(F("# zig | zig real CM  escala das pernas do Fan out: CM = comprimento medido de uma perna inteira, a 2a em diante (grava)"));
  Log.println(F("# pwm E D MS [F]     teste dos fios: E% e D% de PWM (-100 a 100) por MS ms; F como no mov"));
  Log.println(F("# manobra borda [e|d]  controle remoto: re e giro como na fuga da linha (so em ESPERA)"));
  Log.println(F("# alinha on [S]      demo: gira no lugar, em pulsos, ate alinhar com o oponente da frente (sem busca, gira no maximo ALINHA_GIRO_MAX_DEG de cada lado; S segundos, padrao 60); alinha off para"));
  Log.println(F("# ajuste             opcoes do painel gravadas no robo: auto, linha, tof, alinha, wifi, leve, dip, dipmap (ajuste NOME VALOR | ajuste padrao)"));
  Log.println(F("# estrategia rush|flank|fan|chave   escolhe a estrategia (chave = segue a DIP; mexer na chave tambem volta)"));
  Log.println(F("# perfil claro|escuro|chave         perfil do oponente (chave = segue a DIP; vale ate desligar ou mexer na chave)"));
  Log.println(F("# rastreio 0|1|chave                ataque sem pulso cego, estado RASTREIO (chave = segue a DIP 4 com DIP4_FUNCAO 1)"));
  Log.println(F("# arena              localizacao no dojo: centro, incerteza e espaco livre"));
#if ANTI_TRAVA
  Log.println(F("# trava [N]          manobra do empurrao travado: 0 nenhuma 1 lateral 2 torque 3 zigue 4 giro 5 pulso 6 recua"));
#endif
  Log.println(F("# go | stop          inicia (5 s) / para a maquina de estados"));
  Log.println(F("# s1 | s0            liga/desliga stream para o painel (HTML)"));
  Log.println(F("# wifi | wifi off | wifi on   rede e paineis / desliga o radio (modo USB, rastreador completo) / liga de novo"));
  Log.println(F("# wifi alcance 1|0       alcance maior do Wi-Fi para o controle remoto (15 dBm; volta sozinho sem o controle)"));
  Log.println(F("# ============================================"));
}

// Comando lista: tabela de sensores do config.h junto com a calibração e o status de cada um.
static void lista() {
  Log.printf("# geometria: %s\n", GEOMETRIA_NOME);
  Log.println(F("# nome  XSHUT   end.   x    y   ang   ganho  offset  cal     status"));
  for (uint8_t i = 0; i < N_TOF; i++)
    Log.printf("# %-4s  GPIO%-2d  0x%02X %4d %4d %4d  %6.3f %+6.1f  %-6s  %s\n", TOF[i].nome, TOF[i].xshut,
                  TOF[i].endereco, TOF[i].x, TOF[i].y, TOF[i].ang, tof_cal_ganho(i), tof_cal_offset(i),
                  tof_cal_gravada(i) ? "ESP32" : "config",
                  !tof_ok(i) ? "FALHOU" : ((tof_obstruidos() >> i) & 1 ? "OBSTRUIDO (le menos de 15 mm parado)" : "OK"));
  for (uint8_t i = 0; i < N_TOF; i++)
    if (tof_fundo_max(i) > 0) {
      if (tof_fundo_sinal(i) > 0)
        Log.printf("# fundo %-3s leituras de %d a %d mm ignoradas, menos as com sinal acima de %.2f MCPS (fundo zera apaga)\n", TOF[i].nome,
                   tof_fundo_min(i), tof_fundo_max(i), fundoLimite(i));
      else
        Log.printf("# fundo %-3s leituras de %d a %d mm ignoradas (gravado por firmware anterior: refaca o tofcal vazio para o oponente perto voltar a valer)\n",
                   TOF[i].nome, tof_fundo_min(i), tof_fundo_max(i));
    }
  Log.printf("# filtro de leitura falsa dos ToF: %s\n", tof_filtro_ligado() ? "LIGADO (tofiltro 0 desliga)" : "DESLIGADO (tofiltro 1 liga)");
  for (uint8_t i = 0; i < N_TOF; i++)
    if (tof_sinal_min(i) > 0) Log.printf("# sinal %-3s exige %.2f MCPS (aprendido com nada na frente; oponente preto ate ~%d mm)\n", TOF[i].nome,
                                         tof_sinal_min(i), tof_alcance_preto(tof_sinal_min(i)));
  for (uint8_t i = 0; i < N_TOF; i++)
    if (tof_alvo_alcance(i) > 0) Log.printf("# alvo  %-3s ve o adversario medido no tofalvo ate ~%d mm\n", TOF[i].nome, tof_alvo_alcance(i));
  Log.printf("# sensor central (decide ataque): %s\n", tof_centro() >= 0 ? TOF[tof_centro()].nome : "-");
  uint8_t b = chave_bits();
  Log.printf("# chave DIP%s: %d%d%d%d -> estrategia %s, oponente %s (sensores no perfil %s), rastreio %s (a DIP 4 liga o %s)%s\n",
             chave_virtual() ? " (escolhida no painel)" : "", b & 1, (b >> 1) & 1, (b >> 2) & 1, (b >> 3) & 1, estrategia_nome(chave_estrategia()), chave_escuro() ? "ESCURO" : "CLARO",
             tof_perfil_escuro() ? "ESCURO" : "CLARO", chave_rastreio() ? "LIGADO" : "desligado",
             DIP4_FUNCAO == 1 ? "rastreio" : "perfil escuro", chave_conflito() ? " | ! mais de uma estrategia ligada" : "");
  {
    char fios[5]; ajustes_dipmap_texto(ajustes().dipmap, fios);
    const uint8_t m = ajustes().dipmap;
    uint8_t via12 = 0;
    for (uint8_t v = 0; v < 4; v++) if (((m >> (2 * v)) & 3) == 0) via12 = v + 1;
    Log.printf("# fios da chave %s (via 1 a 4 nas entradas 1 GPIO 12, 2 GPIO 14, 3 GPIO 32, 4 GPIO 15): a via %u fica no GPIO 12 e "
               "precisa estar desligada ao ligar o robo\n", fios, (unsigned)via12);
  }
  Log.printf("# %u de %u OK -> %s\n", P.saude.tof_ok, P.saude.tof_total,
                P.saude.pronto ? "PRONTO para lutar" : "NAO inicia (minimo TOF_MINIMO_PARA_LUTAR)");
#if USAR_BORDA
  Log.println(F("# borda  GPIO   x    y   limiar  preto  branco  cal"));
  for (uint8_t i = 0; i < N_BORDA; i++)
    Log.printf("# %-4s   %2d  %4d %4d  %5u  %5u  %5u   %s\n", BORDA[i].nome, BORDA[i].pino, borda_x(i), borda_y(i),
               borda_limiar(i), borda_cal_preto(i), borda_cal_branco(i),
               borda_cal_gravada(i) ? (borda_cal_limiar_gravado(i) ? "pista" : "ESP32") : "padrao");
  for (uint8_t i = 0; i < N_BORDA; i++)
    if (!borda_cal_gravada(i)) { Log.printf("! borda SEM calibracao: rode calborda (sem ela vale o limiar fixo de %d mV)\n", BORDA_LIMIAR_MV); break; }
#else
  Log.println(F("# borda: desativada (USAR_BORDA 0)"));
#endif
}

// Comando scan: busca de dispositivos no barramento I2C. O laço testa todos os endereços e, quando algum
// responde, tenta achar o nome dele na tabela TOF.
// Tempos da tarefa dos sensores (comando tempo): robô parado, desde o último comando, e a última luta
static void tempoToF(bool luta) {
  TofTempos t;
  const char* onde = luta ? "ultima luta" : "robo parado";
  if (!tof_tempos(luta, t)) {
    if (luta) Log.println(F("# ToF na ultima luta: nenhuma luta desde o boot"));
    return;
  }
  Log.printf("# ToF, %s (%.1f s, I2C a %lu kHz agora): leitura dos sensores em %u%% do tempo | %lu us de I2C por medida (pior %lu) | medidas/s:",
             onde, t.ms * 0.001f, (unsigned long)(tof_i2c_hz() / 1000), (unsigned)t.i2cPct,
             (unsigned long)t.usMedida, (unsigned long)t.usMedidaMax);
  uint16_t pior = 0;
  for (uint8_t i = 0; i < N_TOF; i++) {
    Log.printf(" %s %.0f", TOF[i].nome, t.hz[i]);
    if (t.intMaxMs[i] > pior) pior = t.intMaxMs[i];
  }
  Log.printf(" | maior intervalo sem medida de um sensor: %u ms\n", (unsigned)pior);
  if (t.passos)
    Log.printf("# mapa, %s: passo a cada %u ms (pior %u), custo %lu us (pior %lu) | medida do sensor central lida %u ms antes do passo (pior %u)\n",
               onde, (unsigned)t.passoMs, (unsigned)t.passoMaxMs, (unsigned long)t.usPasso, (unsigned long)t.usPassoMax,
               (unsigned)t.idadeMs, (unsigned)t.idadeMaxMs);
}

static void scan() {
  Log.println(F("# varrendo I2C..."));
  uint8_t n = 0;
  tof_i2c_pega();                       // o I2C fica reservado enquanto a varredura roda
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      const char* nome = "?";
      for (uint8_t i = 0; i < N_TOF; i++) if (TOF[i].endereco == a) nome = TOF[i].nome;
      if (a == 0x29) nome = "0x29 = sensor que NAO recebeu endereco (XSHUT solto?)";
      Log.printf("#   0x%02X  %s\n", a, nome);
      n++;
    }
  }
  tof_i2c_solta();
  Log.printf("# %u dispositivo(s)\n", n);
}

// Esta função mantém os sensores lidos e o painel atualizado enquanto alguma rotina espera o usuário
// (calibração), já que nesse tempo o loop() principal fica parado.
// Com a página do controle remoto conectada, os dados do painel (sensores, calibração, mapa) ficam parados: o robô fica só
// com o controle, sem o fluxo pesado do painel no rádio (pedido do Felipe, 02/12). O texto continua chegando.
static bool painelPausado() { return telemetria_controles() > 0; }
static void servico() {
  percepcao_atualiza();
  uint32_t t = millis();
  if (modoStream && !painelPausado() && t - tStream >= STREAM_MS) { tStream = t; streamDados(); }
  if (modoStream && !painelPausado() && oponente_bayes() && t - tMapa >= MAPA_MS) { tMapa = t; streamMapa(); }
}

// A função espera um ENTER (retorno true) ou "x" seguido de ENTER (retorno false), com limite de 120 s.
// Os laços while (entrada_le() >= 0) {} servem para jogar fora o que sobrou na entrada.
static bool esperaEnter() {
  delay(20);
  while (entrada_le() >= 0) {}
  char primeiro = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < 120000) {
    servico();
    int ch;
    while ((ch = entrada_le()) >= 0) {
      if (ch == '\r' || ch == '\n') {
        delay(10);
        while (entrada_le() >= 0) {}
        return primeiro != 'x' && primeiro != 'X';
      }
      if (!primeiro && ch != ' ') primeiro = (char)ch;
    }
  }
  Log.println(F("! tempo esgotado"));
  return false;
}

// Média e desvio padrão de n leituras brutas novas do sensor i. O tof_seq() muda a cada medida
// nova, então a mesma leitura não entra duas vezes na conta.
static bool mediaBruta(uint8_t i, uint8_t n, float& media, float& dp) {
  uint16_t ult = tof_seq(i);
  uint8_t k = 0, ruins = 0;
  float s = 0, s2 = 0;
  uint32_t t0 = millis();
  while (k < n && millis() - t0 < 6000) {
    servico();
    if (tof_seq(i) != ult) {
      ult = tof_seq(i);
      int16_t r = tof_bruto(i);
      if (r > 0) { s += r; s2 += (float)r * r; k++; }
      else if (++ruins > n) return false;
    }
  }
  if (k < n) return false;
  media = s / k;
  dp = sqrtf(max(0.0f, s2 / k - media * media));
  return true;
}

// Conversão do nome digitado no índice do sensor, conferindo se ele pode ser usado agora.
static int8_t sensorDoArg(const char* nome) {
  int8_t i = tof_indice(nome);
  if (i < 0) { Log.printf("! sensor '%s' nao existe na tabela TOF\n", nome); return -1; }
  if (!tof_ok(i)) { Log.printf("! %s nao esta respondendo (lista)\n", TOF[i].nome); return -1; }
  if (estado_atual() != ESPERA) { Log.println(F("! pare o robo antes (stop)")); return -1; }
  return i;
}

// Calibração de 2 pontos (comando cal).
// A conta é corrigido = ganho * bruto + offset. Com isso o erro fixo (offset de fábrica, comum
// nos clones, de +10 a +30 mm) e o erro de escala são corrigidos. O resultado vai para o
// oponente.cpp pela tof_cal_define(), que grava na memória do ESP32.
static void calibra(const char* args) {
  char nome[8] = {0};
  int p1 = CAL_P1_MM, p2 = CAL_P2_MM;
  if (sscanf(args, "%7s %d %d", nome, &p1, &p2) < 1) { Log.println(F("! uso: cal FC   ou   cal FC 50 300")); return; }
  if (p1 < 20 || p2 <= p1 + 100 || p2 > 1000) { Log.println(F("! use P1 >= 20 e P2 pelo menos 100 mm maior")); return; }
  int8_t i = sensorDoArg(nome);
  if (i < 0) return;

  Log.printf("# ===== CALIBRANDO %s (2 pontos: %d e %d mm) =====\n", TOF[i].nome, p1, p2);
  Log.println(F("# Alvo PLANO e FOSCO (papelao, ou o material preto do oponente), maior que 5x5 cm,"));
  Log.println(F("# bem DE FRENTE para o sensor. Distancia medida da FACE DO CHIP preto ate o alvo."));
  const int ref[2] = {p1, p2};
  float m[2];
  // o laço externo passa pelos dois pontos e o while repete a medida até ela ficar estável
  for (uint8_t k = 0; k < 2; k++) {
    while (true) {
      Log.printf("> Alvo a %d mm do %s. ENTER mede (x + ENTER cancela).\n", ref[k], TOF[i].nome);
      if (!esperaEnter()) { Log.println(F("! calibracao cancelada, nada foi gravado")); return; }
      float med, dp;
      if (!mediaBruta(i, 50, med, dp)) { Log.println(F("! sem leituras validas: alvo no cone? repita")); continue; }
      Log.printf("# bruto: media %.1f mm, ruido +-%.1f mm\n", med, dp);
      if (dp > (k == 0 ? 6.0f : 12.0f)) { Log.println(F("! instavel: firme o alvo e o sensor, repita")); continue; }
      m[k] = med;
      break;
    }
  }
  if (m[1] - m[0] < 50) { Log.println(F("! as duas medidas ficaram quase iguais: distancias certas? nada gravado")); return; }
  // reta que passa pelos dois pontos medidos
  float g = (float)(p2 - p1) / (m[1] - m[0]);
  float o = p1 - g * m[0];
  if (g < 0.8f || g > 1.25f) {
    Log.printf("! ganho %.3f fora do normal (0,8 a 1,25). Confira as distancias. Nada gravado.\n", g);
    return;
  }
  tof_cal_define(i, g, o);
  Log.printf("# %s CALIBRADO: ganho %.3f, offset %+.1f mm (gravado no ESP32)\n", TOF[i].nome, g, o);
  Log.printf("# confira: \"medir %s 100\" com o alvo a 100 mm\n", TOF[i].nome);
}

// Comando calver: ganho e offset em uso em cada sensor.
static void calver() {
  Log.println(F("# nome   ganho   offset   origem"));
  for (uint8_t i = 0; i < N_TOF; i++)
    Log.printf("# %-4s  %6.3f  %+6.1f   %s\n", TOF[i].nome, tof_cal_ganho(i), tof_cal_offset(i),
                  tof_cal_gravada(i) ? "cal (ESP32)" : "config.h (sem cal)");
}

// Comando calzera: remoção da calibração de um sensor ou de todos.
static void calzera(const char* arg) {
  if (!strcasecmp(arg, "todos")) { for (uint8_t i = 0; i < N_TOF; i++) tof_cal_zera(i); Log.println(F("# calibracoes apagadas")); return; }
  int8_t i = tof_indice(arg);
  if (i < 0) { Log.println(F("! uso: calzera FC   ou   calzera todos")); return; }
  tof_cal_zera(i);
  Log.printf("# calibracao de %s apagada\n", TOF[i].nome);
}

// Comando medir: o sensor mede 50 vezes com o alvo a uma distância conhecida e o erro aparece no terminal.
static void medir(const char* args) {
  char nome[8] = {0};
  int mm = 0;
  if (sscanf(args, "%7s %d", nome, &mm) != 2 || mm <= 0) { Log.println(F("! uso: medir FC 200")); return; }
  int8_t i = sensorDoArg(nome);
  if (i < 0) return;
  float med, dp;
  Log.printf("# medindo %s com alvo a %d mm...\n", TOF[i].nome, mm);
  if (!mediaBruta(i, 50, med, dp)) { Log.println(F("! poucas leituras validas: alvo dentro do cone e do alcance?")); return; }
  float corr = tof_cal_ganho(i) * med + tof_cal_offset(i);
  Log.printf("# %s: bruto %.1f | corrigido %.1f mm | erro %+.1f mm | ruido +-%.1f mm\n",
                TOF[i].nome, med, corr, corr - mm, dp * tof_cal_ganho(i));
}

// Modos contínuos, chamados pelo debug_passo() de tempos em tempos.
// Modo ver: uma linha com todos os sensores, o oponente, a borda, o rumo e o estado.
static void imprimeVer() {
  for (uint8_t i = 0; i < N_TOF; i++) {
    int16_t v = tof_mm(i);
    if (v < 0) Log.printf("%s: ----  ", TOF[i].nome);
    else       Log.printf("%s:%4d  ", TOF[i].nome, v);
  }
  if (P.op.visto) Log.printf("| OP %+6.1f (+-%4.1f) %4dmm conf %3.0f%% %s", P.op.angulo, P.op.sigma, P.op.dist_mm,
                             P.op.confianca * 100, P.op.centrado ? "CENTRO" : "      ");
  else if (P.op.existe < 0.3f) Log.print("| OP  -- arena vazia            ");
  else            Log.printf("| OP  -- provavel %s (%2.0f%%)    ", P.op.lado_ultimo > 0 ? "ESQ" : P.op.lado_ultimo < 0 ? "DIR" : "?  ", P.op.existe * 100);
#if USAR_BORDA
  Log.printf(" | BORDA %s", P.borda.detectada ? (P.borda.lado < 0 ? "ESQ" : P.borda.lado > 0 ? "DIR" : "AMBAS") : "-");
#endif
  static const char* RM[] = {"-", "ATACAR", "MIRAR", "PROVAVEL", "PROCURAR"};   // mesma ordem do RumoModo
  Log.printf(" | rumo %s %+4.0f", RM[P.rumo.modo < 5 ? P.rumo.modo : 0], P.rumo.angulo);
  if (P.arena.valida) Log.printf(" | centro %+4.0f %4.0fmm (+-%3.0f)%s", P.arena.ang, P.arena.dist, P.arena.sigma, P.arena.confiavel ? "" : "?");
  Log.printf(" | %-10s %s | mot %4d %4d | rodas %+4.0f %+4.0f mm/s | ToF %u/%u\n", estado_nome(estado_atual()),
                estrategia_nome(estados_estrategia()), motores_esq(), motores_dir(), cinematica_roda_esq(), cinematica_roda_dir(),
                P.saude.tof_ok, P.saude.tof_total);
}

// Modo id: aviso quando um sensor acabou de ser coberto (leitura abaixo de 60 mm), para conferir
// se a etiqueta física bate com o nome da tabela. Só a mudança de descoberto para coberto é avisada.
static void imprimeId() {
  uint16_t coberto = 0;
  for (uint8_t i = 0; i < N_TOF; i++) { int16_t r = tof_bruto(i); if (r > 0 && r < 60) coberto |= (1u << i); }
  for (uint8_t i = 0; i < N_TOF; i++)
    if ((coberto & (1u << i)) && !(cobertoAnt & (1u << i)))
      Log.printf(">> COBERTO: %s  (XSHUT no GPIO%d). Confere com a etiqueta?\n", TOF[i].nome, TOF[i].xshut);
  cobertoAnt = coberto;
}

// Modo borda: leitura em mV, limiar e situação de cada TCRT5000.
static void imprimeBorda() {
  for (uint8_t i = 0; i < N_BORDA; i++)
    Log.printf("%s:%4umV(lim %4u) %s  ", BORDA[i].nome, borda_mv(i), borda_limiar(i),
               (P.borda.mascara & (1u << i)) ? "BORDA!" : borda_branco_cru(i) ? "branco" : "preto ");
  Log.println();
}

// Calibração da borda.
// Média e desvio de n leituras (mV) de todos os sensores de borda ao mesmo tempo.
static void __attribute__((unused)) mediaBorda(uint16_t n, float* med, float* dp) {
  float s[N_BORDA] = {0}, s2[N_BORDA] = {0};
  for (uint16_t k = 0; k < n; k++) {
    servico();
    for (uint8_t i = 0; i < N_BORDA; i++) { float v = borda_mv(i); s[i] += v; s2[i] += v * v; }
    delay(2);
  }
  for (uint8_t i = 0; i < N_BORDA; i++) { med[i] = s[i] / n; dp[i] = sqrtf(max(0.0f, s2[i] / n - med[i] * med[i])); }
}

// Diagnóstico e calibração da borda em 3 medidas: ar (nada embaixo), preto e branco.
// A medida no ar mostra se chega luz no receptor sem chão embaixo, o que indica reflexo em uma
// superfície branca colada no sensor (a protoboard, por exemplo) ou luz forte do ambiente.
// O preto e o branco dão o contraste e a polaridade, já que alguns módulos são invertidos.
// O trimpot azul do módulo só ajusta a saída D0. Com o fio no A0 ele não muda nada; com o fio no D0
// o sinal é digital (cerca de 0 V no branco e 3,3 V no preto), o trimpot decide a borda e esta
// calibração não refina nada (o aviso aparece no resultado).
// O branco é opcional: sem ele, o limiar é estimado a partir do preto.
static void calBorda() {
#if USAR_BORDA
  if (estado_atual() != ESPERA) { Log.println(F("! pare o robo antes (stop)")); return; }
  Log.println(F("# ===== BORDA: DIAGNOSTICO + CALIBRACAO (3 medidas) ====="));
  Log.println(F("# O trimpot azul so mexe na saida D0: com o fio no A0 ele NAO importa; com o fio no D0 o sinal e digital e o trimpot decide."));
  Log.println(F("# Para um limiar que valha na pista inteira (arranhoes, volta pela faixa), use a calibracao de pista do painel."));
  float ar[N_BORDA], pr[N_BORDA], br[N_BORDA], dp[N_BORDA], med[N_BORDA];
  bool temBr[N_BORDA];

  Log.println(F("> 1/3 AR: levante o robo uns 10 cm, sem nada embaixo dos sensores (nem mao). ENTER mede (x cancela)."));
  if (!esperaEnter()) { Log.println(F("! cancelado, nada foi gravado")); return; }
  mediaBorda(60, ar, dp);
  for (uint8_t i = 0; i < N_BORDA; i++) Log.printf("# %s no ar: %.0f mV (+-%.0f)\n", BORDA[i].nome, ar[i], dp[i]);

  Log.println(F("> 2/3 PRETO: apoie o robo no preto, os 4 sensores no preto. ENTER mede (x cancela)."));
  if (!esperaEnter()) { Log.println(F("! cancelado, nada foi gravado")); return; }
  mediaBorda(100, pr, dp);
  for (uint8_t i = 0; i < N_BORDA; i++) Log.printf("# %s no preto: %.0f mV (+-%.0f)\n", BORDA[i].nome, pr[i], dp[i]);

  for (uint8_t i = 0; i < N_BORDA; i++) {
    Log.printf("> 3/3 BRANCO: so o sensor %s em cima do branco (faixa do dohyo ou papel sulfite). ENTER mede, x pula.\n", BORDA[i].nome);
    temBr[i] = esperaEnter();
    if (temBr[i]) { mediaBorda(60, med, dp); br[i] = med[i]; Log.printf("# %s no branco: %.0f mV (+-%.0f)\n", BORDA[i].nome, br[i], dp[i]); }
  }

  Log.println(F("# ----- resultado -----"));
  uint8_t gravados = 0;
  // O laço analisa cada sensor: descobre a polaridade, calcula quanta luz chega no ar e no
  // preto, mostra os avisos de montagem e grava a calibração quando não tem problema.
  for (uint8_t i = 0; i < N_BORDA; i++) {
    const char* n = BORDA[i].nome;
    // polaridade: mais luz dá tensão menor (módulo comum) ou maior (módulo invertido)
    bool abaixo;
    if (temBr[i] && fabsf(pr[i] - br[i]) >= 100) abaixo = br[i] < pr[i];
    else if (fabsf(pr[i] - ar[i]) >= 150)        abaixo = pr[i] < ar[i];      // preto reflete um pouco mais que o ar
    else if (ar[i] > 1650)                       abaixo = true;               // escuro = tensão alta (módulo comum)
    else if (ar[i] < 500)                        abaixo = false;              // escuro = tensão baixa (invertido)
    else                                         abaixo = BORDA_BRANCO_ABAIXO;
    // "luz" vai de 0 (escuro total do módulo) a 1 (branco)
    float escuro = abaixo ? 3300.0f : 0.0f;
    // Sem o branco medido, o código estima um branco que coloca o limiar na metade da leitura do
    // preto (na bancada: preto 1070 mV e branco 259 mV deram limiar de 542 mV, perto da metade).
    float alvoBr = temBr[i] ? br[i] : (abaixo ? 0.2308f * pr[i] : (0.15f * pr[i] + 1650.0f) / 0.65f);
    float faixa = fabsf(escuro - alvoBr);
    if (faixa < 1) faixa = 1;
    float luzAr = fabsf(escuro - ar[i]) / faixa, luzPreto = fabsf(escuro - pr[i]) / faixa;
    float contraste = temBr[i] ? fabsf(pr[i] - br[i]) : NAN;
    char tb[8] = "-";
    if (temBr[i]) snprintf(tb, sizeof(tb), "%d", (int)lroundf(br[i]));
    Log.printf("# %s: ar %.0f | preto %.0f | branco %s | luz no ar %.0f%%, no preto %.0f%% | %s\n", n, ar[i], pr[i],
               tb, luzAr * 100, luzPreto * 100,
               abaixo ? "branco = tensao BAIXA" : "branco = tensao ALTA (modulo invertido, o codigo se ajusta)");
    bool ok = true;
    // sinal digital: o fio está no D0 do módulo (saída do comparador), que só vale 0 V ou 3,3 V
    bool digital = (ar[i] < 150 || ar[i] > 3000) && (pr[i] < 150 || pr[i] > 3000) && (!temBr[i] || br[i] < 150 || br[i] > 3000);
    if (digital)
      Log.printf("! %s: so le 0 V ou 3,3 V (sinal DIGITAL). O fio esta no D0 do modulo? Quem decide a borda e o trimpot azul; para o limiar do firmware valer, ligue o fio no A0.\n", n);
    if (luzAr > 0.25f) {
      Log.printf("! %s: chega luz no receptor SEM chao embaixo. Causa provavel: a lateral BRANCA da protoboard\n", n);
      Log.println(F("!    colada no sensor reflete o infravermelho direto no receptor (ou ha sol/lampada forte)."));
      Log.println(F("!    Conserto: cubra a lateral branca perto do sensor com 2-3 voltas de fita isolante PRETA,"));
      Log.println(F("!    ou afaste o sensor uns 5 mm com um calco preto. A face do sensor deve ser o ponto mais baixo."));
    }
    if (temBr[i] && contraste < 300) {
      if (luzAr <= 0.25f && fabsf(pr[i] - ar[i]) < 150 && fabsf(br[i] - ar[i]) < 150)
        Log.printf("! %s: a leitura quase nao muda (ar = preto = branco). Ou o receptor esta cego de luz (reflexo da\n"
                   "!    protoboard branca: tape o sensor com o dedo e veja se muda), ou falta VCC, GND ou o fio A0 -> GPIO%d.\n", n, BORDA[i].pino);
      else if (luzAr <= 0.25f)
        Log.printf("! %s: o seu PRETO reflete infravermelho quase como o branco. Teste em fita isolante preta ou no dohyo.\n", n);
      ok = false;
    }
    if (!temBr[i] && fabsf(pr[i] - ar[i]) < 100 && luzAr > 0.25f)
      Log.printf("! %s: no ar e no preto a leitura e quase a mesma. Meca o branco para ter certeza.\n", n);
    if (ok) {
      borda_cal_define(i, (uint16_t)lroundf(pr[i]), (uint16_t)lroundf(alvoBr));
      gravados++;
      Log.printf("# %s OK: limiar %u mV%s (gravado)\n", n, borda_limiar(i), temBr[i] ? "" : " (branco ESTIMADO: meca o branco quando puder)");
    } else Log.printf("# %s NAO gravado: resolva o problema acima e rode calborda de novo.\n", n);
  }
  Log.printf("# %u de %u sensores de borda calibrados. Passe o robo sobre a faixa branca: o painel mostra o aviso.\n",
             gravados, (unsigned)N_BORDA);
#else
  Log.println(F("! USAR_BORDA esta 0 em config.h"));
#endif
}

// Índice do sensor de borda pelo nome (BFE, BFD, BTE, BTD), sem diferenciar maiúscula de minúscula; -1 se não existir.
static int8_t bordaIndice(const char* nome) {
  for (uint8_t i = 0; i < N_BORDA; i++) if (!strcasecmp(nome, BORDA[i].nome)) return (int8_t)i;
  return -1;
}

// Comando calpista on|off: liga as janelas de mínimo, máximo e média dos sensores de borda (linha J do
// protocolo), usadas pela calibração de pista do painel. Sem argumento, mostra o estado.
static void calPista(const char* arg) {
#if USAR_BORDA
  if (!strcmp(arg, "on") || !strcmp(arg, "1")) {
    if (estado_atual() != ESPERA) { Log.println(F("! pare o robo antes (stop)")); return; }
    borda_pista(true);
    Log.println(F("# calpista ON: linhas J com minimo, maximo e media de cada sensor de borda (desliga sozinho ao sair da ESPERA)"));
  } else if (!strcmp(arg, "off") || !strcmp(arg, "0")) {
    borda_pista(false);
    Log.println(F("# calpista OFF"));
  } else Log.printf("# calpista %s (uso: calpista on|off)\n", borda_pista_ativa() ? "ON" : "OFF");
#else
  (void)arg;
  Log.println(F("! USAR_BORDA esta 0 em config.h"));
#endif
}

// Comando bordalim NOME LIM [PRETO BRANCO]: grava o limiar (mV) de um sensor de borda, calculado pelo painel com
// o pior preto e o pior branco da pista. Preto e branco são os valores típicos (padrão: 3 vezes e 0,3 vez o limiar).
static void bordaLim(const char* arg) {
#if USAR_BORDA
  char nome[8] = "";
  int lim = 0, p = 0, b = 0;
  int n = sscanf(arg, "%7s %d %d %d", nome, &lim, &p, &b);
  int8_t i = n >= 2 ? bordaIndice(nome) : -1;
  if (i < 0 || lim < 50 || lim > 3300 || (n == 3)) {
    Log.println(F("! uso: bordalim NOME LIM [PRETO BRANCO]   (NOME: BFE, BFD, BTE ou BTD; LIM de 50 a 3300 mV)"));
    return;
  }
  if (estado_atual() != ESPERA) { Log.println(F("! pare o robo antes (stop)")); return; }
  if (n < 4) { p = lim * 3; b = lim / 3; }
  p = constrain(p, 0, 4095); b = constrain(b, 0, 4095);
  if (p == b) { Log.println(F("! preto e branco iguais: o sentido do sensor ficaria indefinido")); return; }
  borda_cal_limiar((uint8_t)i, (uint16_t)lim, (uint16_t)p, (uint16_t)b);
  Log.printf("# %s: limiar de pista %u mV gravado (preto %u, branco %u, branco = tensao %s)\n", BORDA[i].nome, borda_limiar(i),
             borda_cal_preto(i), borda_cal_branco(i), borda_branco_abaixo(i) ? "BAIXA" : "ALTA");
  streamCabecalho();
#else
  (void)arg;
  Log.println(F("! USAR_BORDA esta 0 em config.h"));
#endif
}

// Protocolo de texto entre o ESP32 e o painel (painel_sumo.html).
// Cada linha começa com uma letra que indica o tipo. O cabeçalho é enviado nos comandos s1 e geo
// (o painel manda s1 logo depois de abrir a porta USB) e depois de cada calibração:
//   G,i,nome,x,y,ang,z,pe,n     geometria de cada ToF (z: altura da lente em mm; pe 1: módulo de pé, como o TE e o TD;
//     n: quantidade de ToF em uso, para o painel nunca encolher a lista por um cabeçalho que chegou pela metade)
//   I,i,ok                      sensor respondendo
//   C,i,ganho,offset,gravada,fundoMin,fundoMax,sinalMin,alcanceAlvo    calibração do ToF, faixa do fundo (0,0 = sem fundo),
//     alcance do adversário medido no tofalvo (mm, 0 = não medido) e sinal
//     mínimo aprendido em MCPS (0 = não aprendido)
//   R,i,nome,x,y,altura,limiar,preto,branco,gravada,abaixo,limiarDePista,n    sensores de borda (n: quantos são)
//   B,frente,tras,esq,dir,alt_corpo,alt_lente,nomeGeometria,bitola,diametroRoda,larguraRoda  corpo do robô e rodas
//   E,nome0,nome1,...           nomes dos estados
//   K,alcance,map...            mantido para ser compatível com o radar antigo
//   X,bayes,ladoOponente,alcancePreto,massaMin,alcanceLateral,alcanceTras     parâmetros do rastreador e alcances dos ToF
//   F,usarMotores,usarWifi,autoStart,usarBorda,qtdTof,bancada,wifiLigado,linhaLateral,alinhaContagem,wifiLuta,wifiLeve,reservado(0),
//     tofTras,dip,dip4Funcao,fiosChave (chaves do config.h compiladas no firmware e, de autoStart em diante, as opções do painel gravadas na NVS:
//     ajustes.h; tofTras 1: os 5 ToF são FE, FC, FD, TE e TD, sem as laterais; dip -1 segue a chave física, 0 a 15 é a chave DIP virtual do painel; dip4Funcao 1 rastreio, 0 perfil escuro; fiosChave 1234 = entrada de cada via, a calibração da chave)
// Dados enviados a cada STREAM_MS:
//   D,mm0..mmN,bruto0..brutoN,visto,ang*10,dist,conf,mascara,cx,cy,acao,lado,estado,saude,millis,
//     sigma*10,confianca*100,existe*100,rumoModo,rumoAng*10,buscaGanho*100
//     (cx e cy são o centro do oponente; rumoModo: 0 nada, 1 atacar, 2 mirar, 3 provável, 4 procurar)
//   Q,bordaConfirmada,bordaCru,mv0..mv3
//   Z,fase,erro*10,segundos,pulsos,giro*10,limite   demo de alinhamento (giro desde o começo e limite em graus): fase 0 desligado, 1 buscando, 2 virando, 3 alinhado
//     (erro é o ângulo até o oponente, positivo à esquerda; só com o comando alinha ligado)
//   J,seq,voltas,min0,max0,med0,min1,max1,med1,...   janela dos sensores de borda em mV, só com calpista ligado
//     (seq conta as janelas enviadas, então um salto mostra janela perdida; voltas é quantas leituras entraram)
//   A,estrategia,escuro,dip,arenaValida,arenaConfiavel,cx,cy,sigma,aproximacao,contato,descartes,
//     travado,destravas,aquecimento,rastreio,cortes,entradas,painel (painel: a escolha do modo pelo painel, 0 a 15, ou -1
//     seguindo a chave física; entradas: a chave física como chega nos pinos, bit 0 GPIO 12,
//     1 GPIO 14, 2 GPIO 32, 3 GPIO 15, para a calibração dos fios; dip já sai traduzido; travado: 0 livre, 1 empurrao travado, 2 giro preso, 3 manobra do
//     empurrao travado; aquecimento em K; rastreio 1 com a DIP 4 do rastreio; cortes: ataques cortados pelo rastreio)
//     (estrategia: 0 Rush, 1 Flank, 2 Fan out; cx e cy: centro do dojô no referencial do robô, mm)
//   M,40,19,140,40,<mapa>       a cada MAPA_MS (formato explicado no rastreador.h)
static void streamCabecalho() {
  for (uint8_t i = 0; i < N_TOF; i++) {
    Log.printf("G,%u,%s,%d,%d,%d,%.1f,%u,%u\n", i, TOF[i].nome, TOF[i].x, TOF[i].y, TOF[i].ang, tof_lente_z(TOF[i]),
               tof_de_pe(TOF[i]) ? 1 : 0, (unsigned)N_TOF);
    Log.printf("I,%u,%u\n", i, tof_ok(i) ? 1 : 0);
    Log.printf("C,%u,%.4f,%.2f,%u,%d,%d,%.2f,%d\n", i, tof_cal_ganho(i), tof_cal_offset(i), tof_cal_gravada(i) ? 1 : 0, tof_fundo_min(i), tof_fundo_max(i),
               tof_sinal_min(i), tof_alvo_alcance(i));
  }
#if USAR_BORDA
  for (uint8_t i = 0; i < N_BORDA; i++)
    Log.printf("R,%u,%s,%d,%d,%.1f,%u,%u,%u,%u,%u,%u,%u\n", i, BORDA[i].nome, borda_x(i), borda_y(i), BORDA_ALTURA_MM,
               borda_limiar(i), borda_cal_preto(i), borda_cal_branco(i), borda_cal_gravada(i) ? 1 : 0, borda_branco_abaixo(i) ? 1 : 0,
               borda_cal_limiar_gravado(i) ? 1 : 0, (unsigned)N_BORDA);
#endif
  Log.printf("B,%.2f,%.2f,%.2f,%.2f,%.1f,%.1f,%s,%.1f,%.1f,%.1f\n", CORPO_FRENTE_MM, CORPO_TRAS_MM, CORPO_ESQ_MM, CORPO_DIR_MM,
                CORPO_ALTURA_MM, LENTE_ALTURA_MM, GEOMETRIA_NOME, BITOLA_MM, RODA_DIAMETRO_MM, RODA_LARGURA_MM);
  Log.print("E");
  for (uint8_t e = 0; e < N_ESTADOS; e++) Log.printf(",%s", estado_nome((Estado)e));
  Log.println();
  Log.printf("K,%d", TOF_ALCANCE_MM);
  for (uint8_t i = 0; i < N_TOF; i++) Log.printf(",%u", i);
  Log.printf(",%d,%d,0,0\n", TOF_TIMING_US > 25000 ? 1 : 0, MODO_DEFENSIVO);
  Log.printf("X,%d,%d,%d,%.2f,%d,%d\n", oponente_bayes() ? 1 : 0, OPONENTE_LADO_MM, ALCANCE_PRETO_MM, FUSAO_MASSA_MIN,
                TOF_ALCANCE_LATERAL_MM, TOF_ALCANCE_TRAS_MM);
  tcLinha();
  const Ajustes& aj = ajustes();
  char fiosF[5]; ajustes_dipmap_texto(aj.dipmap, fiosF);
  Log.printf("F,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%s\n", USAR_MOTORES, USAR_WIFI, aj.autonomo ? 1 : 0, USAR_BORDA, (int)aj.tof,
             GEOMETRIA_BANCADA, telemetria_wifi_ligado() ? 1 : 0, aj.borda_lateral ? 1 : 0, aj.alinha_contagem ? 1 : 0,
             aj.wifi_luta && WIFI_NA_LUTA ? 1 : 0, aj.wifi_leve ? 1 : 0, 0, aj.tof == 5 && aj.tof_tras ? 1 : 0,
             (int)aj.dip, DIP4_FUNCAO, fiosF);
}

// Linha M com o mapa de probabilidade comprimido pelo rastreador.cpp.
static void streamMapa() {
  static char m[MAPA_NB * MAPA_NR + 4];
  uint16_t n = rastreador_mapa(m, sizeof(m));
  if (!n) return;
  Log.printf("M,%d,%d,%d,%d,", MAPA_NB, MAPA_NR, MAPA_R0, MAPA_DR);
  Log.write((const uint8_t*)m, n);
  Log.println();
}

// Linhas D e Q com o estado atual de toda a percepção, desenhadas pelo painel.
static void streamDados() {
  Log.print('D');
  for (uint8_t i = 0; i < N_TOF; i++) Log.printf(",%d", tof_mm(i));
  for (uint8_t i = 0; i < N_TOF; i++) Log.printf(",%d", tof_bruto(i));
  uint8_t conf = __builtin_popcount(P.op.mascara);
  uint8_t acao = 0;                                   // 0 busca, 1 ataca, 2 e 3 curva, 4 e 5 giro, 6 segura
  if (P.op.visto) {
    if (P.op.centrado) acao = MODO_DEFENSIVO ? 6 : 1;
    else if (fabsf(P.op.angulo) <= 40) acao = P.op.angulo > 0 ? 2 : 3;
    else acao = P.op.angulo > 0 ? 4 : 5;
  }
  Log.printf(",%d,%d,%d,%u,%u,%d,%d,%u,%d,%u,%u,%lu,%d,%d,%d,%u,%d,%d\n", P.op.visto ? 1 : 0, (int)lroundf(P.op.angulo * 10),
                P.op.dist_mm, conf, P.op.mascara, (int)lroundf(P.op.x), (int)lroundf(P.op.y),
                acao, P.op.lado_ultimo, (unsigned)estado_atual(), P.saude.tof_mascara, (unsigned long)millis(),
                (int)lroundf(P.op.sigma * 10), (int)lroundf(P.op.confianca * 100), (int)lroundf(P.op.existe * 100),
                (unsigned)P.rumo.modo, (int)lroundf(P.rumo.angulo * 10), (int)lroundf(P.op.busca_ganho * 100));
#if USAR_BORDA
  // a borda vai em uma segunda linha (Q) para a linha D não passar do tamanho máximo
  Log.printf("Q,%u,%u", P.borda.mascara, P.borda.cru);
  for (uint8_t i = 0; i < N_BORDA; i++) Log.printf(",%u", borda_mv(i));
  Log.println();
  // calibração de pista: a janela de mínimo, máximo e média desde o último envio. Fora da ESPERA
  // (luta) o modo desliga sozinho, para a linha extra não ocupar a serial durante a luta.
  if (borda_pista_ativa() && estado_atual() != ESPERA) { borda_pista(false); Log.println(F("# calpista desligado: o robo saiu da ESPERA")); }
  if (borda_pista_ativa()) {
    static uint32_t seqJanela = 0;
    uint16_t mn[N_BORDA], mx[N_BORDA], md[N_BORDA];
    uint16_t voltas = borda_pista_janela(mn, mx, md);
    if (voltas) {
      Log.printf("J,%lu,%u", (unsigned long)seqJanela++, voltas);
      for (uint8_t i = 0; i < N_BORDA; i++) Log.printf(",%u,%u,%u", mn[i], mx[i], md[i]);
      Log.println();
    }
  }
#endif
  bool ativa = estado_atual() != ESPERA;
  // demo de alinhamento (comando alinha): fase (0 desligado, 1 sem oponente ao alcance, 2 virando, 3 alinhado), erro em décimos de
  // grau, segundos restantes, pulsos, giro desde o rumo inicial em décimos de grau e limite do giro de cada lado em graus (0 na
  // contagem, que busca); a cada 100 ms e quando a fase muda, e uma vez com fase 0 depois de desligar
  {
    static uint8_t faseAntZ = 0;
    static uint32_t tZ = 0;
    uint8_t fz = estados_alinha_fase();
    uint32_t agora = millis();
    if ((fz || faseAntZ) && (fz != faseAntZ || agora - tZ >= 100)) {
      tZ = agora;
      Log.printf("Z,%u,%d,%u,%u,%d,%u\n", (unsigned)fz, (int)lroundf(estados_alinha_erro() * 10), (unsigned)estados_alinha_restante_s(),
                 (unsigned)estados_alinha_pulsos(), (int)lroundf(estados_alinha_giro() * 10), (unsigned)estados_alinha_limite());
    }
    faseAntZ = fz;
  }
  Log.printf("A,%u,%u,%u,%u,%u,%d,%d,%d,%d,%u,%u,%u,%u,%d,%u,%u,%u,%d\n", (unsigned)(ativa ? estados_estrategia() : chave_estrategia()),
             (ativa ? estados_escuro() : chave_escuro()) ? 1 : 0, chave_bits(), P.arena.valida ? 1 : 0, P.arena.confiavel ? 1 : 0,
             (int)lroundf(P.arena.cx), (int)lroundf(P.arena.cy), (int)lroundf(P.arena.sigma), (int)lroundf(P.op.aproximacao),
             P.op.contato ? 1 : 0, tof_descartes(), estados_travado(), estados_destravas(),
             (int)lroundf(cinematica_aquecimento_k()), (ativa ? estados_rastreio() : chave_rastreio()) ? 1u : 0u,
             (unsigned)estados_rastreio_cortes(), (unsigned)chave_entradas(), (int)ajustes().dip);
}

// Linha U do controle remoto (a letra C já é a calibração dos ToF no cabeçalho):
//   U,estado,estrategia,escuro,rastreio,painel,teste,visto,angulo,distancia,borda,v,w,travado,vias,dip4Funcao,alcance,n,
//     ang0,mm0,...,angN-1,mmN-1
// (painel: a escolha do modo pelo painel, 0 a 15, ou -1 seguindo a chave; teste: rodas andando pelo controle na ESPERA;
// distancia em mm, -1 sem medida; borda: máscara dos sensores de linha no branco; v em mm/s e w em graus/s do modelo;
// vias: as 4 vias em uso, bit 0 = via 1, da chave ou do painel; alcance: 1 com o Wi-Fi em WIFI_TX_ALCANCE; n ToF em uso,
// cada um com o ângulo em graus e a medida em mm para o radar, -1 nada no alcance e -3 sensor sem resposta)
static void linhaControle() {
  const bool ativa = estado_atual() != ESPERA;
  char b[300];
  int n = snprintf(b, sizeof(b), "U,%u,%u,%u,%u,%d,%u,%u,%d,%d,%u,%d,%d,%u,%u,%d,%u,%u", (unsigned)estado_atual(),
           (unsigned)(ativa ? estados_estrategia() : chave_estrategia()), (ativa ? estados_escuro() : chave_escuro()) ? 1u : 0u,
           (ativa ? estados_rastreio() : chave_rastreio()) ? 1u : 0u, (int)ajustes().dip, estados_teste_ativo() ? 1u : 0u,
           P.op.visto ? 1u : 0u, (int)lroundf(P.op.angulo), (int)P.op.dist_mm, (unsigned)P.borda.mascara,
           (int)lroundf(cinematica_v_mms()), (int)lroundf(cinematica_w_dps()), (unsigned)estados_travado(),
           (unsigned)chave_bits(), DIP4_FUNCAO, telemetria_alcance_maior() ? 1u : 0u, (unsigned)N_TOF);
  // radar: ângulo e medida de cada ToF em uso (mm; -1 nada no alcance, -3 sensor sem resposta)
  for (uint8_t i = 0; i < N_TOF && n > 0 && n < (int)sizeof(b) - 16; i++)
    n += snprintf(b + n, sizeof(b) - n, ",%d,%d", (int)TOF[i].ang, tof_ok(i) ? (int)tof_mm(i) : -3);
  telemetria_envia_controle(b);
}

// Comando arena: localização no dojô e espaço livre em 8 direções.
static void arena() {
  if (!P.arena.valida) { Log.println(F("# arena: a localizacao comeca no start (go)")); return; }
  Log.printf("# centro do dojo a %.0f mm, %+.0f graus (incerteza %.0f mm, %s) | leituras de fora descartadas: %u\n",
             P.arena.dist, P.arena.ang, P.arena.sigma, P.arena.confiavel ? "confiavel" : "ainda incerta", tof_descartes());
  Log.print("# espaco ate a borda:");
  for (int a = 0; a < 360; a += 45) Log.printf(" %+d:%.0f", a > 180 ? a - 360 : a, arena_livre(a > 180 ? a - 360 : a));
  Log.println(" mm");
  Log.printf("# passo do filtro: %lu us, pior %lu us desde o start (%d particulas a cada %d ms, no nucleo %d)\n",
             (unsigned long)arena_us(), (unsigned long)arena_us_max(), ARENA_N, ARENA_PASSO_MS, xPortGetCoreID());
}

// Comando cin: números do modelo das rodas (cinematica.h), calculados a partir do config.h.
// Servem para conferir o config e para comparar com as medidas do robô montado.
static void cin() {
  Log.printf("# motor: kS %.2f V | kV %.2f mV por mm/s | kA %.2f mV por mm/s2 | tensao no motor %.1f V\n",
                CIN_KS, CIN_KV * 1000, CIN_KA * 1000, CIN_V_DISP);
  Log.printf("# maximos: %.0f mm/s em linha reta | %.0f graus/s no eixo | 180 graus em %.0f ms\n",
                VEL_MAX_MMS, GIRO_MAX_DPS, 180.0f / GIRO_MAX_DPS * 1000);
  Log.printf("# borda: parada no pior caso %.1f mm | margem ate as rodas %.0f mm\n",
                DIST_PARADA_MM, BORDA_FAIXA_MM + BORDA_ATE_RODA_MM);
  Log.printf("# estimativa agora: %+.0f mm/s, %+.0f graus/s (motores %s)\n", cinematica_v_mms(), cinematica_w_dps(),
                USAR_MOTORES ? "ligados" : "desligados");
  Log.printf("# aquecimento estimado dos motores: %.0f K acima do ambiente (limite de %.0f%% do PWM a partir de %.0f K)%s\n",
                cinematica_aquecimento_k(), MOTOR_PWM_QUENTE * 100, MOTOR_QUENTE_K,
                cinematica_limite_termico() ? " | LIMITE LIGADO" : "");
}

// Opções do painel gravadas na NVS (ajustes.h). Só mudam com o robô parado. Mudar a quantidade de ToF reinicia o robô.
static uint32_t tReinicia = 0;       // diferente de zero: reinicia o ESP32 nesse instante (depois de gravar a quantidade de ToF)

static void ajustesImprime() {
  const Ajustes& a = ajustes();
  char dip[20] = "chave fisica";     // chave DIP do painel: vias 1 a 4, da esquerda para a direita, como na chave
  if (a.dip >= 0) snprintf(dip, sizeof dip, "%d%d%d%d (painel)", a.dip & 1, (a.dip >> 1) & 1, (a.dip >> 2) & 1, (a.dip >> 3) & 1);
  char fios[5]; ajustes_dipmap_texto(a.dipmap, fios);
  Log.printf("# ajustes (gravados no robo): auto %d | linha %d (%s) | tof %s (%s) | alinha %d | wifi %d | leve %d | dip %s | fios da chave %s%s\n",
             a.autonomo ? 1 : 0, a.borda_lateral ? 1 : 0, a.borda_lateral ? "colados de lado" : "como no CAD", ajustes_tof_nome(a),
             a.tof == 7 ? "todos" : (a.tof_tras ? "frente e tras, sem laterais" : "frente e laterais"), a.alinha_contagem ? 1 : 0,
             a.wifi_luta ? 1 : 0, a.wifi_leve ? 1 : 0, dip, fios,
             ajustes_gravado() ? "" : " | valores de fabrica");
}

static void ajuste(const char* arg) {
  while (*arg == ' ') arg++;
  if (!*arg) { ajustesImprime(); return; }
  if (estado_atual() != ESPERA) { Log.println(F("! pare o robo antes (stop): as opcoes so mudam em ESPERA")); return; }
  int8_t r = AJUSTE_OK;
  char nome[10] = "", val[8] = ""; int v = -1;
  if (!strcmp(arg, "padrao")) { r = ajustes_padrao(); Log.println(F("# ajustes: valores de fabrica")); }
  else {
    // tof aceita 5 (frente e laterais), 5t (frente e par de trás) e 7; as outras opções, 0 ou 1
    if (sscanf(arg, "%9s %7s", nome, val) == 2) {
      if (!strcasecmp(nome, "tof"))
        r = !strcmp(val, "5") ? ajustes_define_tof(5, false) : !strcasecmp(val, "5t") ? ajustes_define_tof(5, true)
          : !strcmp(val, "7") ? ajustes_define_tof(7, false) : (int8_t)AJUSTE_INVALIDO;
      else if (!strcasecmp(nome, "dip")) {          // 0 a 15 (vias 1 a 4) ou "chave" (volta a seguir a chave física)
        char* fim = nullptr; long d = strtol(val, &fim, 10);
        v = !strcasecmp(val, "chave") ? -1 : (*val && !*fim && d >= 0 && d <= 15) ? (int)d : -2;
        r = v == -2 ? (int8_t)AJUSTE_INVALIDO : ajustes_define("dip", v);
      } else if (!strcasecmp(nome, "dipmap")) {     // fios da chave: 4 dígitos de 1 a 4, a entrada de cada via (1234 = em ordem)
        uint8_t m = 0; bool ok = strlen(val) == 4;
        for (uint8_t i = 0; ok && i < 4; i++) {
          ok = val[i] >= '1' && val[i] <= '4';
          if (ok) m |= (uint8_t)((val[i] - '1') << (2 * i));
        }
        r = ok ? ajustes_define_dipmap(m) : (int8_t)AJUSTE_INVALIDO;
      } else {
        v = (val[0] >= '0' && val[0] <= '1' && !val[1]) ? val[0] - '0' : -1;
        r = ajustes_define(nome, v);
      }
    } else r = AJUSTE_INVALIDO;
    if (r == AJUSTE_INVALIDO) {
      Log.println(F("! uso: ajuste auto|linha|alinha|wifi|leve 0|1 | ajuste tof 5|5t|7 | ajuste dip 0-15|chave | ajuste dipmap 1234 | ajuste padrao | ajuste (mostra)"));
      return;
    }
    if (!strcmp(nome, "auto"))
      Log.println(v ? F("# modo autonomo gravado: vale quando o robo for ligado de novo (para largar agora, use go)")
                    : F("# modo autonomo desligado: o robo fica em ESPERA ate mandarem"));
  }
  if (r == AJUSTE_REINICIA) {
    Log.println(F("# tof gravado: o robo reinicia em 1 s para configurar os sensores"));
    tReinicia = millis() + 1000;
  } else ajustesImprime();
  streamCabecalho();                  // F e R com as opcoes novas (o painel redesenha os sensores de linha)
}

// Calibração dos ToF no dojô (comando tofcal): os passos e, para cada sensor em uso, a distância da medida longe.
static bool fundoCentro = false;     // a medida do fundo em curso é o tofcal vazio (robô no centro do dojô)
// Linha T do painel com o progresso da calibração no dojô, gravado no robô:
//   T,alvo,medida,sensor,p0,p1,...   alvo -1 = rodada de todos os sensores; medida em curso: 0 nenhuma, 1 vazio, 2 perto,
//   3 longe, com o sensor dela (-1 no vazio de todos); p = passos de cada sensor em uso (TC_* do oponente.h)
static void tcLinha() {
  const uint8_t m = tof_aprende_modo();
  const uint8_t med = m == 1 ? (fundoCentro ? 1 : 0) : (m == 2 || m == 3) ? m : 0;
  const int sm = med == 1 ? tof_fundo_so() : med ? (int)tof_alvo_sensor() : -1;
  Log.printf("T,%d,%u,%d", tof_tc_alvo(), med, sm);
  for (uint8_t i = 0; i < N_TOF; i++) Log.printf(",%u", tof_tc_prog(i));
  Log.println();
}
static const char* tcPasso(uint8_t p, uint8_t feito, uint8_t pulado) { return p & feito ? "ok" : p & pulado ? "pulado" : "-"; }
static void tofcalAjuda() {
  Log.println(F("# tofcal: calibracao dos ToF no dojo (77 cm, faixa branca de 2,5 cm), robo parado em ESPERA com o centro do corpo"));
  Log.println(F("#   no centro do dojo, a frente para qualquer lado. Adversario: o robo de 15,2 cm, de frente para o sensor."));
  Log.println(F("#   1. tofcal vazio: ninguem dentro do dojo e nada perto (3 s)"));
  Log.println(F("#   2. para cada sensor: tofcal perto NOME (adversario a 5 cm do quadradinho preto do sensor, centralizado no eixo dele)"));
  Log.println(F("#      e tofcal longe NOME (mesma direcao, a face de fora do adversario onde comeca a faixa branca):"));
  for (uint8_t i = 0; i < N_TOF; i++)
    Log.printf("#      %-3s longe: face do adversario a %.1f cm da lente\n", TOF[i].nome, tof_alvo_longe_mm(TOF[i]) / 10.0f);
  // progresso gravado no robô: continua de onde parou depois de reiniciar o robô ou o painel
  const int8_t a = tof_tc_alvo();
  if (a < 0) Log.println(F("# tofcal: rodada de todos os sensores (tofcal recomeca NOME faz so um)"));
  else Log.printf("# tofcal: rodada so do %s (tofcal recomeca volta a todos)\n", TOF[a].nome);
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (a >= 0 && i != a) continue;
    const uint8_t p = tof_tc_prog(i);
    Log.printf("#   %-3s vazio %s, perto %s, longe %s\n", TOF[i].nome, tcPasso(p, TC_VAZIO, TC_PULA_VAZIO),
               tcPasso(p, TC_PERTO, TC_PULA_PERTO), tcPasso(p, TC_LONGE, TC_PULA_LONGE));
  }
  int8_t s;
  const uint8_t prox = tof_tc_proximo(&s);
  if (prox == 0) Log.printf("# proximo passo: tofcal vazio%s%s\n", s >= 0 ? " " : "", s >= 0 ? TOF[s].nome : "");
  else if (prox <= 2) Log.printf("# proximo passo: tofcal %s %s\n", prox == 1 ? "perto" : "longe", TOF[s].nome);
  else Log.println(F("# rodada pronta (tofcal recomeca [NOME] comeca outra)"));
  tcLinha();
}

// Interpretação de uma linha de comando. Uma cópia com as letras originais é guardada para os
// argumentos (nome do sensor), e a comparação dos comandos é feita em minúsculas.
static void tofDiagComeca();
static void executa(char* c) {
  while (*c == ' ') c++;                // espaços no começo são ignorados
  char original[48];
  strncpy(original, c, sizeof(original) - 1);
  original[sizeof(original) - 1] = 0;
  for (char* p = c; *p; p++) *p = tolower(*p);
  if      (!strcmp(c, "help") || !strcmp(c, "?")) ajuda();
  else if (!strcmp(c, "lista"))  lista();
  else if (!strcmp(c, "scan"))   scan();
  else if (!strcmp(c, "ver"))    { modoVer = !modoVer;     Log.printf("# ver %s\n", modoVer ? "ON" : "OFF"); }
  else if (!strcmp(c, "id"))     { modoId = !modoId; cobertoAnt = 0;
                                   Log.println(modoId ? F("# ID ON: cubra UM sensor por vez com a mao (2-5 cm)") : F("# ID OFF")); }
  else if (!strcmp(c, "borda"))  { modoBorda = !modoBorda; Log.printf("# borda %s\n", modoBorda ? "ON" : "OFF");
#if !USAR_BORDA
                                   Log.println(F("! USAR_BORDA esta 0 em config.h"));
#endif
                                 }
  else if (!strncmp(c, "cal ", 4))     { calibra(original + 4); streamCabecalho(); }
  else if (!strcmp(c, "calver"))       calver();
  else if (!strcmp(c, "calborda") || !strcmp(c, "diagborda")) { calBorda(); streamCabecalho(); }
  else if (!strcmp(c, "bordazera"))    { borda_cal_zera(); Log.println(F("# calibracao da borda apagada")); streamCabecalho(); }
  else if (!strcmp(c, "calpista") || !strncmp(c, "calpista ", 9)) calPista(c + (c[8] ? 9 : 8));
  else if (!strncmp(c, "bordalim ", 9)) bordaLim(original + 9);
  else if (!strncmp(c, "calzera ", 8)) { calzera(original + 8); streamCabecalho(); }
  else if (!strncmp(c, "medir ", 6))   medir(original + 6);
  else if (!strcmp(c, "fundo") || !strcmp(c, "tofcal vazio") || !strncmp(c, "tofcal vazio ", 13)) {
    const bool centro = c[0] == 't';
    const bool umSo = !strncmp(c, "tofcal vazio ", 13);                 // tofcal vazio NOME: só esse sensor grava
    const int8_t so = umSo ? tof_indice(original + 13) : -1;
    if (umSo && (so < 0 || so >= N_TOF)) Log.printf("! tofcal: sensor %s nao esta em uso\n", original + 13);
    else if (estado_atual() != ESPERA || estados_teste_ativo()) Log.println(F("! pare o robo antes (stop): os ToF so sao calibrados parados"));
    else if (tof_aprende_modo()) Log.println(F("! espere a medida em curso terminar"));
    else if (!tof_fundo_aprende(centro, so)) Log.println(F("! sem memoria livre para as amostras; reinicie o robo e tente de novo"));
    else {
      fundoCentro = centro;
      if (so >= 0) Log.printf("# tofcal vazio %s: medindo os ToF por %u s; so o %s grava; robo com o centro no centro do dojo, ninguem dentro do dojo e nada perto\n",
                              TOF[so].nome, (unsigned)(FUNDO_APRENDE_MS / 1000), TOF[so].nome);
      else if (centro) Log.printf("# tofcal vazio: medindo os ToF por %u s; robo com o centro no centro do dojo, ninguem dentro do dojo e nada perto\n",
                                  (unsigned)(FUNDO_APRENDE_MS / 1000));
      else Log.printf("# fundo: medindo os ToF por %u s; deixe o robo parado no chao onde vai lutar e nada a menos de 1 m dele (maos tambem)\n",
                      (unsigned)(FUNDO_APRENDE_MS / 1000));
      if (centro) tcLinha();
    }
  }
  else if (!strcmp(c, "tofcal recomeca") || !strncmp(c, "tofcal recomeca ", 16)) {
    const int8_t i = c[15] == ' ' ? tof_indice(original + 16) : -1;
    if (c[15] == ' ' && (i < 0 || i >= N_TOF)) Log.printf("! tofcal: sensor %s nao esta em uso\n", original + 16);
    else if (tof_aprende_modo()) Log.println(F("! espere a medida em curso terminar"));
    else {
      tof_tc_recomeca(i);
      if (i >= 0) Log.printf("# tofcal: rodada nova so do %s (passo 1: tofcal vazio %s); a calibracao gravada vale ate cada passo ser medido de novo\n",
                             TOF[i].nome, TOF[i].nome);
      else Log.println(F("# tofcal: rodada nova de todos os sensores (passo 1: tofcal vazio); a calibracao gravada vale ate cada passo ser medido de novo"));
      tcLinha();
    }
  }
  else if (!strncmp(c, "tofcal pula ", 12)) {
    char nome[8] = {0}, passo[8] = {0};
    sscanf(original + 12, "%7s %7s", nome, passo);
    for (char* q = passo; *q; q++) *q = tolower(*q);
    const int8_t i = tof_indice(nome);
    const uint8_t bits = !passo[0] ? (TC_PULA_PERTO | TC_PULA_LONGE) : !strcmp(passo, "vazio") ? TC_PULA_VAZIO
                       : !strcmp(passo, "perto") ? TC_PULA_PERTO : !strcmp(passo, "longe") ? TC_PULA_LONGE : 0;
    if (i < 0 || i >= N_TOF) Log.printf("! tofcal: sensor %s nao esta em uso\n", nome);
    else if (!bits) Log.println(F("! uso: tofcal pula NOME [vazio|perto|longe]"));
    else if (tof_aprende_modo()) Log.println(F("! espere a medida em curso terminar"));
    else {
      tof_tc_marca(i, bits);
      Log.printf("# tofcal: %s%s%s pulado nesta rodada\n", passo[0] ? passo : "", passo[0] ? " do " : "", TOF[i].nome);
      tcLinha();
    }
  }
  else if (!strcmp(c, "tofcal")) tofcalAjuda();
  else if (!strncmp(c, "tofcal perto ", 13) || !strncmp(c, "tofcal longe ", 13)) {
    const bool longe = c[7] == 'l';
    int8_t i = tof_indice(original + 13);
    if (i < 0 || i >= N_TOF) Log.printf("! tofcal: sensor %s nao esta em uso\n", original + 13);
    else if (estado_atual() != ESPERA || estados_teste_ativo()) Log.println(F("! pare o robo antes (stop): os ToF so sao calibrados parados"));
    else if (tof_aprende_modo()) Log.println(F("! espere a medida em curso terminar"));
    else if (!tof_alvo_mede(i, longe)) Log.println(F("! sem memoria livre para as amostras; reinicie o robo e tente de novo"));
    else {
      if (longe) Log.printf("# tofcal longe %s: medindo por %u s; adversario de frente para o %s, com a face a %.1f cm da lente (a face de fora onde comeca a faixa branca)\n",
                            TOF[i].nome, (unsigned)(ALVO_MEDE_MS / 1000), TOF[i].nome, tof_alvo_longe_mm(TOF[i]) / 10.0f);
      else Log.printf("# tofcal perto %s: medindo por %u s; adversario de frente para o %s, a %d mm do chip e centralizado\n",
                      TOF[i].nome, (unsigned)(ALVO_MEDE_MS / 1000), TOF[i].nome, ALVO_PERTO_MM);
      tcLinha();
    }
  }
  else if (!strcmp(c, "fundo zera")) { tof_fundo_zera(); Log.println(F("# fundo e sinal aprendidos apagados: os ToF voltam ao padrao do config.h")); streamCabecalho(); }
  else if (!strcmp(c, "tofdiag")) tofDiagComeca();
  else if (!strcmp(c, "tofiltro")) Log.printf("# filtro de leitura falsa dos ToF: %s\n", tof_filtro_ligado() ? "LIGADO" : "DESLIGADO");
  else if (!strcmp(c, "tofiltro 0") || !strcmp(c, "tofiltro 1")) {
    tof_filtro_liga(c[9] == '1');
    Log.printf("# filtro de leitura falsa dos ToF %s (gravado no robo)\n", tof_filtro_ligado() ? "LIGADO" : "DESLIGADO: o ToF volta a usar toda medida com distancia");
  }
  else if (!strcmp(c, "init")) {
    if (estado_atual() != ESPERA) Log.println(F("! pare o robo antes (stop)"));
    else { uint8_t n = tof_reinicia_falhos(); Log.printf("# %u sensor(es) recuperado(s)\n", n); lista(); }
  }
  else if (!strcmp(c, "tempo")) {
    Log.printf("# ciclo atual %lu us | pior %lu us (%.0f Hz no pior caso)\n", (unsigned long)P.saude.ciclo_us,
                  (unsigned long)P.saude.ciclo_us_max, P.saude.ciclo_us_max ? 1e6 / P.saude.ciclo_us_max : 0.0);
    Log.printf("# fusao: %s", oponente_bayes() ? "rastreador bayesiano" : "simples");
    if (oponente_bayes()) Log.printf(" | passo %lu us, pior %lu us (a cada %d ms, no nucleo %d)", (unsigned long)rastreador_us(),
                                     (unsigned long)rastreador_us_max(), (tof_perfil_escuro() ? ESCURO_TIMING_US : TOF_TIMING_US) / 1000,
                                     SENSORES_NUCLEO);
    Log.printf(" | linhas de dados descartadas na USB: %lu", (unsigned long)telemetria_descartes_usb());
#if USAR_WIFI
    Log.printf(" | no WiFi: %lu", (unsigned long)telemetria_descartes_wifi());
#endif
    Log.println();
    tempoToF(false);
    tempoToF(true);
    P.saude.ciclo_us_max = 0;
    rastreador_us_zera();
    tof_tempos_zera();
  }
  else if (!strcmp(c, "i2c")) {
    Log.printf("# I2C dos ToF a %lu kHz | gravado no robo: %s%s | i2c 400 testa e liga o modo rapido (%lu kHz), i2c 100 volta\n",
               (unsigned long)(tof_i2c_hz() / 1000), tof_i2c_rapido_gravado() ? "modo rapido" : "normal",
               tof_i2c_caiu() ? " | o modo rapido saiu por erro de I2C com o robo em uso" : "", (unsigned long)(I2C_RAPIDO_HZ / 1000));
  }
  else if (!strcmp(c, "i2c 400") || !strcmp(c, "i2c 100")) {
    if (estado_atual() != ESPERA) Log.println(F("! pare o robo antes (stop)"));
    else {
      bool rapido = c[4] == '4';
      tof_i2c_pede(rapido);
      if (rapido) Log.println(F("# I2C: teste do modo rapido em todos os ToF ligados..."));
    }
  }
  else if (!strcmp(c, "cin"))    cin();
  else if (!strcmp(c, "arena"))  arena();
  else if (!strncmp(c, "estrategia ", 11) || !strncmp(c, "perfil ", 7) || !strncmp(c, "rastreio ", 9)) {
    bool estr = c[0] == 'e', rast = c[0] == 'r';
    const char* v = c + (estr ? 11 : rast ? 9 : 7);
    if (estado_atual() != ESPERA) Log.println(F("! pare o robo antes (stop): a escolha fica travada durante a luta"));
    else if (rast) {
      int8_t e = !strcmp(v, "0") ? 0 : !strcmp(v, "1") ? 1 : -1;
      if (e < 0 && strcmp(v, "chave")) Log.println(F("! uso: rastreio 0|1|chave"));
      else { chave_forca_rastreio(e); Log.printf("# rastreio: %s%s\n", chave_rastreio() ? "LIGADO" : "desligado", e < 0 ? " (chave DIP)" : " (comando)"); }
    } else if (estr) {
      int8_t e = !strcmp(v, "rush") ? RUSH : !strcmp(v, "flank") ? FLANK : !strncmp(v, "fan", 3) ? FAN_OUT : -1;
      if (e < 0 && strcmp(v, "chave")) Log.println(F("! uso: estrategia rush|flank|fan|chave"));
      else { chave_forca_estrategia(e); Log.printf("# estrategia: %s%s\n", estrategia_nome(chave_estrategia()), e < 0 ? " (chave DIP)" : " (comando)"); }
    } else {
      int8_t e = !strcmp(v, "claro") ? 0 : !strcmp(v, "escuro") ? 1 : -1;
      if (e < 0 && strcmp(v, "chave")) Log.println(F("! uso: perfil claro|escuro|chave"));
      else { chave_forca_escuro(e); Log.printf("# perfil do oponente: %s%s\n", chave_escuro() ? "ESCURO" : "CLARO", e < 0 ? " (chave DIP 4)" : " (comando)"); }
    }
  }
  else if (!strcmp(c, "giro")) {
    Log.printf("# giro: escala %.2f (giro real / giro do modelo). Para medir: robo no dojo, mov 0 360 1000, veja quanto ele girou de "
               "verdade e mande giro real GRAUS. Para trocar direto: giro 0.7\n", cinematica_giro_escala_atual());
  }
  else if (!strncmp(c, "giro real ", 10)) {
    float g = atof(c + 10), est = estados_mov_giro();
    if (g <= 0 || fabsf(est) < 30) Log.println(F("! giro real: rode antes mov 0 360 1000 e mande giro real GRAUS (o giro de verdade, em graus)"));
    else {
      float e = cinematica_giro_escala_atual() * g / fabsf(est);
      if (e < 0.2f || e > 2.0f) Log.printf("! giro real: escala %.2f fora de 0,2 a 2; confira a medida\n", e);
      else giroGrava(e);
    }
  }
  else if (!strcmp(c, "zig")) {
    Log.printf("# zig: pernas de %d mm na diagonal (a primeira com a metade), escala %.2f (real / modelo). Para medir: Fan out sem "
               "oponente, meca uma perna inteira (da 2a em diante) e mande zig real CM. Para trocar direto: zig 2.5\n",
               (int)ZIG4_PERNA_MM, estados_zig_escala_atual());
  }
  else if (!strncmp(c, "zig real ", 9)) {
    float cm = atof(c + 9), e = estados_zig_escala_atual() * cm * 10.0f / ZIG4_PERNA_MM;
    if (cm <= 0) Log.println(F("! zig real: mande o comprimento medido de uma perna inteira, em cm (ex.: zig real 14)"));
    else if (e < 0.3f || e > 5.0f) Log.printf("! zig real: escala %.2f fora de 0,3 a 5; confira a medida\n", e);
    else zigGrava(e);
  }
  else if (!strncmp(c, "zig ", 4)) {
    float e = atof(c + 4);
    if (e < 0.3f || e > 5.0f) Log.println(F("! uso: zig 2.5 (de 0.3 a 5), zig real CM ou zig"));
    else zigGrava(e);
  }
  else if (!strncmp(c, "giro ", 5)) {
    float e = atof(c + 5);
    if (e < 0.2f || e > 2.0f) Log.println(F("! uso: giro 0.7 (de 0.2 a 2), giro real GRAUS ou giro"));
    else giroGrava(e);
  }
  else if (!strncmp(c, "mov ", 4)) {
    float v = 0, w = 0; int ms = 0, fl = 0;
    int n = sscanf(c + 4, "%f %f %d %d", &v, &w, &ms, &fl);
    if (n >= 3 && ms > 0) estados_teste_mov(v, w, (uint16_t)(ms > 3000 ? 3000 : ms), (uint8_t)(fl & 3));
    else Log.println(F("! uso: mov V W MS [F]   (ex.: mov 300 0 1000 ou mov 0 360 1000; F: 1 ignora a linha, 2 sem texto)"));
  }
  else if (!strcmp(c, "manobra borda") || !strncmp(c, "manobra borda ", 14)) {
    const char* l = c[13] == ' ' ? c + 14 : "";
    estados_manobra_borda(l[0] == 'd' || l[0] == 'D' ? -1 : 1);
  }
  else if (!strncmp(c, "manobra", 7)) Log.println(F("! uso: manobra borda [e|d]   (re e giro como na fuga da linha, so em ESPERA)"));
  else if (!strncmp(c, "pwm ", 4)) {
    int e = 0, d = 0, ms = 0, fl = 0;
    int n = sscanf(c + 4, "%d %d %d %d", &e, &d, &ms, &fl);
    if (n >= 3 && ms > 0)
      estados_teste_pwm((int8_t)constrain(e, -100, 100), (int8_t)constrain(d, -100, 100), (uint16_t)(ms > 3000 ? 3000 : ms), (uint8_t)(fl & 3));
    else Log.println(F("! uso: pwm E D MS [F]   (ex.: pwm 30 0 1000 so a roda esquerda para a frente; F como no mov)"));
  }
  else if (!strcmp(c, "alinha") || !strncmp(c, "alinha ", 7)) {
    char acao[8] = ""; int seg = 0;
    int n = c[6] == ' ' ? sscanf(c + 7, "%7s %d", acao, &seg) : 0;
    if (n >= 1 && (!strcmp(acao, "on") || !strcmp(acao, "1"))) {
#if !USAR_MOTORES
      Log.println(F("! USAR_MOTORES esta 0 em config.h: o alinha nao move as rodas. Ponha 1 e grave de novo."));
#endif
      estados_alinha(true, (uint16_t)constrain(seg, 0, ALINHA_TEMPO_MAX_S));
    }
    else if (n >= 1 && (!strcmp(acao, "off") || !strcmp(acao, "0"))) estados_alinha(false, 0);
    else if (n == 0 || n == -1) Log.printf("# alinha %s | fase %u, erro %.1f graus, giro %.1f graus, %u s, %u pulsos (uso: alinha on [S] | alinha off)\n",
                                           estados_alinha_ativo() ? "LIGADO" : "desligado", (unsigned)estados_alinha_fase(),
                                           estados_alinha_erro(), estados_alinha_giro(), (unsigned)estados_alinha_restante_s(), (unsigned)estados_alinha_pulsos());
    else Log.println(F("! uso: alinha on [S] | alinha off"));
  }
#if ANTI_TRAVA
  else if (!strcmp(c, "trava") || !strncmp(c, "trava ", 6)) {
    int m = -1;
    if (c[5] == ' ' && sscanf(c + 6, "%d", &m) == 1 && m >= 0 && m < MT_N) antitrava_define((uint8_t)m);
    else if (c[5] == ' ') Log.println(F("! uso: trava N (0 nenhuma, 1 lateral, 2 torque, 3 zigue, 4 giro, 5 pulso, 6 recua)"));
    Log.printf("# manobra do empurrao travado: %u %s\n", antitrava_manobra(), antitrava_nome(antitrava_manobra()));
  }
#endif
  else if (!strcmp(c, "ajuste") || !strncmp(c, "ajuste ", 7)) ajuste(c + (c[6] ? 7 : 6));
  else if (!strcmp(c, "go"))     { estados_iniciar(); Log.println(F("# start: contagem de 5 s")); }
  else if (!strcmp(c, "stop"))   { estados_parar();   Log.println(F("# parado")); }
  else if (!strcmp(c, "s1") || !strcmp(c, "geo") || !strcmp(c, "cfg")) {
    modoStream = modoStream || !strcmp(c, "s1");
#if USAR_WIFI && WIFI_LIBERA_MAPA
    // painel conectado pela USB (ele manda o s1 ao abrir a porta) sem ninguém na rede Wi-Fi: modo USB, com o rádio
    // desligado e o mapa do rastreador montado; "wifi on" volta ao Wi-Fi
    if (!strcmp(c, "s1") && entrada_da_usb() && telemetria_wifi_ligado() && telemetria_aparelhos() == 0)
      telemetria_wifi_desliga("painel pela USB sem aparelho na rede Wi-Fi: modo USB, com o rastreador completo (\"wifi on\" volta ao Wi-Fi)");
#endif
    streamCabecalho();
    // painel que acabou de conectar: há quanto tempo o robô está ligado e por que reiniciou (as linhas do boot saíram
    // antes de ele conectar). Um robô que "parou sozinho" e aparece ligado há poucos segundos reiniciou.
    if (!strcmp(c, "s1")) {
      Log.printf("# ligado ha %lu s | motivo do ultimo reinicio: %s\n", (unsigned long)(millis() / 1000), estados_motivo_reinicio());
      if (estados_aviso_boot()) Log.println(estados_aviso_boot());
    }
  }
  else if (!strcmp(c, "s0"))     modoStream = false;
  else if (!strcmp(c, "wifi"))     telemetria_wifi_info();
  else if (!strcmp(c, "wifi off")) { if (telemetria_wifi_ligado()) telemetria_wifi_desliga("comando wifi off (modo USB, com o rastreador completo)"); else telemetria_wifi_info(); }
  else if (!strcmp(c, "wifi on"))  telemetria_wifi_liga();
  else if (!strcmp(c, "wifi alcance 1") || !strcmp(c, "wifi alcance 0")) telemetria_alcance(c[13] == '1');
  else Log.printf("! comando desconhecido: %s (digite help)\n", c);
}

void debug_init() { giroCarrega(); ajuda(); lista(); ajustesImprime(); }   // no boot aparecem os comandos, a tabela de sensores e as opções do painel

// Fim da medida do fundo (comando "fundo"): resultado de cada sensor no terminal e cabeçalho novo para o painel. Se o robô
// sair da ESPERA no meio, a medida é cancelada (o oponente perto ou o robô andando estragariam o resultado).
static void fundoPasso() {
  if (tof_aprende_modo() != 1) return;
  if (estado_atual() != ESPERA || estados_teste_ativo()) {
    tof_fundo_cancela();
    if (!fundoCentro) Log.println(F("! fundo: medida cancelada (o robo saiu da ESPERA)"));
    else if (tof_fundo_so() >= 0) Log.printf("! tofcal vazio %s: medida cancelada (o robo saiu da ESPERA)\n", TOF[tof_fundo_so()].nome);
    else Log.println(F("! tofcal vazio: medida cancelada (o robo saiu da ESPERA)"));
    if (fundoCentro) tcLinha();
    return;
  }
  if (!tof_fundo_terminou()) return;
  uint8_t n = 0, nS = 0;
  const int8_t so = tof_fundo_so();
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (so >= 0 && i != so) continue;            // tofcal vazio NOME: só esse sensor gravou
    uint16_t tot = tof_fundo_leituras(i), perto = tof_fundo_perto(i);
    unsigned pct = tot ? (unsigned)(100UL * perto / tot) : 0;
    if (!tof_ok(i)) { Log.printf("# fundo %-3s: sensor sem resposta, nada gravado\n", TOF[i].nome); continue; }
    if (tof_fundo_fixo_virou(i)) {
      n++;
      Log.printf("# fundo %-3s: leitura firme a %d-%d mm sem nada na frente (chao com o sensor inclinado, quina da rampa ou fio) -> leituras de %d a %d mm ignoradas, menos as com sinal acima de %.2f MCPS (oponente)\n",
                 TOF[i].nome, tof_fundo_min(i) + FUNDO_TOL_MM, tof_fundo_max(i) - FUNDO_TOL_MM, tof_fundo_min(i), tof_fundo_max(i), fundoLimite(i));
    } else if (tof_fundo_max(i) > 0) {
      n++;
      Log.printf("# fundo %-3s: peca a %d-%d mm em %u%% das leituras -> leituras de %d a %d mm ignoradas, menos as com sinal acima de %.2f MCPS (oponente)\n", TOF[i].nome,
                 tof_fundo_min(i) + FUNDO_TOL_MM, tof_fundo_max(i) - FUNDO_TOL_MM, pct, tof_fundo_min(i), tof_fundo_max(i), fundoLimite(i));
    } else Log.printf("# fundo %-3s: nenhuma peca fixa perto (%u%% das leituras a ate %d mm)\n", TOF[i].nome, pct, FUNDO_MAX_MM);
    uint16_t med = tof_fundo_medidas(i), f = tof_fundo_falsas(i);
    unsigned pf = med ? (unsigned)(100UL * f / med) : 0;
    if (tof_fundo_fixo(i) > 0)
      Log.printf("! sinal %-3s: algo fixo a %d mm em %u%% das medidas (parede, mao, caixa?): tire da frente e repita; sinal nao aprendido\n",
                 TOF[i].nome, tof_fundo_fixo(i), pf);
    else if (tof_fundo_copiado(i)) {
      nS++;
      Log.printf("# sinal %-3s: via algo alem do alcance (gente em volta?) e nenhuma leitura falsa -> usa o dos outros sensores, %.2f MCPS\n",
                 TOF[i].nome, tof_sinal_min(i));
    }
    else if (tof_sinal_min(i) > 0) {
      nS++;
      Log.printf("# sinal %-3s: %u leituras falsas em %u medidas (%u%%), sinal ate %.2f MCPS -> exige %.2f MCPS%s; oponente preto ate ~%d mm\n",
                 TOF[i].nome, f, med, pf, tof_fundo_sinal_max(i), tof_sinal_min(i),
                 tof_sinal_min(i) >= TOF_SINAL_TETO_MCPS ? " (teto do config.h: o chao reflete muito, incline o sensor para cima)" : "",
                 tof_alcance_preto(tof_sinal_min(i)));
    } else Log.printf("# sinal %-3s: %u leituras falsas em %u medidas, nada a aprender\n", TOF[i].nome, f, med);
  }
  Log.printf("# aprendizado gravado: %u sensor(es) com fundo e %u com sinal minimo%s\n", n, nS,
             tof_filtro_ligado() ? "" : " (! filtro DESLIGADO: tofiltro 1 liga o sinal minimo e a confirmacao)");
  if (fundoCentro && so >= 0) Log.printf("# tofcal vazio %s: ok (agora: tofcal perto %s e tofcal longe %s)\n", TOF[so].nome, TOF[so].nome, TOF[so].nome);
  else if (fundoCentro) Log.println(F("# tofcal vazio: ok (agora, sensor por sensor: tofcal perto NOME e tofcal longe NOME)"));
  streamCabecalho();
}

// Fim de uma medida do adversário (tofcal perto/longe): resultado no terminal e cabeçalho novo para o painel.
static void alvoPasso() {
  const uint8_t modo = tof_aprende_modo();
  if (modo != 2 && modo != 3) return;
  const bool longe = modo == 3;
  const uint8_t i = tof_alvo_sensor();
  if (estado_atual() != ESPERA || estados_teste_ativo()) {
    tof_fundo_cancela();
    Log.printf("! tofcal %s %s: medida cancelada (o robo saiu da ESPERA)\n", longe ? "longe" : "perto", TOF[i].nome);
    tcLinha();
    return;
  }
  if (!tof_alvo_terminou()) return;
  if (tof_alvo_leituras(i) < 10) {
    // por que o sensor não viu: a maior parte das medidas diz o motivo
    TofAlvoDiag g;
    tof_alvo_diag(g);
    const char* m = longe ? "longe" : "perto";
    const char* n = TOF[i].nome;
    if (g.medidas == 0)
      Log.printf("! tofcal %s %s: o %s nao viu o adversario: o sensor nao mediu nada em 2 s (confira com lista)\n", m, n, n);
    else if (longe && g.fundo > 0 && 2 * g.fundo >= g.validas)
      Log.printf("! tofcal %s %s: o %s nao viu o adversario: com ele no lugar, o %s le ~%d mm (sinal %.2f MCPS), dentro do fundo "
                 "dele (%d a %d mm). Essa leitura firme fica na frente do adversario e o esconde: chao no cone (sensor inclinado "
                 "para baixo) ou algo na frente da lente. Deixe o sensor reto e refaca o tofcal vazio, ou use Pular sensor (o %s "
                 "continua vendo o adversario mais perto que %d mm)\n",
                 m, n, n, n, g.dMedia, g.sMedia, tof_fundo_min(i), tof_fundo_max(i), n, tof_fundo_min(i));
    else if (longe && g.fraco > 0 && 2 * g.fraco >= g.validas)
      Log.printf("! tofcal %s %s: o %s nao viu o adversario: ele aparece a ~%d mm, mas com sinal de %.2f MCPS, abaixo do ruido do "
                 "tofcal vazio (%.2f MCPS). O chao no cone e quase tao forte quanto o adversario: uma aba abaixo da lente ou o "
                 "sensor um pouco inclinado para cima resolvem; refaca o tofcal vazio com o dojo vazio\n",
                 m, n, n, g.dMedia, g.sMedia, tof_ruido_sinal(i));
    else if (g.fora > 0 && 2 * g.fora >= g.validas)
      Log.printf("! tofcal %s %s: o %s nao viu o adversario: le ~%d mm, fora da janela esperada (%d a %d mm); confira se o robo "
                 "esta no centro e o adversario de frente para o %s, na distancia pedida\n", m, n, n, g.dMedia, g.jan0, g.jan1, n);
    else if (g.status > g.validas)
      Log.printf("! tofcal %s %s: o %s nao viu o adversario: %u de %u medidas invalidas pelo chip; confira se nada encosta na "
                 "lente ou na janela do suporte\n", m, n, n, g.status, g.medidas);
    else
      Log.printf("! tofcal %s %s: o %s nao viu o adversario (%u de %u medidas sem nada a frente); confira a posicao e repita\n",
                 m, n, n, g.semAlvo, g.medidas);
    Log.printf("#   tofcal %s %s: %u medidas: %u sem alvo, %u invalidas, %u fora da janela, %u no fundo, %u fracas, %u aceitas\n",
               m, n, g.medidas, g.semAlvo, g.status, g.fora, g.fundo, g.fraco, g.aceitas);
    streamCabecalho();
    return;
  }
  if (!longe) {
    int16_t d = tof_alvo_perto_mm(i), erro = ALVO_PERTO_MM - d;
    Log.printf("# tofcal perto %s: ok, le %d mm (esperado %d), sinal %.2f MCPS", TOF[i].nome, d, ALVO_PERTO_MM, tof_alvo_perto_sinal(i));
    if (abs(erro) > ALVO_ERRO_OFFSET_MM)
      Log.printf("; erro de %+d mm: se o adversario estava mesmo a 5 cm, calibre a distancia com cal %s\n", -erro, TOF[i].nome);
    else Log.println();
    if (tof_fundo_max(i) > 0 && d >= tof_fundo_min(i) && d <= tof_fundo_max(i))
      Log.printf("! tofcal perto %s: 5 cm cai no fundo deste sensor (%d a %d mm): um adversario encostado some para ele\n", TOF[i].nome,
                 tof_fundo_min(i), tof_fundo_max(i));
  } else {
    float esp = tof_alvo_longe_mm(TOF[i]);
    int16_t d = tof_alvo_longe_med(i);
    static const char* RES[] = {"", "sinal minimo mantido", "sinal minimo baixado para nao esconder o adversario",
                                "sinal minimo baixado ate perto do ruido: o ruido e quase tao forte quanto o adversario, incline o sensor para cima"};
    uint8_t r = tof_alvo_resultado(i);
    Log.printf("# tofcal longe %s: ok, le %d mm (esperado %.0f), sinal %.2f MCPS, ruido %.2f MCPS -> exige %.2f MCPS (%s); ve este adversario ate ~%d mm (alcance do sensor %d)\n",
               TOF[i].nome, d, esp, tof_alvo_longe_sinal(i), tof_ruido_sinal(i), tof_sinal_limiar(i), RES[r <= 3 ? r : 0], tof_alvo_alcance(i),
               tof_alcance(i));
    if (fabsf(d - esp) > 0.15f * esp)
      Log.printf("! tofcal longe %s: a distancia lida difere da esperada em mais de 15%%: confira se o robo esta no centro e o adversario no lugar\n",
                 TOF[i].nome);
  }
  streamCabecalho();
}

// Comando tofdiag: os contadores do filtro desde o boot são lidos agora e daqui a TOFDIAG_MS; a diferença vira uma tabela.
#define TOFDIAG_MS 3000
static TofDiag* dg0 = nullptr;        // contadores do começo da medida, na memória livre só durante o tofdiag
static uint32_t tDiag = 0;
static bool     diagLigado = false;
static void tofDiagComeca() {
  if (!dg0) dg0 = (TofDiag*)calloc(TOF_MAX, sizeof(TofDiag));
  if (!dg0) { Log.println(F("! tofdiag: sem memoria livre")); return; }
  for (uint8_t i = 0; i < N_TOF; i++) tof_diag_le(i, dg0[i]);
  tDiag = millis(); diagLigado = true;
  Log.printf("# tofdiag: medindo %u s (o robo pode estar como na luta; para ver o chao, nada na frente)\n", (unsigned)(TOFDIAG_MS / 1000));
}
static const char* nomeStatus(uint8_t s) {
  switch (s) {
    case 0: return "nenhum"; case 1: case 2: case 3: return "falha do chip"; case 4: return "sem alvo";
    case 5: return "ruido"; case 6: case 9: return "fase"; case 7: return "sigma"; case 8: case 10: return "perto demais";
    case 11: return "completa"; case 12: case 13: return "calculo"; default: return "ignorada";
  }
}
static void tofDiagPasso() {
  if (!diagLigado || millis() - tDiag < TOFDIAG_MS) return;
  diagLigado = false;
  Log.printf("# tofdiag (%u s), filtro %s: medidas | com distancia | jogadas fora por status, sinal fraco, fundo, sem confirmacao | valem\n",
             (unsigned)(TOFDIAG_MS / 1000), tof_filtro_ligado() ? "LIGADO" : "DESLIGADO");
  Log.println(F("# ToF  medidas  dist  status  fraca  fundo  pulo  valem   sinal(valem) sinal(fora)  ambiente  exige  invalida mais comum"));
  for (uint8_t i = 0; i < N_TOF; i++) {
    TofDiag d; tof_diag_le(i, d);
    TofDiag& a = dg0[i];
    uint32_t tot = d.tot - a.tot, alvo = d.alvo - a.alvo, st = d.status - a.status, fr = d.fraca - a.fraca,
             fu = d.fundo - a.fundo, pu = d.pulo - a.pulo, okv = d.ok - a.ok;
    uint32_t fora = alvo - okv;
    float amb = tot ? (d.amb - a.amb) / tot : 0, sOk = okv ? (d.sinOk - a.sinOk) / okv : 0, sFora = fora ? (d.sinFalso - a.sinFalso) / fora : 0;
    uint8_t pior = 0; uint32_t nPior = 0;
    for (uint8_t k = 0; k < 16; k++) { uint32_t q = d.st[k] - a.st[k]; if (k != 11 && q > nPior) { nPior = q; pior = k; } }
    if (!tof_ok(i)) { Log.printf("# %-3s  FALHOU\n", TOF[i].nome); continue; }
    Log.printf("# %-3s  %7lu %5lu  %6lu %6lu %6lu %5lu %6lu   %8.2f    %8.2f   %8.2f  %5.2f  %s\n", TOF[i].nome, (unsigned long)tot,
               (unsigned long)alvo, (unsigned long)st, (unsigned long)fr, (unsigned long)fu, (unsigned long)pu, (unsigned long)okv,
               sOk, sFora, amb, tof_sinal_limiar(i), nPior ? nomeStatus(pior) : "-");
  }
  free(dg0); dg0 = nullptr;
  Log.println(F("# com nada na frente, 'valem' deve ficar perto de 0; se nao ficar, rode o aprendizado (fundo) no chao da luta."));
  Log.println(F("# ambiente acima de 1 MCPS e luz forte (sol, lampada halogena); sinal em MCPS, quanto maior mais forte o retorno."));
}

// O loop do sumo_esp32.ino chama esta função em toda volta. Primeiro o laço junta os caracteres
// até formar uma linha e executa o comando; depois os modos contínuos ligados são impressos,
// cada um no seu ritmo. O painel liga o stream sozinho, enviando s1 logo depois de conectar.
void debug_passo() {
  int lido;
  while ((lido = entrada_le()) >= 0) {
    char ch = (char)lido;
    if (ch == '\r' || ch == '\n') {
      if (nLinha) { linha[nLinha] = 0; nLinha = 0; executa(linha); }
    } else if (nLinha < sizeof(linha) - 1) linha[nLinha++] = ch;
  }
  uint32_t t = millis();
  if (tReinicia && (int32_t)(t - tReinicia) >= 0) { Serial.flush(); delay(50); ESP.restart(); }
  if (chave_descartou_painel())
    Log.println(F("# chave DIP mexida: vale a chave fisica (a escolha do painel, ou do comando estrategia/perfil/rastreio, saiu)"));
  // linha U do controle remoto, só com uma página do controle conectada (vai só para ela, sem USB): estado, escolha,
  // oponente, linha e rodas, CONTROLE_MS em CONTROLE_MS
  static uint32_t tCtl = 0;
  if (telemetria_controles() && t - tCtl >= CONTROLE_MS) { tCtl = t; linhaControle(); }
  // modo controle remoto: entrou, o painel para (dados e calibrações em curso); saiu, os dados voltam
  static bool pausadoAntes = false;
  const bool pausado = painelPausado();
  if (pausado != pausadoAntes) {
    pausadoAntes = pausado;
    if (pausado) {
      if (tof_aprende_modo() != 0) { tof_fundo_cancela(); Log.println(F("! calibracao dos ToF cancelada: o controle remoto conectou")); }
      if (estados_alinha_ativo()) estados_alinha(false, 0);
      Log.println(F("# controle remoto conectado: dados do painel e calibracoes parados (os ToF seguem ligados para o radar do controle)"));
    } else Log.println(F("# controle remoto saiu: os dados do painel voltam"));
  }
  fundoPasso();
  alvoPasso();
  tofDiagPasso();
  if (modoVer    && t - tVer    >= 200) { tVer = t;    imprimeVer(); }
  if (modoId     && t - tId     >= 50)  { tId = t;     imprimeId(); }
  if (modoBorda  && t - tBorda  >= 200) { tBorda = t;  imprimeBorda(); }
  if (modoStream && !pausado && t - tStream >= STREAM_MS) { tStream = t; streamDados(); }
  if (modoStream && !pausado && oponente_bayes() && t - tMapa >= MAPA_MS) { tMapa = t; streamMapa(); }
}
