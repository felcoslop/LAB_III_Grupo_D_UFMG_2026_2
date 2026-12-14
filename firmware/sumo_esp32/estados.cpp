// estados.cpp
// Implementação da máquina de estados, com as regras do Blackbook [DEDE, s.d.]:
//   capítulo 2: o robô só ataca quando o sensor central vê o alvo centrado; nos outros casos ele mira;
//   capítulo 10: a decisão usa onde o oponente foi visto por último, o recuo de borda dura
//   enquanto o sensor vê branco e mais uma folga de 10 ms, o giro de recuperação continua
//   vigiando o oponente e o modo defensivo nunca avança;
//   capítulo 9: a borda chega aqui já confirmada pelo filtro de tempo do borda.cpp.
// As três estratégias da proposta do Grupo D (Rush, Flank e Fan out) saem da chave DIP e ficam
// travadas no start. Elas mudam a busca e o jeito de chegar no oponente; a borda vem antes de
// tudo nas três, e a fuga da borda termina virada para o centro do dojô (arena.cpp).
// A função estados_passo() é chamada pelo loop() do sumo_esp32.ino logo depois da percepção.
// Cada estado pede um avanço em mm/s e um giro em graus/s; a cinemática (cinematica.cpp)
// transforma o pedido no PWM de cada roda. A fuga da borda usa o perfil PERFIL_BORDA, que não
// tem rampa e usa a tensão toda na hora.

#include "estados.h"
#include "config.h"
#include "telemetria.h"
#include "percepcao.h"
#include "cinematica.h"
#include "motores.h"
#include "arena.h"
#include "chave.h"
#include "oponente.h"
#include "antitrava.h"   // ANTI_TRAVA: manobras do empurrão travado (experimental)
#ifdef ARDUINO_ARCH_ESP32
#include <esp_attr.h>
#include <esp_system.h>
#include <Preferences.h>
#define CAIXA_ATTR RTC_NOINIT_ATTR
#else
#define CAIXA_ATTR
#endif

struct CaixaPreta { uint32_t magia; uint8_t emLuta, estrategia, escuro, rastreio, retomadas; uint32_t confere; };
static CAIXA_ATTR CaixaPreta caixa;
static const uint32_t CAIXA_MAGIA = 0x53554D4Fu;
static uint32_t caixaSoma(const CaixaPreta& c) {
  return c.magia ^ ((uint32_t)c.emLuta | (uint32_t)c.estrategia << 8 | (uint32_t)c.escuro << 16 | (uint32_t)c.rastreio << 24) ^
         ((uint32_t)c.retomadas * 2654435761u);
}
static void caixaGrava() { caixa.magia = CAIXA_MAGIA; caixa.confere = caixaSoma(caixa); }
static bool caixaValida() { return caixa.magia == CAIXA_MAGIA && caixa.confere == caixaSoma(caixa); }
// Marca de luta na NVS (namespace "luta"): gravada quando a contagem começa e apagada na volta à ESPERA. A RTC some quando
// a lógica fica sem energia; a NVS não. Se o boot acha a marca, o ESP32 desligou com a luta em andamento: o firmware não
// para sozinho, então foi falta de energia (cabo USB, chave ou bateria da lógica), ou o robô foi desligado de propósito
// sem o botão. As duas gravações acontecem com o robô parado (no aperto do botão), nunca no meio da luta.
static int8_t lutaNvs = -1;              // o que está gravado (-1: ainda não lido)
static void marcaLutaNvs(bool sim) {
#ifdef ARDUINO_ARCH_ESP32
  if (lutaNvs == (sim ? 1 : 0)) return;
  Preferences pr;
  if (pr.begin("luta", false)) { if (sim) pr.putUChar("em", 1); else pr.remove("em"); pr.end(); }
#endif
  lutaNvs = sim ? 1 : 0;
}
static bool lutaNvsNoBoot() {
#ifdef ARDUINO_ARCH_ESP32
  Preferences pr;
  bool m = false;
  if (pr.begin("luta", true)) { m = pr.isKey("em"); pr.end(); }
  lutaNvs = m ? 1 : 0;
  return m;
#else
  lutaNvs = 0;
  return false;
#endif
}
static bool desligouNaLuta = false;      // o boot achou a marca sem ser uma retomada
static Estado   est = ESPERA;
static uint32_t tEntrada = 0;          // momento em que o estado atual começou
static uint32_t tBordaLimpa = 0;       // última vez em que a borda ainda estava sendo vista
static int8_t   ladoBorda = 0;         // lado da borda que disparou o desvio (-1, 0 ou +1)
// batida de frente na borda (RECUO): sensores da frente que já tocaram o branco (bit 0 esquerda, bit 1 direita), avanço
// da cinemática no primeiro e no segundo toque, e o ponto em que a frente saiu do branco (para a ré mínima)
static uint8_t  toqueFrente = 0;
static float    distToque1 = 0, distToque2 = 0, distLimpa = 0;
static bool     frenteLimpa = false;
// Saída para dentro (BORDA_SAIDA_MM): fase do AVANCO_BORDA depois da fuga, com o oponente fora de vista
static bool     saidaDentro = false;
static float    distSaida0 = 0;        // distância da cinemática no começo do avanço
static uint32_t tSaida = 0;
static float    alvoGiro = 0;          // tamanho do GIRO_BORDA em graus (positivo é esquerda)
static bool     pedidoStart = false;   // start pedido pelo comando "go" (debug ou painel)
static bool     pedidoAuto = false;    // o pedido de start veio da partida automática (modo autônomo), não do "go"
// origem de um start, para o terminal dizer quem largou (o botão, o comando go ou o modo autônomo)
static const char* origemStart() { return P.start ? "botao de inicio" : (pedidoAuto ? "modo autonomo" : "comando go"); }
static const char* origemUlt = "";      // de onde veio a última largada (o rádio desliga nela; telemetria.cpp conta depois)
const char* estados_origem_largada() { return origemUlt; }
static bool     autoFeito = false;     // a partida automática vale uma vez por ligada (qualquer start já conta)
static bool     autoEspera = false;    // sensores prontos e contando AUTO_START_ESPERA_MS
static uint32_t tAutoPronto = 0;       // momento em que os sensores ficaram prontos
static bool     autoArmado = AUTO_START != 0;   // modo autônomo ligado no boot; ligar pelo painel só vale no boot seguinte
static bool     aparelhoNaRede = false; // celular ou computador na rede Wi-Fi do robô (telemetria.cpp)
static bool     autoSegurouAvisado = false;
void estados_aparelho_na_rede(bool sim) { aparelhoNaRede = sim; }
static bool     buscaAvanca = false;   // na BUSCA, true indica o avanço curto que muda o ponto de vista
// vigia com o dojô vazio (config.h VIGIA_*)
static bool     vigiaLigada = false, vigiaPulso = false;
static uint32_t tVigia = 0, tUltVistoLuta = 0;
static float    vigiaGiro0 = 0, giroSemVer = 0;   // giroSemVer: graus girados desde a última vez que o oponente foi visto
static float    vigiaCentro = 0;                   // giro estimado quando a vigia começou: o meio do setor varrido
static int8_t   vigiaSentido = 1, vigiaPos = 0;    // sentido do próximo pulso e posição em pulsos (0 = meio do setor)
static uint16_t vigiaPulsos = 0;
static uint32_t tBusca = 0;            // início do giro ou do avanço atual da BUSCA
static Estrategia estrategia = RUSH;   // travada no start
static bool     escuro = false;        // perfil do oponente, travado no start
static int8_t   ladoFlanco = 1;        // +1 passa pela esquerda do oponente, -1 pela direita
static uint32_t tFimFlanco = 0;        // fim do último flanco (o flanco só volta depois de um tempo)
// onde o adversário foi visto na contagem (os dois robôs parados): vale na largada se a medida dela falhar (13/12)
static bool     vistoContagem = false;
static float    angContagem = 0;
#if FLANCO_LARGADA_LINHA
static float    flAbreDeg = FLANCO_LARGADA_ABRE_DEG;   // curva da abertura do Flank até a linha (pelo adversário visto)
#endif
static bool     aberturaFlanco = false; // FLANCO da abertura do Flank: arco largo, sem esperar a investida acabar
// fases da abertura do Flank até a linha (FLANCO_LARGADA_LINHA): curva de saída, reta até a linha e giro parado
enum : uint8_t { FL_ABRE, FL_RETA, FL_RECUA, FL_ALINHA, FL_MIRA };
static uint8_t  flFase = FL_ABRE;
static uint32_t tFl = 0;                // começo da fase
static uint32_t tBuscaSemCaixa = 0;     // busca depois do giro da linha do Flank: sem ir até a caixa do mapa
static float    flMarco = 0;            // giro no começo da curva de saída
static int8_t   flLadoLinha = 0;        // lado da faixa na batida da frente (-1 esquerda, +1 direita, 0 os dois)
static uint32_t tAtqFrente = 0;        // ataque: última vez com o oponente visto na frente (ATAQUE_SEGURA_MS)
static uint32_t tAtqAberto = 0;        // ataque: começo do oponente visto fora do centro (ATAQUE_ABERTO_MS)
static uint32_t tFlLinha = 0;           // batida da frente na linha (Log)
// Rastreio (DIP 4, config.h RASTREIO_*): ataque sem pulso cego
static bool     rastreio = false;       // travado no start
static bool     rastreioLibera = false; // o RASTREIO (ou o contato) liberou a próxima entrada no ATAQUE
static uint32_t tRtRef = 0;             // começo da janela de rumo parado (0 = recomeça)
static float    rumoRtRef = 0;          // rumo do oponente no dojô no começo da janela
static uint32_t tRtCorta = 0;           // ataque: começo do oponente fora de RASTREIO_CORTA_DEG
static float    dAtqUlt = 0;            // ataque: última distância com o oponente visto
static float    eAtqFiltro = 0;         // ataque no rastreio: ângulo do oponente filtrado (RASTREIO_FILTRO_MS)
static bool     eAtqValido = false;
static bool     rtFreio = false;        // contrapulso do corte do ataque em curso
static uint32_t tRtFreio = 0;
static uint32_t tRtCortou = 0;
static float    eRtFiltro = 0;          // ângulo do oponente filtrado no RASTREIO (RASTREIO_FILTRO_MS)
static bool     eRtValido = false;      // o filtro já tem medida
static bool     rtGirando = false;      // RASTREIO girando parado até o oponente (histerese da zona morta)          // último corte do ataque (o RASTREIO espera RASTREIO_PAUSA_MS antes de atacar de novo)
static uint16_t rtCortes = 0;           // ataques cortados na luta (painel)
// Arrancada do Rush (RUSH_ARRANCADA): reto com tudo na largada até o contato, a borda ou o oponente confirmado
static bool     arrancadaLigada = RUSH_ARRANCADA;
static bool     arrancada = false;      // a arrancada está em curso (dentro do ATAQUE)
static uint32_t tArrancada = 0;         // começo da arrancada
static float    dArrancada = 0;         // distância (cinemática) no começo da arrancada
static bool     arrancadaLenta = false; // arrancada já na velocidade do fim (Log)
static uint32_t tVistoSeguido = 0;      // começo do oponente visto sem interrupção (0 sem ver)
void estados_arrancada(bool liga) { arrancadaLigada = liga; if (!liga) arrancada = false; }
// Largada do Rush pela frente (RUSH_FRENTE): varredura parada em volta da linha de largada até achar o oponente na frente
static bool     rushFrenteLigada = RUSH_FRENTE;
static bool     rushFrente = false;     // a procura da largada está em curso (dentro da BUSCA)
static float    rushRef = 0;            // giro da linha de largada
static int8_t   rushSentido = 1;        // sentido atual da varredura
static uint32_t tRushFrente = 0;
void estados_rush_frente(bool liga) { rushFrenteLigada = liga; if (!liga) rushFrente = false; }
// Procura da largada em pulsos (config.h PROCURA_*), no Rush (rushFrenteLigada) e no Fan out (procuraLequeLigada)
static bool     procuraLequeLigada = PROCURA_LARGADA_FAN;
void estados_procura_largada(bool liga) { procuraLequeLigada = liga; }
static bool     prPulso = false;        // true durante o pulso, false na pausa de medida
static uint32_t tPr = 0;                // começo do pulso ou da pausa
static uint16_t prDur = 0;
static float    prW = 0;
static int8_t   prUltSinal = 0;         // lado do último erro (acerto): troca de lado conta como cruzar o alvo
static uint8_t  prCruzou = 0;
static uint16_t prPulsos = 0;
static uint32_t tTrasAte = 0;           // até quando os ToF de trás não contam (0 = contam)
bool estados_ignora_tras() { return est == CONTAGEM || (tTrasAte && (int32_t)(tTrasAte - P.t_ms) > 0); }
static bool     flancoLinhaLigada = FLANCO_LARGADA_LINHA;   // abertura do Flank até a linha (testes podem desligar)
void estados_flanco_linha(bool liga) { flancoLinhaLigada = liga; }
bool estados_em_arrancada() { return arrancada; }
static uint32_t tFimLeque = 0;         // fim do último zigue-zague do Fan out
// zigue-zague do Fan out (estado LEQUE): fase da sequência, lado do primeiro pivô (+1 esquerda), direção da linha até o
// oponente no referencial da odometria (giro acumulado + ângulo do oponente) e alvo da fase atual (graus ou mm)
static uint8_t  zigFase = 0;
static int8_t   zigLado = 1, zigSentido = 1;   // zigSentido: sentido do pivô atual (+1 para a esquerda)
static float    zigRumo = 0, zigAlvo = 0;
static uint32_t tZigFase = 0, tZig0 = 0;
static float    zigMarco = 0;          // giro ou distância no fim da primitiva anterior
static float    zigFeito[4] = {0};     // o que cada primitiva fez na estimativa da cinemática: pivô 1, reta 1, pivô 2, reta 2
static void zigResumo();               // linha do terminal com o que o zigue-zague fez (mais abaixo)
#if ZIG_MODO >= 3
// zigue-zague em volta da linha de largada (ZIG_MODO 3 e 4): rumo da linha no referencial da odometria, posição do robô
// medida a partir do ponto de largada (para a frente na linha e para o lado dela, + esquerda), perna atual (+1 na
// diagonal da esquerda), rumo pedido, viradas feitas e motivo do fim
static float       z3Ref = 0, z3X = 0, z3Y = 0, z3YMax = 0, z3DistAnt = 0, z3Rumo = 0;
static int8_t      z3Perna = 1;
static uint8_t     z3Pernas = 0, z3Viradas = 0;   // pernas acabadas e viradas completas (pivô feito)
static const char* z3Fim = nullptr;
static float       z3FimAng = 0, z3FimDist = -1;  // oponente no fim (ângulo na linha de largada e distância), para o Log
static uint32_t    tZ3Frente = 0;                 // começo do oponente visto na frente da linha sem interrupção (0 = não)
#endif
// diagonal e segurança do pivô das pernas: o modo 4 tem as dele, mais abertas
#if ZIG_MODO == 4
#define Z3_DIAG_DEG     z4DiagDeg                   // ZIG4_DIAG_DEG, ou mais aberta no zigue-zague mirado perto (config.h)
#define Z3_PIVO_MAX_MS  ZIG4_PIVO_MAX_MS
#else
#define Z3_DIAG_DEG     ZIG_DIAG_DEG
#define Z3_PIVO_MAX_MS  ZIG3_PIVO_MAX_MS
#endif
#if ZIG_MODO == 4
// modo 4: giro parado até o oponente antes das pernas, linha seguindo o oponente e as marcas de tempo dele
static bool        z4Alinha = false, z4Segue = false, z4Final = false;   // z4Final: giro parado até o oponente, perto dele
#if ZIG_MODO == 4
static bool        z4Mirou = false;          // o zigue-zague saiu mirado no oponente (pernas pela distância, config.h)
static float       z4PernaMm = ZIG4_PERNA_MM;   // perna inteira na diagonal, em mm de verdade
static float       z4DiagDeg = ZIG4_DIAG_DEG;   // diagonal das pernas em relação à linha
static int         z4MiraPernas = ZIG4_MIRA_PERNAS;   // pernas do zigue-zague mirado antes do fim por ZIG4_ATACA_MM
static void        z4PernaPelaDistancia();   // (mais abaixo)
#endif
static uint32_t    tZ4Visto = 0, tZ4Chegou = 0;   // última vez com o oponente na frente da linha; começo dele perto
#endif
static float       zigEscala = ZIG4_ESCALA;       // modo 4: distância real / distância do modelo nas pernas (comando zig)
static int8_t   fanSentido = 1, buscaSentido0 = 1;   // sentido atual da varredura da BUSCA e o do começo dela
static uint8_t  buscaVoltas = 0;      // pontas da varredura da BUSCA desde o último avanço
static float    buscaCentro = 0;      // rumo central da varredura no referencial da odometria (giro acumulado, graus)
static float    buscaRelAnt = 0;      // ângulo da frente em relação ao rumo central na volta anterior
static bool     buscaNova = true;     // a varredura recomeça na próxima volta sem pista
static uint8_t  buscaPontas = 0;      // pontas da varredura desde o começo dela ou desde a última volta inteira
static bool     buscaVolta = false;   // volta inteira no eixo em andamento (depois de BUSCA_PONTAS_VOLTA pontas)
static float    buscaVoltaMarco = 0;  // giro no começo da volta inteira
// Começo da varredura: o rumo central é a frente de agora, que aponta para onde o oponente estava (a busca começa logo
// depois de perdê-lo, ou depois de ir atrás da caixa do rastreador) ou, depois da fuga da borda, para dentro do dojô. O
// primeiro sentido é o do rumo do rastreador: o lado do mapa com mais chance de ter o oponente, ou o último lado em
// que ele apareceu. Em 30/10 a varredura chegou a ficar centrada no centro do dojô pela localização, e o robô virava
// para longe do oponente que tinha acabado de sumir dos sensores (ia de um lado para o outro com ele a 8 cm).
static void buscaComeca() {
  buscaCentro = cinematica_giro(); buscaRelAnt = 0; buscaVoltas = 0; buscaPontas = 0; buscaVolta = false;
  fanSentido = buscaSentido0 = P.rumo.angulo >= 0 ? 1 : -1;
  buscaNova = false;
}
static uint32_t tAntPasso = 0;
static uint32_t tReVisto = 0;          // última vez com o oponente colado atrás
static uint32_t tUltContatoRe = 0;     // última vez com o oponente encostado na traseira (0 sem encostar neste ATAQUE_RE)
static uint32_t tEmpurra = 0;          // começo do empurrão em contato atual (0 sem empurrão)
static bool     avisouEmpurrao = false;
static uint32_t tGiroRef = 0;          // janela da conferência do giro preso (0 fora da mira)
static float    angGiroRef = 0, giroRef = 0;
static uint16_t destravas = 0;         // manobras DESTRAVA nesta luta
static int8_t   ladoDestrava = 1;      // lado do oponente na manobra (+1 esquerda)
static bool     destravaComRe = true;  // ré com espaço atrás; sem espaço, avanço reto
static uint32_t tReBateu = 0;          // última DESTRAVA de ré que terminou na borda de trás
// movimento de teste do comando "mov", só em ESPERA (Blackbook, capítulo 11: medir as primitivas)
static bool     movAtivo = false;
static bool     movBruto = false;      // true no teste pwm: PWM direto, sem passar pela cinemática
static float    movV = 0, movW = 0;
static int16_t  movE = 0, movD = 0;
static uint32_t movFim = 0, movIni = 0;
static bool     movIgnoraBorda = false; // controle remoto: a linha branca não encerra o mov/pwm
static bool     movQuieto = false;      // sem as linhas "# mov" e "# pwm" no terminal
static float    movGiroEst = 0;         // giro estimado no fim do último "mov" (comando "giro real")
static uint32_t tMovUlt = 0;            // última volta com as rodas comandadas na ESPERA (o botão não larga logo depois)
// Controle remoto (mov com a flag quieto): avanço e giro suavizados, com parada em zero e pausa na troca de sentido
// (config.h, CTRL_*). O estado segue descendo até zero entre os pacotes, para uma ré logo depois de soltar a frente
// também esperar o robô parar.
static float    rcV = 0, rcW = 0;       // avanço (mm/s) e giro (graus/s) que vão para a cinemática
static uint32_t rcPausaV = 0, rcPausaW = 0;   // fim da pausa em zero de cada um (0: sem pausa)
static uint32_t rcT = 0;
// um passo de x até o alvo: sobe a 'acel' e desce a 'freio' por segundo; trocar de sentido passa por zero e espera
static float rcPasso(float x, float alvo, float acel, float freio, float dt, uint32_t& pausa, uint32_t t) {
  if (pausa) { if ((int32_t)(t - pausa) < 0) return 0; pausa = 0; }
  const bool troca = (x > 0 && alvo < 0) || (x < 0 && alvo > 0);
  const float meta = troca ? 0.0f : alvo;
  const float passo = (fabsf(meta) < fabsf(x) ? freio : acel) * dt;
  const float novo = meta > x ? fminf(meta, x + passo) : fmaxf(meta, x - passo);
  if (troca && novo == 0.0f) { pausa = t + CTRL_PAUSA_MS; if (!pausa) pausa = 1; }
  return novo;
}
static void rcAtualiza(float alvoV, float alvoW, uint32_t t, float freio = CTRL_FREIO_MMS2) {
  const float dt = rcT ? fminf((t - rcT) / 1000.0f, 0.05f) : 0.0f;
  rcT = t;
  // o giro sobe e desce com a mesma aceleração na roda: graus/s² = (mm/s²) / (meia bitola) em radianos
  const float k = (float)RAD_TO_DEG / (BITOLA_MM / 2.0f);
  rcV = rcPasso(rcV, alvoV, CTRL_ACEL_MMS2, freio, dt, rcPausaV, t);
  rcW = rcPasso(rcW, alvoW, CTRL_ACEL_MMS2 * k, freio * k, dt, rcPausaW, t);
}
// manobra de borda do controle remoto (comando "manobra borda"): ré e giro de ANG_GIRO_BORDA, como depois da linha na luta
static uint8_t  manFase = 0;            // 0 nenhuma, 1 ré, 2 giro
static int8_t   manLado = 1;            // +1 gira para a esquerda, -1 para a direita
static uint32_t tMan = 0;
static float    manRef = 0;
float estados_mov_giro() { return movGiroEst; }
// demonstração de alinhamento (comando "alinha"), só em ESPERA
static bool     alinhaAtivo = false;
static bool     alinhaOk = false;       // alinhado (parado, dentro da tolerância)
static uint8_t  alinhaFase = 0;         // 0 desligado, 1 buscando, 2 virando, 3 alinhado (o que o painel mostra)
static bool     alinhaPulso = false;    // true durante o pulso, false durante a pausa de medida
static uint32_t alinhaFim = 0, alinhaT = 0, alinhaDentro = 0;
static uint16_t alinhaDur = 0, alinhaPulsos = 0;
static float    alinhaW = 0, alinhaErro = 0;
static int8_t   alinhaUltSinal = 0;     // sentido do pulso de acerto anterior
static bool     alinhaBusca = false;    // true na contagem de 5 s (gira às cegas atrás do oponente); false na demonstração (só acompanha o que os ToF veem)
static float    alinhaGiro0 = 0;        // giro estimado da cinemática quando o alinhamento ligou (a demonstração mede o giro a partir daqui)
static bool     alinhaLimiteAvisado = false;
static uint32_t alinhaTVe = 0;          // última vez que a demonstração viu o oponente (com ALINHA_SO_FRENTE, só pelos ToF da frente)
static uint8_t  alinhaCruzou = 0;       // pulsos de acerto seguidos que passaram do ponto

