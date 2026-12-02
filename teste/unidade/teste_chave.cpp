// teste_chave.cpp
// Testes da chave DIP virtual do painel (ajustes().dip) sobre chave.cpp: com dip de 0 a 15 as vias valem no lugar da
// chave física (estratégia, perfil escuro, rastreio e conflito); com -1 volta a valer a física.
// Uso (FW = firmware/sumo_esp32):
//   g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I $FW teste/unidade/teste_chave.cpp $FW/chave.cpp -o t && ./t
#include <cstdio>
#include "chave.h"
#include "config.h"

uint32_t relogio_us = 0;
static uint8_t pinosAltos = 0;          // entradas em nível alto: bit 0 GPIO 12, 1 GPIO 14, 2 GPIO 32, 3 GPIO 15
static bool segundaEntrada = false;      // GPIO 33 (PINO_DIP1_ALT) em nível alto
int digitalRead(int pino) {
  if (pino == PINO_DIP1_ALT) return segundaEntrada ? 1 : 0;
  const int idx = pino == PINO_DIP1 ? 0 : pino == PINO_DIP2 ? 1 : pino == PINO_DIP3 ? 2 : pino == PINO_DIP4 ? 3 : -1;
  return idx >= 0 && ((pinosAltos >> idx) & 1) ? 1 : 0;
}
// mexe nos pinos e deixa o filtro de 30 ms passar
static void pinos(uint8_t b) { pinosAltos = b; chave_atualiza(); relogio_us += 40000; chave_atualiza(); }

static int falhas = 0;
static void confere(bool ok, const char* oque, double valor) {
  printf("%s  %-76s %9.2f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}

int main() {
  chave_init();
  ajustes().dip = -1;
  confere(!chave_virtual(), "sem dip: vale a chave física", 0);
  ajustes().dip = 0x01;
  confere(chave_virtual() && chave_bits() == 0x01 && chave_estrategia() == RUSH, "dip 0001: Rush", chave_bits());
  ajustes().dip = 0x02;
  confere(chave_bits() == 0x02 && chave_estrategia() == FLANK, "dip 0010: Flank", chave_bits());
  ajustes().dip = 0x04;
  confere(chave_bits() == 0x04 && chave_estrategia() == FAN_OUT, "dip 0100: Fan out", chave_bits());
  ajustes().dip = 0x03;
  confere(chave_conflito() && chave_estrategia() == RUSH, "dip 0011: conflito, vale a de menor número", chave_bits());
#if DIP4_FUNCAO == 1
  ajustes().dip = 0x0F;
  confere(!chave_conflito() && chave_rastreio() && chave_escuro() && chave_estrategia() == RUSH, "dip 1111: Rush, escuro e rastreio, sem conflito", chave_bits());
  ajustes().dip = 0x08;
  confere(chave_rastreio() && !chave_escuro(), "dip 1000: só o rastreio", chave_bits());
  ajustes().dip = 0x00;
  confere(!chave_rastreio() && chave_escuro() && chave_estrategia() == RUSH, "dip 0000: Rush, escuro, sem rastreio", chave_bits());
#else
  ajustes().dip = 0x08;
  confere(chave_escuro() && !chave_rastreio(), "dip 1000: perfil escuro", chave_bits());
#endif
  ajustes().dip = 0x0F + 1;   // fora da faixa: só os 4 bits baixos contam
  confere(chave_bits() == 0, "os bits acima da via 4 são ignorados", chave_bits());
  ajustes().dip = 0x02;
  chave_forca_estrategia(FAN_OUT);
  confere(chave_estrategia() == FAN_OUT, "o comando estrategia continua passando por cima da chave virtual", 0);
  chave_forca_estrategia(-1);
  ajustes().dip = -1;
  confere(!chave_virtual() && chave_bits() == 0, "dip -1: volta à física (parada, tudo em zero)", chave_bits());

  // fios da chave fora de ordem (calibração do painel): via 1 no GPIO 32, via 2 no 12, via 3 no 15, via 4 no 14 (3142)
  ajustes().dipmap = (uint8_t)(2 | (0 << 2) | (3 << 4) | (1 << 6));
  pinos(0x04);
  confere(chave_entradas() == 0x04 && chave_bits() == 0x01 && chave_estrategia() == RUSH, "3142: o GPIO 32 alto é a via 1 (Rush)", chave_bits());
  pinos(0x01);
  confere(chave_bits() == 0x02 && chave_estrategia() == FLANK, "3142: o GPIO 12 alto é a via 2 (Flank)", chave_bits());
  pinos(0x08);
  confere(chave_bits() == 0x04 && chave_estrategia() == FAN_OUT, "3142: o GPIO 15 alto é a via 3 (Fan out)", chave_bits());
  pinos(0x02 | 0x01);
  confere(chave_bits() == 0x0A, "3142: GPIO 14 e 12 altos são as vias 4 e 2 (Flank com a via 4)", chave_bits());
#if DIP4_FUNCAO == 1
  confere(chave_rastreio() && chave_estrategia() == FLANK, "e a via 4 liga o rastreio", 0);
  pinos(0x0F);
  confere(chave_bits() == 0x0F && chave_escuro() && chave_rastreio() && !chave_conflito(), "3142 com tudo para cima: 1111", chave_bits());
#endif
  pinos(0x00);
  confere(chave_bits() == 0x00, "3142 com tudo para baixo: 0000", chave_bits());
  pinos(0x04); ajustes().dip = 0x02;
  confere(chave_bits() == 0x02 && chave_entradas() == 0x04, "a escolha do painel continua passando por cima, e as entradas seguem cruas", chave_entradas());
  // desde 02/12: a chave física mexida descarta a escolha do painel e a dos comandos (vale o último que mudou)
  (void)chave_descartou_painel();
  pinos(0x01);
  confere(!chave_virtual() && ajustes().dip == -1 && chave_descartou_painel(), "chave mexida: a escolha do painel sai e o aviso vem uma vez", ajustes().dip);
  confere(!chave_descartou_painel(), "o aviso nao se repete", 0);
  chave_forca_estrategia(FAN_OUT); chave_forca_rastreio(1);
  pinos(0x00);
  confere(chave_estrategia() == RUSH && !chave_rastreio() && chave_descartou_painel(), "chave mexida: os comandos estrategia e rastreio tambem saem", chave_estrategia());
  pinos(0x00);
  confere(!chave_descartou_painel(), "chave parada nao descarta nada", 0);
  // segunda entrada da via 1 (GPIO 33): o fio pode sair do GPIO 12, que pesa no boot
  ajustes().dipmap = DIPMAP_PADRAO; segundaEntrada = true; pinos(0x00);
  confere(chave_entradas() == 0x01 && chave_bits() == 0x01, "GPIO 33 alto vale como a entrada 1 (a do GPIO 12)", chave_entradas());
  segundaEntrada = false; pinos(0x00);
  ajustes().dip = -1; ajustes().dipmap = DIPMAP_PADRAO; pinos(0x05);
  confere(chave_bits() == 0x05, "fios em ordem (1234): as entradas são as vias", chave_bits());

  printf(falhas ? "\nERRO: %d falha(s)\n" : "\nOK: 0 falha(s)\n", falhas);
  return falhas ? 1 : 0;
}
