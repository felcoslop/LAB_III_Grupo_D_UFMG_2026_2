// chave.cpp
// Leitura da chave DIP (explicação no chave.h e no config.h).

#include "chave.h"
#include "config.h"

static const uint8_t PINOS[4] = {PINO_DIP1, PINO_DIP2, PINO_DIP3, PINO_DIP4};
static uint8_t  bitsFiltrados = 0, bitsCru = 0;
static uint32_t tMudou = 0;
static int8_t   forcaEstr = -1, forcaEscuro = -1, forcaRastreio = -1;
static const char* NOMES[N_ESTRATEGIAS] = {"RUSH", "FLANK", "FAN_OUT"};

static uint8_t leCru() {
  uint8_t b = 0;
  for (uint8_t i = 0; i < 4; i++) if (digitalRead(PINOS[i]) == HIGH) b |= (1u << i);
  return b;
}

void chave_init() {
  for (uint8_t i = 0; i < 4; i++) pinMode(PINOS[i], INPUT_PULLDOWN);
  bitsCru = bitsFiltrados = leCru();
  tMudou = millis();
}

// A leitura só vale depois de ficar igual por DIP_DEBOUNCE_MS.
void chave_atualiza() {
  uint8_t b = leCru();
  uint32_t agora = millis();
  if (b != bitsCru) { bitsCru = b; tMudou = agora; }
  else if (b != bitsFiltrados && agora - tMudou >= DIP_DEBOUNCE_MS) bitsFiltrados = b;
}

// Fios da chave (ajustes().dipmap, calibração do painel): a via v+1 está na entrada dos bits 2v e 2v+1 do mapa. Com a
// solda fora de ordem, a tradução devolve as vias na ordem de sempre (bit 0 = via 1 ... bit 3 = via 4).
static uint8_t vias(uint8_t fis) {
  const uint8_t m = ajustes().dipmap;
  uint8_t b = 0;
  for (uint8_t v = 0; v < 4; v++) if ((fis >> ((m >> (2 * v)) & 3)) & 1) b |= (uint8_t)(1u << v);
  return b;
}

// Chave DIP virtual do painel (ajustes().dip, 0 a 15): quando existe, vale no lugar da chave física, que fica ignorada.
static uint8_t bitsEfetivos() { int8_t v = ajustes().dip; return v >= 0 ? (uint8_t)(v & 0x0F) : vias(bitsFiltrados); }

uint8_t chave_bits() { return bitsEfetivos(); }
uint8_t chave_entradas() { return bitsFiltrados; }
bool    chave_virtual() { return ajustes().dip >= 0; }

// Com DIP4_FUNCAO 1, as quatro vias para cima (1111) são uma combinação válida (Rush, perfil escuro e rastreio) e não
// contam como conflito de estratégia.
static bool tudoEmCima() { return DIP4_FUNCAO == 1 && (bitsEfetivos() & 0x0F) == 0x0F; }
bool chave_conflito() { return !tudoEmCima() && __builtin_popcount(bitsEfetivos() & 0x07) > 1; }

// DIP 1 = Rush, DIP 2 = Flank, DIP 3 = Fan out; nenhuma ligada vale Rush. Com mais de uma
// ligada vale a de menor número.
Estrategia chave_estrategia() {
  if (forcaEstr >= 0) return (Estrategia)forcaEstr;
  if (bitsEfetivos() & 0x01) return RUSH;
  if (bitsEfetivos() & 0x02) return FLANK;
  if (bitsEfetivos() & 0x04) return FAN_OUT;
  return RUSH;
}

// DIP 4: rastreio (DIP4_FUNCAO 1) ou perfil escuro (DIP4_FUNCAO 0). Com DIP4_FUNCAO 1, o perfil escuro sai pela chave
// toda para baixo (0000: Rush, escuro, ataque de sempre) ou toda para cima (1111: Rush, escuro e rastreio), ou pelo comando.
bool chave_escuro() {
  if (forcaEscuro >= 0) return forcaEscuro != 0;
  if (DIP4_FUNCAO == 0) return (bitsEfetivos() & 0x08) != 0;
  uint8_t b = bitsEfetivos() & 0x0F;
  return b == 0x00 || b == 0x0F;
}
bool chave_rastreio() { return forcaRastreio >= 0 ? forcaRastreio != 0 : (DIP4_FUNCAO == 1 && (bitsEfetivos() & 0x08) != 0); }

const char* estrategia_nome(Estrategia e) { return e < N_ESTRATEGIAS ? NOMES[e] : "?"; }
void chave_forca_estrategia(int8_t e) { forcaEstr = e < N_ESTRATEGIAS ? e : -1; }
void chave_forca_escuro(int8_t escuro) { forcaEscuro = escuro; }
void chave_forca_rastreio(int8_t rastreio) { forcaRastreio = rastreio; }
