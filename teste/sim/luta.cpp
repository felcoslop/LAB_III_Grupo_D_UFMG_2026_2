// luta.cpp
// Simulador de luta com o firmware de verdade (software in the loop). O executável compila os
// módulos do firmware (percepção, ToF, rastreador, borda, estados, cinemática e motores) junto
// com o mundo simulado (mundo.cpp) e o Arduino de mentira (hal.cpp), posiciona os dois robôs
// como manda o regulamento da CoRA (cada um na sua metade, atrás da linha Shikiri, virado para
// qualquer lado), aperta o start e roda o loop do firmware a cada 1 ms até alguém sair do dojô
// ou acabar o round de 90 s. No fim imprime uma linha CSV com o resultado.
//
// Uso: luta [opções]
//   -s N        semente (posição inicial, ruído dos sensores)
//   -o TIPO     oponente: parado, pesado, rapido, lento, errante, toureiro, espelho (toureiro: gira em volta do robô a uns
//               38 cm, para de frente, desvia de quem chega rápido e às vezes ataca, como o teste de bancada do rastreio)
//   -c COR      claro, escuro ou furtivo (refletância do oponente para o ToF)
//   -d BITS     chave DIP (bit 0 = DIP 1 ... bit 3 = DIP 4), como número decimal; o bit 4 (16) não é pino: liga o perfil
//               de oponente escuro pelo comando "perfil escuro" (a DIP 4 é o rastreio com DIP4_FUNCAO 1)
//   -f          coloca pessoas paradas fora do dojô, visíveis para os ToF
//   -t S        duração do round em segundos (padrão 90)
//   -b V        tensão da bateria dos motores (padrão: sorteada entre 11,4 e 12,6 V)
//   -r ARQ      grava o rastro da luta em JSON (para o visualizador da página)
//   -v          mostra o Log do firmware
//   -a          diagnóstico a cada 100 ms: arena e oponente estimados contra os de verdade
//   -x          dojô vazio: o oponente some (como depois de cair) e o round vai até o fim; no fim, uma linha
//               "vazio:" com o início da vigia, o quanto o robô andou e girou nela e se ele caiu
//   -w MM[:F]   fio na frente do LE a MM mm da face (±8 mm), em F das medidas (padrão 1): o sensor "alucina"
//   -e NOME     com -w, o sensor do fio (padrão LE); "-w 126 -e FE -y 3" imita o FE que lê 126 mm firme sem nada na
//               frente (chão visto com o sensor inclinado), como no robô em 29/10
//   -y MM       com -w, variação da leitura do fio (padrão ±8 mm)
//   -p          espera 3,4 s parado antes do start (para comparar com -W na mesma linha do tempo)
//   -W          com -p, aprende o fundo dos ToF (comando fundo) nesse tempo parado, antes do start
//   -k S        depois que o oponente cai, a luta continua por S segundos (o robô chega na borda empurrando e
//               precisa fugir dela); no fim, uma linha "pos:" com as fugas da borda, as vezes em que o giro
//               voltou para o branco, o rumo ao fim de cada giro (erro em relação ao centro do dojô e a
//               distância livre à frente, em % da maior possível), o tempo atacando o oponente caído e se o
//               robô caiu. O oponente caído fica parado além da borda e continua visível para os ToF (-K esconde)
//   -V          com -W, o oponente fica longe enquanto o robô aprende (aprendizado com nada na frente) e volta
//               para o lugar dele antes do start
//   -A          calibração inteira no dojô antes da luta, como no painel: tofcal vazio (com o robô no centro, -W -V -C)
//               e, para cada sensor em uso, o oponente posto a ALVO_PERTO_MM da lente (tofcal perto) e com a face de
//               fora onde começa a faixa branca (tofcal longe); depois os dois voltam para a largada. Uma linha
//               "tofcal:" por sensor diz o que ele leu, o sinal exigido e até onde ele vê o oponente
//   -1 NOME     com -A, depois da calibração inteira: confere o progresso gravado (todos os passos feitos), começa uma
//               rodada só do NOME (tofcal recomeca NOME) e refaz o passo 1 só dele (tofcal vazio NOME) com o chão firme a
//               126 mm aparecendo no NOME e num outro sensor; só o NOME pode gravar. Uma linha "tofcal so:" diz o resultado
//   -C          com -W, o aprendizado é o tofcal vazio: o robô fica com o centro do corpo no centro do dojô enquanto
//               aprende e volta para a largada dele antes do start
//   -g F        chão no cone dos ToF: em F das medidas sem alvo, leitura falsa fraca do chão (hal.h)
//   -F          filtro de leitura falsa dos ToF desligado (comando tofiltro 0)
//   -R          modelo medido no robô (29/10): sinal do ToF em MCPS físicos (hal.h), adversário escuro com 0,07 de
//               refletância (0,03 MCPS.m², o do tofcal no robô), furtivo 0,035 e chão (-g) com o sinal do tofcal vazio
//   -B          com -g: o chão na faixa branca devolve sinal forte, e além da borda nada (hal.h)
//   -P A:B      com -f: pessoas de A a B metros da borda (padrão 0,60:1,20, a regra da equipe desde 30/10, com os
//               alcances de 400 e 450 mm dos ToF; até 29/10, 0,12:0,80, que hoje pede os alcances de 140 e 200 mm)
//   -N F        com -R -g: fator no sinal do chão (0,3 imita uma aba abaixo da lente)
//   -j MM:VAR:S:NOMES  com -R: chão firme nos sensores da lista (ex.: FE,FC,FD), lido a MM ± VAR mm com S MCPS; o chip
//               devolve o retorno mais forte, então o alvo com menos sinal fica escondido atrás do chão (o FE do robô
//               em 30/10). Com -W -V -C o tofcal vazio aprende essa faixa como fundo
//   -O GAP:ANG  depois da largada sorteada, o oponente vai para GAP mm à frente da ponta da rampa, a ANG graus do rumo
//               do robô, virado para ele (busca com o oponente perto)
//   -D P        em P das medidas, o ToF não devolve o alvo de verdade (face inclinada ou escura do adversário)
//   -Z          teste parado de detecção, sem start: depois da calibração (se houver), o robô e o oponente vão para
//               lugares sorteados (o robô em metade das vezes perto da borda; o oponente ausente em 20% das vezes) e,
//               depois de 1,5 s, uma linha "Z,presente,dist,ang,visto,errAng,errDist,tDet,fantasma,existe"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <map>
#include "Arduino.h"
#include "Preferences.h"
#include "config.h"
#include "percepcao.h"
#include "estados.h"
#include "chave.h"
#include "oponente.h"
#include "cinematica.h"
#include "motores.h"
#include "hal.h"
#include "mundo.h"

