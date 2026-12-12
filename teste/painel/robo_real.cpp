// robo_real.cpp
// Robô para o teste do painel no navegador com o servidor de verdade: o telemetria.cpp do firmware (USAR_WIFI 1) roda no
// computador sobre sockets reais (teste/unidade/stub_wifi: a porta 80 vira 8080, só no 127.0.0.1). Ele entrega o painel em
// http://127.0.0.1:8080/ (WIFI_SERVE_PAINEL), responde s1 com um cabeçalho mínimo (5 ToF, 4 sensores de linha) e manda D, Q e
// A a cada 20 ms; os outros comandos voltam no terminal como "# recebido: ...". Usado pelo teste/painel/smoke_robo_real.mjs.
// Compilação (uma linha só, FW = firmware/sumo_esp32):
//   g++ -std=c++11 -O1 -DUSAR_WIFI=1 -I teste/unidade/stub_wifi -I teste/unidade/stub -I $FW teste/painel/robo_real.cpp
//       $FW/telemetria.cpp -o robo_real
#include <cstdio>
#include <cstring>
#include <string>
#include <chrono>
#include <thread>
#include "WiFi.h"
#include "esp_wifi.h"
#include "ESPmDNS.h"
#include "ArduinoOTA.h"
#include "Update.h"
#include "esp_system.h"
#include "esp_ota_ops.h"
#include "config.h"
#include "telemetria.h"
#include "estados.h"

uint32_t relogio_us = 0;
int g_wifi_if_largura = -1, g_wifi_largura = -1;
int g_envio_max = 0;
WiFiFalso WiFi;
MDNSFalso MDNS;
ArduinoOTAFalso ArduinoOTA;
UpdateFalso Update;
int g_reinicios = 0;
bool g_particao_ota = true;
void estados_aparelho_na_rede(bool) {}
// mapa do rastreador sob demanda (oponente.cpp): aqui o pedido é atendido na hora
static bool mapaAtivo = true;
static int  mapaPedidos = 0;
void tof_mapa(bool ligado) { mapaAtivo = ligado; mapaPedidos++; }
bool tof_mapa_ativo() { return mapaAtivo; }
Estado estado_atual() { return ESPERA; }
bool estados_teste_ativo() { return false; }
bool estados_alinha_ativo() { return false; }
const char* estados_origem_largada() { return ""; }
bool estados_reinicio_por_falha() { return false; }
const char* estados_motivo_reinicio() { return "computador"; }
void motores_para() {}
size_t SerialFalso::write(uint8_t c) { fputc(c, stderr); return 1; }
SerialFalso Serial;

static void cabecalho() {
  const char* sens[5][4] = {{"LE","46","70","90"},{"FE","77","32","17"},{"FC","83","0","0"},{"FD","77","-34","-17"},{"LD","46","-70","-90"}};
  for (int i = 0; i < 5; i++) {
    Log.printf("G,%d,%s,%s,%s,%s\n", i, sens[i][0], sens[i][1], sens[i][2], sens[i][3]);
    Log.printf("I,%d,1\n", i);
    Log.printf("C,%d,1.0000,0.00,0\n", i);
  }
  const char* b[4][3] = {{"BFE","96","62"},{"BFD","96","-62"},{"BTE","-27","69"},{"BTD","-27","-69"}};
  for (int i = 0; i < 4; i++) Log.printf("R,%d,%s,%s,%s,3.0,600,0,0,0,1,0\n", i, b[i][0], b[i][1], b[i][2]);
  Log.println("B,118.00,34.00,75.50,75.50,55.0,24.0,ROBO");
  Log.println("E,ESPERA,CONTAGEM,BUSCA,MIRA,ATAQUE,FLANCO,ATAQUE_RE,DESTRAVA,RECUO,GIRO_BORDA,AVANCO_BORDA,SAIDA_LATERAL,LEQUE,RASTREIO");
  Log.println("K,600,0,1,2,3,4,0,0,0,0");
  Log.println("X,1,152,550,0.25,80,200");
  Log.println("F,1,1,0,1,5,0,1,0,0,0,1");
}

int main() {
  auto t0 = std::chrono::steady_clock::now();
  auto agora = [&]() { return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count() + 1000000; };
  relogio_us = agora();
  telemetria_init();
  bool stream = false; uint32_t ultD = 0; std::string linha;
  for (;;) {
    relogio_us = agora();
    telemetria_passo();
    int ch;
    while ((ch = entrada_le()) >= 0) {
      if (ch == '\n') {
        fprintf(stderr, "[robo] comando: '%s'\n", linha.c_str());
        if (linha == "s1") { stream = true; cabecalho(); }
        else if (linha == "s0") stream = false;
        else Log.printf("# recebido: %s\n", linha.c_str());
        linha.clear();
      } else linha.push_back((char)ch);
    }
    uint32_t ms = relogio_us / 1000;
    if (stream && ms - ultD >= 20) {
      ultD = ms;
      Log.printf("D,300,-1,-1,-1,-1,310,-1,-1,-1,-1,1,150,300,2,3,290,80,3,1,0,31,%lu,20,90,100,2,150,0\n", (unsigned long)ms);
      Log.println("Q,0,0,1200,1200,1200,1200");
      Log.println("A,0,0,0,1,1,0,0,20,0,0,0,0,0,0,0,0");
    }
    std::this_thread::sleep_for(std::chrono::microseconds(300));
  }
}