static const char* NOMES[N_ESTADOS] = {"ESPERA", "CONTAGEM", "BUSCA", "MIRA", "ATAQUE", "FLANCO", "ATAQUE_RE",
                                       "DESTRAVA", "RECUO", "GIRO_BORDA", "AVANCO_BORDA", "SAIDA_LATERAL", "LEQUE",
                                       "RASTREIO"};

const char* estado_nome(Estado e) { return e < N_ESTADOS ? NOMES[e] : "?"; }
Estado      estado_atual()        { return est; }
Estrategia  estados_estrategia()  { return estrategia; }
bool        estados_escuro()      { return escuro; }
bool        estados_rastreio()    { return rastreio; }
uint16_t    estados_rastreio_cortes() { return rtCortes; }
uint16_t    estados_destravas()   { return destravas; }

static void zigInicia();                // começo do zigue-zague do Fan out (mais abaixo)

// Troca de estado. Toda troca aparece no log e reinicia os tempos usados pelos estados.
static bool rastreioDesvia(Estado novo);   // rastreio: a MIRA e o ATAQUE de longe viram RASTREIO (mais abaixo)
static void entra(Estado novo) {
  if (rastreio && (novo == MIRA || novo == ATAQUE) && rastreioDesvia(novo)) novo = RASTREIO;
  rastreioLibera = false;
  if (novo == est) return;
  Log.printf("# estado: %s -> %s\n", NOMES[est], NOMES[novo]);
  if (est == FLANCO) { tFimFlanco = P.t_ms; aberturaFlanco = false; }
  if (est == ATAQUE) arrancada = false;
  if (est == ATAQUE && novo == RASTREIO) tRtCortou = marca_ms(P.t_ms);   // ataque desfeito (corte ou oponente aberto): pausa antes do próximo
  if (est == LEQUE) { tFimLeque = P.t_ms; zigResumo(); }
  if (est == BUSCA) { vigiaLigada = false; vigiaPulso = false; rushFrente = false; prPulso = false; }   // fora da BUSCA não há vigia; ao voltar, ela recomeça parada
  saidaDentro = false;                                             // a saída para dentro acaba em qualquer troca de estado
  est = novo;
  tEntrada = P.t_ms;
  if (novo == BUSCA) { buscaAvanca = false; tBusca = P.t_ms; buscaNova = true; }
  if (novo == GIRO_BORDA) cinematica_zera_odometria();   // o giro de recuperação é medido a partir daqui
  if (novo == ATAQUE_RE) { tReVisto = P.t_ms; tUltContatoRe = 0; }
  if (novo == ESPERA) tTrasAte = 0;
  if (novo == ATAQUE) { tAtqFrente = P.op.visto ? marca_ms(P.t_ms) : 0; tAtqAberto = 0; tRtCorta = 0; dAtqUlt = 0; eAtqValido = false; }
  if (novo == RASTREIO) { tRtRef = 0; eRtValido = false; rtGirando = false; }
  if (novo == LEQUE) zigInicia();
  tBordaLimpa = P.t_ms;
  if (novo == ESPERA || novo == CONTAGEM) oponente_borda_frente_apaga();
  if ((novo == ESPERA || novo == CONTAGEM) && caixa.emLuta) { caixa.emLuta = 0; caixaGrava(); }
  if (novo == CONTAGEM) marcaLutaNvs(true);       // robô parado, 5 s antes da largada (a ESPERA apaga depois, parada)
  if (novo == CONTAGEM) vistoContagem = false;
}

// Os estados de luta são todos os que vêm depois da CONTAGEM na ordem do enum.
static bool emLuta() { return est >= BUSCA; }

// LED de status. Com PINO_LED -1 (pino ocupado pela chave DIP) a função não faz nada.
static void led(bool aceso) {
#if PINO_LED >= 0
  digitalWrite(PINO_LED, aceso ? HIGH : LOW);
#else
  (void)aceso;
#endif
}

// LED de robô travado (PINO_LED_TRAVA, opcional): aceso enquanto o empurrão estiver travado ou a
// manobra de destravar rodar.
static void ledTrava(bool aceso) {
#if PINO_LED_TRAVA >= 0
  digitalWrite(PINO_LED_TRAVA, aceso ? HIGH : LOW);
#else
  (void)aceso;
#endif
}

// ---- caixa preta da luta (memória da RTC) ----
// A memória da RTC sobrevive ao reinício do ESP32 por queda de tensão (brownout), cão de guarda ou erro, mas não a
// desligar a chave da lógica. Ela guarda se o robô estava lutando e com qual escolha. Se o ESP32 reiniciar no meio da
// luta por uma falha (RETOMA_LUTA_APOS_REINICIO, config.h), a luta continua na hora, sem a contagem de 5 s e sem o
// rádio, com a mesma estratégia; antes, o robô acordava parado em ESPERA e parecia ter "desligado sozinho".
static int  motivoReinicio = 0;          // esp_reset_reason() do boot (no computador, 0)
static bool retomaPendente = false;      // reinício no meio da luta: a luta volta no primeiro passo
static const char* nomeMotivo(int m) {
#ifdef ARDUINO_ARCH_ESP32
  switch (m) {
    case ESP_RST_POWERON:  return "energia ligada (chave, cabo ou botao EN)";
    case ESP_RST_EXT:      return "pino EN";
    case ESP_RST_SW:       return "reinicio pelo firmware";
    case ESP_RST_PANIC:    return "erro do firmware (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "cao de guarda (travamento)";
    case ESP_RST_BROWNOUT: return "QUEDA DE TENSAO (brownout)";
    default:               return "outro";
  }
#else
  (void)m; return "computador";
#endif
}
// Decide no boot, antes do rádio (sumo_esp32.ino): true quando a luta foi interrompida por uma falha e vai continuar.
bool estados_reinicio_em_luta() {
#ifdef ARDUINO_ARCH_ESP32
  motivoReinicio = (int)esp_reset_reason();
  const bool falha = motivoReinicio == ESP_RST_BROWNOUT || motivoReinicio == ESP_RST_PANIC || motivoReinicio == ESP_RST_INT_WDT ||
                     motivoReinicio == ESP_RST_TASK_WDT || motivoReinicio == ESP_RST_WDT;
#else
  const bool falha = motivoReinicio != 0;
#endif
  const bool marca = lutaNvsNoBoot();
  if (!caixaValida()) { memset(&caixa, 0, sizeof(caixa)); caixaGrava(); retomaPendente = false; }
  else {
    retomaPendente = RETOMA_LUTA_APOS_REINICIO && falha && caixa.emLuta && caixa.retomadas < RETOMA_MAX;
    if (caixa.emLuta && !retomaPendente) { caixa.emLuta = 0; caixaGrava(); }
  }
  desligouNaLuta = marca && !retomaPendente;
  if (desligouNaLuta) marcaLutaNvs(false);
  return retomaPendente;
}
// Aviso do boot para o terminal e para o painel (debug.cpp manda de novo quando um painel conecta); nullptr sem aviso
const char* estados_aviso_boot() {
  if (!desligouNaLuta) return nullptr;
  return "! o ESP32 DESLIGOU com a contagem ou a luta em andamento (o firmware nunca para sozinho): faltou energia na logica "
         "(cabo USB da bateria da ESP, chave ou bateria fraca) ou o robo foi desligado sem o botao";
}
void estados_simula_reinicio(int motivo) { motivoReinicio = motivo; }   // testes no computador
// reinício por falha (queda de tensão, travamento ou erro), e não por ligar a chave ou gravar o firmware
bool estados_reinicio_por_falha() {
#ifdef ARDUINO_ARCH_ESP32
  return motivoReinicio == ESP_RST_BROWNOUT || motivoReinicio == ESP_RST_PANIC || motivoReinicio == ESP_RST_INT_WDT ||
         motivoReinicio == ESP_RST_TASK_WDT || motivoReinicio == ESP_RST_WDT;
#else
  return motivoReinicio != 0;
#endif
}
const char* estados_motivo_reinicio() { return nomeMotivo(motivoReinicio); }

void estados_init() {
#if PINO_LED >= 0
  pinMode(PINO_LED, OUTPUT);
#endif
#if PINO_LED_TRAVA >= 0
  pinMode(PINO_LED_TRAVA, OUTPUT);
  digitalWrite(PINO_LED_TRAVA, LOW);
#endif
  est = ESPERA; tEntrada = millis(); tAntPasso = millis();
  autoArmado = ajustes().autonomo;     // o painel liga o modo autônomo gravando na NVS, e o robô não larga na hora do clique
  autoFeito = false; autoEspera = false;   // uma partida automática por ligada
  if (retomaPendente) {
    estrategia = caixa.estrategia < N_ESTRATEGIAS ? (Estrategia)caixa.estrategia : RUSH;
    escuro = caixa.escuro != 0; rastreio = caixa.rastreio != 0;
    tof_perfil(escuro);
    autoFeito = true;
  }
}

uint8_t estados_travado() {
  if (est == DESTRAVA) return 2;
#if ANTI_TRAVA
  if (antitrava_ativa()) return 3;
#endif
  return tEmpurra && P.t_ms - tEmpurra >= T_TRAVA_MS ? 1 : 0;
}
void estados_iniciar() { pedidoStart = true; pedidoAuto = false; }
void estados_parar()   { entra(ESPERA); movAtivo = false; manFase = 0; tMovUlt = 0; alinhaAtivo = false; alinhaOk = false; alinhaFase = 0; cinematica_para(); }
// controle remoto mexendo as rodas na ESPERA, ou há menos de START_ANDANDO_FOLGA_MS: o aperto que larga vira o longo
// (percepcao.cpp), contra o ruído dos motores no fio do botão
bool estados_rodas_no_controle(uint32_t t_ms) {
  return manFase || movAtivo || (tMovUlt && t_ms - tMovUlt < START_ANDANDO_FOLGA_MS);
}

// Movimento de teste: o robô parado em ESPERA anda com avanço v e giro w por ms milissegundos e
// no fim o terminal mostra o que a cinemática estimou. A distância medida com a régua e o giro
// medido no chão, comparados com a estimativa, acertam o modelo (comando cin e config.h).
// Qualquer borda vista para o teste na hora.
void estados_teste_mov(float v_mms, float w_dps, uint16_t ms, uint8_t flags) {
  if (est != ESPERA) { Log.println(F("! mov so funciona com o robo parado (ESPERA)")); return; }
  estados_alinha(false, 0);
  manFase = 0;
  movV = v_mms; movW = w_dps; movIni = millis(); movFim = movIni + (ms > 3000 ? 3000 : ms);
  cinematica_zera_odometria();
  movBruto = false;
  movIgnoraBorda = flags & TESTE_IGNORA_BORDA; movQuieto = flags & TESTE_QUIETO;
  movAtivo = true;
  if (!movQuieto) Log.printf("# mov: %.0f mm/s e %.0f graus/s por %u ms%s\n", movV, movW, (unsigned)(movFim - movIni),
                             movIgnoraBorda ? " (linha ignorada)" : "");
}

// Teste de PWM direto, usado para conferir os fios: cada roda recebe a porcentagem pedida
// (-100 a 100, positivo é para a frente) por ms milissegundos, sem cinemática nem rampa.
void estados_teste_pwm(int8_t esq_pct, int8_t dir_pct, uint16_t ms, uint8_t flags) {
  if (est != ESPERA) { Log.println(F("! pwm so funciona com o robo parado (ESPERA)")); return; }
  estados_alinha(false, 0);
  manFase = 0;
  esq_pct = constrain(esq_pct, -100, 100); dir_pct = constrain(dir_pct, -100, 100);
  movE = esq_pct * 255 / 100; movD = dir_pct * 255 / 100;
  movIni = millis(); movFim = movIni + (ms > 3000 ? 3000 : ms);
  movBruto = true;
  movIgnoraBorda = flags & TESTE_IGNORA_BORDA; movQuieto = flags & TESTE_QUIETO;
  movAtivo = true;
  if (!movQuieto) Log.printf("# pwm: esquerda %d%% (%d) e direita %d%% (%d) por %u ms%s\n", esq_pct, movE, dir_pct, movD,
                             (unsigned)(movFim - movIni), movIgnoraBorda ? " (linha ignorada)" : "");
}

bool estados_teste_ativo() { return movAtivo || manFase; }

// Manobra de borda pelo controle remoto, com o robô em ESPERA: a fuga da linha da luta sem a linha (ré curta em tensão
// cheia e giro de ANG_GIRO_BORDA para o lado pedido), para treinar e mostrar a manobra. A linha não encerra a manobra.
void estados_manobra_borda(int8_t lado) {
  if (est != ESPERA) { Log.println(F("! manobra so funciona com o robo parado (ESPERA)")); return; }
  estados_alinha(false, 0);
  movAtivo = false;
  manLado = lado < 0 ? -1 : 1;
  manFase = 1; tMan = P.t_ms; manRef = cinematica_dist();
  Log.printf("# manobra de borda: re e giro de %d graus para a %s\n", (int)ANG_GIRO_BORDA, manLado > 0 ? "esquerda" : "direita");
}
// um passo da manobra; false quando ela acabou
static bool manobraPasso() {
  if (manFase == 1) {
    cinematica_comanda(-VEL_MAX_MMS, 0, PERFIL_BORDA);
    if (manRef - cinematica_dist() >= MANOBRA_RE_MM || P.t_ms - tMan >= MANOBRA_RE_MAX_MS) { manFase = 2; tMan = P.t_ms; manRef = cinematica_giro(); }
    return true;
  }
  cinematica_comanda(0, manLado * GIRO_BORDA_DPS, PERFIL_BORDA);
  if (fabsf(cinematica_giro() - manRef) >= ANG_GIRO_BORDA || P.t_ms - tMan >= MANOBRA_GIRO_MAX_MS) {
    manFase = 0;
    cinematica_para();
    return false;
  }
  return true;
}

// ---- demonstração de alinhamento (config.h ALINHA_*) ----
void estados_alinha(bool liga, uint16_t segundos) {
  if (!liga) {
    if (alinhaAtivo) Log.println(F("# alinha: desligado"));
    alinhaAtivo = false; alinhaOk = false; alinhaFase = 0; alinhaPulso = false;
    if (est == ESPERA) cinematica_para();
    return;
  }
  if (est != ESPERA) { Log.println(F("! alinha so funciona com o robo parado (ESPERA)")); return; }
  if (!segundos) segundos = ALINHA_TEMPO_PADRAO_S;
  if (segundos > ALINHA_TEMPO_MAX_S) segundos = ALINHA_TEMPO_MAX_S;
  movAtivo = false;
  alinhaAtivo = true; alinhaOk = false; alinhaPulso = false; alinhaFase = 1;
  alinhaT = millis(); alinhaFim = alinhaT + (uint32_t)segundos * 1000UL;
  alinhaDentro = 0; alinhaPulsos = 0; alinhaUltSinal = 0; alinhaCruzou = 0; alinhaErro = 0;
  alinhaBusca = false; alinhaGiro0 = cinematica_giro(); alinhaLimiteAvisado = false; alinhaTVe = 0;
  Log.printf("# alinha: ligado por %u s (so gira no lugar, nao anda, linha ignorada, so acompanha o oponente da frente, no maximo %d graus de cada lado%s); alinha off para parar\n",
             (unsigned)segundos, (int)ALINHA_GIRO_MAX_DEG, ALINHA_SO_FRENTE ? ", so os ToF da frente" : "");
}
bool     estados_alinha_ativo() { return alinhaAtivo; }
uint8_t  estados_alinha_fase()  { return alinhaAtivo ? alinhaFase : 0; }
float    estados_alinha_erro()  { return alinhaErro; }
uint16_t estados_alinha_pulsos() { return alinhaPulsos; }
float    estados_alinha_giro()   { return alinhaAtivo ? cinematica_giro() - alinhaGiro0 : 0.0f; }
uint16_t estados_alinha_limite() { return (alinhaAtivo && !alinhaBusca) ? (uint16_t)ALINHA_GIRO_MAX_DEG : 0; }
uint16_t estados_alinha_restante_s() {
  if (!alinhaAtivo || (int32_t)(alinhaFim - millis()) <= 0) return 0;
  return (uint16_t)((alinhaFim - millis() + 999) / 1000);
}

