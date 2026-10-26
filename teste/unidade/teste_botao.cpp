// teste_botao.cpp
// Testes do filtro do botão de início (firmware/sumo_esp32/botao.h), no computador. O loop do firmware é imitado
// com uma leitura por milissegundo. Confere que um aperto de verdade dá exatamente um start, que pulsos curtos para 0 V
// (ruído dos motores nos jumpers, ou os pulsos de 80 ns do ESP32 nos GPIO 36 e 39) nunca dão start, que um pino preso
// em 0 V desde o boot (botão em curto ou fio no lugar errado) não dá a largada e é reconhecido, e que o botão
// trepidando ao ser apertado ainda dá um start só.
// Uso: g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I firmware/sumo_esp32 teste/unidade/teste_botao.cpp -o t && ./t
#include <cstdio>
#include <cstdlib>
#include "botao.h"
#include "config.h"

static const uint32_t SEGURA = START_SEGURA_MS;
static int falhas = 0;
static void confere(bool ok, const char* oque, double valor = 0) {
  printf("%s  %-80s %8.0f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}

struct Loop {
  FiltroBotao f;
  uint32_t t = 0;
  int starts = 0;
  // roda ms voltas com o pino em "baixo" (apertado) ou não
  void roda(uint32_t ms, bool baixo) { for (uint32_t i = 0; i < ms; i++) { if (f.atualiza(baixo, t, SEGURA)) starts++; t++; } }
};

int main() {
  // 1. boot com o botão solto, depois um aperto de 150 ms e outro de 300 ms
  {
    Loop l; l.roda(500, false);
    confere(l.starts == 0 && !l.f.presoDesdeOBoot(), "boot com o botão solto: nenhum start e o botão visto solto");
    l.roda(150, true);
    confere(l.starts == 1, "aperto de 150 ms: exatamente um start", l.starts);
    l.roda(400, false); l.roda(300, true); l.roda(100, false);
    confere(l.starts == 2, "segundo aperto: o segundo start (segurar não repete)", l.starts);
  }
  // 2. o start sai SEGURA ms depois de apertar, não antes
  {
    Loop l; l.roda(200, false);
    uint32_t t0 = l.t; int quando = -1;
    for (uint32_t i = 0; i < 100; i++) { if (l.f.atualiza(true, l.t, SEGURA) && quando < 0) quando = (int)(l.t - t0); l.t++; }
    confere(quando == (int)SEGURA && SEGURA >= 5 && SEGURA <= 50, "o start sai depois de START_SEGURA_MS de aperto contínuo (ms)", quando);
  }
  // 3. pulsos falsos: uma leitura em 0 V a cada 3 a 40 ms, por 10 minutos, e grupos de até 5 leituras seguidas
  {
    Loop l; l.roda(300, false);
    srand(7);
    uint32_t fim = l.t + 600000;
    int pulsos = 0;
    while (l.t < fim) {
      l.roda(3 + rand() % 38, false);
      int n = 1 + (rand() % 100 < 10 ? rand() % 5 : 0);
      l.roda(n, true); pulsos++;
    }
    confere(l.starts == 0, "pulsos falsos de 1 a 5 ms em 10 minutos: nenhum start", pulsos);
    l.roda(100, true);
    confere(l.starts == 1, "e logo depois um aperto de verdade ainda funciona", l.starts);
  }
  // 4. pino preso em 0 V desde o boot (botão em curto ou fio errado): nada de largada, e o firmware sabe disso
  {
    Loop l; l.roda(5000, true);
    confere(l.starts == 0 && l.f.presoDesdeOBoot(), "pino em 0 V desde o boot: nenhum start e o defeito é reconhecido", l.starts);
    l.roda(100, false);                                 // fio corrigido ou botão solto: agora vale
    confere(!l.f.presoDesdeOBoot(), "solto pela primeira vez: o filtro passa a aceitar o botão");
    l.roda(100, true);
    confere(l.starts == 1, "e o aperto seguinte dá o start", l.starts);
  }
  // 5. botão trepidando ao apertar (8 ms alternando a cada 1 ms) e depois firme
  {
    Loop l; l.roda(300, false);
    for (int i = 0; i < 8; i++) l.roda(1, i % 2 == 0);
    l.roda(200, true); l.roda(10, false); l.roda(1, true); l.roda(300, false);   // trepida também ao soltar
    confere(l.starts == 1, "aperto com trepidação: um start só", l.starts);
  }
  // 6. toque curto demais (10 ms) não conta; um aperto normal de pessoa (mais de 50 ms) conta
  {
    Loop l; l.roda(300, false); l.roda(10, true); l.roda(200, false);
    confere(l.starts == 0, "toque de 10 ms: não conta", l.starts);
    l.roda(60, true);
    confere(l.starts == 1, "aperto de 60 ms: conta", l.starts);
  }
  printf(falhas ? "\nERRO: %d falha(s)\n" : "\nOK: 0 falha(s)\n", falhas);
  return falhas ? 1 : 0;
}