using namespace sim;

// ==================== IA do oponente (com a posição real, atrasada) ====================
struct IA {
  std::string tipo;
  double vMax = 0.5;            // m/s em linha reta
  double tDecide = 0, tFase = 0;
  int    fase = 0;              // 0 normal, 1 recuo da borda, 2 giro da borda
  double giroAlvo = 0;
  double rumoErrante = 0, tRumo = 0;
  double vCmd = 0, wCmd = 0;
  std::vector<double> hx, hy;   // histórico da posição do robô do Grupo D (atraso de percepção)
  int    modoT = 0;             // toureiro: 0 gira em volta, 1 parado de frente, 2 ataque
  double tModo = 0;
  int    sentidoT = 1;
};

static double normaliza(double a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }

// velocidade livre da roda do oponente, para converter (v, w) em tensão
static double vLivre(const Param& p) { return p.rpmLivre * 2 * M_PI / 60 * p.raio; }

static void iaPasso(Mundo& M, IA& ia, double dt, bool liberado) {
  Robo& o = M.op;
  if (o.p.freado || !liberado || o.fora) { o.rodaE.v = o.rodaD.v = 0; return; }
  ia.hx.push_back(M.nosso.x); ia.hy.push_back(M.nosso.y);
  const size_t atraso = 8;      // 8 passos de 5 ms = 40 ms de atraso de percepção
  if (ia.hx.size() > atraso + 1) { ia.hx.erase(ia.hx.begin()); ia.hy.erase(ia.hy.begin()); }
  double ax = ia.hx.front(), ay = ia.hy.front();
  double dx = ax - o.x, dy = ay - o.y, dist = std::hypot(dx, dy);
  double rumo = normaliza(std::atan2(dy, dx) - o.th);
  const double vm = vLivre(o.p) * 0.95;
  // borda: os cantos da frente ou de trás do oponente na faixa branca
  double fx, fy, tx, ty;
  o.paraMundo(o.p.frente * 0.8, 0, fx, fy);
  o.paraMundo(-o.p.tras * 0.8, 0, tx, ty);
  bool bordaFrente = std::hypot(fx, fy) > R_DOJO - FAIXA, bordaTras = std::hypot(tx, ty) > R_DOJO - FAIXA;
  if (ia.fase == 0 && (bordaFrente || bordaTras) && M.t - ia.tFase > 0.3) {
    ia.fase = 1; ia.tFase = M.t; ia.vCmd = bordaFrente ? -vm : vm; ia.wCmd = 0;
  }
  if (ia.fase == 1) {
    if (M.t - ia.tFase > 0.25) { ia.fase = 2; ia.tFase = M.t; ia.giroAlvo = M.uniforme(0, 1) < 0.5 ? 1 : -1; }
  } else if (ia.fase == 2) {
    ia.vCmd = 0; ia.wCmd = ia.giroAlvo * 6;
    if (M.t - ia.tFase > 0.35) { ia.fase = 0; ia.tFase = M.t; }
  } else if (ia.tipo == "toureiro") {
    // ciclo: gira em volta do robô a ~38 cm (1 a 2,5 s), para de frente para ele (0,5 a 1,2 s) e às vezes ataca (até 1,5 s);
    // fora do ataque, desvia de lado com tudo quando o robô do Grupo D chega a menos de 55 cm a mais de 0,25 m/s
    if (M.t >= ia.tModo) {
      if (ia.modoT == 0) { ia.modoT = 1; ia.tModo = M.t + M.uniforme(0.5, 1.2); }
      else if (ia.modoT == 1 && M.uniforme(0, 1) < 0.35) { ia.modoT = 2; ia.tModo = M.t + 1.5; }
      else { ia.modoT = 0; ia.tModo = M.t + M.uniforme(1.0, 2.5); ia.sentidoT = M.uniforme(0, 1) < 0.5 ? 1 : -1; }
    }
    double bx = ia.hx.back(), by = ia.hy.back();
    double distAnt = std::hypot(ax - o.x, ay - o.y), distAgora = std::hypot(bx - o.x, by - o.y);
    double chega = (distAnt - distAgora) / (0.005 * std::max<size_t>(1, ia.hx.size() - 1));   // m/s com que o robô se aproxima
    bool desvia = ia.modoT != 2 && dist < 0.55 && chega > 0.25;
    if (ia.modoT == 0 || desvia) {
      double raio = desvia ? 0 : (dist - 0.38) * 2.5;        // corrige a distância da órbita
      double alvo = normaliza(rumo + ia.sentidoT * (M_PI / 2 - std::max(-0.6, std::min(0.6, raio))));
      ia.wCmd = std::max(-8.0, std::min(8.0, 8 * alvo));
      ia.vCmd = std::fabs(alvo) < 0.8 ? (desvia ? vm : 0.6 * vm) : 0.2 * vm;
    } else if (ia.modoT == 1) {
      ia.vCmd = 0; ia.wCmd = std::max(-6.0, std::min(6.0, 8 * rumo));
    } else {
      ia.wCmd = std::max(-8.0, std::min(8.0, 10 * rumo));
      ia.vCmd = std::fabs(rumo) < 0.35 ? vm : (std::fabs(rumo) < 1.0 ? 0.35 * vm : 0);
    }
  } else {
    bool ve = dist < 0.65 && (ia.tipo != "errante" || (dist < 0.35 && std::fabs(rumo) < 0.6));
    if (ve) {
      ia.wCmd = std::max(-8.0, std::min(8.0, 10 * rumo));
      ia.vCmd = std::fabs(rumo) < 0.35 ? vm : (std::fabs(rumo) < 1.0 ? 0.35 * vm : 0);
    } else if (ia.tipo == "errante") {
      if (M.t > ia.tRumo) { ia.rumoErrante = M.uniforme(-M_PI, M_PI); ia.tRumo = M.t + M.uniforme(0.6, 1.5); }
      double alvo = normaliza(ia.rumoErrante - o.th);
      ia.wCmd = std::max(-5.0, std::min(5.0, 6 * alvo));
      ia.vCmd = 0.5 * vm;
    } else {
      ia.vCmd = 0; ia.wCmd = 3.5;     // procura girando
    }
  }
  // diferencial: tensão proporcional à velocidade pedida de cada roda
  double vE = ia.vCmd - ia.wCmd * o.p.bitola / 2, vD = ia.vCmd + ia.wCmd * o.p.bitola / 2;
  double vMaxRoda = vLivre(o.p);
  double esc = std::max(1.0, std::max(std::fabs(vE), std::fabs(vD)) / vMaxRoda);
  o.rodaE.v = vE / esc / vMaxRoda * o.p.vBat;
  o.rodaD.v = vD / esc / vMaxRoda * o.p.vBat;
  (void)dt;
}