// Um passo do alinhamento, chamado a cada volta do loop em ESPERA. Só comanda giro (v = 0).
static void alinhaComeca(float w, uint16_t dur) {
  alinhaW = w; alinhaDur = dur; alinhaPulso = true; alinhaT = P.t_ms; alinhaPulsos++;
}
// Demonstração: o giro previsto do próximo pulso cabe no limite? Sempre cabe o que traz o robô de volta ao rumo inicial.
static bool alinhaCabe(float graus) {
  if (alinhaBusca || ALINHA_GIRO_MAX_DEG <= 0) return true;
  float g = cinematica_giro() - alinhaGiro0;
  return fabsf(g + graus) <= ALINHA_GIRO_MAX_DEG || fabsf(g + graus) < fabsf(g);
}
// Demonstração com ALINHA_SO_FRENTE: o oponente só conta se algum ToF da frente (FE, FC, FD) o vê agora e o ângulo
// estimado cai no campo deles. O que só um lateral ou um traseiro vê fica de fora, e o robô não gira para o lado nem
// para trás. A contagem de 5 s (alinhaBusca) e a luta continuam com todos os sensores.
static bool alinhaSoFrente() { return ALINHA_SO_FRENTE && !alinhaBusca; }
static uint16_t mascaraFrente() {
  uint16_t m = 0;
  for (uint8_t i = 0; i < N_TOF && i < 16; i++) if (abs(TOF[i].ang) <= ALINHA_SENSOR_FRENTE_DEG) m |= (uint16_t)(1u << i);
  return m;
}
static void alinhaPasso() {
  if ((int32_t)(P.t_ms - alinhaFim) >= 0) {
    alinhaAtivo = false; alinhaOk = false; alinhaFase = 0; alinhaPulso = false;
    cinematica_para();
    Log.println(F("# alinha: tempo esgotado"));
    return;
  }
  const float e = P.op.angulo;
  const bool ve = P.op.visto && (!alinhaSoFrente() || ((P.op.mascara & mascaraFrente()) && fabsf(e) <= ALINHA_FRENTE_MAX_DEG));
  if (ve) { alinhaErro = e; alinhaTVe = marca_ms(P.t_ms); }
  // tempo sem ver o oponente: na demonstração só pela frente, senão o que o rastreador diz
  const uint32_t semVer = alinhaSoFrente() ? (alinhaTVe ? P.t_ms - alinhaTVe : 99999u) : P.op.ms_sem_ver;
  if (alinhaPulso) {
    // o pulso acaba no tempo, ou na hora quando o oponente já está no centro ou o giro passou dele
    bool fim = P.t_ms - alinhaT >= alinhaDur;
    if (ve && (fabsf(e) <= ALINHA_TOL_DEG || (alinhaW > 0 ? e < 0 : e > 0))) fim = true;
    if (!fim) { cinematica_comanda(0, alinhaW); return; }
    alinhaPulso = false; alinhaT = P.t_ms;
  }
  cinematica_para();                                   // pausa: parado, os ToF medem sem o robô girando
  if (P.t_ms - alinhaT < ALINHA_PAUSA_MS) { alinhaFase = alinhaOk ? 3 : (ve ? 2 : 1); return; }

  if (alinhaOk) {                                      // alinhado: só sai com folga (histerese) ou oponente sumido
    bool saiu = ve ? fabsf(e) > ALINHA_TOL_DEG * ALINHA_SAI_FATOR : semVer > ALINHA_PERDE_MS;
    if (!saiu) { alinhaFase = 3; return; }
    alinhaOk = false; alinhaDentro = 0; alinhaCruzou = 0; alinhaUltSinal = 0;
    Log.println(F("# alinha: o oponente saiu do alinhamento, voltando a girar"));
  }
  if (ve && fabsf(e) <= ALINHA_TOL_DEG) {              // dentro da tolerância: confirma por ALINHA_SEGURA_MS
    if (!alinhaDentro) alinhaDentro = marca_ms(P.t_ms);
    if (P.t_ms - alinhaDentro >= ALINHA_SEGURA_MS) {
      alinhaOk = true; alinhaFase = 3;
      Log.printf("# alinha: ALINHADO (erro %.1f graus, oponente a %d mm, %u pulsos)\n", e, (int)P.op.dist_mm, (unsigned)alinhaPulsos);
    } else alinhaFase = 2;
    return;
  }
  alinhaDentro = 0;
  if (ve) {                                            // acerto: pulso proporcional ao erro, sem passar do ponto
    int8_t sinal = e > 0 ? 1 : -1;
    if (alinhaUltSinal != 0 && sinal != alinhaUltSinal) alinhaCruzou++; else alinhaCruzou = 0;
    alinhaUltSinal = sinal;
    if (alinhaCruzou >= 2 && fabsf(e) <= 2.5f * ALINHA_TOL_DEG) {   // as rodas não acertam mais fino que isso
      alinhaOk = true; alinhaFase = 3;
      Log.printf("# alinha: ALINHADO no melhor que as rodas acertam (erro %.1f graus, %u pulsos)\n", e, (unsigned)alinhaPulsos);
      return;
    }
    if (!alinhaCabe(sinal * ALINHA_FRACAO_PULSO * fabsf(e))) {      // oponente fora do que a demonstração acompanha: fica parado
      alinhaFase = 1;
      if (!alinhaLimiteAvisado) {
        alinhaLimiteAvisado = true;
        Log.printf("# alinha: o oponente esta alem de %d graus do rumo inicial; o robo fica parado no lugar\n", (int)ALINHA_GIRO_MAX_DEG);
      }
      return;
    }
    alinhaLimiteAvisado = false;
    float aw = constrain(ALINHA_K_DPS_GRAU * fabsf(e), (float)ALINHA_W_MIN_DPS, (float)ALINHA_W_MAX_DPS);
    int dur = (int)(1000.0f * ALINHA_FRACAO_PULSO * fabsf(e) / aw);
    alinhaComeca(sinal * aw, (uint16_t)constrain(dur, (int)ALINHA_PULSO_MIN_MS, (int)ALINHA_PULSO_MAX_MS));
    alinhaFase = 2;
    return;
  }
  // sem ver o oponente. Contagem de 5 s: busca em pulsos (com a estimativa do rastreador ainda boa, gira para ela; senão, para
  // o último lado visto). Demonstração: só segue a estimativa por ALINHA_SEGUE_MS depois de perdê-lo e, fora isso, fica parada
  // (a linha está ignorada e o robô não pode varrer a arena nem sair do lugar).
  alinhaFase = 1; alinhaUltSinal = 0; alinhaCruzou = 0;
  const bool estimaBoa = P.op.existe >= 0.5f && semVer < (alinhaBusca ? 1500u : (uint32_t)ALINHA_SEGUE_MS) && fabsf(e) > 1.0f &&
                         (!alinhaSoFrente() || fabsf(e) <= ALINHA_FRENTE_MAX_DEG);
  if (!alinhaBusca && !estimaBoa) return;
  int8_t sinal = estimaBoa ? (e > 0 ? 1 : -1) : (P.op.lado_ultimo != 0 ? P.op.lado_ultimo : 1);
  if (!alinhaCabe(sinal * ALINHA_BUSCA_W_DPS * ALINHA_BUSCA_PULSO_MS / 1000.0f)) return;
  alinhaComeca(sinal * (float)ALINHA_BUSCA_W_DPS, ALINHA_BUSCA_PULSO_MS);
}

// Contagem de 5 s com o ajuste "alinha" ligado: o mesmo alinhamento da demonstração (só gira, em pulsos), até a luta
// começar. Sem o ajuste, a contagem fica parada, como manda o regulamento da CoRA.
static void contagemAlinha() {
  if (!alinhaAtivo) {
    alinhaAtivo = true; alinhaOk = false; alinhaPulso = false; alinhaFase = 1;
    alinhaT = P.t_ms; alinhaFim = P.t_ms + (uint32_t)T_CONTAGEM_MS + 2000UL;
    alinhaDentro = 0; alinhaPulsos = 0; alinhaUltSinal = 0; alinhaCruzou = 0; alinhaErro = 0;
    alinhaBusca = true; alinhaGiro0 = cinematica_giro(); alinhaLimiteAvisado = false; alinhaTVe = 0;
    Log.println(F("# contagem: so gira ate ficar de frente para o oponente (ajuste alinha 0 deixa o robo parado)"));
  }
  alinhaPasso();
}
static void contagemFim() {
  alinhaAtivo = false; alinhaOk = false; alinhaFase = 0; alinhaPulso = false;
  cinematica_para();
}

