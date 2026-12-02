// ajustes.cpp
// Leitura e gravação dos ajustes do painel na NVS (explicação no ajustes.h).
#include "ajustes.h"
#include <Preferences.h>
#include <strings.h>   // strcasecmp

static const char* NS = "ajustes";

static Ajustes fabrica() {
  return Ajustes{QTD_TOF, AUTO_START != 0, false, false, false, WIFI_LEVE != 0, TOF5_FRENTE_TRAS != 0, -1, DIPMAP_PADRAO};
}

void ajustes_carrega() {
  Ajustes& a = ajustes();
  a = fabrica();
  Preferences pr;
  if (!pr.begin(NS, true)) return;
  uint16_t t = pr.getUShort("tof", a.tof);
  if (t == 5 || t == 7) a.tof = (uint8_t)t;
  if (pr.isKey("toft")) a.tof_tras = pr.getUShort("toft", 0) != 0;
  if (pr.isKey("auto")) a.autonomo = pr.getUShort("auto", 0) != 0;
  if (pr.isKey("blat")) a.borda_lateral = pr.getUShort("blat", 0) != 0;
  if (pr.isKey("alin")) a.alinha_contagem = pr.getUShort("alin", 0) != 0;
  if (pr.isKey("wifi")) a.wifi_luta = pr.getUShort("wifi", 0) != 0;
  if (pr.isKey("leve")) a.wifi_leve = pr.getUShort("leve", 0) != 0;
  if (pr.isKey("dipmap")) { uint16_t m = pr.getUShort("dipmap", DIPMAP_PADRAO); if (m <= 255 && ajustes_dipmap_valido((uint8_t)m)) a.dipmap = (uint8_t)m; }
  // a escolha do painel (dip) não fica mais gravada desde 02/12: o robô sempre liga seguindo a chave física, e a
  // escolha gravada por um firmware anterior é apagada
  const bool dipVelho = pr.isKey("dip");
  pr.end();
  if (dipVelho && pr.begin(NS, false)) { pr.remove("dip"); pr.end(); }
}

// Os sensores em uso (quantidade e, com 5, laterais ou par de trás) só mudam no boot: o resto do firmware configurou
// os sensores com a escolha antiga. Gravar uma escolha diferente da em uso pede reiniciar; voltar à em uso cancela.
int8_t ajustes_define_tof(uint8_t n, bool tras) {
  if (n != 5 && n != 7) return AJUSTE_INVALIDO;
  if (n == 7) tras = false;                       // com 7 não existe escolha: são todos
  Preferences pr;
  if (pr.begin(NS, false)) { pr.putUShort("tof", n); pr.putUShort("toft", tras ? 1 : 0); pr.end(); }
  const Ajustes& a = ajustes();
  const bool emUsoTras = a.tof == 5 && a.tof_tras;
  return (a.tof != n || emUsoTras != tras) ? AJUSTE_REINICIA : AJUSTE_OK;
}

int8_t ajustes_define(const char* nome, int valor) {
  Ajustes& a = ajustes();
  if (!strcasecmp(nome, "tof")) return ajustes_define_tof(valor < 0 || valor > 255 ? 0 : (uint8_t)valor, false);
  // escolha do painel: 0 a 15 vale no lugar da chave física, -1 volta a seguir a física. Só na RAM (até 01/12 ficava
  // gravada, e uma escolha esquecida no painel passava por cima da chave em todas as lutas seguintes): vale até a chave
  // física mexer (chave.cpp) ou o robô desligar
  if (!strcasecmp(nome, "dip")) {
    if (valor < -1 || valor > 15) return AJUSTE_INVALIDO;
    a.dip = (int8_t)valor;
    return AJUSTE_OK;
  }
  const char* chave = nullptr;
  if (valor != 0 && valor != 1) return AJUSTE_INVALIDO;
  if      (!strcasecmp(nome, "auto"))   { chave = "auto"; a.autonomo = valor; }
  else if (!strcasecmp(nome, "linha"))  { chave = "blat"; a.borda_lateral = valor; }
  else if (!strcasecmp(nome, "alinha")) { chave = "alin"; a.alinha_contagem = valor; }
  else if (!strcasecmp(nome, "wifi"))   { chave = "wifi"; a.wifi_luta = valor; }
  else if (!strcasecmp(nome, "leve"))   { chave = "leve"; a.wifi_leve = valor; }
  else return AJUSTE_INVALIDO;
  Preferences pr;
  if (pr.begin(NS, false)) { pr.putUShort(chave, (uint16_t)valor); pr.end(); }
  return AJUSTE_OK;
}

// Fios da chave DIP: cada via (1 a 4) numa entrada diferente (GPIO 12, 14, 32 e 15), 2 bits por via.
bool ajustes_dipmap_valido(uint8_t m) {
  uint8_t usadas = 0;
  for (uint8_t v = 0; v < 4; v++) usadas |= (uint8_t)(1u << ((m >> (2 * v)) & 3));
  return usadas == 0x0F;
}

// "1234": o dígito da via v é a entrada dela (1 GPIO 12, 2 GPIO 14, 3 GPIO 32, 4 GPIO 15).
void ajustes_dipmap_texto(uint8_t m, char* txt) {
  for (uint8_t v = 0; v < 4; v++) txt[v] = (char)('1' + ((m >> (2 * v)) & 3));
  txt[4] = 0;
}

// Calibração da chave física (painel): grava os fios e volta a valer a chave física (apaga a escolha do painel).
int8_t ajustes_define_dipmap(uint8_t m) {
  if (!ajustes_dipmap_valido(m)) return AJUSTE_INVALIDO;
  Ajustes& a = ajustes();
  a.dipmap = m; a.dip = -1;
  Preferences p;
  if (p.begin(NS, false)) {
    if (m == DIPMAP_PADRAO) p.remove("dipmap"); else p.putUShort("dipmap", m);
    p.end();
  }
  return AJUSTE_OK;
}

// O padrão de fábrica apaga as opções, mas não os fios da chave (a calibração descreve a solda, não uma escolha).
int8_t ajustes_padrao() {
  const uint8_t fios = ajustes().dipmap;
  Preferences pr;
  if (pr.begin(NS, false)) { pr.clear(); if (fios != DIPMAP_PADRAO) pr.putUShort("dipmap", fios); pr.end(); }
  const Ajustes emUso = ajustes();            // os sensores em uso só mudam no próximo boot
  const Ajustes f = fabrica();
  ajustes() = f;
  ajustes().dipmap = fios;
  ajustes().tof = emUso.tof;
  ajustes().tof_tras = emUso.tof_tras;
  const bool trasEmUso = emUso.tof == 5 && emUso.tof_tras, trasFabrica = f.tof == 5 && f.tof_tras;
  return (emUso.tof != f.tof || trasEmUso != trasFabrica) ? AJUSTE_REINICIA : AJUSTE_OK;
}

bool ajustes_gravado() {
  Preferences pr;
  if (!pr.begin(NS, true)) return false;
  bool g = pr.isKey("tof") || pr.isKey("toft") || pr.isKey("auto") || pr.isKey("blat") || pr.isKey("alin") || pr.isKey("wifi") ||
           pr.isKey("leve");
  pr.end();
  return g;
}

const char* ajustes_tof_nome(const Ajustes& a) {
  if (a.tof == 7) return "7";
  return a.tof_tras ? "5t" : "5";
}