// ==================== posição inicial (regulamento da CoRA) ====================
// Cada robô fica inteiro na sua metade, atrás da linha imaginária da Shikiri (a 5 cm do centro),
// com folga para nenhum sensor de borda começar no branco. O rumo é um de cinco: virado para o
// oponente, para os dois lados, de costas ou sorteado.
static void posiciona(Mundo& M, Robo& r, int lado, int jeito) {
  for (int tent = 0; tent < 1000; tent++) {
    double th;
    switch (jeito) {
      case 0: th = lado > 0 ? M_PI : 0; break;              // de frente para o oponente
      case 1: th = M_PI / 2; break;
      case 2: th = -M_PI / 2; break;
      case 3: th = lado > 0 ? 0 : M_PI; break;              // de costas
      default: th = M.uniforme(-M_PI, M_PI);
    }
    r.th = th;
    r.x = lado * M.uniforme(0.06, 0.30);
    r.y = M.uniforme(-0.25, 0.25);
    double cx[4], cy[4];
    r.cantos(cx, cy);
    bool ok = true;
    for (int k = 0; k < 4; k++) {
      if (lado * cx[k] < 0.05) ok = false;                          // passou da linha Shikiri
      if (std::hypot(cx[k], cy[k]) > R_DOJO - FAIXA - 0.012) ok = false;   // canto no branco
    }
    if (ok) return;
  }
  r.x = lado * 0.15; r.y = 0; r.th = lado > 0 ? M_PI : 0;
}

// ==================== rastro para o visualizador ====================
static FILE* rastro = nullptr;
static bool primeiroRastro = true;
static void gravaRastro(const Mundo& M) {
  if (!rastro) return;
  float ox = (float)(M.nosso.x * 1000), oy = (float)(M.nosso.y * 1000);
  // estimativa do oponente no referencial do dojô (o firmware guarda no referencial do robô)
  double c = std::cos(M.nosso.th), s = std::sin(M.nosso.th);
  double ex = M.nosso.x * 1000 + c * P.op.x - s * P.op.y, ey = M.nosso.y * 1000 + s * P.op.x + c * P.op.y;
  fprintf(rastro, "%s[%.3f,%.0f,%.0f,%.3f,%.0f,%.0f,%.3f,%d,%d,%.0f,%.0f,%d,%d", primeiroRastro ? "" : ",\n",
          M.t, ox, oy, M.nosso.th, M.op.x * 1000, M.op.y * 1000, M.op.th, (int)estado_atual(),
          P.op.visto ? 1 : 0, ex, ey, motores_esq(), motores_dir());
#if __has_include("arena.h")
  // centro do dojô estimado (arena.cpp) no referencial do dojô, incerteza e confiança
  if (P.arena.valida) {
    double ax = M.nosso.x * 1000 + c * P.arena.cx - s * P.arena.cy, ay = M.nosso.y * 1000 + s * P.arena.cx + c * P.arena.cy;
    fprintf(rastro, ",%.0f,%.0f,%.0f,%d", ax, ay, P.arena.sigma, P.arena.confiavel ? 1 : 0);
  } else fprintf(rastro, ",0,0,-1,0");
#endif
  fprintf(rastro, "]");
  primeiroRastro = false;
}

