// teste_chave.cpp
// Testes da chave DIP virtual do painel (ajustes().dip) sobre chave.cpp: com dip de 0 a 15 as vias valem no lugar da
// chave física (estratégia, perfil escuro, rastreio e conflito); com -1 volta a valer a física.
// Uso (FW = firmware/sumo_esp32):
//   g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I $FW teste/unidade/teste_chave.cpp $FW/chave.cpp -o t && ./t
#include <cstdio>
#include "chave.h"
#include "config.h"

uint32_t relogio_us = 0;
int digitalRead(int) { return 0; }      // chave física toda para baixo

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

  printf(falhas ? "\nERRO: %d falha(s)\n" : "\nOK: 0 falha(s)\n", falhas);
  return falhas ? 1 : 0;
}