// Mira no oponente. O giro é proporcional ao ângulo (K_MIRA graus/s por grau), limitado a
// GIRO_MIRA_MAX_DPS. Até ANG_MIRA_CURVA o robô também avança, com v = VEL_MAX.cos(ângulo), e o
// caminho vira uma curva para o oponente; mais aberto que isso, o robô só gira no eixo. Quando
// as duas coisas não cabem na velocidade das rodas, a cinemática corta o avanço e mantém o giro.
// No modo defensivo o robô nunca avança.
static void mira(float ang) {
  float w = constrain(K_MIRA * ang, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
#if MODO_DEFENSIVO
  cinematica_comanda(0, w);
#else
  float v = fabsf(ang) <= ANG_MIRA_CURVA ? VEL_MAX_MMS * cosf(ang * (float)DEG_TO_RAD) : 0;
  cinematica_comanda(v, w);
#endif
}

// Investida: o oponente vem rápido de frente. Nas três estratégias o robô recebe de frente e
// empurra com o torque todo, em vez de oferecer a lateral numa curva.
static bool investida() {
  return P.op.visto && P.op.aproximacao > APROX_RAPIDA_MMS && fabsf(P.op.angulo) <= APROX_RAPIDA_DEG;
}

// Localização conferida com a borda (pedido do Felipe, 30/10: na borda o robô às vezes virava para o lado errado e
// seguia pela faixa). A borda que acabou de aparecer diz de que lado o centro do dojô não pode estar: com a frente no
// branco o centro fica atrás, com a traseira no branco ele fica na frente, e com um lado no branco ele fica do outro
// lado. Se a localização diz o contrário, ela está errada (rodas que patinaram no empurrão, modelo das rodas diferente
// do robô), e o robô deixa de usá-la por ARENA_DUVIDA_MS: gira para longe da borda e procura como sem localização.
static uint32_t tArenaDuvida = 0;
static bool arenaOk() { return P.arena.confiavel && !(tArenaDuvida && P.t_ms - tArenaDuvida < ARENA_DUVIDA_MS); }
bool estados_arena_ok() { return arenaOk(); }
static void confereArena(bool frente, bool tras, int8_t lado) {
  if (!P.arena.confiavel) return;
  float a = P.arena.ang;
  const char* qual = nullptr;
  if (frente && !tras && fabsf(a) < 90 - ARENA_COERENCIA_DEG)       qual = "frente no branco e o centro na frente";
  else if (tras && !frente && fabsf(a) > 90 + ARENA_COERENCIA_DEG)  qual = "traseira no branco e o centro atras";
  else if (lado < 0 && a > ARENA_COERENCIA_DEG)                     qual = "lado esquerdo no branco e o centro na esquerda";
  else if (lado > 0 && a < -ARENA_COERENCIA_DEG)                    qual = "lado direito no branco e o centro na direita";
  if (!qual) return;
  if (!(tArenaDuvida && P.t_ms - tArenaDuvida < ARENA_DUVIDA_MS))
    Log.printf("# localizacao errada (%s, a %+.0f graus): giro e busca sem ela por %u ms\n", qual, a, (unsigned)ARENA_DUVIDA_MS);
  tArenaDuvida = marca_ms(P.t_ms);
}

// O flanco só vale na estratégia Flank, com o oponente visto longe o bastante e à frente, sem
// investida e depois de um tempo do último flanco. O lado é o que tem mais espaço até a borda;
// sem localização, o lado que pede menos giro.
static bool escolheLadoFlanco() {
  if (arenaOk()) {
    float le = arena_livre(P.op.angulo + FLANCO_DESVIO_DEG), ld = arena_livre(P.op.angulo - FLANCO_DESVIO_DEG);
    if (le < FLANCO_LIVRE_MIN_MM && ld < FLANCO_LIVRE_MIN_MM) return false;
    ladoFlanco = le >= ld ? 1 : -1;
  } else ladoFlanco = P.op.angulo >= 0 ? -1 : 1;
  return true;
}
static uint32_t tUltContato = 0;       // última vez com o oponente encostado na luta
static bool flancoDireto = false;      // Flank depois da abertura até a linha: sem arco até o primeiro contato
static bool podeFlanquear() {
  if (estrategia != FLANK || !P.op.visto || investida()) return false;
  if (flancoDireto) return false;
  // depois de encostar no oponente o Flank termina o empurrão como o Rush: um flanco novo só depois de
  // FLANCO_POS_CONTATO_MS sem contato (no robô, em 30/10, ele batia, recuava um pouco e saía girando para o lado)
  if (tUltContato && P.t_ms - tUltContato < FLANCO_POS_CONTATO_MS) return false;
  if (P.t_ms - tFimFlanco < 2000 && tFimFlanco) return false;
  float d = P.op.dist_mm > 0 ? P.op.dist_mm : P.rumo.dist_mm - OPONENTE_LADO_MM / 2;
  if (d < FLANCO_FECHA_MM + 60 || fabsf(P.op.angulo) > FLANCO_ABRE_DEG - 15) return false;
  return escolheLadoFlanco();
}

// O zigue-zague do Fan out no meio da luta (ZIG_NA_LUTA) vale com o oponente à vista, longe e na
// frente, sem investida e depois de um tempo do último.
static float distOponente() { return P.op.dist_mm > 0 ? P.op.dist_mm : P.rumo.dist_mm - OPONENTE_LADO_MM / 2; }
// Oponente sumido há pouco, com a caixa do rastreador ainda no mapa: o Flank e o Fan out seguem para a caixa
// (P.op.angulo continua sendo a melhor estimativa) por até MANOBRA_PERDE_MS, em vez de voltar para a busca.
static bool segueCaixa() {
  return !P.op.visto && P.rumo.modo == RUMO_PROVAVEL && P.op.ms_sem_ver <= MANOBRA_PERDE_MS;
}
static bool podeLeque() {
#if ZIG_NA_LUTA && ZIG_MODO < 3
  if (estrategia != FAN_OUT || !P.op.visto || investida()) return false;
  if (tFimLeque && P.t_ms - tFimLeque < 2000) return false;
  return distOponente() > ZIG_LUTA_MIN_MM && fabsf(P.op.angulo) <= ABERTURA_ANG_MAX_DEG;
#else
  return false;
#endif
}

// Oponente colado atrás (com 7 sensores ou com o 5t, que veem atrás): girar 180 graus na frente dele
// leva quase meio segundo e mostra a lateral, então o robô empurra de ré, com o mesmo torque.
static float erroRe() { float e = P.op.angulo - 180.0f; if (e < -180) e += 360; return e; }
// Trava da largada: nos primeiros LARGADA_SEM_RE_MS da luta, nada de ré fora da fuga da borda (config.h)
static uint32_t tLargada = 0;
static bool largadaSemRe() { return LARGADA_SEM_RE_MS > 0 && tLargada && P.t_ms - tLargada < LARGADA_SEM_RE_MS; }
bool estados_largada_sem_re() { return largadaSemRe(); }
// escala do zigue-zague do Fan out (ZIG_MODO 4): distância real / distância do modelo nas pernas (comando zig)
void  estados_zig_escala(float e) { if (e >= 0.3f && e <= 5.0f) zigEscala = e; }
float estados_zig_escala_atual()  { return zigEscala; }
// Tolerância do ângulo do ataque de ré: maior com o oponente colado (DIST_RE_PERTO_MM), porque o mapa põe o oponente
// colado em uns 140 graus (TE e TD virados 20 graus para fora)
static bool doisDeTras() {
  uint8_t n = 0, v = 0;
  for (uint8_t i = 0; i < N_TOF; i++)
    if (abs(TOF[i].ang) >= 140) { n++; if (P.op.mascara & (1u << i)) v++; }
  return n >= 2 && v >= 2;
}
static uint16_t colados(bool frente);
static float angRe() {
  // Encostado de lado na traseira (02/12: oponente atrás e um pouco para um lado), só um ToF de trás o vê; a leitura abaixo
  // do mínimo (colado) vale como os dois, porque o chão nunca dá essa leitura (o cone de trás só pega o chão a uns 11 cm)
  return P.rumo.dist_mm > 0 && P.rumo.dist_mm <= DIST_RE_PERTO_MM && (doisDeTras() || colados(false)) ? ANG_RE_PERTO_DEG : ANG_RE_DEG;
}
static bool atrasColado() {
  if (largadaSemRe()) return false;
  return P.op.visto && fabsf(erroRe()) <= angRe() && P.rumo.dist_mm > 0 && P.rumo.dist_mm <= DIST_RE_MM;
}

// ToF colados (leitura abaixo do mínimo) na frente ou atrás: oponente encostado naquele lado
static uint16_t colados(bool frente) {
  uint16_t m = 0;
  for (uint8_t i = 0; i < N_TOF; i++)
    if ((frente && abs(TOF[i].ang) <= 30) || (!frente && abs(TOF[i].ang) >= 140)) m |= (1u << i);
  return P.op.colados & m;
}

// Empurrão em contato: atacando (de frente ou de ré) com o oponente encostado no lado do ataque.
static bool empurrando() {
  if (est == ATAQUE) return P.op.contato || colados(true);
  if (est == ATAQUE_RE) return colados(false) || (atrasColado() && P.rumo.dist_mm <= OPONENTE_LADO_MM / 2 + CONTATO_MM + 20);
  return false;
}

// Giro preso: na mira com o oponente aberto (giro no eixo ou curva fechada), a cinemática estima
// que o robô girou GIRO_TRAVA_DEG em T_GIRO_TRAVA_MS e o ângulo do oponente melhorou menos que
// GIRO_TRAVA_GANHO_DEG. Com o oponente encostado na lateral, a quina dele segura a do robô e o
// giro não acontece; sem contato, o oponente que gira junto (ou foge girando) também aparece
// assim, e a manobra curta não atrapalha.
static bool giroPreso() {
  if ((est != MIRA && est != RASTREIO) || !P.op.visto || fabsf(P.op.angulo) <= ANG_MIRA_CURVA) { tGiroRef = 0; return false; }
  if (!tGiroRef) { tGiroRef = P.t_ms; angGiroRef = fabsf(P.op.angulo); giroRef = cinematica_giro(); return false; }
  if (P.t_ms - tGiroRef < T_GIRO_TRAVA_MS) return false;
  bool preso = fabsf(cinematica_giro() - giroRef) >= GIRO_TRAVA_DEG && angGiroRef - fabsf(P.op.angulo) < GIRO_TRAVA_GANHO_DEG;
  tGiroRef = P.t_ms; angGiroRef = fabsf(P.op.angulo); giroRef = cinematica_giro();
  return preso;
}

// Começo da manobra DESTRAVA. A quina do oponente segura a quina da frente do robô; uns 8 cm
// para trás ou para a frente já soltam as duas. Com espaço atrás (sem branco atrás há pouco, nenhuma
// ré anterior batendo na borda nos últimos 5 s e, com a localização confiável, mais de
// DESTRAVA_LIVRE_MM até a borda), o robô dá ré; sem espaço, avança reto, para dentro do dojô.
static void iniciaDestrava() {
  destravas++;
  ladoDestrava = P.op.angulo >= 0 ? 1 : -1;
  destravaComRe = !largadaSemRe() && !P.borda.tras && !oponente_borda_tras_recente() && !(tReBateu && P.t_ms - tReBateu < 5000) &&
                  (!arenaOk() || arena_livre(180) > DESTRAVA_LIVRE_MM);
  Log.printf("# giro preso pelo oponente a %+.0f graus: %s\n", P.op.angulo, destravaComRe ? "re curta" : "avanco curto");
  entra(DESTRAVA);
}

// Escolha de estado com o oponente visto (comum à busca, à mira e ao fim do giro da borda).
static void decideComOponente() {
  if (atrasColado())        entra(ATAQUE_RE);
  else if (podeFlanquear()) entra(FLANCO);
  else if (podeLeque())     entra(LEQUE);
  else if (P.op.centrado)   entra(ATAQUE);
  else                      entra(MIRA);
}

// Rastreio (DIP 4): a MIRA sempre, e o ATAQUE com o oponente longe, viram RASTREIO. O ataque passa direto quando o
// RASTREIO o liberou (rumo travado) e quando o oponente está encostado, colado na frente ou perto (RASTREIO_PERTO_MM).
static bool rastreioPerto() { return P.op.visto && distOponente() <= RASTREIO_PERTO_MM; }
static bool rastreioDesvia(Estado novo) {
  if (novo == MIRA) return true;
  if (rastreioLibera || P.op.contato || colados(true) || rastreioPerto()) return false;
  return true;
}
static bool freioRastreio(float dt) {           // true quando as duas rodas pararam (ou no tempo máximo)
#if RASTREIO_FREIO_MAX_MS <= 0
  (void)dt; return true;                         // sem contrapulso (desde 13/12)
#endif
  const float k = dt / (MOTOR_TAU_MS / 1000.0f + dt) / 2;
  float e = cinematica_roda_esq(), d = cinematica_roda_dir();
  bool freiaE = fabsf(e) > (VEL_MAX_MMS + fabsf(e)) * k, freiaD = fabsf(d) > (VEL_MAX_MMS + fabsf(d)) * k;
  if ((!freiaE && !freiaD) || (int32_t)(P.t_ms - tRtFreio) >= (int32_t)RASTREIO_FREIO_MAX_MS) return true;
  float ae = freiaE ? -copysignf(VEL_MAX_MMS / 2, e) : 0;
  float ad = freiaD ? -copysignf(VEL_MAX_MMS / 2, d) : 0;
  cinematica_comanda((ae + ad) / 2, (ad - ae) / BITOLA_MM * (float)RAD_TO_DEG, PERFIL_BORDA);
  return false;
}
// Corte do ataque no rastreio: contrapulso em cada roda até ela parar (como no zigue-zague do Fan out), já nesta volta,
// e volta ao RASTREIO, que mira de novo parado.
static void cortaAtaque(const char* porque, float dt) {
  rtCortes++;
  Log.printf("# rastreio: ataque cortado (%s), oponente a %+.0f graus%s\n", porque, P.op.angulo, P.op.visto ? "" : " (estimado)");
  entra(RASTREIO);
#if RASTREIO_FREIO_MAX_MS > 0
  rtFreio = true; tRtFreio = marca_ms(P.t_ms);
  if (freioRastreio(dt)) rtFreio = false;
#else
  (void)dt;                                     // desde 13/12 o corte só para: o RASTREIO segue com o robô parando
#endif
}

// Abertura: o que cada estratégia faz quando os 5 s acabam com o oponente à vista (config.h).
static void abertura() {
  bool naFrente = fabsf(P.op.angulo) <= ABERTURA_ANG_MAX_DEG && !atrasColado();
  if (estrategia == FLANK && naFrente && escolheLadoFlanco()) { entra(FLANCO); aberturaFlanco = true; }
  else if (estrategia == FAN_OUT && naFrente)                entra(LEQUE);
  else                                                       decideComOponente();
}

// Tamanho do giro depois da borda. Com a localização confiável o robô gira até ficar de frente
// para o centro do dojô; sem ela, depois de uma batida de frente com os dois sensores da frente, gira 180 graus menos
// o ângulo da batida (ANG_GIRO_FRENTE no config.h), e nos outros casos ANG_GIRO_BORDA para longe do lado da borda.
static void preparaGiro() {
  bool deFrente = est == RECUO && (toqueFrente & 3) == 3;
  if (arenaOk()) { alvoGiro = P.arena.ang; return; }
  if (deFrente) {
    // ângulo da batida: o segundo sensor andou d a mais que o primeiro até a faixa, numa largura w entre os dois
    float w = 0;
    for (uint8_t i = 0; i < N_BORDA; i++) for (uint8_t j = 0; j < N_BORDA; j++)
      if (BORDA[i].frente && BORDA[j].frente && BORDA[i].lado < 0 && BORDA[j].lado > 0) w = fabsf((float)(borda_y(i) - borda_y(j)));
    float d = distToque2 - distToque1;
    float a = (w > 1 && d > 0) ? atan2f(d, w) * (float)RAD_TO_DEG : 0;
    if (a > 180 - ANG_GIRO_BORDA) a = 180 - ANG_GIRO_BORDA;   // batida muito torta: no mínimo o giro de um sensor só
    // o primeiro a tocar diz de que lado está a borda; o robô gira para o outro (empate: lado do último oponente)
    int8_t sentido = ladoBorda != 0 ? ladoBorda : (P.op.lado_ultimo != 0 ? P.op.lado_ultimo : 1);
    alvoGiro = sentido * ((float)ANG_GIRO_FRENTE - a);
    return;
  }
  int8_t sentido = ladoBorda != 0 ? ladoBorda : (P.op.lado_ultimo != 0 ? P.op.lado_ultimo : 1);
  alvoGiro = sentido * (float)ANG_GIRO_BORDA;
}

// Fim da fuga da borda: o robô nunca para sozinho (só o botão de início, o stop ou o go o levam à ESPERA); depois da fuga, procura.
static void fimDaFuga() { entra(BUSCA); }

// Saída para dentro (pedido do Felipe, 10/11): fuga feita e oponente fora de vista. O robô estava começando a busca a
// poucos centímetros da faixa, e a varredura girando no eixo levava os sensores de linha de volta ao branco. Antes de
// procurar, ele avança BORDA_SAIDA_MM de frente: depois do giro da fuga a frente aponta para dentro do dojô, o lado com
// mais pista livre. O avanço é uma fase do AVANCO_BORDA (saidaDentro), nas três estratégias.
static void saiParaDentro() {
#if BORDA_SAIDA_MM > 0
  entra(AVANCO_BORDA);
  saidaDentro = true; distSaida0 = cinematica_dist(); tSaida = P.t_ms;
  Log.printf("# borda: fuga feita sem o oponente a vista: avanco de %d mm para dentro do dojo antes da busca\n", (int)BORDA_SAIDA_MM);
  return;
#else
  fimDaFuga();
#endif
}

// Posição dos sensores de linha da frente (esquerda e direita), para a reta da faixa na memória da borda.
static void sensoresFrente(float& xl, float& yl, float& xr, float& yr) {
  xl = xr = 90; yl = 60; yr = -60;
  for (uint8_t i = 0; i < N_BORDA; i++) {
    if (!BORDA[i].frente) continue;
    if (BORDA[i].lado < 0) { xl = borda_x(i); yl = borda_y(i); } else { xr = borda_x(i); yr = borda_y(i); }
  }
}
// Reta da faixa da batida de frente para a memória da borda (oponente.cpp). m: sensores que tocaram primeiro (bit 0
// esquerda, bit 1 direita); d: quanto o robô andou até o segundo tocar (< 0 quando ainda não tocou).
static void memoriaBorda(uint8_t m, float d, bool nova) {
  float xl, yl, xr, yr; sensoresFrente(xl, yl, xr, yr);
  float nx = 1, ny = 0, L = (xl + xr) / 2;
  if (m != 3 && d < 0) {                       // um sensor só: reta inclinada para o lado dele, passando por ele
    float a = BORDA_MEM_ANG_UM_DEG * (float)DEG_TO_RAD;
    bool esq = m & 1;
    nx = cosf(a); ny = esq ? sinf(a) : -sinf(a);
    L = esq ? nx * xl + ny * yl : nx * xr + ny * yr;
  } else if (m != 3) {                         // o segundo tocou depois de d mm: a reta passa pelos dois pontos
    float ax = (m & 1) ? xl : xr, ay = (m & 1) ? yl : yr;
    float bx = ((m & 1) ? xr : xl) + d, by = (m & 1) ? yr : yl;
    nx = -(by - ay); ny = bx - ax;
    if (nx < 0) { nx = -nx; ny = -ny; }
    float k = sqrtf(nx * nx + ny * ny);
    if (k < 1) { nx = 1; ny = 0; } else { nx /= k; ny /= k; }
    L = nx * ax + ny * ay;
  }
  if (nova) oponente_borda_frente(nx, ny, L); else oponente_borda_frente_reta(nx, ny, L);
}

// Sensores da frente no branco agora (bit 0 esquerda, bit 1 direita), pela máscara da borda confirmada.
static uint8_t frenteNoBranco() {
  uint8_t m = 0;
  for (uint8_t i = 0; i < N_BORDA; i++)
    if ((P.borda.mascara & (1u << i)) && BORDA[i].frente) m |= BORDA[i].lado < 0 ? 1 : 2;
  if (!P.borda.mascara && P.borda.frente) m = P.borda.lado < 0 ? 1 : (P.borda.lado > 0 ? 2 : 3);
  return m;
}

// Fuga da borda. Cada sensor confirmado no branco diz de que lado está a borda:
//   - só frente: RECUO; só trás: AVANCO_BORDA (nunca um giro para trás, porque atrás da faixa
//     não existe oponente para procurar);
//   - um lado inteiro (frente e trás do mesmo lado): SAIDA_LATERAL, uma curva para dentro com a
//     roda de dentro parada, que é o movimento que menos joga o canto de trás para fora;
//   - frente e trás em lados opostos (robô atravessado na faixa): giro direto para o centro.
static void decideFuga() {
  saidaDentro = false;                   // borda no meio da saída para dentro: fuga normal
  bool fe = false, fd = false, te = false, td = false;
  for (uint8_t i = 0; i < N_BORDA; i++) {
    if (!(P.borda.mascara & (1u << i))) continue;
    if (BORDA[i].frente) { if (BORDA[i].lado < 0) fe = true; else fd = true; }
    else                 { if (BORDA[i].lado < 0) te = true; else td = true; }
  }
  if (!P.borda.mascara) {                // sem máscara (não deveria acontecer): valem os resumos
    fe = P.borda.frente && P.borda.lado <= 0; fd = P.borda.frente && P.borda.lado >= 0;
    te = P.borda.tras && P.borda.lado <= 0;   td = P.borda.tras && P.borda.lado >= 0;
  }
  ladoBorda = P.borda.lado;
  bool frente = fe || fd, tras = te || td;
  confereArena(frente && !((fe && te && !fd && !td) || (fd && td && !fe && !te)), tras && !((fe && te && !fd && !td) || (fd && td && !fe && !te)),
               (fe && te && !fd && !td) ? -1 : ((fd && td && !fe && !te) ? 1 : 0));
  if ((fe && te && !fd && !td) || (fd && td && !fe && !te)) { ladoBorda = fe ? -1 : 1; entra(SAIDA_LATERAL); }
  else if (frente && tras)                                  { entra(GIRO_BORDA); preparaGiro(); }
  else if (frente) {
    if (est != RECUO) {                                        // batida nova: os toques começam a contar aqui
      toqueFrente = 0; frenteLimpa = false;
      distToque1 = distToque2 = cinematica_dist();
    }
    uint8_t m = frenteNoBranco();
    if (m == 3 && toqueFrente == 0) ladoBorda = 0;             // os dois juntos: borda de frente
    if (est != RECUO && m) memoriaBorda(m, -1, true);          // a faixa fica guardada: o que estiver além dela é de fora
    toqueFrente |= m;
    entra(RECUO);
  }
  else                                                      entra(AVANCO_BORDA);
}

// Busca. Com a caixa do rastreador no mapa (oponente que sumiu dos sensores há pouco), o robô vai
// até ela. Sem caixa e longe do centro (pela localização), volta para o meio procurando no
// caminho. Sem pista nenhuma, a varredura com os ToF da frente vai de um lado para o outro em volta
// da frente de quando ela começou (busca() abaixo); Rush e Flank varrem girando no eixo, e o Fan
// out avança devagar.
// Dojô vazio: muito tempo sem ver, uma volta inteira sem achar e o rastreador sem pista (com histerese para sair).
static bool dojoVazio() {
  if (!VIGIA_DOJO_VAZIO || P.op.visto || P.rumo.modo != RUMO_PROCURAR) return false;
  if (P.op.existe >= (vigiaLigada ? VIGIA_EXISTE_SAI : VIGIA_EXISTE_ENTRA)) return false;
  if (vigiaLigada) return true;
  return P.t_ms - tUltVistoLuta >= VIGIA_SEM_VER_MS && giroSemVer >= VIGIA_VARREDURA_DEG;
}
static void saiVigia(const char* motivo) {
  if (!vigiaLigada) return;
  vigiaLigada = false; vigiaPulso = false;
  Log.printf("# vigia: fim (%s)\n", motivo);
}
// Parado no lugar; só o cone da frente varre um setor em volta do rumo em que a vigia começou: pulsos curtos de
// VIGIA_PULSO_DEG, VIGIA_LADO_PULSOS para a esquerda, depois o dobro para a direita, o dobro para a esquerda...
static void vigia() {
  if (!vigiaLigada) {
    vigiaLigada = true; vigiaPulso = false; tVigia = P.t_ms; vigiaPulsos = 0;
    vigiaCentro = cinematica_giro(); vigiaPos = 0; vigiaSentido = 1;     // começa para a esquerda
    Log.printf("# vigia: %u s sem ver o oponente e uma volta inteira sem achar; parado no lugar, varrendo +-%d graus com a frente\n",
               (unsigned)((P.t_ms - tUltVistoLuta) / 1000), (int)(VIGIA_LADO_PULSOS * VIGIA_PULSO_DEG));
  }
  if (!vigiaPulso) {
    cinematica_comanda(0, 0);                    // parado (rampa normal; abaixo de 2 mm/s as rodas ficam sem tensão)
    if (P.t_ms - tVigia < VIGIA_PAUSA_MS) return;
    // ponta do setor: pela contagem de pulsos ou pelo giro estimado (o que chegar primeiro), troca o sentido
    const float lado = (float)(VIGIA_LADO_PULSOS * VIGIA_PULSO_DEG);
    const float rel = cinematica_giro() - vigiaCentro;
    if (vigiaSentido > 0 && (vigiaPos >= VIGIA_LADO_PULSOS || rel >= lado - VIGIA_PULSO_DEG / 2)) vigiaSentido = -1;
    else if (vigiaSentido < 0 && (vigiaPos <= -VIGIA_LADO_PULSOS || rel <= -lado + VIGIA_PULSO_DEG / 2)) vigiaSentido = 1;
    vigiaPulso = true; tVigia = P.t_ms; vigiaGiro0 = cinematica_giro(); vigiaPulsos++; vigiaPos += vigiaSentido;
  }
  cinematica_comanda(0, vigiaSentido * (float)VIGIA_GIRO_DPS);
  if (fabsf(cinematica_giro() - vigiaGiro0) >= VIGIA_PULSO_DEG || P.t_ms - tVigia >= VIGIA_PULSO_MAX_MS) {
    vigiaPulso = false; tVigia = P.t_ms;
  }
}

bool estados_vigia() { return est == BUSCA && vigiaLigada; }

static void busca() {
  if (dojoVazio()) { vigia(); return; }
  if (vigiaLigada) { saiVigia("o rastreador voltou a achar o oponente"); buscaAvanca = false; tBusca = P.t_ms; }
#if MODO_DEFENSIVO
  cinematica_comanda(0, (P.rumo.angulo >= 0 ? 1 : -1) * GIRO_BUSCA_DPS);   // +1 gira para a esquerda, -1 para a direita
  return;
#endif
  bool semCaixa = tBuscaSemCaixa && P.t_ms - tBuscaSemCaixa < FLANCO_SEM_CAIXA_MS;
  if (P.rumo.modo == RUMO_PROVAVEL && !semCaixa) {
    // O mapa ainda sabe onde o oponente deve estar (a caixa do painel), sem sensor confirmando agora: o robô vai até
    // a caixa com a curva da mira (giro proporcional ao ângulo). Antes o giro era cheio até 12 graus, e no robô o vai e
    // vem do giro, com o atraso do rastreador, fazia o robô passar da caixa para um lado e para o outro.
    float a = P.rumo.angulo;
    float w = constrain(K_MIRA * a, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
    float v = fabsf(a) <= BUSCA_CAIXA_DEG ? VEL_BUSCA_MMS * cosf(a * (float)DEG_TO_RAD) : 0;
    cinematica_comanda(v, w);
    buscaNova = true;
    return;
  }
  if (arenaOk() && P.arena.dist > RETORNO_DIST_MM) {   // volta ao centro do dojô
    float a = P.arena.ang;
    float w = constrain(K_MIRA * a, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
    float v = fabsf(a) <= 60 ? VEL_RETORNO_MMS * cosf(a * (float)DEG_TO_RAD) : 0;
    cinematica_comanda(v, w);
    buscaNova = true;
    return;
  }
  // Sem pista nenhuma (nem sensor, nem caixa no mapa): varredura de um lado para o outro com os ToF da frente (os que
  // enxergam mais longe), BUSCA_VARRE_DEG para cada lado do rumo central (buscaComeca acima), invertendo o sentido nas
  // pontas, e um avanço de T_BUSCA_AVANCO_MS de frente para o rumo central depois de cada ida e volta, que muda o ponto
  // de vista (pedido do Felipe, 30/10). O Fan out avança devagar durante a varredura.
  if (buscaNova) buscaComeca();
  if (buscaVolta) {
    // volta inteira no eixo (pedido do Felipe, 31/10): depois de BUSCA_PONTAS_VOLTA pontas da varredura sem achar nada,
    // o robô gira 360 graus para os sensores da frente passarem pelas costas, onde o par de trás só vê até 22 cm
    if (fabsf(cinematica_giro() - buscaVoltaMarco) < 360.0f) { cinematica_comanda(0, buscaSentido0 * GIRO_BUSCA_DPS); return; }
    buscaNova = true;
    buscaComeca();
  }
  float rel = cinematica_giro() - buscaCentro;
  int8_t s0 = fanSentido;
  if (rel * s0 >= BUSCA_VARRE_DEG) { fanSentido = -s0; buscaVoltas++; buscaPontas++; }
  // ida e volta feita: o avanço sai quando a frente passa de novo pelo rumo central, e não na ponta da varredura,
  // que pode estar virada para a borda; depois de BUSCA_PONTAS_VOLTA pontas, no lugar do avanço vem a volta inteira
  if (buscaVoltas >= 2 && buscaRelAnt * rel <= 0 && fanSentido == buscaSentido0) {
    buscaVoltas = 0;
    if (buscaPontas >= BUSCA_PONTAS_VOLTA) { buscaVolta = true; buscaVoltaMarco = cinematica_giro(); buscaRelAnt = rel; return; }
    buscaAvanca = true; tBusca = P.t_ms;
  }
  buscaRelAnt = rel;
  bool espaco = !arenaOk() || arena_livre(0) > FAN_LIVRE_MIN_MM;
  if (buscaAvanca) {                             // avanço curto de reajuste de posição
    if (espaco && P.t_ms - tBusca < T_BUSCA_AVANCO_MS) { cinematica_comanda(VEL_BUSCA_MMS, 0); return; }
    buscaAvanca = false;
  }
  if (estrategia == FAN_OUT) cinematica_comanda(espaco ? FAN_VEL_MMS : 0, fanSentido * FAN_GIRO_DPS);
  else                       cinematica_comanda(0, fanSentido * GIRO_BUSCA_DPS);
}

// Flanco: o rumo pedido é o ângulo do oponente mais FLANCO_DESVIO_DEG para o lado escolhido. Com
// o desvio constante, o caminho vira uma espiral que fecha na lateral do oponente; perto dele,
// ou com ele aberto demais, o robô ataca direto.
#if FLANCO_LARGADA_LINHA
// Abertura do Flank até a linha (FLANCO_LARGADA_LINHA, config.h): curva de saída, reta até a faixa, ré curta para sair
// dela, giro parado até ficar perpendicular à borda com a frente para dentro (de frente para o centro do dojô), varredura
// com os ToF da frente e ataque com tudo no oponente achado.
static float    flAlvo = 0;             // giro que põe a frente para o centro do dojô (perpendicular à borda, para dentro)
static int8_t   flVarreSentido = 1;     // primeiro lado da varredura, de frente para o centro
static uint8_t  flVarreEtapa = 0;       // 0: indo para o primeiro lado; 1: voltando para o outro
static bool     flViu = false;          // oponente já visto no giro da linha (Log)
// voltaCentro: giro que põe a frente de novo para o centro do dojô (graus, positivo para a esquerda)
static void flancoNaoAchou(const char* motivo, float voltaCentro) {
  tBuscaSemCaixa = marca_ms(P.t_ms);
#if BORDA_SAIDA_MM > 0
  // o robô está na faixa: a frente volta para o centro do dojô e ele sai para dentro antes de procurar
  Log.printf("# flanco: oponente nao achado (%s): frente para o centro (%+.0f graus) e avanco para dentro antes da busca\n",
             motivo, voltaCentro);
  if (fabsf(voltaCentro) > BORDA_SAIDA_ALINHA_DEG) { entra(GIRO_BORDA); alvoGiro = voltaCentro; }
  else saiParaDentro();
#else
  (void)voltaCentro;
  Log.printf("# flanco: oponente nao achado (%s): busca no lugar\n", motivo);
  entra(BUSCA);
#endif
}
// Primeiro lado da varredura: o do mapa, com o oponente na metade da frente (os dois lados são varridos de qualquer
// jeito, e o mapa só muda a ordem); sem isso, o lado de dentro da curva de saída.
static int8_t primeiroLado() {
  if (P.op.existe > 0 && fabsf(P.op.angulo) < 90 && fabsf(P.op.angulo) > 1) return P.op.angulo > 0 ? 1 : -1;
  return -ladoFlanco;
}
static void flancoLinha() {
  uint32_t tf = P.t_ms - tFl;
  if (P.op.contato && flFase != FL_RECUA) { entra(ATAQUE); return; }   // o oponente encostou na frente: empurrão
  if (flFase == FL_ABRE) {
    if (fabsf(cinematica_giro() - flMarco) < flAbreDeg && tf < FLANCO_LARGADA_ABRE_MS) {
      cinematica_comanda(VEL_MAX_MMS / 2, ladoFlanco * VEL_MAX_MMS / BITOLA_MM * (float)RAD_TO_DEG);
      return;
    }
    flFase = FL_RETA; tFl = P.t_ms; tf = 0;
  }
  if (flFase == FL_RETA) {
    if (tf < FLANCO_LARGADA_RETA_MS) { cinematica_comanda(VEL_MAX_MMS, 0); return; }
    Log.println(F("# flanco: reta sem achar a linha no tempo maximo: varredura daqui"));
    flFase = FL_MIRA; tFl = P.t_ms; tf = 0; flMarco = cinematica_giro(); flViu = false;
    flVarreEtapa = 0; flVarreSentido = primeiroLado();
  }
  if (flFase == FL_RECUA) {
    // freio com ré só até a frente sair do branco (mais FLANCO_LINHA_RE_MM, 0 de fábrica desde 05/11: o recuo de 5 cm
    // atrapalhava o giro), para o giro não começar com a frente na faixa
    if (P.borda.frente) flMarco = cinematica_dist();
    if ((P.borda.frente || flMarco - cinematica_dist() < FLANCO_LINHA_RE_MM) && tf < FLANCO_LINHA_RE_MAX_MS) {
      cinematica_comanda(-VEL_MAX_MMS, 0, PERFIL_BORDA);
      return;
    }
    // Giro sempre para dentro, o lado contrário ao da curva de saída (Felipe, 05/11), até a frente ficar para o centro do
    // dojô: o tamanho vem da localização quando ela concorda com o lado; sem ela, ANG_GIRO_BORDA (135 graus). Com a
    // localização, o giro é a direção do centro do dojô (P.arena.ang), que depende da largada e de FLANCO_LARGADA_ABRE_DEG.
    bool loc = arenaOk() && P.arena.ang * -ladoFlanco > 45;
    float tam = loc ? constrain(fabsf(P.arena.ang), 45.0f, 180.0f) : (float)ANG_GIRO_BORDA;
    flAlvo = -ladoFlanco * tam;
    (void)flLadoLinha;
    Log.printf("# flanco: re feita; giro de %+.0f graus para ficar de frente para o centro (%s)\n", flAlvo,
               loc ? "localizacao" : "sensor da linha");
    flFase = FL_ALINHA; tFl = P.t_ms; tf = 0; flMarco = cinematica_giro(); flViu = false;
  }
  // Oponente confirmado por algum sensor, no giro ou na varredura: giro parado até ele ficar na frente e ataque reto
  // com tudo (a mira normal do Flank abriria um arco). O mapa sem o oponente à vista fica de fora: o mapa velho já levou
  // o robô a procurar atrás, longe do oponente.
  if (P.op.visto) {
    if (!flViu) {
      flViu = true;
      Log.printf("# flanco: oponente visto a %+.0f graus no %s, %u ms depois da linha\n", P.op.angulo,
                 flFase == FL_ALINHA ? "giro para dentro" : "varredura", (unsigned)(P.t_ms - tFlLinha));
    }
    if (fabsf(P.op.angulo) <= FLANCO_MIRA_TOL_DEG || P.op.centrado) {
      Log.printf("# flanco: oponente na frente (%+.0f graus): ataque\n", P.op.angulo);
      entra(ATAQUE);
      return;
    }
    if (tf >= FLANCO_MIRA_MAX_MS) { entra(MIRA); return; }
    cinematica_comanda(0, constrain(K_MIRA * P.op.angulo, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS));
    return;
  }
  if (tf >= FLANCO_MIRA_MAX_MS) {
    float rel = cinematica_giro() - flMarco;
    flancoNaoAchou("tempo maximo do giro na linha", flFase == FL_ALINHA ? flAlvo - rel : -rel);
    return;
  }
  if (flFase == FL_ALINHA) {
    float falta = flAlvo - (cinematica_giro() - flMarco);
    if (fabsf(falta) > FLANCO_ALINHA_TOL_DEG) {
      cinematica_comanda(0, constrain(K_MIRA * falta, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS));
      return;
    }
    // de frente para o centro: o dojô inteiro fica a até 90 graus da frente, e a varredura cobre os vãos entre os ToF
    Log.printf("# flanco: de frente para o centro em %u ms: varredura de %d graus para cada lado\n", (unsigned)tf, FLANCO_VARRE_LADO_DEG);
    flFase = FL_MIRA; flMarco = cinematica_giro(); flVarreEtapa = 0;
    flVarreSentido = primeiroLado();
  }
  // varredura em volta da direção do centro: primeiro para o lado do mapa, depois para o outro
  float rel = cinematica_giro() - flMarco;
  int8_t sentido = flVarreEtapa == 0 ? flVarreSentido : -flVarreSentido;
  if (sentido * rel >= FLANCO_VARRE_LADO_DEG) {
    if (++flVarreEtapa >= 2) { flancoNaoAchou("varredura de frente para o centro", -rel); return; }
    sentido = -sentido;
  }
  cinematica_comanda(0, sentido * (float)FLANCO_VARRE_DPS);
}
#endif

static void flanco(uint32_t t) {
#if FLANCO_LARGADA_LINHA
  if (aberturaFlanco) { flancoLinha(); return; }
#endif
  float d = distOponente();
  // na abertura o arco segue mesmo com o oponente vindo rápido; perto dele (FLANCO_FECHA_MM), a mira vira o robô para a
  // lateral dele e o ataque entra
  bool fim = aberturaFlanco
      ? (P.op.contato || d <= FLANCO_FECHA_MM || fabsf(P.op.angulo) >= FLANCO_ABRE_DEG || t >= T_ABERTURA_FLANCO_MS)
      : (d <= FLANCO_FECHA_MM || fabsf(P.op.angulo) >= FLANCO_ABRE_DEG || t >= T_FLANCO_MAX_MS || investida());
  if (fim) {
    if (P.op.centrado) entra(ATAQUE); else entra(MIRA);
    return;
  }
  float alvo = P.op.angulo + ladoFlanco * (aberturaFlanco ? ABERTURA_FLANCO_DEG : FLANCO_DESVIO_DEG);
  float w = constrain(K_MIRA * alvo, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
  float c = cosf(alvo * (float)DEG_TO_RAD);
  cinematica_comanda(VEL_MAX_MMS * (c > 0.35f ? c : 0.35f), w);
}

// Fan out: zigue-zague (estado LEQUE), a abertura preferida do autor do Sumo Robot Blackbook (capítulo 11), no
// formato do código da placa dele (JSumo Genesis 2): pivô para um lado da linha até o oponente, contrapulso, reta
// curta, contrapulso, pivô para o outro lado, contrapulso, reta mais longa, contrapulso. Cada primitiva roda com as
// rodas em 100% (PERFIL_BORDA). O livro manda medir as primitivas (quanto o robô anda e gira em tanto tempo, o
// comando mov) e montar a tática com elas; aqui o modelo da cinemática é essa medida, e cada primitiva termina pelo
// ângulo ou pela distância estimada, e não por um tempo fixo que muda com a bateria. O fim de cada primitiva desconta
// o que o robô ainda gira ou anda no contrapulso, para o ângulo e a distância caírem no alvo. O segundo pivô é medido
// a partir de onde o oponente está agora (ele pode ter andado). Os sensores são lidos o tempo todo (capítulo 10):
// oponente encostado ou centrado perto vira ataque na hora, colado atrás vira ataque de ré, e a borda (decideFuga)
// vem antes de tudo, como em qualquer estado. No fim, a escolha normal: sensor de lado gira, sensor da frente avança.
// Este texto descreve os modos 1 e 2 (ZIG_MODO, config.h; o 2 usa pernas fechadas no lugar das primitivas). O modo 3, o
// padrão, faz o zigue-zague em volta da linha de largada (ela vai até o oponente visto na largada a até ZIG_REF_MAX_DEG
// da frente) com as pernas inteiras, sem olhar o oponente: só o contato, um ToF colado na frente ou uma medida a até
// ZIG_PERTO_MM encerram antes (z3Acompanha e leque, abaixo).
enum : uint8_t { ZIG_GIRO1, ZIG_FREIO1, ZIG_RETA1, ZIG_FREIO2, ZIG_GIRO2, ZIG_FREIO3, ZIG_RETA2, ZIG_FREIO4, ZIG_FIM };
// fases do ZIG_MODO 3, repetidas a cada perna: pivô para a diagonal, contrapulso, reta até o lado, contrapulso
enum : uint8_t { Z3_GIRO, Z3_FREIO_G, Z3_RETA, Z3_FREIO_R };

#if ZIG_MODO == 1 || ZIG_MODO >= 3
// Quanto a roda ainda anda (mm) do começo do contrapulso até parar, saindo de v0 com a tensão toda ao contrário. No
// modelo da cinemática (atraso MOTOR_TAU_MS, regime VEL_MAX_MMS), v(t) = -Vm + (v0 + Vm) e^(-t/tau), e a integral até
// v = 0 dá tau (v0 - Vm ln(1 + v0/Vm)): uns 9 mm saindo da velocidade máxima.
static float sobraFreio(float v0) {
#if ZIG_FREIO_MAX_MS > 0
  v0 = fabsf(v0);
  return MOTOR_TAU_MS / 1000.0f * (v0 - VEL_MAX_MMS * logf(1.0f + v0 / VEL_MAX_MMS));
#else
  (void)v0;
  return 0;
#endif
}
#endif

static void zigInicia() {
#if ZIG_LADO == 0
  // sorteado: o fim dos 5 s cai num microssegundo qualquer, e o ruído do ângulo medido mistura mais
  zigLado = (((micros() >> 4) ^ (uint32_t)lroundf(fabsf(P.op.angulo) * 64)) & 1) ? 1 : -1;
#elif ZIG_LADO == 2
  zigLado = P.op.angulo >= 0 ? -1 : 1;                     // primeiro para longe do lado em que o oponente está
#elif ZIG_LADO == 3
  zigLado = P.op.angulo >= 0 ? 1 : -1;                     // primeiro para o lado em que o oponente está
#else
  zigLado = ZIG_LADO > 0 ? 1 : -1;
#endif
#if ZIG_MODO >= 3
#if ZIG_MODO == 4
  // o oponente visto na metade da frente (o rastreador já o acompanha desde a contagem): primeiro o giro parado até ele
  // ficar reto na frente, e a linha do zigue-zague vai até ele; sem ele, a linha é o rumo da largada
  bool usaOp = P.op.visto && fabsf(P.op.angulo) <= ZIG4_ALINHA_MAX_DEG;
  z4Segue = usaOp; z4Alinha = usaOp && fabsf(P.op.angulo) > ZIG4_ALINHA_TOL_DEG;
  tZ4Visto = usaOp ? marca_ms(P.t_ms) : 0; tZ4Chegou = 0; z4Final = false;
  z4PernaMm = ZIG4_PERNA_MM; z4DiagDeg = ZIG4_DIAG_DEG; z4MiraPernas = ZIG4_MIRA_PERNAS; z4Mirou = false;
  if (usaOp) z4PernaPelaDistancia();
#else
  // a linha de largada: o robô larga de frente para o adversário, então o rumo atual; com o oponente visto quase na
  // frente, a linha até ele (uma medida só, na largada: o rumo das pernas não acompanha o ângulo medido depois)
  bool usaOp = P.op.visto && fabsf(P.op.angulo) <= ZIG_REF_MAX_DEG;
#endif
  z3Ref = cinematica_giro() + (usaOp ? P.op.angulo : 0);
  z3X = z3Y = z3YMax = 0; z3DistAnt = cinematica_dist(); z3Pernas = z3Viradas = 0; z3Fim = nullptr;
  z3FimDist = -1; tZ3Frente = 0;
  z3Perna = zigLado;
  z3Rumo = z3Ref + z3Perna * Z3_DIAG_DEG;
#if ZIG_MODO == 4
  if (z4Alinha) z3Rumo = z3Ref;                  // o primeiro pivô só deixa o oponente reto na frente
#endif
  zigFase = Z3_GIRO; zigSentido = z3Rumo >= cinematica_giro() ? 1 : -1; tZigFase = tZig0 = P.t_ms;
#if ZIG_MODO == 4
  if (usaOp)
    Log.printf("# zigue-zague: oponente a %+.0f graus e %.0f mm, %s, pernas de %d mm na diagonal ate ele (escala %.2f)\n",
               P.op.angulo, distOponente(), z4Alinha ? "gira parado ate ele" : "ja na frente", (int)z4PernaMm, zigEscala);
  else
    Log.printf("# zigue-zague: sem oponente visto, para a frente: meia perna na diagonal da %s e pernas de %d mm (escala %.2f)\n",
               zigLado > 0 ? "esquerda" : "direita", (int)ZIG4_PERNA_MM, zigEscala);
#else
  Log.printf("# zigue-zague: primeira perna na diagonal da %s, %d mm para cada lado da linha%s\n",
             zigLado > 0 ? "esquerda" : "direita", (int)ZIG_LATERAL_MM, usaOp ? " (linha ate o oponente visto)" : " (linha do rumo da largada)");
#endif
  return;
#endif
  zigRumo = cinematica_giro() + P.op.angulo;
  zigFase = ZIG_GIRO1; zigAlvo = zigRumo + zigLado * ZIG_GIRO1_DEG; tZigFase = tZig0 = P.t_ms;
  zigSentido = zigAlvo >= cinematica_giro() ? 1 : -1;
  zigMarco = cinematica_giro();
  for (float& f : zigFeito) f = 0;
#if ZIG_MODO == 2
  zigSentido = zigLado; zigMarco = cinematica_dist();
#endif
  Log.printf("# zigue-zague: primeiro pivo para a %s, oponente a %+.0f graus e %.0f mm\n", zigLado > 0 ? "esquerda" : "direita",
             P.op.angulo, distOponente());
}

#if ZIG_MODO == 1
// Uma volta da fase atual (dt: tempo desde a volta anterior, em s); true quando a fase acabou e a próxima já pode
// rodar nesta mesma volta.
static bool zigPasso(float dt) {
  switch (zigFase) {
    case ZIG_GIRO1: case ZIG_GIRO2: {              // pivô no eixo, as duas rodas em 100% em sentidos opostos
      if (zigFase == ZIG_GIRO2 && ZIG_GIRO2_SEGUE && P.op.visto) {   // o alvo acompanha o oponente visto durante o pivô
        zigRumo = cinematica_giro() + P.op.angulo;
        zigAlvo = zigRumo - zigLado * ZIG_GIRO2_DEG;
      }
      // o pivô acaba quando o que falta cabe no giro do contrapulso (o sentido é o do começo da fase: se o alvo
      // passar para trás do robô, o pivô acaba ali mesmo)
      float falta = zigSentido * (zigAlvo - cinematica_giro()), w = zigSentido * cinematica_w_dps();
      float sobra = w > 0 ? sobraFreio(w * (float)DEG_TO_RAD * BITOLA_MM / 2) * 2 / BITOLA_MM * (float)RAD_TO_DEG : 0;
      if (falta <= sobra) break;
      cinematica_comanda(0, zigSentido * GIRO_MAX_DPS, PERFIL_BORDA);
      return false;
    }
    case ZIG_RETA1: case ZIG_RETA2: {              // reta com as duas rodas em 100%
      float falta = zigAlvo - cinematica_dist(), v = cinematica_v_mms();
      if (falta <= (v > 0 ? sobraFreio(v) : 0)) break;
      cinematica_comanda(VEL_MAX_MMS, 0, PERFIL_BORDA);
      return false;
    }
    case ZIG_FREIO1: case ZIG_FREIO2: case ZIG_FREIO3: case ZIG_FREIO4: {   // contrapulso em cada roda até ela parar
      // cada roda recebe a tensão toda ao contrário enquanto mais uma volta do loop não a fizer passar do zero
      // (no modelo, uma volta tira (Vm + |v|) dt / (tau + dt) da velocidade); depois fica solta
      const float k = dt / (MOTOR_TAU_MS / 1000.0f + dt) / 2;
      float e = cinematica_roda_esq(), d = cinematica_roda_dir();
      bool freiaE = fabsf(e) > (VEL_MAX_MMS + fabsf(e)) * k, freiaD = fabsf(d) > (VEL_MAX_MMS + fabsf(d)) * k;
      if ((!freiaE && !freiaD) || P.t_ms - tZigFase >= ZIG_FREIO_MAX_MS) break;
      float ae = freiaE ? -copysignf(VEL_MAX_MMS / 2, e) : 0;
      float ad = freiaD ? -copysignf(VEL_MAX_MMS / 2, d) : 0;
      cinematica_comanda((ae + ad) / 2, (ad - ae) / BITOLA_MM * (float)RAD_TO_DEG, PERFIL_BORDA);
      return false;
    }
    default:
      return false;
  }
  // fim da fase: guarda o que a primitiva fez (contando o contrapulso) e prepara a próxima
  if (zigFase == ZIG_FREIO1 || zigFase == ZIG_FREIO3) { zigFeito[zigFase == ZIG_FREIO1 ? 0 : 2] = cinematica_giro() - zigMarco; zigMarco = cinematica_dist(); }
  if (zigFase == ZIG_FREIO2 || zigFase == ZIG_FREIO4) { zigFeito[zigFase == ZIG_FREIO2 ? 1 : 3] = cinematica_dist() - zigMarco; zigMarco = cinematica_giro(); }
  zigFase++; tZigFase = P.t_ms;
  if (zigFase == ZIG_RETA1) zigAlvo = cinematica_dist() + ZIG_RETA1_MM;
  if (zigFase == ZIG_RETA2) zigAlvo = cinematica_dist() + ZIG_RETA2_MM;
  if (zigFase == ZIG_GIRO2) {                       // o segundo pivô sai de onde o oponente está agora
    if (P.op.visto || P.rumo.modo == RUMO_PROVAVEL) zigRumo = cinematica_giro() + P.op.angulo;
    zigAlvo = zigRumo - zigLado * ZIG_GIRO2_DEG;
    zigSentido = zigAlvo >= cinematica_giro() ? 1 : -1;
  }
  return zigFase != ZIG_FIM;
}
#endif

#if ZIG_MODO >= 3
// Zigue-zague em volta da linha de largada (ZIG_MODO 3, pedido do Felipe em 09/11, como no Sumo Robot Blackbook): pernas
// nas duas diagonais da frente, de ZIG_LATERAL_MM de um lado da linha até ZIG_LATERAL_MM do outro (a primeira sai da
// linha, então tem a metade), cada uma feita de primitivas com as rodas em 100%: pivô até a diagonal, contrapulso, reta
// até o lado, contrapulso. A posição vem da cinemática, projetada na linha de largada a cada volta.
static void z3Acompanha() {
  float d = cinematica_dist(), dd = d - z3DistAnt, a = (cinematica_giro() - z3Ref) * (float)DEG_TO_RAD;
  z3DistAnt = d;
  z3X += dd * cosf(a); z3Y += dd * sinf(a);
  if (fabsf(z3Y) > z3YMax) z3YMax = fabsf(z3Y);
}
// pivô no eixo até o rumo da perna; acaba quando o que falta cabe no giro do contrapulso (como no modo 1)
static bool z3Pivo() {
  float falta = zigSentido * (z3Rumo - cinematica_giro()), w = zigSentido * cinematica_w_dps();
  float sobra = w > 0 ? sobraFreio(w * (float)DEG_TO_RAD * BITOLA_MM / 2) * 2 / BITOLA_MM * (float)RAD_TO_DEG : 0;
  if (falta <= sobra || P.t_ms - tZigFase >= Z3_PIVO_MAX_MS) return true;
  cinematica_comanda(0, zigSentido * GIRO_MAX_DPS, PERFIL_BORDA);
  return false;
}
// contrapulso em cada roda até ela parar (como no modo 1)
static bool z3Freio(float dt) {
  const float k = dt / (MOTOR_TAU_MS / 1000.0f + dt) / 2;
  float e = cinematica_roda_esq(), d = cinematica_roda_dir();
  bool freiaE = fabsf(e) > (VEL_MAX_MMS + fabsf(e)) * k, freiaD = fabsf(d) > (VEL_MAX_MMS + fabsf(d)) * k;
  if ((!freiaE && !freiaD) || P.t_ms - tZigFase >= ZIG_FREIO_MAX_MS) return true;
  float ae = freiaE ? -copysignf(VEL_MAX_MMS / 2, e) : 0;
  float ad = freiaD ? -copysignf(VEL_MAX_MMS / 2, d) : 0;
  cinematica_comanda((ae + ad) / 2, (ad - ae) / BITOLA_MM * (float)RAD_TO_DEG, PERFIL_BORDA);
  return false;
}
// reta com tudo no rumo da perna até o robô chegar a ZIG_LATERAL_MM do lado da perna, descontado o que ele ainda anda
// no contrapulso; uma correção pequena de giro segura o rumo da perna (o rumo não olha o oponente)
// Quanto cada perna sai para o lado da linha, no modelo das rodas. Modo 4: meia perna na diagonal (ZIG4_PERNA_MM / 2) de
// cada lado, dividida pela escala do zigue-zague (o robô anda zigEscala vezes o que o modelo calcula).
static float z3Lateral() {
#if ZIG_MODO == 4
  return z4PernaMm / 2.0f * sinf(z4DiagDeg * (float)DEG_TO_RAD) / zigEscala;
#else
  return z3Pernas == 0 ? ZIG_LATERAL1_MM : ZIG_LATERAL_MM;
#endif
}
static bool z3Reta() {
  float falta = z3Lateral() - z3Perna * z3Y, v = cinematica_v_mms();
  float sobra = v > 0 ? sobraFreio(v) * sinf(Z3_DIAG_DEG * (float)DEG_TO_RAD) : 0;
  if (falta <= sobra || P.t_ms - tZigFase >= ZIG3_RETA_MAX_MS) return true;
  float w = constrain(K_MIRA * (z3Rumo - cinematica_giro()), -ZIG3_CORRIGE_DPS, (float)ZIG3_CORRIGE_DPS);
  cinematica_comanda(VEL_MAX_MMS, w, PERFIL_BORDA);
  return false;
}
#if ZIG_MODO == 4
static float anguloEntre(float a) {              // ângulo em graus levado para -180..180
  while (a > 180) a -= 360;
  while (a < -180) a += 360;
  return a;
}
// Zigue-zague mirado no oponente: a perna sai do tamanho que a distância medida pede para caberem ZIG4_MIRA_PERNAS pernas
// (a primeira é meia perna) até uns ZIG_PERTO_MM dele, cada uma avançando perna x cos(diagonal); perto, a diagonal abre
// para cada perna sair pelo menos ZIG4_MIRA_BALANCO_MM para cada lado da linha, e sem espaço ficam menos pernas (config.h)
static void z4PernaPelaDistancia() {
  const float d = distOponente();
  if (!P.op.visto || d <= 0) return;
  const float livre = fmaxf(d - ZIG_PERTO_MM, 1.0f);     // até onde as pernas podem avançar
  float th = ZIG4_DIAG_DEG * (float)DEG_TO_RAD;
  int n = ZIG4_MIRA_PERNAS;
  float perna = livre / ((n - 0.5f) * cosf(th));
  if (perna / 2.0f * sinf(th) < ZIG4_MIRA_BALANCO_MM) {
    // perto: a diagonal abre para o avanço de cada perna caber com o balanço mínimo para cada lado
    const float avanco = livre / (n - 0.5f);
    const float thMax = ZIG4_MIRA_DIAG_MAX_DEG * (float)DEG_TO_RAD;
    const float thPede = atan2f(2.0f * ZIG4_MIRA_BALANCO_MM, avanco);
    th = fminf(fmaxf(thPede, th), thMax);
    perna = 2.0f * ZIG4_MIRA_BALANCO_MM / sinf(th);
    // nem na diagonal mais aberta cabem as n pernas: menos pernas, pelo menos 2 (uma para cada lado)
    if (thPede > thMax) n = constrain((int)floorf(livre / (perna * cosf(th)) + 0.5f), 2, (int)ZIG4_MIRA_PERNAS);
  }
  z4PernaMm = constrain(perna, (float)ZIG4_PERNA_MIN_MM, (float)ZIG4_PERNA_MM);
  z4DiagDeg = th * (float)RAD_TO_DEG;
  z4MiraPernas = n;
  z4Mirou = true;
  Log.printf("# zigue-zague: mirado no oponente a %.0f mm, %d pernas de %.0f mm a %.0f graus da linha ate ele (%.0f mm para cada lado)\n",
             d, n, z4PernaMm, z4DiagDeg, z4PernaMm / 2.0f * sinf(th));
}
// Fim do giro parado até o oponente: a linha do zigue-zague é a frente agora, corrigida pela medida nova do oponente
// quando ele está quase reto na frente, e começa a primeira perna, a meia perna na diagonal do lado ZIG_LADO.
static void z4FimAlinha() {
  z4Alinha = false;
  bool ve = P.op.visto && fabsf(P.op.angulo) <= 20;
  z3Ref = cinematica_giro() + (ve ? P.op.angulo : 0);
  if (ve) z4PernaPelaDistancia();               // a distância medida já de frente para ele
  z3X = z3Y = z3YMax = 0; z3DistAnt = cinematica_dist();
  z3Rumo = z3Ref + z3Perna * Z3_DIAG_DEG;
  zigSentido = z3Rumo >= cinematica_giro() ? 1 : -1;
  zigFase = Z3_GIRO;
  Log.printf("# zigue-zague: de frente para o oponente (%s), primeira perna na diagonal da %s\n",
             ve ? "visto" : "pela medida da largada", z3Perna > 0 ? "esquerda" : "direita");
}
// Fim de uma perna, com o oponente firme na frente da linha: a linha passa a ir do centro do zigue-zague (o robô menos o
// lado da linha em que ele está) até o oponente, girando no máximo ZIG4_SEGUE_MAX_DEG de uma vez, e o lado do robô passa
// a ser medido na linha nova. Assim o zigue-zague continua em volta do caminho até o oponente, mesmo com ele andando.
static void z4NovaLinha() {
  if (!P.op.visto || !tZ3Frente || P.t_ms - tZ3Frente < (uint32_t)ZIG4_FIRME_MS) return;
  float d = distOponente();
  if (d <= 0) return;
  float phi = (cinematica_giro() + P.op.angulo) * (float)DEG_TO_RAD, n = (z3Ref + 90) * (float)DEG_TO_RAD;
  float y = z3Y * zigEscala;                       // lado do robô na linha, em mm de verdade
  float ox = d * cosf(phi) + y * cosf(n), oy = d * sinf(phi) + y * sinf(n);
  float delta = constrain(anguloEntre(atan2f(oy, ox) * (float)RAD_TO_DEG - z3Ref), -(float)ZIG4_SEGUE_MAX_DEG, (float)ZIG4_SEGUE_MAX_DEG);
  z3Ref += delta;
  z3Y *= cosf(delta * (float)DEG_TO_RAD);
  if (!z4Segue) Log.println(F("# zigue-zague: oponente na frente, o zigue-zague passa a ir ate ele"));
  z4Segue = true;
  if (fabsf(delta) >= 3) Log.printf("# zigue-zague: linha %+.0f graus, para o oponente a %.0f mm\n", delta, d);
}
#endif
// Uma volta da fase atual; true quando a fase acabou e a próxima já pode rodar nesta mesma volta. No fim de cada perna, a
// virada para a diagonal do outro lado.
static bool z3Passo(float dt) {
  bool fim;
  switch (zigFase) {
    case Z3_GIRO:                 fim = z3Pivo(); break;
    case Z3_FREIO_G: case Z3_FREIO_R: fim = z3Freio(dt); break;
    case Z3_RETA:                 fim = z3Reta(); break;
    default:                      return false;
  }
  if (!fim) return false;
#if ZIG_MODO == 4
  if (zigFase == Z3_FREIO_G && z4Alinha) {         // fim do giro parado até o oponente: começam as pernas
    z4FimAlinha();
    tZigFase = P.t_ms;
    return true;
  }
#endif
  if (zigFase == Z3_FREIO_R) {                     // fim da perna: virada para a diagonal do outro lado
#if ZIG_MODO == 4
    if (z4Final) { zigFase = Z3_GIRO; tZigFase = P.t_ms; return true; }   // perto do oponente: o giro até ele
#endif
    z3Pernas++;
#if ZIG_MODO == 4
    z4NovaLinha();
#endif
    z3Perna = -z3Perna;
    z3Rumo = z3Ref + z3Perna * Z3_DIAG_DEG;
    zigSentido = z3Rumo >= cinematica_giro() ? 1 : -1;
    Log.printf("# zigue-zague: virada %u para a diagonal da %s, robo %+.0f mm do lado da linha e %.0f mm a frente da largada\n",
               (unsigned)z3Pernas, z3Perna > 0 ? "esquerda" : "direita", z3Y, z3X);
    zigFase = Z3_GIRO;
  } else {
    if (zigFase == Z3_GIRO) z3Viradas = z3Pernas;  // virada completa (o primeiro pivô, que sai da linha, não conta)
    zigFase++;
  }
  tZigFase = P.t_ms;
  return true;
}
#endif

// Uma linha por zigue-zague, para conferir as primitivas com a régua e o transferidor (como o comando mov).
static void zigResumo() {
#if ZIG_MODO >= 3
#if ZIG_MODO == 4
  const float k = zigEscala;                       // em mm de verdade, pela escala do zigue-zague
#else
  const float k = 1;
#endif
  Log.printf("# zigue-zague: %u ms, %u perna(s), ate %.0f mm do lado da linha, %.0f mm a frente da largada, fim: %s",
             (unsigned)(P.t_ms - tZig0), (unsigned)z3Pernas, z3YMax * k, z3X * k, z3Fim ? z3Fim : "borda");
  if (z3FimDist >= 0) Log.printf(" (oponente a %+.0f graus da linha de largada, %.0f mm)", z3FimAng, z3FimDist);
  Log.println();
  return;
#elif ZIG_MODO == 2
  Log.printf("# zigue-zague: %u ms, %.0f trocas de lado\n", (unsigned)(P.t_ms - tZig0), zigFeito[1]);
  return;
#endif
  static const char* FASES[] = {"pivo 1", "freio 1", "reta 1", "freio 2", "pivo 2", "freio 3", "reta 2", "freio 4", "fim"};
  if (zigFase < ZIG_FIM) {                         // saiu no meio: a primitiva atual conta até aqui
    uint8_t i = zigFase / 2;
    zigFeito[i] = (i % 2 ? cinematica_dist() : cinematica_giro()) - zigMarco;
  }
  Log.printf("# zigue-zague: %u ms, pivo 1 %+.0f graus, reta 1 %.0f mm, pivo 2 %+.0f graus, reta 2 %.0f mm%s%s\n",
             (unsigned)(P.t_ms - tZig0), zigFeito[0], zigFeito[1], zigFeito[2], zigFeito[3],
             zigFase == ZIG_FIM ? "" : ", saiu em ", zigFase == ZIG_FIM ? "" : FASES[zigFase]);
}

static void leque(float dt) {
#if ZIG_MODO < 3
  if (atrasColado()) { entra(ATAQUE_RE); return; }
#endif
#if ZIG_MODO == 4
  // Zigue-zague que segue o oponente (pedido do Felipe, 15/11). Sem oponente: ZIG4_PERNAS pernas para a frente e a busca.
  // Com o oponente firme na frente da linha: as pernas continuam (a linha vai até ele no fim de cada uma, z4NovaLinha)
  // até ele ficar a menos de ZIG4_ATACA_MM, e então a mira e o ataque. O contato, um ToF colado na frente ou uma medida a
  // até ZIG_PERTO_MM na frente do robô levam ao ataque na hora. Leitura de trás não conta (trava da frente, como no modo 3).
  z3Acompanha();
  float aLinha = P.op.angulo + (cinematica_giro() - z3Ref);
  while (aLinha > 180) aLinha -= 360;
  while (aLinha < -180) aLinha += 360;
  bool naFrente = P.op.visto && fabsf(aLinha) <= ZIG_FRENTE_ANG_DEG;
  if (!naFrente) tZ3Frente = 0;
  else { if (!tZ3Frente) tZ3Frente = marca_ms(P.t_ms); tZ4Visto = marca_ms(P.t_ms); }
  bool firme = naFrente && P.t_ms - tZ3Frente >= (uint32_t)ZIG4_FIRME_MS;
  bool encostado = P.op.contato || colados(true);
  bool perto = P.op.visto && P.op.dist_mm >= 0 && P.op.dist_mm <= ZIG_PERTO_MM && fabsf(P.op.angulo) <= 30;
  // mirado no oponente: o fim por ZIG4_ATACA_MM só depois das ZIG4_MIRA_PERNAS pernas (o zigue-zague até ele sai inteiro)
  if (!(firme && distOponente() <= ZIG4_ATACA_MM) || (z4Mirou && z3Pernas < z4MiraPernas)) tZ4Chegou = 0;
  else if (!tZ4Chegou) tZ4Chegou = marca_ms(P.t_ms);
  bool chegou = tZ4Chegou && P.t_ms - tZ4Chegou >= 40;   // duas ou três medidas seguidas perto
  bool sumiu = z4Segue && (!tZ4Visto || P.t_ms - tZ4Visto > ZIG4_PERDE_MS);
  bool completo = !z4Final && (z3Pernas >= (z4Segue ? ZIG4_PERNAS_MAX : ZIG4_PERNAS) || (sumiu && z3Pernas >= ZIG4_PERNAS));
  // perto do oponente: giro parado até ele ficar reto na frente (a medida nova corrige o alvo a cada volta) e o ataque
  if (chegou && !z4Final && !encostado && !perto && !P.op.centrado) {
    z4Final = true;
    // no meio da reta, o contrapulso vem antes do giro (z3Passo); no pivô ou no freio dele, o pivô segue com o alvo novo
    if (zigFase == Z3_RETA) zigFase = Z3_FREIO_R;
    else if (zigFase != Z3_FREIO_R) zigFase = Z3_GIRO;
    tZigFase = P.t_ms;
    Log.printf("# zigue-zague: oponente a %.0f mm e %+.0f graus, gira parado ate ele e ataca\n", distOponente(), P.op.angulo);
  }
  if (z4Final && P.op.visto && fabsf(P.op.angulo) <= 90 && zigFase == Z3_GIRO) {
    z3Rumo = cinematica_giro() + P.op.angulo;
    zigSentido = P.op.angulo >= 0 ? 1 : -1;
  }
  z3Fim = encostado ? "contato"
        : perto ? "oponente perto"
        : (chegou && P.op.centrado) ? "chegou perto do oponente"
        : (z4Final && zigFase == Z3_RETA) ? "de frente para o oponente"
        : (completo && firme) ? "zigue-zague completo, oponente visto"
        : completo ? (sumiu ? "oponente sumiu" : "zigue-zague completo")
        : (!z4Final && P.t_ms - tZig0 >= (z4Segue ? (uint32_t)ZIG4_T_MAX_MS : (uint32_t)ZIG4_T_SEM_OP_MS)) ? "tempo maximo"
        : (!z4Segue && z3X * zigEscala >= ZIG4_FRENTE_MAX_MM) ? "frente maxima"
        : (zigFase == Z3_RETA && arenaOk() && arena_livre(0) < ZIG_LIVRE_MIN_MM) ? "borda perto na frente" : nullptr;
  if (z3Fim) {
    if (P.op.visto) { z3FimAng = aLinha; z3FimDist = distOponente(); }
    if (encostado || perto || z4Final || (firme && P.op.centrado)) entra(ATAQUE);
    else if (firme)                               entra(MIRA);
    else                                          entra(BUSCA);
    return;
  }
  for (uint8_t k = 0; k < 3 && !(z4Final && zigFase == Z3_RETA) && z3Passo(dt); k++) {}
#elif ZIG_MODO == 3
  // Zigue-zague independente (pedido do Felipe, 10/11): as ZIG_PERNAS pernas (2 para cada lado) saem inteiras, sem olhar
  // o oponente visto nem a caixa do mapa, para o movimento aparecer completo e a frente não girar atrás de uma medida
  // falsa. Só o contato, um ToF colado na frente ou uma medida de sensor a até ZIG_PERTO_MM na frente acabam com ele
  // antes, direto para o ataque. Com as pernas feitas, o oponente visto na frente da linha leva à mira ou ao ataque e,
  // sem ele, à busca. Ficam as seguranças: ZIG3_T_MAX_MS, ZIG_FRENTE_MAX_MM à frente da largada e a borda perto na frente
  // (com a localização confiável); a borda vista é a fuga normal, antes do switch.
  // Trava da frente (ZIG_FRENTE_ANG_DEG e ZIG_CONFIRMA_MS): no fim, o oponente só conta na metade da frente da linha de
  // largada, visto sem interrupção por ZIG_CONFIRMA_MS; nada de trás vira mira ou ataque de ré.
  z3Acompanha();
  float aLinha = P.op.angulo + (cinematica_giro() - z3Ref);
  while (aLinha > 180) aLinha -= 360;
  while (aLinha < -180) aLinha += 360;
  bool naFrente = P.op.visto && fabsf(aLinha) <= ZIG_FRENTE_ANG_DEG;
  if (!naFrente) tZ3Frente = 0;
  else if (!tZ3Frente) tZ3Frente = marca_ms(P.t_ms);
#if ZIG_CONFIRMA_MS > 0
  bool firme = naFrente && P.t_ms - tZ3Frente >= (uint32_t)ZIG_CONFIRMA_MS;
#else
  bool firme = naFrente;
#endif
  bool encostado = P.op.contato || colados(true);
  // perto: medida de um sensor (e não a caixa do mapa) a até ZIG_PERTO_MM, a até 30 graus da frente do robô
  bool perto = P.op.visto && P.op.dist_mm >= 0 && P.op.dist_mm <= ZIG_PERTO_MM && fabsf(P.op.angulo) <= 30;
  bool completo = z3Pernas >= ZIG_PERNAS;
  z3Fim = encostado ? "contato"
        : perto ? "oponente perto"
        : (completo && firme) ? "zigue-zague completo, oponente visto"
        : completo ? "zigue-zague completo"
        : (P.t_ms - tZig0 >= ZIG3_T_MAX_MS) ? "tempo maximo"
        : (z3X >= ZIG_FRENTE_MAX_MM) ? "frente maxima"
        : (zigFase == Z3_RETA && arenaOk() && arena_livre(0) < ZIG_LIVRE_MIN_MM) ? "borda perto na frente" : nullptr;
  if (z3Fim) {
    if (P.op.visto) { z3FimAng = aLinha; z3FimDist = distOponente(); }
    if (encostado || perto || (firme && P.op.centrado)) entra(ATAQUE);
    else if (firme)                               entra(MIRA);
    else                                          entra(BUSCA);
    return;
  }
  for (uint8_t k = 0; k < 3 && z3Pernas < ZIG_PERNAS && z3Passo(dt); k++) {}
#else
  if (P.op.contato || (P.op.centrado && distOponente() <= ZIG_ATAQUE_MM)) { entra(ATAQUE); return; }
#if ZIG_MODO == 1 && ZIG_INVESTIDA_MM > 0
  // oponente vindo rápido e já perto: não há tempo de sair da frente dele, e de lado o robô perde; vira de frente e
  // recebe com o torque todo, como nas três estratégias
  if (P.op.visto && P.op.aproximacao > APROX_RAPIDA_MMS && distOponente() <= ZIG_INVESTIDA_MM) {
    Log.printf("# zigue-zague: oponente vindo a %.0f mm/s e a %.0f mm, robo vira de frente\n", P.op.aproximacao, distOponente());
    if (P.op.centrado) entra(ATAQUE); else entra(MIRA);
    return;
  }
#endif
#if ZIG_MODO == 2
  // pernas fechadas: em cada perna o rumo pedido é o ângulo do oponente mais ZIG_DESVIO_DEG para um lado, corrigido a
  // cada volta, e a perna acaba pela distância andada (a primeira tem meia perna, para o caminho ficar simétrico em
  // volta da linha até o oponente); a frente nunca passa de ZIG_DESVIO_DEG do oponente
  (void)dt;
  if (!P.op.visto && !segueCaixa()) { entra(BUSCA); return; }
  if (distOponente() <= ZIG_ATAQUE_MM || fabsf(P.op.angulo) > ZIG_ANG_MAX_DEG || P.t_ms - tEntrada >= T_ZIG_MAX_MS) {
    zigFase = ZIG_FIM;
    if (P.op.centrado) entra(ATAQUE); else entra(MIRA);
    return;
  }
  float perna = zigFeito[1] == 0 ? ZIG_PERNA_MM / 2.0f : ZIG_PERNA_MM;
  if (cinematica_dist() - zigMarco >= perna) { zigSentido = -zigSentido; zigMarco = cinematica_dist(); zigFeito[1]++; }
  float alvo = P.op.angulo + zigSentido * ZIG_DESVIO_DEG;
  float w = constrain(K_MIRA * alvo, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS);
  float c = cosf(alvo * (float)DEG_TO_RAD);
  cinematica_comanda(VEL_MAX_MMS * ZIG_VEL * (c > 0.35f ? c : 0.35f), w);
#else
  if (P.t_ms - tEntrada >= T_ZIG_MAX_MS) zigFase = ZIG_FIM;
  for (uint8_t k = 0; k < 3 && zigPasso(dt); k++) {}
  if (zigFase == ZIG_FIM) {
    entra(BUSCA);
    if (P.op.visto) decideComOponente();
  }
#endif
#endif
}

// Começo da luta: estratégia e perfil travados e localização iniciada com o oponente visto
// durante a contagem (ele está parado na outra metade do dojô).
static void comecaLuta() {
  destravas = 0; tEmpurra = 0; tGiroRef = 0; avisouEmpurrao = false; tUltContato = 0; tArenaDuvida = 0; flancoDireto = false;
  tLargada = marca_ms(P.t_ms);
#if ANTI_TRAVA
  antitrava_inicia_luta();
#endif
  arena_inicia(P.op.visto, P.op.x, P.op.y);
  arena_le(P.arena);
  tUltVistoLuta = P.t_ms; giroSemVer = 0; vigiaLigada = false; vigiaPulso = false;
  rtCortes = 0; rtFreio = false; rastreioLibera = false; tRtCortou = 0;
  caixa.emLuta = 1; caixa.estrategia = (uint8_t)estrategia; caixa.escuro = escuro; caixa.rastreio = rastreio;
  if (!retomaPendente) caixa.retomadas = 0;
  caixaGrava();
  Log.printf("# luta: estrategia %s, oponente %s%s%s\n", estrategia_nome(estrategia), escuro ? "ESCURO" : "CLARO",
             rastreio ? ", RASTREIO (ataque sem pulso cego)" : "", P.op.visto ? ", oponente visto na largada" : "");
}

// Procura da largada (config.h PROCURA_*): o robô só gira no eixo, em pulsos devagar com pausas em que os ToF medem
// parados, até achar o adversário e deixá-lo reto na frente; então a estratégia de sempre (Rush: ataque; Fan out:
// zigue-zague com a linha até ele). true enquanto a procura continua (o passo da BUSCA acaba aqui).
static void procuraFim(const char* motivo) {
  rushFrente = false; prPulso = false;
  Log.printf("# %s: %s, oponente a %+.0f graus e %.0f mm, %u ms e %u pulsos depois da largada\n",
             estrategia == RUSH ? "rush" : "fan out", motivo, P.op.angulo, distOponente(),
             (unsigned)(P.t_ms - tRushFrente), (unsigned)prPulsos);
}
static bool procuraPasso() {
  const float e = P.op.angulo;
  const bool ve = P.op.visto && fabsf(e) <= PROCURA_ANG_MAX_DEG;
  // encostado, ou colado na frente: nada de alinhar, ataque na hora (no Fan out também, como na regra dos 5 a 8 cm)
  if (P.op.contato || colados(true) || (ve && P.op.dist_mm >= 0 && P.op.dist_mm <= PROCURA_PERTO_MM && fabsf(e) <= 30)) {
    procuraFim("oponente encostado na frente: ataque");
    entra(ATAQUE);
    return true;
  }
  if (P.t_ms - tRushFrente >= PROCURA_MAX_MS) {
    procuraFim("ninguem achado no tempo maximo");
    if (estrategia == FAN_OUT) { entra(LEQUE); return true; }
    return false;                                  // Rush: a busca normal, nesta mesma volta
  }
  if (prPulso) {
    // o pulso acaba no tempo, ou na hora com o oponente no centro ou com o giro passando dele
    bool fim = P.t_ms - tPr >= prDur;
    if (ve && (fabsf(e) <= PROCURA_TOL_DEG || (prW > 0 ? e < 0 : e > 0))) fim = true;
    if (!fim) { cinematica_comanda(0, prW); return true; }
    prPulso = false; tPr = P.t_ms;
  }
  cinematica_para();                               // pausa: parado, os ToF medem sem o robô girando
  if (P.t_ms - tPr < ALINHA_PAUSA_MS) return true;
  if (ve) {
    const int8_t sinal = e > 0 ? 1 : -1;
    if (prUltSinal != 0 && sinal != prUltSinal) prCruzou++; else if (fabsf(e) > PROCURA_TOL_DEG) prCruzou = 0;
    prUltSinal = sinal;
    if (fabsf(e) <= PROCURA_TOL_DEG || (prCruzou >= 2 && fabsf(e) <= 2.5f * PROCURA_TOL_DEG)) {
      procuraFim("oponente achado e alinhado");
      if (estrategia == FAN_OUT) entra(LEQUE);
      // rastreio (DIP 4): a procura em pulsos já mirou parada, medindo nas pausas: mirou, vai, sem esperar a trava do
      // RASTREIO (13/12)
      else if (rastreio) { rastreioLibera = true; entra(ATAQUE); }
      else if (P.op.contato || P.op.centrado) entra(ATAQUE);
      else entra(MIRA);
      return true;
    }
    // acerto: pulso proporcional ao erro, sem passar do ponto (o mesmo da demonstração de alinhamento)
    float aw = constrain(ALINHA_K_DPS_GRAU * fabsf(e), (float)ALINHA_W_MIN_DPS, (float)ALINHA_W_MAX_DPS);
    int dur = (int)(1000.0f * ALINHA_FRACAO_PULSO * fabsf(e) / aw);
    prW = sinal * aw; prDur = (uint16_t)constrain(dur, (int)ALINHA_PULSO_MIN_MS, (int)ALINHA_PULSO_MAX_MS);
    rushSentido = sinal;                           // perdido depois, a varredura recomeça para o lado em que ele estava
  } else {
    // sem ver o oponente: varredura em pulsos de PROCURA_VARRE_DEG para cada lado da linha de largada
    prUltSinal = 0; prCruzou = 0;
    const float rel = cinematica_giro() - rushRef;
    if (rel * rushSentido >= PROCURA_VARRE_DEG) rushSentido = -rushSentido;
    prW = rushSentido * (float)PROCURA_W_DPS; prDur = PROCURA_PULSO_MS;
  }
  prPulso = true; tPr = P.t_ms; prPulsos++;
  cinematica_comanda(0, prW);
  return true;
}

void estados_passo() {
  if (retomaPendente) {                 // reinício no meio da luta: ela continua agora, sem contagem
    caixa.retomadas++;
    Log.printf("! o ESP32 reiniciou NO MEIO DA LUTA (%s): a luta continua sem contagem (%u de %u retomadas)\n",
               nomeMotivo(motivoReinicio), (unsigned)caixa.retomadas, (unsigned)RETOMA_MAX);
    comecaLuta();
    retomaPendente = false;
    entra(BUSCA);
    tEntrada = P.t_ms;
  }
  uint32_t t = P.t_ms - tEntrada;      // tempo dentro do estado atual
  float dt = (P.t_ms - tAntPasso) * 0.001f;
  tAntPasso = P.t_ms;
  if (dt > 0.05f) dt = 0.05f;

  // dojô vazio: tempo e giro desde a última vez que o oponente foi visto (a vigia da BUSCA usa os dois)
  if (emLuta()) {
    if (P.op.contato || colados(true)) { tUltContato = marca_ms(P.t_ms); flancoDireto = false; }
    if (P.op.visto) { tUltVistoLuta = P.t_ms; giroSemVer = 0; saiVigia("oponente visto"); }
    else giroSemVer += fabsf(cinematica_w_dps()) * dt;
  }

  // Botão de início liga e desliga: um aperto na contagem ou na luta para o robô em ESPERA, e o aperto seguinte
  // começa outra contagem de 5 s (na ESPERA, abaixo). O evento do aperto vale só nesta volta, então a função
  // termina aqui para a ESPERA não tomá-lo por um novo start.
  if (P.start && (est == CONTAGEM || emLuta())) {
    Log.printf("# botao de inicio: %s, robo parado (aperte de novo para outra contagem de 5 s)\n",
               est == CONTAGEM ? "contagem cancelada" : "luta interrompida");
#if ANTI_TRAVA
    antitrava_aborta();
#endif
    contagemFim();
    estados_parar();
    pedidoStart = false;
    return;
  }

  // Modo autônomo: o comando go no meio da luta para o robô e recomeça a contagem de 5 s.
  if (emLuta() && ajustes().autonomo && pedidoStart) {
    Log.printf("# %s: luta interrompida, contagem de 5 s reiniciada\n", origemStart());
    pedidoStart = false;
    cinematica_para();
    entra(CONTAGEM);
    contagemFim();                          // limpa o alinhamento anterior; a contagem refaz o dela
    t = 0;
  }

  // A borda tem prioridade máxima em qualquer estado de luta (decideFuga). Durante a fuga a
  // borda continua vigiada: uma quina que volta ao branco no meio do giro (ou um empurrão do
  // oponente) leva de novo à fuga.
  bool emFuga = est == RECUO || (est == AVANCO_BORDA && !saidaDentro) || est == SAIDA_LATERAL ||
                (est == GIRO_BORDA && P.borda.frente && P.borda.tras);
#if ANTI_TRAVA
  // a manobra recua (ré até a borda de trás) cuida dessa borda: a saída dela já é para a frente
  if (antitrava_cuida_borda()) emFuga = true;
#endif
  // Flank até a linha: a borda só da frente na curva ou na reta é o fim da reta (ré curta, giro para o oponente e ataque), e
  // na ré curta ela é esperada; a borda de trás, e qualquer borda no giro, levam à fuga normal
  bool soFrente = P.borda.detectada && P.borda.frente && !P.borda.tras;
  bool linhaFlanco = FLANCO_LARGADA_LINHA && est == FLANCO && aberturaFlanco && soFrente && flFase <= FL_RECUA;
  if (linhaFlanco && flFase != FL_RECUA) {
    Log.printf("# flanco: linha da frente em %u ms: re curta e giro para dentro\n", (unsigned)(P.t_ms - tEntrada));
    flLadoLinha = P.borda.lado; tFlLinha = P.t_ms;
    memoriaBorda(frenteNoBranco(), -1, true);      // a faixa fica guardada: o que estiver além dela é de fora
    flFase = FL_RECUA; tFl = P.t_ms; flMarco = cinematica_dist();
  }
  if (emLuta() && !emFuga && P.borda.detectada && !linhaFlanco) {
    if (est == DESTRAVA && destravaComRe && P.borda.tras) tReBateu = marca_ms(P.t_ms);
#if ANTI_TRAVA
    antitrava_aborta();
#endif
    decideFuga(); t = 0;
  }

  // Travamentos. O empurrão em contato não é interrompido (nas lutas simuladas, soltar no meio
  // dele entregou a luta), mas aparece no log e no painel e faz o modelo térmico contar a roda
  // parada. O giro preso vira a manobra DESTRAVA.
  bool emp = emLuta() && empurrando();
  if (emp) { if (!tEmpurra) tEmpurra = P.t_ms; }
  else { tEmpurra = 0; avisouEmpurrao = false; }
  if (emp && !avisouEmpurrao && P.t_ms - tEmpurra >= T_TRAVA_MS) {
    avisouEmpurrao = true;
    Log.printf("# empurrao travado ha %u ms (motor %.0f K acima do ambiente)\n", (unsigned)(P.t_ms - tEmpurra), cinematica_aquecimento_k());
  }
  bool preso = emLuta() && giroPreso();
  cinematica_rodas_travadas((emp && P.t_ms - tEmpurra >= 300) || est == DESTRAVA || preso);
  if (preso) { iniciaDestrava(); t = 0; }
  ledTrava(emLuta() && estados_travado() != 0);   // LED opcional de robô travado
#if ANTI_TRAVA
  // caixa do oponente parada no ataque: a manobra comanda as rodas enquanto dura; a borda (acima)
  // e o giro preso vêm antes e cancelam a manobra
  {
    bool ativaAntes = antitrava_ativa();
    bool comandou = emLuta() && antitrava_passo(est == ATAQUE);
    if (ativaAntes && !antitrava_ativa() && est == ATAQUE) {
      // fim da manobra: o robô acabou de sair da linha do oponente (recua) ou de mudar o empurrão, e o empurrão às
      // cegas do ATAQUE (EMPURRA_SEGURA_MS) não vale mais; a decisão recomeça pelo que os sensores e o mapa dizem
      tUltContato = 0;
      if (P.op.visto) decideComOponente(); else entra(BUSCA);
      t = 0;
    }
    if (comandou) return;
  }
#endif

  switch (est) {
    case ESPERA:
      // a marca de luta da NVS sai com o robô já parado há 300 ms: a gravação na flash não atrasa a parada dos motores
      if (lutaNvs == 1 && t >= 300) marcaLutaNvs(false);
      // parado, a chave manda: estratégia e perfil do oponente seguem a DIP (o perfil vai para os sensores)
      estrategia = chave_estrategia();
      escuro = chave_escuro();
      rastreio = chave_rastreio();
      tof_perfil(escuro);
      if (movAtivo && ((P.borda.detectada && !movIgnoraBorda) || P.t_ms >= movFim)) {
        movAtivo = false;
        if (movQuieto) { /* controle remoto: nenhuma linha no terminal */ }
        else if (movBruto) Log.printf("# pwm: fim%s em %u ms\n", P.borda.detectada && !movIgnoraBorda ? " (BORDA)" : "", (unsigned)(P.t_ms - movIni));
        else {
          movGiroEst = cinematica_giro();
          Log.printf("# mov: fim%s em %u ms | estimado %.0f mm e %.0f graus\n", P.borda.detectada && !movIgnoraBorda ? " (BORDA)" : "",
                     (unsigned)(P.t_ms - movIni), cinematica_dist(), movGiroEst);
        }
      }
      // controle remoto: o avanço e o giro descem até zero também entre os pacotes (a roda segue girando um pouco)
      if (!(movAtivo && !movBruto && movQuieto)) rcAtualiza(0, 0, P.t_ms, CTRL_SOLTO_MMS2);
      if (manFase)              manobraPasso();           // manobra de borda do controle remoto
      else if (movAtivo && movBruto) motores(movE, movD);
      else if (movAtivo && movQuieto) {                   // controle remoto: suave, sem inverter com a roda girando
        rcAtualiza(movV, movW, P.t_ms);
        cinematica_comanda(rcV, rcW, PERFIL_CONTROLE);
      }
      else if (movAtivo)        cinematica_comanda(movV, movW);
      else if (alinhaAtivo)     alinhaPasso();            // demo: só gira até alinhar (a linha não é consultada)
      else                      cinematica_para();
      if (manFase || movAtivo) tMovUlt = marca_ms(P.t_ms);
      // LED aceso fixo indica robô pronto; piscando rápido indica que faltam sensores
      led(P.saude.pronto || (P.t_ms / 100) % 2);
      // partida sem botão (modo autônomo do painel, ou AUTO_START 1 no config.h): com os sensores prontos e o perfil
      // do oponente já aplicado, espera AUTO_START_ESPERA_MS e pede o start uma única vez por ligada. O pedido só sai
      // quando o start vai ser aceito, porque um start recusado (sensores faltando, perfil em troca) seria perdido.
      // com um aparelho na rede Wi-Fi do robô, a partida automática espera: a luta desligaria o rádio no meio da
      // calibração ou da gravação (o botão e o "go" continuam valendo)
      if (ajustes().autonomo && autoArmado && !autoFeito && aparelhoNaRede) {
        if (!autoSegurouAvisado) Log.println(F("# partida automatica esperando: aparelho na rede Wi-Fi do robo (a luta comeca quando ele sair, ou pelo botao)"));
        autoSegurouAvisado = true;
      } else autoSegurouAvisado = false;
      if (!ajustes().autonomo || !autoArmado || autoFeito || movAtivo || alinhaAtivo || !P.saude.pronto || tof_perfil_escuro() != escuro ||
          aparelhoNaRede) autoEspera = false;
      else if (!autoEspera) { autoEspera = true; tAutoPronto = P.t_ms; }
      else if (P.t_ms - tAutoPronto >= AUTO_START_ESPERA_MS) {
        autoEspera = false;
        pedidoStart = true;
        pedidoAuto = true;
        Log.println(F("# AUTO_START: contagem de 5 s"));
      }
      // com as rodas andando pelo controle remoto (e logo depois), o aperto do botão não larga: o ruído dos motores no
      // GPIO 2 deu largadas falsas na competição de 01/12 (START_APOS_MOV_MS, config.h). O "go" continua valendo.
#if START_APOS_MOV_MS > 0
      if (P.start && tMovUlt && P.t_ms - tMovUlt < START_APOS_MOV_MS) {
        Log.println(F("! botao de inicio ignorado: o controle remoto estava andando (ruido dos motores no fio do botao?). Pare e aperte de novo."));
        P.start = false;
      }
#endif
      if (P.start || pedidoStart) {
        pedidoStart = false;
        movAtivo = false; manFase = 0;
        alinhaAtivo = false; alinhaOk = false; alinhaFase = 0;
        // o start nunca é recusado (pedido do Felipe, 30/10): sensores faltando ou o perfil ainda em troca só geram aviso
        if (!P.saude.pronto)
          Log.printf("! ATENCAO: so %u de %u sensores de oponente OK (minimo %d); a luta comeca mesmo assim. Rode 'lista'.\n",
                     P.saude.tof_ok, P.saude.tof_total, TOF_MINIMO_PARA_LUTAR);
        if (tof_perfil_escuro() != escuro)
          Log.println(F("! ATENCAO: perfil do oponente ainda sendo aplicado nos sensores; termina durante a contagem"));
        {
          if (chave_conflito()) Log.println(F("! chave DIP com mais de uma estrategia ligada: vale a de menor numero"));
          Log.printf("# largada pelo %s: contagem de 5 s\n", origemStart());
          origemUlt = origemStart();
          const bool doBoot = P.start && P.start_desde_ms;
          entra(CONTAGEM);
          // aperto feito durante o boot: a contagem conta a partir dele (até START_BOOT_RECUA_MAX_MS antes de agora)
          if (doBoot) {
            uint32_t atras = P.t_ms - P.start_desde_ms;
            if (atras > START_BOOT_RECUA_MAX_MS) atras = START_BOOT_RECUA_MAX_MS;
            tEntrada = P.t_ms - atras;
            Log.printf("# contagem contada desde o aperto no boot: faltam %lu ms\n", (unsigned long)(T_CONTAGEM_MS - atras));
          }
          autoFeito = true;                          // botão, "go" ou partida automática: só vale uma vez por ligada
        }
      }
      break;

    case CONTAGEM:                                   // regra da CoRA: 5 s parado (só gira com o ajuste alinha ligado)
      if (pedidoStart) {                             // go durante a contagem: os 5 s recomeçam (o botão para, acima)
        Log.printf("# %s: contagem de 5 s reiniciada\n", origemStart());
        pedidoStart = false;
        tEntrada = P.t_ms; t = 0;
        contagemFim();
      }
      if (ajustes().alinha_contagem) contagemAlinha();
      else                           cinematica_para();
#if CONTAGEM_LONGO
      // ToF em longo alcance até CONTAGEM_LONGO_FIM_MS antes do fim, e então o perfil da luta (config.h)
      tof_perfil(t + CONTAGEM_LONGO_FIM_MS < T_CONTAGEM_MS ? true : escuro);
#endif
      // onde o adversário está na contagem, na metade da frente (os de trás não contam na contagem)
      if (P.op.visto && fabsf(P.op.angulo) <= PROCURA_ANG_MAX_DEG) { vistoContagem = true; angContagem = P.op.angulo; }
      led((t / 250) % 2);                            // LED piscando devagar durante a contagem
      if (t >= T_CONTAGEM_MS) {
        contagemFim();
        comecaLuta();
        tTrasAte = marca_ms(P.t_ms + (estrategia == FLANK ? TRAS_IGNORA_FLANK_MS : TRAS_IGNORA_LARGADA_MS));
        entra(BUSCA);
#if FLANCO_LARGADA_LINHA
        if (estrategia == FLANK && flancoLinhaLigada) {
          // Flank: arco até a linha, esteja o oponente onde estiver (FLANCO_LARGADA_LINHA, config.h)
          if (FLANCO_LARGADA_LADO != 0) ladoFlanco = FLANCO_LARGADA_LADO;
          else if (!escolheLadoFlanco()) ladoFlanco = 1;
          flAbreDeg = FLANCO_LARGADA_ABRE_DEG;
#if FLANCO_LARGADA_PELO_OPONENTE
          // o adversário visto (agora ou na contagem) de um lado: a abertura vai para o outro, mais aberta (config.h)
          const bool vAgora = P.op.visto && fabsf(P.op.angulo) <= PROCURA_ANG_MAX_DEG;
          const float aOp = vAgora ? P.op.angulo : angContagem;
          if ((vAgora || vistoContagem) && fabsf(aOp) >= FLANCO_LADO_MIN_DEG) {
            ladoFlanco = aOp > 0 ? -1 : 1;
            flAbreDeg = fminf(FLANCO_LARGADA_ABRE_DEG + fabsf(aOp), (float)FLANCO_LARGADA_ABRE_MAX_DEG);
          }
#endif
          entra(FLANCO); aberturaFlanco = true; flancoDireto = FLANCO_DIRETO;
          flFase = FL_ABRE; tFl = P.t_ms; flMarco = cinematica_giro();
          Log.printf("# flanco: arco de %.0f graus ate a linha pela %s, oponente a %+.0f graus%s\n", flAbreDeg,
                     ladoFlanco > 0 ? "esquerda" : "direita", P.op.visto ? P.op.angulo : angContagem,
                     P.op.visto ? "" : vistoContagem ? " (visto na contagem)" : " (nao visto)");
        } else
#endif
        // Rush e Fan out: primeiro acha o adversário sem sair do lugar, em pulsos, e alinha a frente nele (procuraPasso)
        if ((estrategia == RUSH && rushFrenteLigada && !(arrancadaLigada && !rastreio)) ||
            (estrategia == FAN_OUT && procuraLequeLigada)) {
          rushFrente = true; rushRef = cinematica_giro(); tRushFrente = P.t_ms;
          rushSentido = P.op.visto ? (P.op.angulo >= 0 ? 1 : -1)
                      : vistoContagem ? (angContagem >= 0 ? 1 : -1)          // visto na contagem: começa por esse lado
                      : (P.op.lado_ultimo != 0 ? P.op.lado_ultimo : 1);
          prPulso = false; tPr = P.t_ms - ALINHA_PAUSA_MS; prUltSinal = 0; prCruzou = 0; prPulsos = 0;
          Log.printf("# %s: procura da largada em pulsos, sem sair do lugar%s\n", estrategia == RUSH ? "rush" : "fan out",
                     P.op.visto ? "" : " (oponente nao visto na contagem)");
        } else
#if ZIG_MODO >= 3
        // Fan out: zigue-zague em volta da linha de largada, esteja o oponente visto ou não (o robô larga de frente para ele)
        if (estrategia == FAN_OUT) entra(LEQUE); else
#endif
        if (estrategia == RUSH && arrancadaLigada && !rastreio) {
          // Rush: arrancada reta, sem olhar a busca nem a mira (RUSH_ARRANCADA, config.h)
          entra(ATAQUE);
          arrancada = true; tArrancada = P.t_ms; tVistoSeguido = 0; dArrancada = cinematica_dist(); arrancadaLenta = false;
          Log.printf("# rush: arrancada reta%s\n", P.op.visto ? "" : " (oponente nao visto na contagem)");
        } else if (P.op.visto) abertura();            // quem já está à vista recebe a abertura da estratégia
      }
      break;

    case BUSCA:
      led(false);                                    // em luta o LED fica apagado
      if (rushFrente) {
        if (procuraPasso()) break;                   // procura da largada em pulsos (Rush e Fan out)
      }
      if (P.op.visto) { decideComOponente(); break; }
      busca();
      break;

    case MIRA:
      if (!P.op.visto)    { if (P.op.contato) { entra(ATAQUE); break; } entra(BUSCA); break; }
      if (atrasColado())  { entra(ATAQUE_RE); break; }
      if (podeFlanquear()) { entra(FLANCO); break; }
      if (podeLeque())     { entra(LEQUE); break; }
      if (P.op.centrado)  { entra(ATAQUE); break; }
      mira(P.op.angulo);                             // curva até ANG_MIRA_CURVA, giro no eixo acima disso
      break;

    case RASTREIO: {                                 // DIP 4: gira parado com o oponente na frente; ataca com o rumo travado
      if (rtFreio) {                                 // corte do ataque: primeiro o contrapulso
        if (!freioRastreio(dt)) break;
        rtFreio = false; tRtRef = 0;
      }
      if (P.op.contato || colados(true)) { rastreioLibera = true; entra(ATAQUE); break; }
      if (atrasColado())   { entra(ATAQUE_RE); break; }
      if (!P.op.visto) {
        // sumiu: gira parado para a caixa do mapa enquanto ela vale (MANOBRA_PERDE_MS), depois a busca de sempre
        tRtRef = 0; eRtValido = false;
        if (!segueCaixa()) { entra(BUSCA); break; }
        cinematica_comanda(0, constrain(K_MIRA * P.op.angulo, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS));
        break;
      }
      if (podeFlanquear()) { entra(FLANCO); break; }
      if (podeLeque())     { entra(LEQUE); break; }
      // ângulo filtrado: a medida de um oponente quase na frente pula entre os sensores (-20, 0 e +20 graus), e o giro
      // parado seguia cada pulo, com as rodas trocando de sentido a cada medida (vaivém da competição de 01/12)
      if (!eRtValido) { eRtFiltro = P.op.angulo; eRtValido = true; }
      else eRtFiltro += (P.op.angulo - eRtFiltro) * (dt / (RASTREIO_FILTRO_MS / 1000.0f + dt));
      float e = eRtFiltro;
      float rumo = cinematica_giro() + e;            // rumo do oponente no dojô: giro do robô mais o ângulo medido
      bool alinhado = fabsf(e) <= RASTREIO_ALINHA_DEG;
      if (!tRtRef || !alinhado || fabsf(rumo - rumoRtRef) > RASTREIO_RUMO_DEG) { tRtRef = marca_ms(P.t_ms); rumoRtRef = rumo; }
      bool vindo = P.op.aproximacao >= RASTREIO_VINDO_MMS;    // o oponente vem na direção do robô
      const char* motivo = rastreioPerto() && fabsf(e) <= RASTREIO_CORTA_DEG          ? "perto"
                         : vindo && fabsf(e) <= RASTREIO_CORTA_DEG                     ? "vindo de frente"
                         : tLargada && P.t_ms - tLargada < RASTREIO_LARGADA_MS && fabsf(e) <= RASTREIO_CORTA_DEG ? "largada"
                         : alinhado && P.t_ms - tRtRef >= RASTREIO_TRAVA_MS            ? "rumo travado"
                         : RASTREIO_PACIENCIA_MS > 0 && alinhado && t >= RASTREIO_PACIENCIA_MS ? "paciencia"
                         : nullptr;
      // depois de um corte, a mira parada fica pelo menos RASTREIO_PAUSA_MS antes de atacar de novo (contra o vaivém)
      if (motivo && tRtCortou && P.t_ms - tRtCortou < RASTREIO_PAUSA_MS) motivo = nullptr;
      if (motivo) {
        Log.printf("# rastreio: ataque (%s), oponente a %+.0f graus e %.0f mm\n", motivo, e, distOponente());
        rastreioLibera = true; entra(ATAQUE); break;
      }
      // vindo na direção do robô, ou perto, e ainda fora da frente: a mira de sempre (curva andando), para receber de frente
      // e com embalo; longe, parado ou andando de lado: giro parado, sem avançar
      if ((vindo || rastreioPerto()) && fabsf(e) <= ANG_MIRA_CURVA) { mira(e); break; }
      // alinhado: parado, esperando o rumo travar; o giro parado até ele começa com o ângulo filtrado além de
      // RASTREIO_ALINHA_DEG + RASTREIO_HISTERESE_DEG e acaba dentro de RASTREIO_ALINHA_DEG (sem liga-desliga na borda da faixa)
      if (fabsf(e) > RASTREIO_ALINHA_DEG + RASTREIO_HISTERESE_DEG) rtGirando = true;
      else if (alinhado) rtGirando = false;
      if (!rtGirando) cinematica_comanda(0, 0);
      else cinematica_comanda(0, constrain(K_MIRA * e, -(float)GIRO_MIRA_MAX_DPS, (float)GIRO_MIRA_MAX_DPS));
      break;
    }

    case FLANCO:
      // na abertura até a linha o robô não reage ao oponente perdido: a posição estimada mira o fim
      if (!(FLANCO_LARGADA_LINHA && aberturaFlanco) && !P.op.visto && !segueCaixa()) { entra(BUSCA); break; }
      flanco(t);
      break;

    case LEQUE:                                      // Fan out: zigue-zague de primitivas medidas
      leque(dt);
      break;

    case ATAQUE_RE: {                                // empurrão de ré com o oponente colado atrás
      // Colado na traseira, o ToF de trás perde a leitura: a lente fica 4 mm para dentro da face de trás, e com o
      // oponente encostado ela fica cega. Antes do encosto, o empurrão continua por T_SEGURA_CONTATO_MS depois da última
      // vez em que o oponente foi visto ali; depois do encosto, como no ATAQUE de frente (EMPURRA_SEGURA_MS), a ré segue
      // com tudo, reta, mesmo sem ver o oponente, e só larga se ele aparecer claramente em outro lado. A borda de trás
      // (decideFuga, acima do switch) encerra. Na competição de 01/12 o robô dava uma batidinha de ré, perdia o oponente
      // encostado e saía girando.
      float e = erroRe();
      const bool encostado = colados(false) || (atrasColado() && P.rumo.dist_mm <= OPONENTE_LADO_MM / 2 + CONTATO_MM + 20);
      if (atrasColado()) tReVisto = P.t_ms;
      if (encostado) tUltContatoRe = marca_ms(P.t_ms);
      const bool segura = P.t_ms - tReVisto <= T_SEGURA_CONTATO_MS;
      const bool empurra = tUltContatoRe && P.t_ms - tUltContatoRe <= EMPURRA_SEGURA_MS;
      const bool outroLado = P.op.visto && fabsf(e) > 60 && P.op.dist_mm > CONTATO_MM * 2 && !colados(false);
      if (!P.op.visto && !segura && !empurra) { entra(BUSCA); break; }
      if (P.op.visto && (fabsf(e) > angRe() + 15 || P.rumo.dist_mm > DIST_RE_MM + 80) && (!empurra || outroLado)) { entra(MIRA); break; }
      // antes do encosto a correção de giro é a da mira (K_MIRA); encostado, a do empurrão de frente (K_ATAQUE), para as duas
      // rodas ficarem perto do máximo; sem ver o oponente, ou com ele fora da faixa da ré, reto
      const bool mira = P.op.visto && fabsf(e) <= angRe() + 15;
      cinematica_comanda(-VEL_MAX_MMS, mira ? (empurra ? K_ATAQUE : K_MIRA) * e : 0);
      break;
    }

    case ATAQUE:
      if (arrancada) {
        // arrancada do Rush: reto com tudo; só o contato, o oponente confirmado sem interrupção, o tempo máximo e a borda
        // (acima, antes do switch) acabam com ela
        if (P.op.visto) { if (!tVistoSeguido) tVistoSeguido = marca_ms(P.t_ms); } else tVistoSeguido = 0;
        const char* motivo = P.op.contato ? "contato"
                           : (tVistoSeguido && P.t_ms - tVistoSeguido >= RUSH_CONFIRMA_MS) ? "oponente confirmado"
                           : (P.t_ms - tArrancada >= RUSH_ARRANCADA_MAX_MS) ? "tempo maximo" : nullptr;
        if (!motivo) {
          // Depois de RUSH_LIVRE_MM sem ver o oponente, a faixa do outro lado pode estar perto: a arrancada segue reta na
          // fração RUSH_VEL_FIM da velocidade, para o robô conseguir parar nela (Felipe, 05/11: largando na ponta, com o
          // oponente fora do caminho, ele chegava na faixa com tudo e não parava). Com o oponente visto, segue com tudo.
          bool lenta = RUSH_LIVRE_MM > 0 && !P.op.visto && cinematica_dist() - dArrancada >= RUSH_LIVRE_MM;
          if (lenta && !arrancadaLenta) {
            arrancadaLenta = true;
            Log.printf("# rush: %d mm sem ver o oponente: %.0f%% da velocidade ate a faixa\n", RUSH_LIVRE_MM, RUSH_VEL_FIM * 100);
          }
          cinematica_comanda(VEL_MAX_MMS * (lenta ? RUSH_VEL_FIM : 1.0f), P.op.centrado ? K_ATAQUE * P.op.angulo : 0);
          break;
        }
        arrancada = false;
        Log.printf("# rush: fim da arrancada em %u ms (%s, oponente a %+.0f graus)\n", (unsigned)(P.t_ms - tArrancada), motivo,
                   P.op.angulo);
        if (P.op.contato) tUltContato = marca_ms(P.t_ms);
      }
      // Com o oponente colado na frente, o ToF pode perder a leitura por um instante: o empurrão
      // continua (P.op.contato) e o robô só volta a mirar quando o alvo sai do centro com folga.
    {
      // Depois de encostar, o empurrão vai até a borda (pedido do Felipe, 30/10: o robô dava só um toque e largava):
      // por EMPURRA_SEGURA_MS depois do último contato o robô continua empurrando mesmo sem ver o oponente ou com ele
      // um pouco fora do centro; só larga se o oponente aparecer claramente em outro lado. A borda (decideFuga) encerra.
      bool empurra = tUltContato && P.t_ms - tUltContato <= EMPURRA_SEGURA_MS;
      bool outroLado = P.op.visto && fabsf(P.op.angulo) > 60 && P.op.dist_mm > CONTATO_MM * 2;
      // Antes do contato, uma falha curta dos ToF não vira giro: com o oponente visto na frente há até ATAQUE_SEGURA_MS,
      // o ataque segue reto (um robô de 1 kg e 15 cm de lado não sai da frente nesse tempo), e o oponente fora do centro
      // só vira mira depois de ATAQUE_ABERTO_MS seguidos, ou na hora se estiver aberto demais (ATAQUE_ABERTO_DEG)
      bool naFrente = P.op.visto && fabsf(P.op.angulo) <= CENTRO_DEG + 6;
      if (naFrente || P.op.contato) tAtqFrente = marca_ms(P.t_ms);
      bool segura = tAtqFrente && P.t_ms - tAtqFrente <= ATAQUE_SEGURA_MS;
      bool aberto = P.op.visto && !P.op.centrado && fabsf(P.op.angulo) > CENTRO_DEG + 6;
      if (!aberto) tAtqAberto = 0;
      else if (!tAtqAberto) tAtqAberto = marca_ms(P.t_ms);
      bool abertoFirme = aberto && (fabsf(P.op.angulo) > ATAQUE_ABERTO_DEG || P.t_ms - tAtqAberto >= ATAQUE_ABERTO_MS);
      // Rastreio (DIP 4): longe do oponente, sem contato e sem empurrão, o ataque não segue às cegas. O oponente fora de
      // RASTREIO_CORTA_DEG por RASTREIO_CORTA_MS, ou perdido de vista (a última medida longe), corta o ataque.
      // O oponente vindo na direção do robô (RASTREIO_VINDO_MMS) não corta: ele é recebido de frente.
      // o ataque dura pelo menos RASTREIO_ATAQUE_MIN_MS antes de poder ser cortado (contra o vaivém)
      if (rastreio && !arrancada && !P.op.contato && !empurra && !colados(true) && P.op.aproximacao < RASTREIO_VINDO_MMS &&
          t >= RASTREIO_ATAQUE_MIN_MS) {
        if (P.op.visto) dAtqUlt = distOponente();
        bool longe = P.op.visto ? dAtqUlt > RASTREIO_PERTO_MM : (dAtqUlt == 0 || dAtqUlt > RASTREIO_PERTO_MM);
        // ângulo filtrado: a medida pula entre os ToF da frente; a falha de medida não corta (a perda de vista é a do
        // ataque normal, abaixo), só o oponente firme de lado, fora dos três ToF da frente (config.h, 13/12)
        if (P.op.visto) {
          if (!eAtqValido) { eAtqFiltro = P.op.angulo; eAtqValido = true; }
          else eAtqFiltro += (P.op.angulo - eAtqFiltro) * (dt / (RASTREIO_FILTRO_MS / 1000.0f + dt));
        }
        bool fora = P.op.visto && eAtqValido && fabsf(eAtqFiltro) > RASTREIO_CORTA_DEG;
        if (!fora) tRtCorta = 0;
        else if (!tRtCorta) tRtCorta = marca_ms(P.t_ms);
        if (longe && fora && P.t_ms - tRtCorta >= RASTREIO_CORTA_MS) { cortaAtaque("oponente mudou de rumo", dt); break; }
      }
      if (empurra && !P.op.visto && P.op.frente_livre) {
        // o oponente saiu da frente no empurrão (caiu do dojô): recuo da borda, que o robô provavelmente está nela
        Log.printf("# empurrao: frente livre %u ms depois do contato (oponente caiu?): recuo\n", (unsigned)(P.t_ms - tUltContato));
        tUltContato = 0;
        if (largadaSemRe()) { cinematica_para(); entra(BUSCA); break; }
        toqueFrente = 0; frenteLimpa = false; ladoBorda = 0;
        entra(RECUO);
        break;
      }
      if (!P.op.visto && !P.op.contato && !empurra && !segura) { entra(BUSCA); break; }
      if (abertoFirme && !P.op.contato && (!empurra || outroLado)) { entra(MIRA); break; }
    }
#if MODO_DEFENSIVO
      cinematica_para();                             // no modo defensivo a lâmina fica parada no chão
#else
      // empurrão na velocidade máxima, com uma correção de giro pequena (K_ATAQUE, menor que a da
      // mira) para o oponente não escorregar para fora do centro: até CENTRO_DEG o giro pedido é pequeno
      // sem sensor confirmando (oponente colado demais para o ToF), reto: a caixa do rastreador pula com o oponente
      // colado, e de 30/10 a 31/10 o empurrão que seguia a caixa (e acabava com ela a mais de 30 graus) virava toquinho
      cinematica_comanda(VEL_MAX_MMS, P.op.visto ? K_ATAQUE * P.op.angulo : 0);
#endif
      break;

    case DESTRAVA:                                   // solta a quina presa e volta a mirar
      if (t < (destravaComRe ? T_DESTRAVA_RE_MS : T_DESTRAVA_AVANCO_MS))
        cinematica_comanda(destravaComRe ? -VEL_MAX_MMS : VEL_MAX_MMS, 0);
      else { entra(BUSCA); if (P.op.visto) decideComOponente(); }
      break;

    case RECUO: {                                    // o robô recua enquanto a frente vê branco
      // Recuo que não tira a frente do branco em T_RECUO_BLOQ_MS indica o robô preso entre a
      // borda e o oponente (ou patinando): o recuo vira uma curva de ré, que desencaixa a traseira
      // e vira a frente para o centro do dojô (ou para longe do lado da borda).
      float w = 0;
      if (t >= T_RECUO_BLOQ_MS && P.borda.frente) {
        int8_t s = arenaOk() ? (P.arena.ang >= 0 ? 1 : -1) : (ladoBorda != 0 ? -ladoBorda : 1);
        w = s * GIRO_BORDA_DPS * 0.6f;
      }
      cinematica_comanda(-VEL_MAX_MMS, w, PERFIL_BORDA);
      // o segundo sensor da frente tocando o branco ainda no embalo para a frente dá o ângulo da batida
      uint8_t m = frenteNoBranco();
      if ((m & ~toqueFrente) && toqueFrente) {
        distToque2 = cinematica_dist();
        if (toqueFrente != 3) memoriaBorda(toqueFrente, distToque2 - distToque1, false);
      }
      toqueFrente |= m;
      if (P.borda.tras) { preparaGiro(); entra(GIRO_BORDA); break; }   // a traseira chegou na borda: fim do recuo
      if (P.borda.frente) { tBordaLimpa = P.t_ms; frenteLimpa = false; }   // ainda no branco: o tempo é renovado
      else {
        if (!frenteLimpa) { frenteLimpa = true; distLimpa = cinematica_dist(); }
        // ré mínima depois da faixa (RECUO_MIN_MM), para o giro inteiro caber sem os sensores da frente voltarem ao branco
        bool reFeita = distLimpa - cinematica_dist() >= RECUO_MIN_MM || P.t_ms - tBordaLimpa >= T_RECUO_MIN_MAX_MS;
        if (atrasColado() && P.t_ms - tBordaLimpa >= T_RECUO_EXTRA_MS) entra(ATAQUE_RE);   // o recuo já empurra o oponente de trás
        else if (reFeita && P.t_ms - tBordaLimpa >= T_RECUO_EXTRA_MS) { preparaGiro(); entra(GIRO_BORDA); }
      }
      break;
    }

    case AVANCO_BORDA:                               // o robô avança enquanto a traseira vê branco
      if (saidaDentro) {
        // saída para dentro: reto com a frente para dentro do dojô, vigiando o oponente; a borda leva à fuga normal
        // (regra da borda acima, que vale nesta fase)
        if (P.op.visto)   { decideComOponente(); break; }
        if (P.op.contato) { entra(ATAQUE); break; }
        cinematica_comanda(BORDA_SAIDA_VEL_MMS, 0);
        if (cinematica_dist() - distSaida0 >= BORDA_SAIDA_MM || P.t_ms - tSaida >= T_BORDA_SAIDA_MAX_MS) fimDaFuga();
        break;
      }
      cinematica_comanda(VEL_MAX_MMS, 0, PERFIL_BORDA);
      if (P.borda.frente) { entra(GIRO_BORDA); preparaGiro(); break; } // a frente também chegou: hora de girar
      if (P.borda.tras) tBordaLimpa = P.t_ms;
      else if (P.t_ms - tBordaLimpa >= T_RECUO_EXTRA_MS) saiParaDentro();   // já de frente para dentro do dojô
      break;

    case SAIDA_LATERAL: {                            // borda em um lado: curva para dentro, roda de dentro parada
      // ladoBorda -1 é a borda na esquerda: a roda esquerda vai para a frente e a direita fica
      // parada, e o robô vira para a direita (giro negativo, para dentro)
      float w = ladoBorda * VEL_MAX_MMS / BITOLA_MM * (float)RAD_TO_DEG;
      cinematica_comanda(VEL_MAX_MMS / 2, w, PERFIL_BORDA);
      bool lado = false;
      for (uint8_t i = 0; i < N_BORDA; i++)
        if ((P.borda.mascara & (1u << i)) && BORDA[i].lado == ladoBorda) lado = true;
      if (lado) tBordaLimpa = P.t_ms;
      else if (P.t_ms - tBordaLimpa >= T_RECUO_EXTRA_MS) { entra(GIRO_BORDA); preparaGiro(); }
      else if (P.borda.frente && !lado) { entra(RECUO); }
      break;
    }

    case GIRO_BORDA: {                               // giro para o centro, vigiando o oponente
      // O giro acaba quando a cinemática estima o ângulo pedido, e não por um tempo fixo;
      // T_GIRO_BORDA_MAX_MS é só a segurança para o caso de a estimativa não chegar lá.
      int8_t sentido = alvoGiro >= 0 ? 1 : -1;
      cinematica_comanda(0, sentido * GIRO_BORDA_DPS);
      if (P.op.visto)                                          decideComOponente();
      else if (fabsf(cinematica_giro()) >= fabsf(alvoGiro) - 10 || t >= T_GIRO_BORDA_MAX_MS) saiParaDentro();
      break;
    }

    default:
      entra(ESPERA);                                 // estado inválido: retorno ao início por segurança
  }
}
