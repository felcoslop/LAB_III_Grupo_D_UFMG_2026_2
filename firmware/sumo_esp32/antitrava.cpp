// antitrava.cpp
// Detecção do empurrão travado pela caixa do rastreador e manobras para sair dele (antitrava.h).
#include "antitrava.h"
#if ANTI_TRAVA
#include "percepcao.h"
#include "cinematica.h"
#include "arena.h"
#include "oponente.h"
#include "telemetria.h"
#include "estados.h"

static uint8_t  manobra = ANTI_TRAVA_MANOBRA;   // manobra escolhida (comando "trava N")
static uint8_t  emCurso = MT_NENHUMA;           // manobra em andamento
static bool     ativa = false;
static uint32_t tIni = 0;                       // começo da manobra em andamento
static uint32_t tPausa = 0;                     // fim da última manobra
static uint32_t tRef = 0;                       // começo da janela com a caixa parada (0 sem janela)
static uint32_t tPerto = 0;                     // última volta com o oponente perto ou encostado
static uint32_t tFora = 0;                      // começo da saída da caixa da tolerância (0 dentro)
static float    dRef = 0, aRef = 0;             // caixa no começo da janela (mm, graus)
static int8_t   lado = 1;                       // +1 esquerda, -1 direita
static uint16_t disparos = 0;
static uint8_t  fase = 0;                       // recua: 0 ré até a borda, 1 curva para a diagonal, 2 saída reta
static uint32_t tFase = 0;                      // começo da fase da recua
static float    marco = 0;                      // recua: giro (fase 1) ou avanço (fase 2) no começo da fase
static uint32_t tLonge = 0;                     // recua: começo do afastamento atual da caixa do oponente (0 colada)
static bool     solto = false;                  // recua: a caixa do oponente ficou afastada por ANTI_TRAVA_RECUA_FIRME_MS
static float    dIni = 0;                       // recua: distância da caixa do oponente no começo da ré (mm)
static bool     seguidor = false;               // recua: nesta luta o oponente veio colado na ré (a recua não sai mais)

static const char* NOMES[MT_N] = {"nenhuma", "lateral", "torque", "zigue", "giro", "pulso", "recua"};

const char* antitrava_nome(uint8_t m) { return m < MT_N ? NOMES[m] : "?"; }
uint8_t     antitrava_manobra()       { return manobra; }
void        antitrava_define(uint8_t m) { if (m < MT_N) manobra = m; }
bool        antitrava_ativa()         { return ativa; }
uint16_t    antitrava_disparos()      { return disparos; }
uint32_t    antitrava_parado_ms()     { return tRef ? P.t_ms - tRef : 0; }

void antitrava_inicia_luta() { ativa = false; tRef = 0; tPausa = 0; disparos = 0; fase = 0; seguidor = false; }
bool antitrava_cuida_borda() { return ativa && emCurso == MT_RECUA && P.borda.tras && !P.borda.frente; }
void antitrava_aborta()      { if (ativa) { ativa = false; tPausa = marca_ms(P.t_ms); } tRef = 0; }