int main(int argc, char** argv) {
  uint32_t semente = 1;
  std::string tipo = "espelho", cor = "escuro", arqRastro;
  int dip = 0;
  bool pessoas = false, diag = false, vazio = false, preFase = false, aprendeFundo = false, aprendeVazio = false, semFiltro = false;
  bool calCentro = false, calAlvo = false;
  bool i2cRapido = false;               // -I: comando i2c 400 logo depois do boot (teste e modo rápido do I2C dos ToF)
  std::string calSoNome;                // -1
  int calSoFase = 0, calSoI = -1, calSoOutro = -1;
  std::map<std::string, double> nvsAntes;
  double tRound = 90, vBat = -1, posVitoria = 0;
  bool caidoInvisivel = false;
  double pesMin = -1, pesMax = -1;      // -P: distância das pessoas à borda (m)
  bool estatico = false;                // -Z
  double opGap = -1, opAng = 0;         // -O: oponente perto, a opGap mm da ponta da rampa e a opAng graus
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto prox = [&]() { return i + 1 < argc ? argv[++i] : (char*)""; };
    if (a == "-s") semente = (uint32_t)atol(prox());
    else if (a == "-o") tipo = prox();
    else if (a == "-c") cor = prox();
    else if (a == "-d") dip = atoi(prox());
    else if (a == "-f") pessoas = true;
    else if (a == "-t") tRound = atof(prox());
    else if (a == "-b") vBat = atof(prox());
    else if (a == "-r") arqRastro = prox();
    else if (a == "-v") H.verboso = true;
    else if (a == "-a") diag = true;
    else if (a == "-x") vazio = true;
    else if (a == "-w") { std::string v = prox(); H.fioMm = atoi(v.c_str()); size_t k = v.find(':'); if (k != std::string::npos) H.fioFrac = atof(v.c_str() + k + 1); }
    else if (a == "-e") { static std::string nomeFio; nomeFio = prox(); H.fioSensor = nomeFio.c_str(); }
    else if (a == "-y") H.fioVar = atoi(prox());
    else if (a == "-p") preFase = true;
    else if (a == "-W") { preFase = true; aprendeFundo = true; }
    else if (a == "-k") posVitoria = atof(prox());
    else if (a == "-K") caidoInvisivel = true;
    else if (a == "-V") aprendeVazio = true;
    else if (a == "-C") calCentro = true;
    else if (a == "-A") { calAlvo = true; calCentro = true; preFase = true; aprendeFundo = true; aprendeVazio = true; }
    else if (a == "-1") calSoNome = prox();
    else if (a == "-g") H.chaoFrac = atof(prox());
    else if (a == "-F") semFiltro = true;
    else if (a == "-R") H.realista = true;
    else if (a == "-B") H.faixaBranca = true;
    else if (a == "-Z") estatico = true;
    else if (a == "-N") H.chaoEscala = atof(prox());
    else if (a == "-P") { std::string v = prox(); pesMin = atof(v.c_str()); size_t k = v.find(':'); pesMax = k != std::string::npos ? atof(v.c_str() + k + 1) : pesMin; }
    else if (a == "-j") {
      if (sscanf(prox(), "%d:%d:%lf:%63s", &H.chaoFirmeMm, &H.chaoFirmeVar, &H.chaoFirmeMcps, H.chaoFirmeNomes) != 4) {
        fprintf(stderr, "-j MM:VAR:S:NOMES, por exemplo -j 95:11:0.45:FE,FC,FD\n"); return 2;
      }
    }
    else if (a == "-O") { std::string v = prox(); opGap = atof(v.c_str()); size_t k = v.find(':'); opAng = k != std::string::npos ? atof(v.c_str() + k + 1) : 0; }
    else if (a == "-D") H.perdaFrac = atof(prox());
    else if (a == "-I") i2cRapido = true;
  }
  Mundo M(semente * 2654435761u + 17);
  H.mundo = &M;
  M.opForaVisivel = posVitoria > 0 && !caidoInvisivel;
  H.dip = (uint8_t)dip;
  M.op.p = paramOponente(tipo);
  // claro: 0,6; escuro: preto comum (0,05); furtivo: preto fosco (0,025) com laterais inclinadas
  // que desviam o infravermelho, como o chassi da proposta do Grupo D e o URC10
  M.op.p.refl = cor == "claro" ? 0.6 : (cor == "furtivo" ? 0.025 : 0.05);
  if (H.realista && cor != "claro") M.op.p.refl = cor == "furtivo" ? 0.035 : 0.07;   // -R: o adversário do tofcal no robô
  if (pesMin < 0) { pesMin = 0.60; pesMax = 1.20; }   // plateia a 60 cm ou mais da borda (regra da equipe, 30/10)
  M.op.p.furtivo = cor == "furtivo";
  if (vBat < 0) vBat = M.uniforme(11.4, 12.6);
  M.nosso.p.vBat = vBat;
  int jeitoNosso = (int)M.uniforme(0, 5), jeitoOp = (int)M.uniforme(0, 5);
  posiciona(M, M.nosso, +1, jeitoNosso);
  posiciona(M, M.op, -1, jeitoOp);
  if (vazio) { M.op.x = 50; M.op.y = 50; }      // longe de tudo: nenhum sensor alcança
  else if (opGap >= 0) {
    // -O: oponente a opGap mm da ponta da rampa, a opAng graus do rumo do robô, virado para ele
    const double a = M.nosso.th + opAng * M_PI / 180, d = M.nosso.p.frente + opGap / 1000.0 + M.op.p.frente;
    M.op.x = M.nosso.x + d * std::cos(a); M.op.y = M.nosso.y + d * std::sin(a); M.op.th = a + M_PI;
  }
  if (pessoas) {
    // pessoas e juiz em volta do dojô: pernas de 12 a 80 cm da borda (ou -P), refletância de roupa comum
    int n = 4 + (int)M.uniforme(0, 3);
    for (int k = 0; k < n; k++) {
      double a = M.uniforme(-M_PI, M_PI), r = R_DOJO + M.uniforme(pesMin, pesMax);
      M.fora.push_back({r * std::cos(a), r * std::sin(a), 0.06, M.uniforme(0.2, 0.6)});
    }
  }
  if (!arqRastro.empty()) { rastro = fopen(arqRastro.c_str(), "w"); if (rastro) fprintf(rastro, "{\"quadros\":[\n"); }

  IA ia; ia.tipo = tipo;
  // boot do firmware (o robô está parado no dojô, ainda sem start)
  motores_init();
  cinematica_init();
  percepcao_init();
  estados_init();
  if (dip & 16) chave_forca_escuro(1);   // -d com o bit 4: perfil escuro pelo comando (a DIP 4 é o rastreio)

  const double dtFis = 0.00025;
  const uint64_t passoLoop = 1000;      // loop do firmware a cada 1 ms
  uint64_t tStart = H.us + 200000 + (preFase ? (uint64_t)(FUNDO_APRENDE_MS + 400) * 1000 : 0);   // start 0,2 s depois do boot
  if (calAlvo || estatico) tStart = UINT64_MAX / 2;     // -A: o start sai quando a calibração termina; -Z: não sai
  if (semFiltro) tof_filtro_liga(false);
  if (i2cRapido) tof_i2c_pede(true);
  if (aprendeFundo) { tof_fundo_zera(); tof_fundo_aprende(calCentro); }
  // tofcal vazio (-C): o robô vai para o centro do dojô (centro do corpo, mesmo rumo) e volta para a largada no fim
  const double xLarg = M.nosso.x, yLarg = M.nosso.y, thLarg = M.nosso.th;
  const double xOp = M.op.x, yOp = M.op.y, thOp = M.op.th;
  int calSensor = -1; bool calLonge = false;          // -A: sensor e medida em curso (-1: ainda no tofcal vazio)
  const double cCorpo = (CORPO_FRENTE_MM - CORPO_TRAS_MM) / 2000.0;
  const double xCen = -cCorpo * std::cos(thLarg), yCen = -cCorpo * std::sin(thLarg);   // centro do corpo no centro do dojô
  // -A: põe o oponente de frente para o sensor i, com a face a d mm da lente, centralizado no eixo dele. O robô volta
  // para o centro antes (no FE e no FD o oponente a 5 cm encosta na quina da rampa e empurra um pouco)
  auto poeOponente = [&](int i, double d) {
    M.nosso.x = xCen; M.nosso.y = yCen; M.nosso.th = thLarg; M.nosso.vx = M.nosso.vy = M.nosso.w = 0;
    double lx, ly;
    M.nosso.paraMundo(TOF[i].x / 1000.0, TOF[i].y / 1000.0, lx, ly);
    const double a = M.nosso.th + TOF[i].ang * M_PI / 180, ux = std::cos(a), uy = std::sin(a);
    M.op.x = lx + (d / 1000.0 + M.op.p.frente) * ux; M.op.y = ly + (d / 1000.0 + M.op.p.frente) * uy; M.op.th = a + M_PI;
    M.op.vx = M.op.vy = M.op.w = 0;
  };
  if (aprendeFundo && calCentro) { M.nosso.x = xCen; M.nosso.y = yCen; }
  M.opOculto = aprendeFundo && aprendeVazio;      // aprendizado com nada na frente; o oponente volta antes do start
  bool apertou = false;
  double tLiberado = -1;                // instante em que os robôs podem andar (5 s depois do start)
  uint64_t proxRastro = 0, proxIa = 0, proxDiag = 0;
  int resultado = 0;                    // 1 vitória, -1 derrota empurrado, -2 queda própria, 0 empate
  double tFim = 0;
  int bordas = 0;
  Estado estAnt = estado_atual();
  double tFantasma = 0;                 // tempo mirando ou atacando algo fora do dojô
  // dojô vazio (-x): início da vigia, caminho e giro dentro dela, maior distância do ponto onde ela começou
  double tVigia = -1, xVig = 0, yVig = 0, thVig = 0, xAntVig = 0, yAntVig = 0, andouVig = 0, desvioVig = 0;
  double giroMinVig = 0, giroMaxVig = 0; int saidasVig = 0; bool vgAnt = false;
  // detecção antes do primeiro contato: tempo até a primeira estimativa certa e parte do tempo
  // em que o oponente estava dentro de algum cone e a estimativa estava certa (estabilidade)
  double tDet = -1;
  long nVisivel = 0, nCerto = 0;
  bool jaEncostou = false;
  // depois da vitória (-k): fugas, voltas ao branco durante o giro, rumo ao fim de cada giro, queda
  double tVitoria = -1; int fugasPos = 0, voltasGiro = 0, girosPos = 0; bool caiuPos = false; double tCaidoPos = 0;
  std::vector<double> errGiro, livreGiro;
  // o robô nunca para sozinho: se o firmware voltar para a ESPERA depois da largada (sem o botão, o stop ou o go), isto marca quando
  double tFimFw = -1;
  int zFase = 0; double tZ0 = 0, tZDet = -1; bool zPres = false;   // -Z
  M.t = H.us * 1e-6;
  while (true) {
    // botão de start: solta 50 ms depois do instante do start. O firmware só aceita o aperto depois de START_SEGURA_MS
    // seguidos (botao.h), então o dedo desce esse tempo antes, e a largada cai no mesmo instante das versões anteriores
    if (!apertou && H.us + START_SEGURA_MS * 1000ULL >= tStart) { H.botao = true; if (H.us >= tStart + 50000) { H.botao = false; apertou = true; tLiberado = H.us * 1e-6 + 5.0; } }
    // firmware
    percepcao_atualiza();
    estados_passo();
    percepcao_manutencao(estado_atual() == ESPERA && !estados_teste_ativo());
    if (calAlvo && calSensor >= 0 && tof_alvo_terminou()) {
      const int i = calSensor;
      if (calLonge)
        printf("tofcal: %s perto %d mm sinal %.2f | longe %d mm (esperado %.0f) sinal %.2f | %u leituras | exige %.2f MCPS (resultado %u) | ve o oponente ate %d mm (alcance %d)\n",
               TOF[i].nome, tof_alvo_perto_mm(i), tof_alvo_perto_sinal(i), tof_alvo_longe_med(i), tof_alvo_longe_mm(TOF[i]),
               tof_alvo_longe_sinal(i), tof_alvo_leituras(i), tof_sinal_limiar(i), tof_alvo_resultado(i), tof_alvo_alcance(i), tof_alcance(i));
      if (!calLonge) { calLonge = true; poeOponente(i, tof_alvo_longe_mm(TOF[i])); tof_alvo_mede(i, true); }
      else if (++calSensor < N_TOF) { calLonge = false; poeOponente(calSensor, ALVO_PERTO_MM); tof_alvo_mede(calSensor, false); }
      else if (!calSoNome.empty() && calSoFase == 0) {
        // -1 NOME: o progresso gravado da rodada inteira e o passo 1 refeito só para o NOME, com o chão firme a 126 mm
        // aparecendo nele e em outro sensor
        int8_t s; const uint8_t prox = tof_tc_proximo(&s);
        printf("tofcal progresso: alvo %d", tof_tc_alvo());
        for (uint8_t k = 0; k < N_TOF; k++) printf(" %s=%u", TOF[k].nome, tof_tc_prog(k));
        printf(" | proximo %u\n", prox);
        calSoI = tof_indice(calSoNome.c_str());
        calSoOutro = calSoI == 1 ? 2 : 1;          // outro sensor da frente (FE ou FC), que também vê o chão firme
        tof_tc_recomeca(calSoI);
        nvsAntes = Preferences::copia();
        H.chaoFirmeMm = 126; H.chaoFirmeVar = 3; H.chaoFirmeMcps = 0.6;
        snprintf(H.chaoFirmeNomes, sizeof(H.chaoFirmeNomes), "%s,%s", TOF[calSoI].nome, TOF[calSoOutro].nome);
        M.nosso.x = xCen; M.nosso.y = yCen; M.nosso.th = thLarg; M.nosso.vx = M.nosso.vy = M.nosso.w = 0;
        M.opOculto = true;
        tof_fundo_aprende(true, calSoI);
        calSoFase = 1; calSensor = -3;
      }
      else {                               // fim: os dois voltam para a largada e o start sai daqui a 0,4 s
        M.nosso.x = xLarg; M.nosso.y = yLarg; M.nosso.th = thLarg; M.op.x = xOp; M.op.y = yOp; M.op.th = thOp;
        M.nosso.vx = M.nosso.vy = M.nosso.w = 0; M.op.vx = M.op.vy = M.op.w = 0;
        tStart = estatico ? UINT64_MAX / 2 : H.us + 400000;
        calSensor = -2;
      }
    }
    if (tof_fundo_terminou()) {
      M.opOculto = false;
      if (calSoFase == 1) {                // -1: só o NOME podia gravar
        const std::map<std::string, double> depois = Preferences::copia();
        int outros = 0, doNome = 0;
        const std::string pre = std::string("tofcal/") + TOF[calSoI].nome + "_";
        std::map<std::string, double> todas = nvsAntes;
        for (auto& kv : depois) todas[kv.first];
        for (auto& kv : todas) {
          const auto a = nvsAntes.find(kv.first);
          const auto b = depois.find(kv.first);
          const bool igual = (a == nvsAntes.end()) == (b == depois.end()) && (a == nvsAntes.end() || a->second == b->second);
          if (igual) continue;
          if (kv.first.rfind(pre, 0) == 0) doNome++;
          else if (kv.first != "tofcal/tc_alvo") { outros++; printf("tofcal so: mudou %s\n", kv.first.c_str()); }
        }
        printf("tofcal so: %s | chaves mudadas: %d do %s, %d dos outros sensores | fundo do %s %d a %d mm, do %s %d a %d mm | progresso",
               TOF[calSoI].nome, doNome, TOF[calSoI].nome, outros, TOF[calSoI].nome, tof_fundo_min(calSoI), tof_fundo_max(calSoI),
               TOF[calSoOutro].nome, tof_fundo_min(calSoOutro), tof_fundo_max(calSoOutro));
        for (uint8_t k = 0; k < N_TOF; k++) printf(" %s=%u", TOF[k].nome, tof_tc_prog(k));
        int8_t s; const uint8_t prox = tof_tc_proximo(&s);
        printf(" | alvo %d proximo %u %s\n", tof_tc_alvo(), prox, s >= 0 ? TOF[s].nome : "-");
        H.chaoFirmeMm = 0; H.chaoFirmeNomes[0] = 0;
        M.nosso.x = xLarg; M.nosso.y = yLarg; M.nosso.th = thLarg; M.op.x = xOp; M.op.y = yOp; M.op.th = thOp;
        M.nosso.vx = M.nosso.vy = M.nosso.w = 0; M.op.vx = M.op.vy = M.op.w = 0;
        tStart = estatico ? UINT64_MAX / 2 : H.us + 400000;
        calSoFase = 2; calSensor = -2;
      }
      else if (calAlvo) { calSensor = 0; calLonge = false; poeOponente(0, ALVO_PERTO_MM); tof_alvo_mede(0, false); }
      else if (calCentro) { M.nosso.x = xLarg; M.nosso.y = yLarg; M.nosso.th = thLarg; }
      if (H.verboso)
        for (uint8_t i = 0; i < N_TOF; i++)
          printf("# fundo %s: %d a %d mm, sinal %.2f MCPS (%u falsas, sinal ate %.2f)\n", TOF[i].nome, tof_fundo_min(i), tof_fundo_max(i),
                 tof_sinal_min(i), tof_fundo_falsas(i), tof_fundo_sinal_max(i));
    }
    Estado e = estado_atual();
    if (tLiberado > 0 && M.t >= tLiberado && e == ESPERA && tFimFw < 0) { tFimFw = M.t - tLiberado; }
#if __has_include("arena.h")
    bool fugaAnt = estAnt == RECUO || estAnt == AVANCO_BORDA || estAnt == SAIDA_LATERAL || estAnt == GIRO_BORDA;
    bool fuga = e == RECUO || e == AVANCO_BORDA || e == SAIDA_LATERAL || e == GIRO_BORDA;
#else
    bool fugaAnt = estAnt == RECUO || estAnt == AVANCO_BORDA || estAnt == GIRO_BORDA;
    bool fuga = e == RECUO || e == AVANCO_BORDA || e == GIRO_BORDA;
#endif
    if (e != estAnt && !fugaAnt && fuga) { bordas++; if (tVitoria >= 0) fugasPos++; }
    // depois da vitória, qualquer ataque é contra o oponente caído além da borda (ou gente em volta)
    if (tVitoria >= 0 && (e == MIRA || e == ATAQUE || e == ATAQUE_RE || e == FLANCO || e == LEQUE || e == RASTREIO)) tCaidoPos += passoLoop * 1e-6;
    if (tVitoria >= 0 && e != estAnt && estAnt == GIRO_BORDA) {
      if (fuga) voltasGiro++;                // o giro passou um sensor de linha de novo pelo branco
      else {
        // fim do giro: erro do rumo em relação ao centro e distância livre à frente até a borda
        double hx = std::cos(M.nosso.th), hy = std::sin(M.nosso.th), px = M.nosso.x, py = M.nosso.y;
        double r = std::hypot(px, py), pd = px * hx + py * hy;
        double livre = -pd + std::sqrt(std::max(0.0, pd * pd - (r * r - R_DOJO * R_DOJO)));
        errGiro.push_back(std::fabs(std::remainder(M.nosso.th - std::atan2(-py, -px), 2 * M_PI)) * 180 / M_PI);
        livreGiro.push_back(100 * livre / (R_DOJO + r));
        girosPos++;
      }
    }
    estAnt = e;
    // perseguição de fantasma: mirando ou atacando, com a estimativa mais perto de um objeto de fora
    if ((e == MIRA || e == ATAQUE) && !M.fora.empty() && P.op.visto) {
      double c = std::cos(M.nosso.th), s = std::sin(M.nosso.th);
      double ex = M.nosso.x + (c * P.op.x - s * P.op.y) / 1000, ey = M.nosso.y + (s * P.op.x + c * P.op.y) / 1000;
      double dOp = std::hypot(ex - M.op.x, ey - M.op.y), dFora = 1e9;
      for (auto& o : M.fora) dFora = std::min(dFora, std::hypot(ex - o.x, ey - o.y));
      if (dFora + 0.08 < dOp) tFantasma += passoLoop * 1e-6;
    }
    if (tLiberado > 0 && M.t >= tLiberado && !M.op.fora) {
      if (M.contato) jaEncostou = true;
      double ox, oy;
      M.nosso.paraCorpo(M.op.x, M.op.y, ox, oy);
      double angReal = std::atan2(oy, ox) * 180 / M_PI;
      double err = std::fabs(std::remainder(P.op.angulo - angReal, 360.0));
      bool certo = P.op.visto && err < 20;
      if (tDet < 0 && P.op.visto && err < 15) tDet = M.t - tLiberado;
      if (!jaEncostou) {
        bool vis = false;
        for (uint8_t i = 0; i < N_TOF && !vis; i++)
          for (int k = -1; k <= 1 && !vis; k++) {
            double d = M.alcanceVisivel(TOF[i].x, TOF[i].y, TOF[i].ang + 9.0 * k, nullptr);
            if (d > 0 && d < 520) vis = true;
          }
        if (vis) { nVisivel++; if (certo) nCerto++; }
      }
    }
    // motores do robô do Grupo D: tensão média a partir do PWM nos pinos IN
    double vDisp = M.nosso.p.vBat - M.nosso.p.quedaPonte;
    M.nosso.rodaE.v = tensaoMotorEsq(vDisp);
    M.nosso.rodaD.v = tensaoMotorDir(vDisp);
    // IA do oponente a cada 5 ms
    bool liberado = tLiberado > 0 && M.t >= tLiberado;
    if (H.us >= proxIa) { if (!vazio) iaPasso(M, ia, 0.005, liberado); proxIa = H.us + 5000; }
    if (vazio && liberado) {                // dojô vazio: o que o robô faz na vigia
      bool vg = estados_vigia();
      if (vg && tVigia < 0) { tVigia = M.t - tLiberado; xVig = M.nosso.x; yVig = M.nosso.y; thVig = M.nosso.th; }
      if (tVigia >= 0) {
        double dth = std::remainder(M.nosso.th - thVig, 2 * M_PI) * 180 / M_PI;
        if (vg) { andouVig += std::hypot(M.nosso.x - xAntVig, M.nosso.y - yAntVig); giroMinVig = std::min(giroMinVig, dth); giroMaxVig = std::max(giroMaxVig, dth); }
        if (!vg && vgAnt) saidasVig++;
        desvioVig = std::max(desvioVig, std::hypot(M.nosso.x - xVig, M.nosso.y - yVig));
      }
      xAntVig = M.nosso.x; yAntVig = M.nosso.y; vgAnt = vg;
    }
    // física até o próximo loop
    uint64_t alvo = H.us + passoLoop;
    while (H.us < alvo) { M.passo(dtFis); H.us += (uint64_t)(dtFis * 1e6); }
    M.t = H.us * 1e-6;
    if (rastro && H.us >= proxRastro) { gravaRastro(M); proxRastro = H.us + 20000; }
#if __has_include("arena.h")
    if (diag && H.us >= proxDiag && liberado) {
      proxDiag = H.us + 100000;
      // centro do dojô de verdade no referencial do robô, contra a estimativa da arena
      double rx, ry, ox, oy;
      M.nosso.paraCorpo(0, 0, rx, ry);
      M.nosso.paraCorpo(M.op.x, M.op.y, ox, oy);
      printf("t=%6.2f %-13s arena %s c=(%5.0f,%5.0f) real (%5.0f,%5.0f) sig %4.0f | op %s est (%5.0f,%5.0f) real (%5.0f,%5.0f) ap %4.0f col %02x %s\n",
             M.t - tLiberado, estado_nome(estado_atual()), P.arena.confiavel ? "OK" : (P.arena.valida ? "? " : "--"),
             P.arena.cx, P.arena.cy, rx * 1000, ry * 1000, P.arena.sigma, P.op.visto ? "V" : "-", P.op.x, P.op.y,
             ox * 1000, oy * 1000, P.op.aproximacao, P.op.colados, P.op.contato ? "CONTATO" : "");
    }
#endif
    // -Z: teste parado de detecção
    if (estatico) {
      if (zFase == 0 && (!calAlvo || calSensor == -2) && !tof_fundo_aprendendo() && M.t > 0.3) {
        auto dentro = [&](const Robo& r, double folga) {
          double cx[4], cy[4];
          r.cantos(cx, cy);
          for (int k = 0; k < 4; k++) if (std::hypot(cx[k], cy[k]) > R_DOJO - folga) return false;
          return true;
        };
        const bool naBorda = M.uniforme(0, 1) < 0.5;
        for (int t = 0; t < 500; t++) {
          double rr = naBorda ? M.uniforme(0.20, 0.31) : 0.30 * std::sqrt(M.uniforme(0, 1)), a = M.uniforme(-M_PI, M_PI);
          M.nosso.x = rr * std::cos(a); M.nosso.y = rr * std::sin(a); M.nosso.th = M.uniforme(-M_PI, M_PI);
          if (dentro(M.nosso, 0.003)) break;
        }
        zPres = M.uniforme(0, 1) < 0.8;
        if (zPres) {
          for (int t = 0; t < 500; t++) {
            double rr = 0.33 * std::sqrt(M.uniforme(0, 1)), a = M.uniforme(-M_PI, M_PI);
            M.op.x = rr * std::cos(a); M.op.y = rr * std::sin(a); M.op.th = M.uniforme(-M_PI, M_PI);
            if (dentro(M.op, 0.003) && std::hypot(M.op.x - M.nosso.x, M.op.y - M.nosso.y) > 0.24) break;
          }
        }
        M.opOculto = !zPres;
        M.nosso.vx = M.nosso.vy = M.nosso.w = 0; M.op.vx = M.op.vy = M.op.w = 0;
        zFase = 1; tZ0 = M.t;
      } else if (zFase == 1) {
        double ox, oy;
        M.nosso.paraCorpo(M.op.x, M.op.y, ox, oy);
        const double angReal = std::atan2(oy, ox) * 180 / M_PI, distReal = std::hypot(ox, oy) * 1000;
        const double errA = std::fabs(std::remainder(P.op.angulo - angReal, 360.0));
        if (zPres && tZDet < 0 && P.op.visto && errA < 15) tZDet = M.t - tZ0;
        if (M.t >= tZ0 + 1.5) {
          // estimativa mais perto de uma pessoa que do oponente (ou visto sem oponente): fantasma
          double c = std::cos(M.nosso.th), sn = std::sin(M.nosso.th);
          double ex = M.nosso.x + (c * P.op.x - sn * P.op.y) / 1000, ey = M.nosso.y + (sn * P.op.x + c * P.op.y) / 1000;
          double dOp = zPres ? std::hypot(ex - M.op.x, ey - M.op.y) : 1e9, dFora = 1e9;
          for (auto& o : M.fora) dFora = std::min(dFora, std::hypot(ex - o.x, ey - o.y));
          int fant = P.op.visto && (!zPres || dFora + 0.08 < dOp) ? (dFora < 0.25 ? 2 : 1) : 0;   // 2: na pessoa, 1: outra coisa
          const double errD = P.op.visto ? std::fabs(std::hypot(P.op.x, P.op.y) - distReal) : -1;
          printf("Z,%d,%.0f,%.1f,%d,%.1f,%.0f,%.3f,%d,%.2f\n", zPres ? 1 : 0, zPres ? distReal : -1.0, zPres ? angReal : 0.0,
                 P.op.visto ? 1 : 0, zPres ? errA : -1.0, zPres ? errD : -1.0, tZDet, fant, P.op.existe);
          return 0;
        }
      }
      continue;
    }
    // fim do round
    if (posVitoria > 0 && !vazio && M.op.fora && !M.nosso.fora) {
      if (tVitoria < 0) {
        tVitoria = M.t; resultado = 1; tFim = M.t - (tLiberado > 0 ? tLiberado : M.t);
        // o oponente cai do dojô: fica parado no chão logo além da borda, com a face de dentro a 1 cm dela
        double r = std::hypot(M.op.x, M.op.y), raio = OPONENTE_LADO_MM / 2000.0 + 0.01;
        if (r > 1e-6) { M.op.x *= (R_DOJO + raio) / r; M.op.y *= (R_DOJO + raio) / r; }
      }
      if (M.t >= tVitoria + posVitoria) break;
      if (tLiberado > 0 && M.t >= tLiberado + tRound) break;
      continue;
    }
    if (tVitoria >= 0) { caiuPos = M.nosso.fora; break; }
    if (M.nosso.fora || (M.op.fora && !vazio)) {
      if (M.nosso.fora && M.op.fora) resultado = 0;
      else if (M.op.fora) resultado = 1;
      else resultado = (M.t - M.tUltContato < 0.3) ? -1 : -2;
      tFim = M.t - (tLiberado > 0 ? tLiberado : M.t);
      break;
    }
    if (tLiberado > 0 && M.t >= tLiberado + tRound) { resultado = 0; tFim = tRound; break; }
    if (!apertou && H.us > tStart + 2800000) break;   // start não aceito (sensores faltando)
  }
  if (rastro) {
    fprintf(rastro, "\n],\"oponente\":\"%s\",\"cor\":\"%s\",\"dip\":%d,\"semente\":%u,\"resultado\":%d,\"tempo\":%.2f,"
            "\"liberado\":%.3f,\"fora\":[", tipo.c_str(), cor.c_str(), dip, semente, resultado, tFim, tLiberado);
    for (size_t k = 0; k < M.fora.size(); k++) fprintf(rastro, "%s[%.0f,%.0f,%.0f]", k ? "," : "", M.fora[k].x * 1000, M.fora[k].y * 1000, M.fora[k].raio * 1000);
    // nomes dos estados na ordem do enum (o visualizador não guarda uma cópia da lista)
    fprintf(rastro, "],\"estados\":[");
    for (int k = 0; k < N_ESTADOS; k++) fprintf(rastro, "%s\"%s\"", k ? "," : "", estado_nome((Estado)k));
#if __has_include("chave.h")
    fprintf(rastro, "],\"estrategia\":\"%s\",\"escuro\":%s}\n", estrategia_nome(estados_estrategia()), estados_escuro() ? "true" : "false");
#else
    fprintf(rastro, "]}\n");
#endif
    fclose(rastro);
  }
  if (tFimFw >= 0) printf("fim: o firmware PAROU SOZINHO aos %.2f s (so o botao, o stop e o go podem parar o robo)\n", tFimFw);
  if (calAlvo && calSensor != -2) printf("tofcal: INCOMPLETA (a luta acabou antes do fim da calibracao, no sensor %d)\n", calSensor);
  // TEMPOS=1: tempos da tarefa dos sensores na luta, como no comando tempo do robô (no simulador o I2C e o passo do
  // mapa não gastam tempo, então valem os intervalos e a idade da medida do sensor central no passo)
  if (getenv("TEMPOS")) {
    TofTempos t;
    if (tof_tempos(true, t))
      printf("tempos: I2C a %u kHz | passo do mapa a cada %u ms (pior %u) | medida do sensor central lida %u ms antes do passo (pior %u) | %lu medidas em %.1f s\n",
             (unsigned)(tof_i2c_hz() / 1000), (unsigned)t.passoMs, (unsigned)t.passoMaxMs, (unsigned)t.idadeMs, (unsigned)t.idadeMaxMs,
             (unsigned long)t.medidas, t.ms * 0.001);
  }
  static const char* NOME[] = {"queda_propria", "derrota", "empate", "vitoria"};
  printf("%u,%s,%s,%d,%s,%.2f,%.2f,%d,%.2f,%.2f,%d,%d,%.3f,%.3f\n", semente, tipo.c_str(), cor.c_str(), dip,
         NOME[resultado + 2], tFim, M.tContatoTotal, bordas, tFantasma, vBat, jeitoNosso, jeitoOp,
         tDet, nVisivel ? (double)nCerto / nVisivel : -1.0);
  if (posVitoria > 0) {
    auto media = [](const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? -1.0 : s / v.size(); };
    printf("pos: %s | fugas %d | voltas ao branco no giro %d | giros %d, erro do rumo %.0f graus, livre a frente %.0f%% | atacando o caido %.2f s | %s | %s\n",
           tVitoria >= 0 ? "vitoria" : "sem vitoria", fugasPos, voltasGiro, girosPos, media(errGiro), media(livreGiro), tCaidoPos,
           caiuPos ? "CAIU" : "no dojo", estado_atual() == ESPERA ? "parado" : "lutando");
  }
  if (vazio)
    printf("vazio: vigia aos %.1f s | andou %.0f mm na vigia, no máximo %.0f mm do ponto onde ela começou | giro de %+.0f a %+.0f graus | saídas %d | %s\n",
           tVigia, andouVig * 1000, desvioVig * 1000, giroMinVig, giroMaxVig, saidasVig, M.nosso.fora ? "CAIU" : "no dojô");
  return 0;
}
