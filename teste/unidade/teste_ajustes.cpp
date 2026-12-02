// teste_ajustes.cpp
// Testes das opções do painel gravadas na NVS (ajustes.cpp), no computador, com a NVS de mentira dos stubs: valor de
// fábrica, validação, gravação que sobrevive a um "boot" (ajustes_carrega), os sensores de oponente em uso (5 com as
// laterais, 5 com o par de trás ou 7), que só mudam depois de reiniciar, a ordem em que o firmware vê cada escolha
// (TOF[i]), o volta-ao-padrão e a posição dos sensores de linha da frente (borda_x e borda_y) nas duas disposições.
// Uso (uma linha só, FW = firmware/sumo_esp32):
//   g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I $FW teste/unidade/teste_ajustes.cpp $FW/ajustes.cpp -o t && ./t
#include <cstdio>
#include <cstring>
#include <string>
#include "ajustes.h"
#include <Preferences.h>

uint32_t relogio_us = 0;

static int falhas = 0;
static void confere(bool ok, const char* oque, double valor) {
  printf("%s  %-76s %9.2f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}
static void boot() { ajustes_carrega(); }   // o setup do robô lê a NVS antes de qualquer módulo
// nomes de TOF[0] a TOF[TOF_MAX - 1], separados por espaço, e uma barra depois dos N_TOF em uso
static std::string ordem() {
  std::string s;
  for (uint8_t i = 0; i < TOF_MAX; i++) { if (i == N_TOF) s += "|"; else if (i) s += " "; s += TOF[i].nome; }
  return s;
}

int main() {
  // a tabela sempre traz os sete sensores; os dois últimos são o par de trás
  confere(TOF_MAX == 7, "a tabela de ToF tem sempre 7 sensores", TOF_MAX);
  confere(!strcmp(TOF_TABELA[5].nome, "TE") && !strcmp(TOF_TABELA[6].nome, "TD"), "e os dois últimos são TE e TD", 0);
  confere(GEOMETRIA_BANCADA == 0, "GEOMETRIA_BANCADA vale 0", GEOMETRIA_BANCADA);

  // valor de fábrica
  boot();
  confere(ajustes().tof == QTD_TOF && (uint8_t)N_TOF == QTD_TOF, "fábrica: quantidade de ToF igual ao QTD_TOF do config.h", N_TOF);
  confere(ajustes().autonomo == (AUTO_START != 0), "fábrica: modo autônomo igual ao AUTO_START do config.h", ajustes().autonomo);
  confere(!ajustes().borda_lateral && !ajustes().alinha_contagem && !ajustes().wifi_luta, "fábrica: linha no CAD, contagem parada e Wi-Fi desligado na luta", 0);
  confere(ajustes().wifi_leve == (WIFI_LEVE != 0), "fábrica: Wi-Fi leve igual ao WIFI_LEVE do config.h", ajustes().wifi_leve);
  confere(!ajustes_gravado(), "fábrica: nada gravado na NVS", 0);

  // validação
  confere(ajustes_define("tof", 6) == AJUSTE_INVALIDO, "tof 6 é inválido", 6);
  confere(ajustes_define("auto", 2) == AJUSTE_INVALIDO, "auto 2 é inválido", 2);
  confere(ajustes_define("linha", -1) == AJUSTE_INVALIDO, "linha -1 é inválido", -1);
  confere(ajustes_define("nada", 1) == AJUSTE_INVALIDO, "nome desconhecido é inválido", 0);
  confere(ajustes_define("fim", 0) == AJUSTE_INVALIDO && ajustes_define("fim", 1) == AJUSTE_INVALIDO, "fim não existe mais (o robô nunca para sozinho): ajuste fim é inválido", 0);
  confere(ajustes_define("leve", 2) == AJUSTE_INVALIDO, "leve 2 é inválido", 2);
  confere(ajustes_define("dip", 16) == AJUSTE_INVALIDO && ajustes_define("dip", -2) == AJUSTE_INVALIDO, "dip fora de -1 a 15 é inválido", 16);
  confere(!ajustes_gravado(), "e nenhuma recusa grava alguma coisa", 0);

  // opções que valem na hora
  confere(ajustes_define("auto", 1) == AJUSTE_OK && ajustes().autonomo, "auto 1: grava e vale", ajustes().autonomo);
  confere(ajustes_define("linha", 1) == AJUSTE_OK && ajustes().borda_lateral, "linha 1: grava e vale", ajustes().borda_lateral);
  confere(ajustes_define("ALINHA", 1) == AJUSTE_OK && ajustes().alinha_contagem, "alinha 1 (maiúsculas): grava e vale", ajustes().alinha_contagem);
  confere(ajustes_define("wifi", 1) == AJUSTE_OK && ajustes().wifi_luta, "wifi 1: grava e vale", ajustes().wifi_luta);
  const bool leveFabrica = WIFI_LEVE != 0;
  confere(ajustes_define("leve", leveFabrica ? 0 : 1) == AJUSTE_OK && ajustes().wifi_leve == !leveFabrica, "leve (contrário da fábrica): grava e vale", ajustes().wifi_leve);
  confere(ajustes_gravado(), "agora existe ajuste gravado", 0);

  // sobrevive ao boot
  ajustes() = Ajustes{QTD_TOF, false, false, false, false, leveFabrica, TOF5_FRENTE_TRAS != 0, -1, DIPMAP_PADRAO};     // RAM zerada pelo reset
  boot();
  confere(ajustes().autonomo && ajustes().borda_lateral && ajustes().alinha_contagem && ajustes().wifi_luta && ajustes().wifi_leve == !leveFabrica,
          "depois do boot as cinco opções voltam da NVS", 0);
  confere(ajustes_define("auto", 0) == AJUSTE_OK && !ajustes().autonomo, "auto 0 desliga", ajustes().autonomo);
  boot();
  confere(!ajustes().autonomo && ajustes().borda_lateral, "e o desligado também fica gravado", ajustes().autonomo);

  // quantidade de ToF: só vale depois de reiniciar
  const uint8_t outra = QTD_TOF == 5 ? 7 : 5;
  const bool trasF = TOF5_FRENTE_TRAS != 0;               // a escolha de fábrica (5, 5t ou 7)
  confere(ajustes_define_tof(QTD_TOF, trasF) == AJUSTE_OK, "tof igual ao em uso: não pede reiniciar", QTD_TOF);
  confere(ajustes_define("tof", outra) == AJUSTE_REINICIA, "tof diferente do em uso: pede reiniciar", outra);
  confere((uint8_t)N_TOF == QTD_TOF, "e a quantidade em uso só muda no boot", N_TOF);
  confere(ajustes_define_tof(QTD_TOF, trasF) == AJUSTE_OK, "voltar ao valor em uso cancela o pedido", QTD_TOF);
  boot();
  confere((uint8_t)N_TOF == QTD_TOF, "depois do boot continua a quantidade original", N_TOF);
  ajustes_define("tof", outra);
  boot();
  confere((uint8_t)N_TOF == outra, "depois do boot a quantidade gravada passa a valer", N_TOF);
  confere(N_TOF <= TOF_MAX, "e cabe na tabela", N_TOF);

  // 5 sensores com o par de trás no lugar das laterais (5t)
  ajustes_define("tof", 5); boot();
  confere((uint8_t)N_TOF == 5 && !ajustes().tof_tras, "tof 5: frente e laterais", N_TOF);
  printf("       ordem com 5: %s\n", ordem().c_str());
  confere(ordem() == "LE FE FC FD LD|TE TD", "com 5 e laterais: LE FE FC FD LD em uso, TE e TD de fora (a ordem de sempre)", 0);
  confere(ajustes_define_tof(5, true) == AJUSTE_REINICIA, "5t com 5 laterais em uso: pede reiniciar", 0);
  confere(ordem() == "LE FE FC FD LD|TE TD", "e a escolha em uso só muda no boot", 0);
  boot();
  confere((uint8_t)N_TOF == 5 && ajustes().tof_tras, "depois do boot: 5 sensores com o par de trás", N_TOF);
  printf("       ordem com 5t: %s\n", ordem().c_str());
  confere(ordem() == "FE FC FD TE TD|LE LD", "com 5t: FE FC FD TE TD em uso, LE e LD de fora (XSHUT em LOW)", 0);
  bool igual = true;                                      // cada sensor leva o próprio XSHUT, endereço e posição
  for (uint8_t i = 0; i < TOF_MAX; i++)
    for (uint8_t k = 0; k < TOF_MAX; k++)
      if (!strcmp(TOF[i].nome, TOF_TABELA[k].nome))
        igual = igual && TOF[i].xshut == TOF_TABELA[k].xshut && TOF[i].endereco == TOF_TABELA[k].endereco &&
                TOF[i].x == TOF_TABELA[k].x && TOF[i].y == TOF_TABELA[k].y && TOF[i].ang == TOF_TABELA[k].ang;
  confere(igual, "cada sensor mantém o XSHUT, o endereço e a posição da tabela", 0);
  bool semLateral = true;
  for (uint8_t i = 0; i < N_TOF; i++) semLateral = semLateral && !tof_lateral(TOF[i]);
  confere(semLateral, "nenhum lateral (60 a 120 graus) entre os em uso", 0);
  confere(ajustes_define_tof(5, true) == AJUSTE_OK, "5t de novo: nada a reiniciar", 0);
  confere(ajustes_define("tof", 5) == AJUSTE_REINICIA, "tof 5 (laterais) com 5t em uso: pede reiniciar", 0);
  confere(ajustes_define_tof(7, true) == AJUSTE_REINICIA, "tof 7 com 5t em uso: pede reiniciar", 0);
  boot();
  confere((uint8_t)N_TOF == 7 && ordem() == "LE FE FC FD LD TE TD", "7: todos, na ordem da tabela", N_TOF);
  ajustes_define_tof(5, true); boot();
  confere(ordem() == "FE FC FD TE TD|LE LD", "volta para 5t depois do 7", 0);

  // sensores de linha da frente
  ajustes().borda_lateral = false;
  confere(borda_x(0) == BORDA[0].x && borda_y(0) == BORDA[0].y, "linha no CAD: borda_x e borda_y são os da tabela (BFE)", borda_y(0));
  ajustes().borda_lateral = true;
  bool achouE = false, achouD = false, trasIgual = true;
  for (uint8_t i = 0; i < N_BORDA; i++) {
    if (BORDA[i].frente && BORDA[i].lado < 0) { achouE = borda_x(i) == BORDA_LATERAL_X_MM && borda_y(i) == BORDA_LATERAL_Y_MM; }
    if (BORDA[i].frente && BORDA[i].lado > 0) { achouD = borda_x(i) == BORDA_LATERAL_X_MM && borda_y(i) == -BORDA_LATERAL_Y_MM; }
    if (!BORDA[i].frente && (borda_x(i) != BORDA[i].x || borda_y(i) != BORDA[i].y)) trasIgual = false;
  }
  confere(achouE, "colados de lado: o da frente esquerda vai para y positivo (esquerda)", BORDA_LATERAL_Y_MM);
  confere(achouD, "colados de lado: o da frente direita vai para y negativo (direita)", -BORDA_LATERAL_Y_MM);
  confere(trasIgual, "colados de lado: os de trás não mudam", 0);

  // chave DIP virtual do painel
  confere(ajustes().dip == -1, "dip começa seguindo a chave física", ajustes().dip);
  confere(ajustes_define("dip", 5) == AJUSTE_OK && ajustes().dip == 5, "dip 5: vale na hora", ajustes().dip);
  boot();
  confere(ajustes().dip == -1, "dip so na RAM: depois do boot, de volta a chave fisica (desde 02/12)", ajustes().dip);
  { Preferences p; p.begin("ajustes", false); p.putUShort("dip", 7); p.end(); }   // escolha gravada por um firmware anterior
  boot();
  { Preferences p; p.begin("ajustes", true); bool ficou = p.isKey("dip"); p.end();
    confere(ajustes().dip == -1 && !ficou, "escolha gravada por firmware anterior: ignorada e apagada no boot", ficou); }
  ajustes_define("dip", 5);
  confere(ajustes_define("dip", 15) == AJUSTE_OK && ajustes().dip == 15, "dip 15: vale", ajustes().dip);
  confere(ajustes_define("dip", -1) == AJUSTE_OK && ajustes().dip == -1, "dip -1: volta à chave física", ajustes().dip);
  boot();
  confere(ajustes().dip == -1, "e continua física depois do boot", ajustes().dip);
  ajustes_define("dip", 3);

  // fios da chave (calibração do painel)
  char txt[5];
  ajustes_dipmap_texto(ajustes().dipmap, txt);
  confere(ajustes().dipmap == DIPMAP_PADRAO && txt[0] == '1' && txt[3] == '4', "fios da chave começam em ordem (1234)", ajustes().dipmap);
  confere(ajustes_define_dipmap(0x00) == AJUSTE_INVALIDO && ajustes_define_dipmap(0xE0) == AJUSTE_INVALIDO, "mapa com duas vias na mesma entrada é inválido", 0);
  const uint8_t m3142 = (uint8_t)(2 | (0 << 2) | (3 << 4) | (1 << 6));   // via 1 no GPIO 32, 2 no 12, 3 no 15, 4 no 14
  confere(ajustes_define_dipmap(m3142) == AJUSTE_OK && ajustes().dipmap == m3142 && ajustes().dip == -1, "dipmap 3142 grava e volta a valer a chave física", ajustes().dip);
  ajustes_dipmap_texto(ajustes().dipmap, txt);
  confere(txt[0] == '3' && txt[1] == '1' && txt[2] == '4' && txt[3] == '2' && !txt[4], "e o texto é 3142", 0);
  ajustes().dipmap = DIPMAP_PADRAO; boot();
  confere(ajustes().dipmap == m3142 && ajustes().dip == -1, "os fios sobrevivem ao boot, sem a escolha do painel", ajustes().dipmap);
  ajustes_define("dip", 3);

  // padrão de fábrica
  ajustes_define("auto", 1); ajustes_define("wifi", 1);
  const int8_t r = ajustes_padrao();
  confere(!ajustes_gravado() && ajustes().autonomo == (AUTO_START != 0) && !ajustes().borda_lateral && !ajustes().wifi_luta && ajustes().wifi_leve == leveFabrica && ajustes().dip == -1 && ajustes().dipmap == m3142, "ajuste padrao: apaga tudo menos os fios da chave e volta ao valor de fábrica", 0);
  const bool fabricaTras = QTD_TOF == 5 && TOF5_FRENTE_TRAS;
  confere(r == (fabricaTras ? AJUSTE_OK : AJUSTE_REINICIA) && ordem() == "FE FC FD TE TD|LE LD",
          "ajuste padrao com 5t em uso: pede reiniciar (se a fábrica for outra) e mantém a em uso", N_TOF);
  boot();
  confere((uint8_t)N_TOF == QTD_TOF && ajustes().tof_tras == (TOF5_FRENTE_TRAS != 0), "e depois do boot volta aos sensores de fábrica", N_TOF);
  confere(ajustes().dipmap == m3142, "e os fios da chave continuam depois do boot", ajustes().dipmap);
  confere(!strcmp(ajustes_tof_nome(ajustes()), QTD_TOF == 7 ? "7" : (TOF5_FRENTE_TRAS ? "5t" : "5")), "e o nome da escolha confere", 0);

  printf(falhas ? "\nERRO: %d falha(s)\n" : "\nOK: 0 falha(s)\n", falhas);
  return falhas ? 1 : 0;
}