static float difAng(float a, float b) {
  float d = a - b;
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

// Lado com mais espaço até a borda (localização no dojô); sem localização confiável, o lado
// contrário ao deslocamento da caixa, que tira a frente do robô de baixo do empurrão.
static int8_t ladoLivre() {
  if (estados_arena_ok()) return arena_livre(90) >= arena_livre(-90) ? 1 : -1;
  return P.op.angulo >= 0 ? -1 : 1;
}

// Espaço atrás para a ré da manobra lateral (as mesmas condições da DESTRAVA)
static bool espacoAtras() {
  return !P.borda.tras && !oponente_borda_tras_recente() && (!estados_arena_ok() || arena_livre(180) > ANTI_TRAVA_LIVRE_MM);
}

static void termina() { ativa = false; tPausa = marca_ms(P.t_ms); tRef = 0; }

// Lado da diagonal da recua, já na borda de trás. Um sensor de trás só no branco indica a traseira
// torta em relação à borda (o robô de frente para um dos lados do centro); a curva para o lado
// contrário a esse sensor leva a frente para o centro do dojô, sem a quina de trás passar pela
// faixa. Com os dois sensores, ou nenhum (fim pela localização ou pelo tempo), vale ladoLivre.
static int8_t ladoDiagonal() {
  bool te = false, td = false;
  uint16_t m = P.borda.mascara | P.borda.cru;
  for (uint8_t i = 0; i < N_BORDA; i++)
    if (!BORDA[i].frente && (m & (1u << i))) { if (BORDA[i].lado < 0) te = true; else td = true; }
  if (te != td) return te ? -1 : 1;
  return ladoLivre();
}

// Recua: uma volta da fase atual; false quando a manobra acabou.
static bool recua() {
  uint32_t tf = P.t_ms - tFase;
  if (fase == 0) {
    // ré reta com a tensão toda (perfil da borda, sem rampa e sem o limite térmico) até um dos sensores de linha de
    // trás ver a faixa branca (pedido do Felipe, 30/10: a ré vai inteira, 100%, até a linha)
#if ANTI_TRAVA_RECUA_CONFERE
    // conferência opcional: a caixa do rastreador (filtrada, a mesma da detecção) se afasta quando o oponente fica
    // para trás; o afastamento precisa durar ANTI_TRAVA_RECUA_FIRME_MS, para um salto da estimativa não passar por
    // oponente solto
    float folga = hypotf(P.op.x, P.op.y) - dIni;
    bool colado = folga < ANTI_TRAVA_RECUA_SOLTO_MM;
    if (colado) tLonge = 0;
    else if (!tLonge) tLonge = marca_ms(P.t_ms);
    else if (P.t_ms - tLonge >= ANTI_TRAVA_RECUA_FIRME_MS) solto = true;
    // oponente que ficou para trás e voltou a encostar (veio atrás do robô): a mesma coisa que o que segue colado
    bool alcancou = solto && folga < ANTI_TRAVA_RECUA_SOLTO_MM / 2;
    if (ANTI_TRAVA_RECUA_SEGUE_MS > 0 && ((!solto && tf >= ANTI_TRAVA_RECUA_SEGUE_MS) || alcancou)) {
      // o oponente veio junto, colado na frente durante a ré: na borda de trás ele empurraria o robô para fora na
      // curva. A ré para aqui, o ATAQUE volta a empurrar e, nesta luta, a recua não sai de novo.
      seguidor = true;
      Log.printf("# recua: oponente %s na re aos %u ms (ele segue): volta a empurrar, sem recua nesta luta\n",
                 alcancou ? "encostou de novo" : "colado", (unsigned)tf);
      return false;
    }
    bool borda = P.borda.tras;
    bool perto = estados_arena_ok() && arena_livre(180) <= ANTI_TRAVA_RECUA_LIVRE_MM;
    if (!borda && !perto && tf < ANTI_TRAVA_RECUA_MAX_MS) { cinematica_comanda(-VEL_MAX_MMS, 0, PERFIL_BORDA); return true; }
    const char* motivo = borda ? "borda de tras" : (perto ? "borda perto pela localizacao" : "tempo maximo");
    if (ANTI_TRAVA_RECUA_SEGUE_MS > 0 && colado) {
      // fim da ré com o oponente encostado (veio junto, ou a borda chegou antes da conferência): a curva na borda
      // entregaria a lateral a quem empurra. A fuga normal da borda leva o robô para a frente, contra ele.
      seguidor = true;
      Log.printf("# recua: %s em %u ms com o oponente colado: volta a empurrar, sem recua nesta luta\n", motivo, (unsigned)tf);
      return false;
    }
#else
    bool borda = P.borda.tras;
    if (!borda && tf < ANTI_TRAVA_RECUA_MAX_MS) { cinematica_comanda(-VEL_MAX_MMS, 0, PERFIL_BORDA); return true; }
    const char* motivo = borda ? "linha branca atras" : "tempo maximo";
#endif
    lado = ladoDiagonal();
    Log.printf("# recua: %s em %u ms, diagonal para a %s\n", motivo, (unsigned)tf, lado > 0 ? "esquerda" : "direita");
    fase = 1; tFase = P.t_ms; tf = 0; marco = cinematica_giro();
  }
  if (fase == 1) {
    // curva para a diagonal com a roda de dentro parada e a de fora com tudo (como a SAIDA_LATERAL da borda)
    if (fabsf(cinematica_giro() - marco) < ANTI_TRAVA_DIAG_DEG && tf < ANTI_TRAVA_DIAG_MAX_MS) {
      cinematica_comanda(VEL_MAX_MMS / 2, lado * VEL_MAX_MMS / BITOLA_MM * (float)RAD_TO_DEG, PERFIL_BORDA);
      return true;
    }
    fase = 2; tFase = P.t_ms; tf = 0; marco = cinematica_dist();
  }
  // saída reta na diagonal, fora da linha do oponente; batida nele no caminho (de lado) devolve o comando ao ATAQUE
  if (cinematica_dist() - marco < ANTI_TRAVA_SAIDA_MM && tf < ANTI_TRAVA_SAIDA_MAX_MS && !(P.op.contato && tf > 100)) {
    cinematica_comanda(VEL_MAX_MMS, 0, PERFIL_BORDA);
    return true;
  }
  return false;
}

// Uma volta da manobra em andamento; false quando ela acabou (o estado volta a comandar).
static bool executa() {
  uint32_t t = P.t_ms - tIni;
  switch (emCurso) {
    case MT_LATERAL:
      if (t < ANTI_TRAVA_RE_MS) { cinematica_comanda(-VEL_MAX_MMS, lado * (float)ANTI_TRAVA_RE_GIRO_DPS); return true; }
      if (t < ANTI_TRAVA_RE_MS + ANTI_TRAVA_ARCO_MS && !(P.op.contato && t > ANTI_TRAVA_RE_MS + 100)) {
        // arco pela lateral do oponente, como o FLANCO: rumo no ângulo dele mais o desvio
        float alvo = P.op.angulo + lado * (float)ANTI_TRAVA_ARCO_DEG;
        float w = constrain(K_MIRA * alvo, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
        float c = cosf(alvo * (float)DEG_TO_RAD);
        cinematica_comanda(VEL_MAX_MMS * (c > 0.35f ? c : 0.35f), w);
        return true;
      }
      break;
    case MT_TORQUE:
      if (t < ANTI_TRAVA_TORQUE_MS) { cinematica_comanda(VEL_MAX_MMS, lado * (float)ANTI_TRAVA_TORQUE_DPS); return true; }
      break;
    case MT_ZIGUE:
      if (t < ANTI_TRAVA_TORQUE_MS) {
        int8_t s = ((t / ANTI_TRAVA_ZIGUE_MS) % 2) ? -lado : lado;
        cinematica_comanda(VEL_MAX_MMS, s * (float)ANTI_TRAVA_TORQUE_DPS);
        return true;
      }
      break;
    case MT_GIRO:
      // perfil da borda: tensão toda nas duas rodas desde o primeiro ms; com o limitador de aceleração do
      // perfil normal o giro nem começava antes de o oponente empurrar o robô para trás
      if (t < ANTI_TRAVA_GIRO_MS) { cinematica_comanda(0, lado * GIRO_MAX_DPS, PERFIL_BORDA); return true; }
      break;
    case MT_PULSO:
      // três ciclos: solta as rodas por um instante (o oponente empurra o robô para trás, o peso
      // vai para a rampa e a ponta desce) e volta a empurrar pelo próprio ATAQUE
      if (t < 3 * ANTI_TRAVA_PULSO_MS) {
        if (t % ANTI_TRAVA_PULSO_MS < ANTI_TRAVA_SOLTA_MS) { cinematica_para(); return true; }
        return false;
      }
      break;
    case MT_RECUA:
      if (recua()) return true;
      break;
    default:
      break;
  }
  termina();
  return false;
}

bool antitrava_passo(bool podeAgir) {
  if (ativa) {
    if (!podeAgir) { termina(); return false; }
    // o pulso devolve o comando ao ATAQUE entre as soltas sem acabar a manobra
    return executa();
  }
  bool perto = (P.op.visto || P.op.contato) &&
               (P.op.contato || (P.op.dist_mm >= 0 && P.op.dist_mm <= ANTI_TRAVA_PERTO_MM));
  // colado demais, o ToF perde o oponente por instantes: uma falha de até ANTI_TRAVA_FORA_MS * 2 não zera a janela (sem
  // isso, no empurrão travado a janela recomeçava a cada falha e a recua demorava ou nem saía)
  if (perto) tPerto = marca_ms(P.t_ms);
  else if (tPerto && P.t_ms - tPerto < 2 * ANTI_TRAVA_FORA_MS) perto = true;
  // Diagnóstico para o dojô: ataque longo com o oponente por perto e a recua sem sair, uma linha por ataque com o
  // que faltou (a janela da caixa parada recomeçando, a leitura longe demais ou o contato caindo)
  static uint32_t tAtq = 0, recomecos = 0; static bool avisou = false;
  if (!podeAgir) { tAtq = 0; recomecos = 0; avisou = false; }
  else if (!tAtq) tAtq = marca_ms(P.t_ms);
  else if (!avisou && P.t_ms - tAtq >= 2 * ANTI_TRAVA_T_MS && P.op.visto && P.op.dist_mm >= 0 && P.op.dist_mm <= 200) {
    avisou = true;
    Log.printf("# ataque ha %u ms com o oponente a %d mm e %+.0f graus e sem recua: contato %d, encostado %d, janela %u ms, "
               "recomecos %u\n", (unsigned)(P.t_ms - tAtq), P.op.dist_mm, P.op.angulo, P.op.contato ? 1 : 0, perto ? 1 : 0,
               tRef ? (unsigned)(P.t_ms - tRef) : 0u, (unsigned)recomecos);
  }
  if (!podeAgir || !perto || (tPausa && P.t_ms - tPausa < ANTI_TRAVA_PAUSA_MS)) { tRef = 0; return false; }
  float d = hypotf(P.op.x, P.op.y), a = atan2f(P.op.y, P.op.x) * (float)RAD_TO_DEG;
  if (!tRef) { tRef = P.t_ms; dRef = d; aRef = a; tFora = 0; return false; }
  // um salto curto da estimativa (leitura colada no contato) não zera a janela; fora da
  // tolerância por mais de ANTI_TRAVA_FORA_MS, a caixa andou e a janela recomeça ali. Encostado de frente (contato), a
  // caixa não vale: o ToF colado perde a leitura e o rastreador, com o avanço pedido às rodas, leva a caixa para dentro
  // do robô em poucos milissegundos; até 05/11 isso zerava a janela no empurrão de frente do Rush e do Flank, e a recua
  // só saía no Fan out, que chega de lado e mantém um ToF da quina lendo o oponente
  bool encostado = P.op.contato || P.op.colados;
  if (encostado) { tFora = 0; dRef = d; aRef = a; }
  else if (fabsf(d - dRef) > ANTI_TRAVA_TOL_MM || fabsf(difAng(a, aRef)) > ANTI_TRAVA_TOL_DEG) {
    if (!tFora) tFora = marca_ms(P.t_ms);
    if (P.t_ms - tFora >= ANTI_TRAVA_FORA_MS) { tRef = P.t_ms; dRef = d; aRef = a; tFora = 0; recomecos++; }
    return false;
  }
  tFora = 0;
  if (P.t_ms - tRef < (cinematica_limite_termico() ? ANTI_TRAVA_T_QUENTE_MS : ANTI_TRAVA_T_MS)) return false;
  // trava da largada (LARGADA_SEM_RE_MS): a janela fica cheia e a manobra sai na primeira volta depois da trava
  if (estados_largada_sem_re()) return false;
#if ANTI_TRAVA_RECUA_CONFERE
  if (manobra == MT_RECUA && seguidor) {          // oponente que segue na ré: só o aviso, como a manobra 0
    disparos++;
    Log.printf("# caixa parada ha %u ms: recua desligada nesta luta (oponente segue na re)\n", (unsigned)(P.t_ms - tRef));
    tRef = 0; tPausa = marca_ms(P.t_ms);
    return false;
  }
  if (manobra == MT_RECUA && (P.borda.tras || oponente_borda_tras_recente() ||
                              (estados_arena_ok() && arena_livre(180) < ANTI_TRAVA_RECUA_ATRAS_MM))) {
    // pouco espaço atrás (borda de trás vista há pouco ou pela localização): a ré não ganha distância nenhuma e
    // deixaria o robô na borda com o oponente na frente
    Log.printf("# caixa parada ha %u ms, mas sem espaco atras para a recua: continua empurrando\n", (unsigned)(P.t_ms - tRef));
    tRef = 0; tPausa = marca_ms(P.t_ms);
    return false;
  }
  if (manobra == MT_RECUA && !cinematica_limite_termico() && estados_arena_ok() && arena_livre(0) <= ANTI_TRAVA_RECUA_FRENTE_MM) {
    // o oponente encostado já está na beirada do dojô pela localização: o empurrão está perto de dar certo, e a ré
    // entregaria o lugar; com o motor frio o robô continua empurrando (com o motor quente, a ré sai mesmo assim)
    Log.printf("# caixa parada ha %u ms, mas o oponente esta na borda (%.0f mm livres na frente): continua empurrando\n",
               (unsigned)(P.t_ms - tRef), arena_livre(0));
    tRef = 0; tPausa = marca_ms(P.t_ms);
    return false;
  }
#endif
  disparos++;
  lado = ladoLivre();
  emCurso = manobra;
  if (emCurso == MT_LATERAL && !espacoAtras()) emCurso = MT_TORQUE;   // sem espaço atrás, a ré entregaria a luta
  if (emCurso == MT_RECUA)
    Log.printf("# caixa parada ha %u ms a %.0f mm e %+.0f graus%s: manobra recua (re ate a linha de tras e saida na diagonal)\n",
               (unsigned)(P.t_ms - tRef), d, a, cinematica_limite_termico() ? " com o motor quente" : "");
  else
    Log.printf("# caixa parada ha %u ms a %.0f mm e %+.0f graus%s: manobra %s para a %s\n", (unsigned)(P.t_ms - tRef), d, a,
               cinematica_limite_termico() ? " com o motor quente" : "", antitrava_nome(emCurso), lado > 0 ? "esquerda" : "direita");
  if (emCurso == MT_NENHUMA) { tRef = 0; tPausa = marca_ms(P.t_ms); return false; }
  ativa = true;
  tIni = tFase = P.t_ms;
  fase = 0; tLonge = 0; solto = false; dIni = d;
  return executa();
}

#endif  // ANTI_TRAVA
