// oponente.cpp
// Módulo dos sensores de oponente VL53L0X (placas CJVL53L0XV2 / GY-530), 5 ou 7 conforme o QTD_TOF.
// Ele cuida de quatro coisas: ligar os sensores e dar um endereço I2C para cada um, ler as
// distâncias, descartar o que cai fora do dojô e juntar as leituras em um único oponente.
//
// Divisão entre os núcleos (SENSORES_NUCLEO): a leitura pelo I2C, o descarte e o passo do
// rastreador rodam numa tarefa do FreeRTOS no núcleo 0 (tof_ciclo); o loop, no núcleo 1, só lê a
// estimativa pronta (oponente_funde). O I2C passa por um mutex, porque alguns comandos do
// terminal (init, scan) também usam o barramento, e as mensagens da tarefa saem pelo loop, já
// que o Log não pode ser escrito pelos dois núcleos ao mesmo tempo. Sem a tarefa (SENSORES_NUCLEO
// -1, ou no simulador do computador), o tof_ciclo roda dentro do loop.
//
// Cuidados com as placas clone, medidos na bancada: os pinos SDA e SCL têm pull-up para
// 2,8 V e não têm conversor de nível, então funcionam direto no ESP32 (3,3 V) mas não no
// Arduino de 5 V. O XSHUT também não tem conversor, por isso o código nunca coloca nível
// alto nele: para desligar o pino vira saída em LOW e para ligar vira entrada com o pull-up
// interno do ESP32 (cerca de 45 kOhm para 3,3 V), que fica abaixo do máximo do chip (3,6 V).

#include "oponente.h"
#include "config.h"
#include "telemetria.h"
#include "rastreador.h"
#include "cinematica.h"
#include "arena.h"
#include <Wire.h>
#include <VL53L0X.h>
#include <Preferences.h>
#include <math.h>
#include <stdlib.h>

#if defined(ARDUINO_ARCH_ESP32) && SENSORES_NUCLEO >= 0
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#define COM_TAREFA 1
static TaskHandle_t      tarefa = nullptr;
static SemaphoreHandle_t mutexI2C = nullptr;
static portMUX_TYPE      travaEv = portMUX_INITIALIZER_UNLOCKED;
#define TRAVA_EV()    portENTER_CRITICAL(&travaEv)
#define DESTRAVA_EV() portEXIT_CRITICAL(&travaEv)
#else
#define COM_TAREFA 0
#define TRAVA_EV()
#define DESTRAVA_EV()
#endif

static VL53L0X  sensor[TOF_MAX];        // um objeto da biblioteca Pololu para cada sensor
static volatile bool ok[TOF_MAX];       // sensor respondendo
static volatile int16_t bruto[TOF_MAX], filtrado[TOF_MAX];   // leitura crua e leitura corrigida com mediana
static int16_t  hist[TOF_MAX][3];       // últimas 3 leituras de cada sensor, para a mediana
static uint8_t  hIdx[TOF_MAX];          // posição atual no histórico circular
static uint32_t tUlt[TOF_MAX];          // momento da última medida nova
static volatile uint32_t tColado[TOF_MAX];   // última medida abaixo de TOF_MIN_MM: algo encostado no sensor
static bool     obstruido[TOF_MAX];      // leitura colada já parado antes da luta: fio, lâmina ou poeira na lente
static volatile uint16_t seq[TOF_MAX];  // contador de medidas novas
static uint8_t  errI2C[TOF_MAX];        // erros de I2C seguidos (sensor que sumiu do barramento)
static uint32_t hashUlt[TOF_MAX];       // resultado anterior do chip (12 bytes), para achar o chip congelado
static uint8_t  nIgual[TOF_MAX];        // resultados seguidos iguais byte a byte
static uint8_t  nSemMedida[TOF_MAX];    // consultas seguidas em que o chip respondeu no I2C sem medida nova
static uint32_t tChute[TOF_MAX];        // reinício da medida contínua de um chip travado (0 = nenhum em curso)
static uint8_t  nFalhaRetry[TOF_MAX];   // tentativas seguidas sem religar (espera dobrada na luta)
static uint32_t tProxRetry[TOF_MAX];    // próxima tentativa na luta deste sensor
static uint8_t  ordemRetry[TOF_MAX];    // sensores na ordem das tentativas: os da frente primeiro
static uint8_t  ordemLeitura[TOF_MAX];  // sensores na ordem da leitura: os da frente por último (TOF_LE_FRENTE_NO_FIM)
static int8_t   idxCentro = -1;       // índice do sensor central

// calibração: leitura corrigida = ganho * bruto + offset
static float    calGanho[TOF_MAX];
static float    calOffset[TOF_MAX];
static bool     calNvs[TOF_MAX];        // true quando a calibração veio do comando "cal" e está gravada
static Preferences prefs;             // acesso à memória NVS do ESP32

// fundo (FUNDO_* no config.h): faixa ignorada de cada sensor, já com a folga; 0 = sem fundo. A tarefa dos sensores lê
// a faixa e, durante a medida, soma as leituras; o loop começa e termina a medida e grava o resultado.
static volatile int16_t fundoMin[TOF_MAX], fundoMax[TOF_MAX];
// Sinal (MCPS) da leitura mais forte dentro da faixa do fundo no aprendizado; 0 = desconhecido (faixa gravada por
// firmware anterior). Dentro da faixa, uma leitura FUNDO_SINAL_FATOR vezes mais forte que isso é um objeto de verdade
// (o oponente perto), e não o fundo: o chão visto pela borda de baixo do cone devolve pouco sinal (0,2 a 0,5 MCPS no
// tofcal vazio do robô), e o oponente preto a 8 cm devolve uns 4 MCPS.
static volatile float    fundoSinal[TOF_MAX];
static bool fundoForte(uint8_t i, float sinal) {
  if (FUNDO_SINAL_FATOR <= 0 || fundoSinal[i] <= 0) return false;
  float lim = FUNDO_SINAL_FATOR * fundoSinal[i];
  return sinal >= (lim > FUNDO_SINAL_MIN_MCPS ? lim : FUNDO_SINAL_MIN_MCPS);
}
static volatile bool     aprendendo = false;
static volatile uint8_t  apModo = 0;               // 1: com nada na frente; 2 e 3: adversário perto e longe (tofcal)
static bool              apCentro = false;         // modo 1 com o robô no centro do dojô (tofcal vazio)
static int8_t            apSo = -1;                // modo 1 só para um sensor (tofcal vazio NOME); -1: todos
static uint8_t           tcProg[TOF_MAX];          // progresso da calibração no dojô, por sensor (TC_*)
static int8_t            tcAlvo = -1;              // sensor da rodada da calibração no dojô (-1: todos)
static volatile uint8_t  alvoI = 0;                // sensor medido nos modos 2 e 3
static volatile int16_t  alvoJan0 = 0, alvoJan1 = 0;   // janela de distância aceita nessa medida
static uint32_t          aprendeFim = 0;
static volatile uint16_t apN[TOF_MAX], apK[TOF_MAX];
static volatile int16_t  apMin[TOF_MAX], apMax[TOF_MAX];
// amostras do aprendizado com nada na frente: distância corrigida e sinal (milésimos de MCPS) das medidas que passam
// no status do chip; apT conta todas as medidas, até as sem alvo. Os dois vetores (uns 5,6 KB) ficam na memória livre
// só durante o aprendizado: com o Wi-Fi, a memória estática da ESP32 não tem folga para eles o tempo todo. Com o
// rastreador ligado, eles ficam no rascunho dele (rastreador_rascunho), e o rastreador para enquanto isso: desde os
// alcances de 650 mm (30/10) o mapa ocupa uns 78 KB, e com o Wi-Fi o malloc dos 5,6 KB falhava ("sem memoria livre").
#define AP_AMOSTRAS 200
static volatile bool     apEmprestado = false;   // amostras no rascunho do rastreador (que fica parado)
static int16_t* volatile apC = nullptr;   // [TOF_MAX * AP_AMOSTRAS]
static uint16_t* volatile apS = nullptr;
#define AP(i, k) ((uint16_t)(i) * AP_AMOSTRAS + (k))
static volatile uint16_t apM[TOF_MAX], apT[TOF_MAX];
// resultado do último aprendizado para o terminal: leituras falsas, sinal mais forte delas e objeto fixo visto
static uint16_t          apFalsas[TOF_MAX];
static float             apSinalMax[TOF_MAX];
static int16_t           apFixo[TOF_MAX];
static bool              apCopiado[TOF_MAX];      // sinal copiado dos outros sensores (este via algo além do alcance)
static bool              apFixoFundo[TOF_MAX];    // leitura firme longe (até FUNDO_FIXO_MAX_MM) que virou fundo
// calibração no dojô com o adversário (tofcal perto/longe): retorno dele em cada sensor, sinal vezes distância ao
// quadrado (MCPS.m², 0 = não medido, gravado na NVS), e o resultado das últimas medidas para o terminal
static float             kAlvo[TOF_MAX];
static uint16_t          alvoN[TOF_MAX];
static int16_t           alvoPertoMm[TOF_MAX], alvoLongeMm[TOF_MAX];
static float             alvoPertoS[TOF_MAX], alvoLongeS[TOF_MAX];
static uint8_t           alvoRes[TOF_MAX];        // longe: 0 não viu, 1 sinal mantido, 2 sinal baixado, 3 baixado até o ruído,
                                                  // 4 o fundo do sensor esconde o adversário
// o que aconteceu com cada medida do sensor medido (TofAlvoDiag): contado pela tarefa dos sensores durante a medida
static volatile uint16_t adSem, adStatus, adVal, adFora, adFundo, adFraco;
static volatile float    adSomaC, adSomaS;

// filtro de leitura falsa (TOF_* no config.h): sinal mínimo aprendido de cada sensor (0 = vale TOF_SINAL_MIN_MCPS),
// liga/desliga gravado na NVS e estado da confirmação
static volatile float    sinalMin[TOF_MAX];
static volatile bool     filtroLigado = true;
static int16_t           cAnt[TOF_MAX], cAnt2[TOF_MAX];   // duas últimas medidas que passaram no status, no sinal e no fundo
static uint8_t           nSeg[TOF_MAX];                   // medidas seguidas na mesma distância
// diagnóstico (comando tofdiag): contadores desde o boot, lidos pelo loop por diferença
static volatile uint32_t dgTot[TOF_MAX], dgAlvo[TOF_MAX], dgStatus[TOF_MAX], dgFraca[TOF_MAX], dgFundo[TOF_MAX],
                         dgPulo[TOF_MAX], dgOk[TOF_MAX];
static volatile uint32_t dgSt[TOF_MAX][16];
static volatile float    dgAmb[TOF_MAX], dgSinOk[TOF_MAX], dgSinFalso[TOF_MAX];
static volatile float    ultSinal[TOF_MAX], ultAmb[TOF_MAX];
static volatile uint8_t  ultSt[TOF_MAX];

// estado da fusão (núcleo 1)
static float    ultAng = 0;
static int8_t   ultLado = 0;
static uint32_t tVisto = 0;
static bool     jaViu = false;
static uint32_t passoAnt = 0;         // último passo do rastreador já usado na aproximação
static float    rhoAnt = 0, aprox = 0;
static uint32_t tRhoAnt = 0;

// dados para o rastreador: última medida corrigida de cada sensor, sem a mediana
// (-1 significa que mediu e não tem nada no alcance; -2 significa sem medida válida)
static volatile int16_t ultZ[TOF_MAX];
static int16_t  alcance[TOF_MAX];      // maior leitura que ainda fica dentro do raio TOF_ALCANCE_MM em volta do robô
static uint16_t seqUsado[TOF_MAX];     // última medida já entregue ao rastreador
static bool     usaBayes = false;    // true quando o rastreador conseguiu memória e está ativo
static volatile int8_t mapaPedido = -1;   // pedido do loop para a tarefa dos sensores: 1 montar o mapa, 0 devolver, -1 nada
static uint32_t tPasso = 0;          // momento do último passo do rastreador

// perfil do oponente (claro ou escuro): orçamento de tempo de cada medida e tempo para perder o alvo
static volatile bool escuroAtual = false, escuroPedido = false;
static volatile uint32_t periodoMs = TOF_TIMING_US / 1000;
static volatile uint32_t perdeMs = FUSAO_PERDE_MS;

// pedidos do núcleo 1 para a tarefa e avisos da tarefa para o núcleo 1
static volatile bool     manutencaoLiberada = false;
static uint32_t          tRetry = 0;
static volatile uint32_t tTrasBranco = 0;          // última vez em que a borda de trás estava no branco
static volatile bool     trasBrancoJa = false;
static uint16_t          evCaiu = 0, evVoltou = 0, evTravou = 0;  // sensores que caíram, voltaram ou travaram (Log)
static uint16_t          evChute = 0, evMediu = 0;   // medida reiniciada num chip travado e chip que voltou a medir com isso
static volatile uint16_t msChute[TOF_MAX];          // tempo sem medida quando a medida foi reiniciada, para o Log
static volatile uint16_t msVolta[TOF_MAX];          // duração do último religamento, para o Log
static volatile bool     evBarramento = false;      // barramento I2C reiniciado (Log)
static bool              barramentoAvisado = false; // aviso só no primeiro reinício, até algum sensor voltar
static volatile uint16_t descartes = 0;             // leituras descartadas por cair fora do dojô
// memória da borda da frente (BORDA_MEM_*): reta da faixa no referencial da batida e pose do robô nele (núcleo 0)
static volatile bool     memPedido = false, memAtiva = false;
static volatile float    memNx = 1, memNy = 0, memL = 0;
static float             memX = 0, memY = 0, memTh = 0;
static uint32_t          memT0 = 0;

// Velocidade do I2C (comando i2c): o modo rápido só entra depois do teste de leitura e sai sozinho se der erro
static volatile uint32_t i2cHz = I2C_CLOCK_HZ;      // velocidade em uso
static bool              i2cGravado = false;        // modo rápido gravado na NVS
static volatile uint8_t  i2cPedido = 0;             // pedido do loop para a tarefa: 1 testar e ligar o rápido, 2 voltar ao normal
static volatile uint8_t  i2cAviso = 0;              // aviso da tarefa para o loop: 1 rápido ligado, 2 teste com erro, 3 voltou
                                                    // ao normal por erro com o robô em uso, 4 normal a pedido
static volatile uint16_t i2cTesteErros = 0;         // do último teste: erros e tempo médio de uma leitura (us)
static volatile uint32_t i2cTesteUs = 0;
static uint8_t           i2cErros = 0;              // erros de I2C com o modo rápido (núcleo 0)
static volatile bool     i2cCaiu = false;           // o modo rápido saiu por erro desde o boot (comando i2c)
static uint32_t          tI2cErro = 0;

// Tempos da tarefa dos sensores (comando tempo), em duas janelas: 0 com o robô parado e 1 da contagem ao fim da luta
struct Tm {
  uint32_t ms;                          // duração da janela
  uint32_t usI2C;                       // tempo dentro da leitura dos sensores (consultas e medidas)
  uint32_t med, usMed, usMedMax;        // medidas lidas e tempo de I2C de cada uma
  uint32_t n[TOF_MAX];                  // medidas de cada sensor
  uint16_t intMax[TOF_MAX];             // maior intervalo entre duas medidas do sensor (ms)
  uint32_t passos, usPasso, usPassoMax; // passos do mapa e custo de cada um
  uint32_t somaPassoMs;                 // soma dos intervalos entre os passos
  uint16_t passoMax;
  uint32_t nIdade, somaIdade;           // idade da medida mais nova do sensor central no começo do passo
  uint16_t idadeMax;
};
static Tm                tm[2];
static uint8_t           tmJ = 0;                   // janela em uso
static uint32_t          tmAnt = 0;                 // começo do ciclo anterior (ms)
static volatile bool     tmZera = false;            // pedido do loop: zerar a janela do robô parado

static const char* MOTIVO = "FALHOU (VCC/GND/SDA/SCL frouxo ou fio XSHUT deste sensor)";

// XSHUT: saída LOW desliga o sensor; entrada com pull-up liga sem nunca forçar nível alto
static void xshutDesliga(uint8_t i) { pinMode(TOF[i].xshut, OUTPUT); digitalWrite(TOF[i].xshut, LOW); }
static void xshutLiga(uint8_t i)    { pinMode(TOF[i].xshut, INPUT_PULLUP); }

// limpeza das leituras de um sensor (usada no boot e quando ele cai ou volta)
static void zeraLeitura(uint8_t i) {
  errI2C[i] = 0;
  bruto[i] = filtrado[i] = -1;
  ultZ[i] = -2;
  hist[i][0] = hist[i][1] = hist[i][2] = -1;
  cAnt[i] = cAnt2[i] = -1; nSeg[i] = 0;
  hashUlt[i] = 0; nIgual[i] = 0;
  nSemMedida[i] = 0; tChute[i] = 0;
  tUlt[i] = millis();
}

// Perfil do chip. No claro só o orçamento muda (os outros valores ficam os de fábrica, como
// sempre foram); no escuro entra o longo alcance. O chip precisa estar parado para receber os
// pulsos novos do laser, porque a troca refaz a calibração de referência.
static void aplicaPerfilChip(uint8_t i, bool escuro) {
  if (escuro) {
    sensor[i].setSignalRateLimit(ESCURO_SINAL_MCPS);
    sensor[i].setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, ESCURO_VCSEL_PRE);
    sensor[i].setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, ESCURO_VCSEL_FINAL);
    sensor[i].setMeasurementTimingBudget(ESCURO_TIMING_US);
  } else {
    sensor[i].setSignalRateLimit(0.25f);
    sensor[i].setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 14);
    sensor[i].setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 10);
    sensor[i].setMeasurementTimingBudget(TOF_TIMING_US);
  }
}

// Esta função liga um sensor, que acorda no endereço de fábrica 0x29, e passa ele para o
// endereço da tabela. Ela só funciona se nenhum outro sensor estiver no 0x29 naquele momento
// (os que falharam continuam com XSHUT em LOW).
static bool iniciaUm(uint8_t i) {
  xshutDesliga(i);
  delay(5);
  xshutLiga(i);
  delay(15);                          // o boot do sensor leva menos de 2 ms, 15 ms dá folga
  sensor[i] = VL53L0X();              // o objeto volta a apontar para o 0x29
  sensor[i].setTimeout(100);
  if (!sensor[i].init()) { xshutDesliga(i); return false; }
  sensor[i].setAddress(TOF[i].endereco);
  if (escuroAtual) aplicaPerfilChip(i, true);
  else sensor[i].setMeasurementTimingBudget(TOF_TIMING_US);   // perfil claro: exatamente como antes
  sensor[i].startContinuous(0);       // modo contínuo: o sensor mede sozinho, o código só busca o resultado
  return true;
}

// ==================== calibração (NVS é a memória que não apaga ao desligar) ====================

// O laço percorre os sensores e procura as chaves "<NOME>_g" e "<NOME>_o" na NVS;
// sem calibração gravada, o sensor usa ganho 1 e o offset do config.h.
static void calCarrega() {
  prefs.begin("tofcal", true);
  for (uint8_t i = 0; i < N_TOF; i++) {
    char kg[12], ko[12];
    snprintf(kg, sizeof(kg), "%s_g", TOF[i].nome);
    snprintf(ko, sizeof(ko), "%s_o", TOF[i].nome);
    if (prefs.isKey(kg) && prefs.isKey(ko)) {
      calGanho[i] = prefs.getFloat(kg, 1.0f);
      calOffset[i] = prefs.getFloat(ko, 0.0f);
      calNvs[i] = true;
    } else {
      calGanho[i] = 1.0f;
      calOffset[i] = TOF[i].offset_mm;
      calNvs[i] = false;
    }
    char k0[12], k1[12];
    snprintf(k0, sizeof(k0), "%s_f0", TOF[i].nome);
    snprintf(k1, sizeof(k1), "%s_f1", TOF[i].nome);
    if (prefs.isKey(k0) && prefs.isKey(k1)) { fundoMin[i] = (int16_t)prefs.getUShort(k0, 0); fundoMax[i] = (int16_t)prefs.getUShort(k1, 0); }
    else fundoMin[i] = fundoMax[i] = 0;
    char kf[12];
    snprintf(kf, sizeof(kf), "%s_fs", TOF[i].nome);
    fundoSinal[i] = fundoMax[i] > 0 && prefs.isKey(kf) ? prefs.getFloat(kf, 0.0f) : 0.0f;
    char ks[12];
    snprintf(ks, sizeof(ks), "%s_s", TOF[i].nome);
    sinalMin[i] = prefs.isKey(ks) ? prefs.getFloat(ks, 0.0f) : 0.0f;
    char kk[12];
    snprintf(kk, sizeof(kk), "%s_k", TOF[i].nome);
    kAlvo[i] = prefs.isKey(kk) ? prefs.getFloat(kk, 0.0f) : 0.0f;
  }
  filtroLigado = !prefs.isKey("filtro") || prefs.getUChar("filtro", 1) != 0;
  for (uint8_t i = 0; i < TOF_MAX; i++) {
    char kp[12];
    snprintf(kp, sizeof(kp), "%s_p", TOF[i].nome);
    tcProg[i] = i < N_TOF && prefs.isKey(kp) ? prefs.getUChar(kp, 0) : 0;
  }
  uint8_t a = prefs.isKey("tc_alvo") ? prefs.getUChar("tc_alvo", 0) : 0;   // 0: todos; 1 + índice: um sensor
  tcAlvo = a >= 1 && a <= N_TOF ? (int8_t)(a - 1) : -1;
  i2cGravado = prefs.isKey("i2c_rapido") && prefs.getUChar("i2c_rapido", 0) != 0;
  prefs.end();
}

// ==================== progresso da calibração no dojô (tofcal) ====================
// Chaves "<NOME>_p" (passos feitos e pulados) e "tc_alvo" (0 ou ausente: todos os sensores; 1 + índice: um sensor).
static void tcGrava(uint8_t i) {                  // com o prefs aberto
  char kp[12];
  snprintf(kp, sizeof(kp), "%s_p", TOF[i].nome);
  if (tcProg[i]) prefs.putUChar(kp, tcProg[i]); else prefs.remove(kp);
}
int8_t  tof_tc_alvo()          { return tcAlvo; }
uint8_t tof_tc_prog(uint8_t i) { return i < N_TOF ? tcProg[i] : 0; }
void tof_tc_recomeca(int8_t alvo) {
  if (alvo >= (int8_t)N_TOF) alvo = -1;
  prefs.begin("tofcal", false);
  tcAlvo = alvo < 0 ? -1 : alvo;
  if (tcAlvo < 0) prefs.remove("tc_alvo"); else prefs.putUChar("tc_alvo", (uint8_t)(tcAlvo + 1));
  for (uint8_t i = 0; i < N_TOF; i++) if (tcAlvo < 0 || i == tcAlvo) { tcProg[i] = 0; tcGrava(i); }
  prefs.end();
}
void tof_tc_marca(uint8_t i, uint8_t bits) {
  if (i >= N_TOF || (tcProg[i] & bits) == bits) return;
  tcProg[i] |= bits;
  prefs.begin("tofcal", false);
  tcGrava(i);
  prefs.end();
}
static bool tcResolvido(uint8_t p, uint8_t feito, uint8_t pulado) { return (p & (feito | pulado)) != 0; }
uint8_t tof_tc_proximo(int8_t* sensor) {
  if (tcAlvo >= 0) {
    const uint8_t p = tcProg[tcAlvo];
    *sensor = tcAlvo;
    if (!tcResolvido(p, TC_VAZIO, TC_PULA_VAZIO)) return 0;
    if (!tcResolvido(p, TC_PERTO, TC_PULA_PERTO)) return 1;
    if (!tcResolvido(p, TC_LONGE, TC_PULA_LONGE)) return 2;
    return 3;
  }
  *sensor = -1;
  for (uint8_t i = 0; i < N_TOF; i++) if (!tcResolvido(tcProg[i], TC_VAZIO, TC_PULA_VAZIO)) return 0;
  for (uint8_t i = 0; i < N_TOF; i++) {
    *sensor = i;
    if (!tcResolvido(tcProg[i], TC_PERTO, TC_PULA_PERTO)) return 1;
    if (!tcResolvido(tcProg[i], TC_LONGE, TC_PULA_LONGE)) return 2;
  }
  *sensor = -1;
  return 3;
}

// ==================== filtro de leitura falsa ====================
// Status do chip: 11 é medida completa; 8 e 10 são alvo perto demais, que só valem perto (o oponente encostado).
static bool statusValido(uint8_t st, int16_t c) {
  if (!TOF_FILTRO_STATUS) return true;
  if (st == 11) return true;
  return (st == 8 || st == 10) && c <= TOF_STATUS_PERTO_MM;
}
static float limiarSinal(uint8_t i) { return sinalMin[i] > 0 ? sinalMin[i] : TOF_SINAL_MIN_MCPS; }
static bool mesmaDistancia(int16_t a, int16_t b) {
  int16_t m = a < b ? a : b;
  return a > 0 && b > 0 && abs(a - b) <= TOF_SALTO_MM + TOF_SALTO_FRAC * m;
}

void tof_filtro_liga(bool on) {
  filtroLigado = on;
  prefs.begin("tofcal", false);
  prefs.putUChar("filtro", on ? 1 : 0);
  prefs.end();
  for (uint8_t i = 0; i < N_TOF; i++) { cAnt[i] = cAnt2[i] = -1; nSeg[i] = 0; }
}
bool  tof_filtro_ligado()        { return filtroLigado; }
float tof_sinal_min(uint8_t i)   { return i < N_TOF ? sinalMin[i] : 0.0f; }
float tof_sinal_limiar(uint8_t i){ return i < N_TOF && filtroLigado ? limiarSinal(i) : 0.0f; }
float tof_sinal_ult(uint8_t i)   { return i < N_TOF ? ultSinal[i] : 0.0f; }
float tof_ambiente_ult(uint8_t i){ return i < N_TOF ? ultAmb[i] : 0.0f; }
uint8_t tof_status_ult(uint8_t i){ return i < N_TOF ? ultSt[i] : 0; }
void tof_diag_le(uint8_t i, TofDiag& d) {
  d = TofDiag();
  if (i >= N_TOF) return;
  d.tot = dgTot[i]; d.alvo = dgAlvo[i]; d.status = dgStatus[i]; d.fraca = dgFraca[i]; d.fundo = dgFundo[i];
  d.pulo = dgPulo[i]; d.ok = dgOk[i]; d.amb = dgAmb[i]; d.sinOk = dgSinOk[i]; d.sinFalso = dgSinFalso[i];
  for (uint8_t k = 0; k < 16; k++) d.st[k] = dgSt[i][k];
}
// Até onde um oponente preto continua visível exigindo um sinal s (MCPS), pelo 1/d² do retorno: o preto some em
// ALCANCE_PRETO_MM com o limite do chip (0,25 MCPS no claro; ESCURO_SINAL_MCPS e ESCURO_ALCANCE_MM no escuro).
int16_t tof_alcance_preto(float s) {
  float lim = escuroAtual ? ESCURO_SINAL_MCPS : 0.25f;
  float alc = escuroAtual ? ESCURO_ALCANCE_MM : ALCANCE_PRETO_MM;
  if (s <= lim) return (int16_t)alc;
  return (int16_t)lroundf(alc * sqrtf(lim / s));
}

// ==================== fundo (peças do próprio robô no cone) ====================
static bool aprendeComeca(uint8_t modo, uint32_t ms) {
  if (aprendendo) return false;
  if (!apC && usaBayes) {
    // o rascunho do rastreador: pego com o I2C reservado, entre dois ciclos da tarefa dos sensores, então o passo do
    // rastreador não está no meio; o tofCiclo não chama o rastreador enquanto as amostras estão emprestadas
    const size_t nC = sizeof(int16_t) * TOF_MAX * AP_AMOSTRAS, nS = sizeof(uint16_t) * TOF_MAX * AP_AMOSTRAS;
    tof_i2c_pega();
    uint8_t* r = (uint8_t*)rastreador_rascunho(nC + nS);
    if (r) { apC = (int16_t*)r; apS = (uint16_t*)(r + nC); apEmprestado = true; }
    tof_i2c_solta();
  }
  if (!apC) apC = (int16_t*)malloc(sizeof(int16_t) * TOF_MAX * AP_AMOSTRAS);
  if (!apS) apS = (uint16_t*)malloc(sizeof(uint16_t) * TOF_MAX * AP_AMOSTRAS);
  if (!apC || !apS) { free(apC); free(apS); apC = nullptr; apS = nullptr; return false; }
  for (uint8_t i = 0; i < TOF_MAX; i++) {
    apN[i] = apK[i] = apM[i] = apT[i] = 0; apMin[i] = 32767; apMax[i] = 0;
    if (modo == 1) { apFalsas[i] = 0; apSinalMax[i] = 0; apFixo[i] = 0; apFixoFundo[i] = false; }
  }
  apModo = modo;
  aprendeFim = millis() + ms;
  __sync_synchronize();
  aprendendo = true;
  return true;
}
bool tof_fundo_aprende(bool centro, int8_t so) {
  if (so >= (int8_t)N_TOF) return false;
  if (!aprendeComeca(1, FUNDO_APRENDE_MS)) return false;
  apCentro = centro;
  apSo = so < 0 ? -1 : so;
  return true;
}
int8_t tof_fundo_so()       { return apSo; }
bool   tof_aprende_centro() { return apCentro; }
// Medida do adversário perto (a ALVO_PERTO_MM) ou longe (face de fora na linha onde começa a faixa branca) num sensor.
bool tof_alvo_mede(uint8_t i, bool longe) {
  if (i >= N_TOF || aprendendo) return false;
  if (longe) {
    float d = tof_alvo_longe_mm(TOF[i]);
    if (d < 20) return false;
    alvoJan0 = (int16_t)(0.6f * d); alvoJan1 = (int16_t)(1.5f * d);
  } else { alvoJan0 = TOF_MIN_MM; alvoJan1 = 3 * ALVO_PERTO_MM; }
  alvoI = i;
  alvoN[i] = 0;
  if (longe) alvoRes[i] = 0;
  adSem = adStatus = adVal = adFora = adFundo = adFraco = 0; adSomaC = adSomaS = 0;
  return aprendeComeca(longe ? 3 : 2, ALVO_MEDE_MS);
}
uint8_t tof_aprende_modo() { return aprendendo ? apModo : 0; }
// Libera as amostras. A tarefa dos sensores só escreve nelas com o I2C reservado e o aprendizado ligado: com o
// aprendizado desligado e o I2C pego aqui, ela não está no meio de uma escrita.
static void liberaAmostras() {
  tof_i2c_pega();
  int16_t* c = apC; uint16_t* s = apS;
  bool emprestado = apEmprestado;
  apC = nullptr; apS = nullptr;
  apEmprestado = false;                            // o rastreador volta a rodar no próximo ciclo
  tof_i2c_solta();
  if (!emprestado) { free(c); free(s); }
}
void tof_fundo_cancela() { aprendendo = false; liberaAmostras(); }
bool tof_fundo_aprendendo() { return aprendendo; }

static void ordena(int16_t* v, uint16_t n) {          // inserção: no máximo AP_AMOSTRAS valores, uma vez por aprendizado
  for (uint16_t a = 1; a < n; a++) { int16_t x = v[a]; int16_t b = a; while (b > 0 && v[b - 1] > x) { v[b] = v[b - 1]; b--; } v[b] = x; }
}

// Fim do aprendizado com nada na frente. Para cada sensor, com as medidas que passaram no status do chip:
//   fundo: se pelo menos FUNDO_FRACAO delas caem a até FUNDO_MAX_MM e ficam numa faixa estreita (FUNDO_ESPALHA_MM entre
//          os 10% mais perto e os 10% mais longe), é peça do robô: a faixa vira fundo, como antes;
//   sinal: as que sobram dentro do alcance são leituras falsas (o chão, reflexo). Se forem muitas e quase na mesma
//          distância, é um objeto de verdade na frente (parede, mão): nada é aprendido e o terminal avisa. Senão o
//          sensor passa a exigir TOF_SINAL_MARGEM vezes o sinal mais forte delas, no máximo TOF_SINAL_TETO_MCPS.
//          O retorno de um alvo além do alcance (gente em volta do dojô) esconde o do chão; o sensor que passou pelo
//          menos um quarto das medidas vendo algo assim, sem leitura falsa, usa o maior sinal aprendido pelos outros.
bool tof_fundo_terminou() {
  if (!aprendendo || apModo != 1 || (int32_t)(millis() - aprendeFim) < 0) return false;
  aprendendo = false;
  __sync_synchronize();
  tof_i2c_pega();                                  // espera a tarefa dos sensores terminar a volta em que estava
  tof_i2c_solta();
  if (!apC || !apS) return true;
  int16_t tmp[AP_AMOSTRAS];
  prefs.begin("tofcal", false);
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (apSo >= 0 && i != apSo) continue;          // tofcal vazio NOME: só esse sensor grava
    char k0[12], k1[12], ks[12];
    snprintf(k0, sizeof(k0), "%s_f0", TOF[i].nome);
    snprintf(k1, sizeof(k1), "%s_f1", TOF[i].nome);
    snprintf(ks, sizeof(ks), "%s_s", TOF[i].nome);
    uint16_t m = apM[i] < AP_AMOSTRAS ? apM[i] : AP_AMOSTRAS;
    // fundo: medidas perto, faixa estreita
    uint16_t nPerto = 0;
    for (uint16_t k = 0; k < m; k++) if (apC[AP(i, k)] <= FUNDO_MAX_MM) tmp[nPerto++] = apC[AP(i, k)];
    bool temFundo = false;
    if (ok[i] && apN[i] >= 10 && nPerto >= 5 && nPerto >= FUNDO_FRACAO * apN[i]) {
      ordena(tmp, nPerto);
      int16_t p10 = tmp[nPerto / 10], p90 = tmp[nPerto - 1 - nPerto / 10];
      if (p90 - p10 <= FUNDO_ESPALHA_MM) {
        int16_t a = p10 - FUNDO_TOL_MM, b = p90 + FUNDO_TOL_MM;
        fundoMin[i] = a < 1 ? 1 : a;
        fundoMax[i] = b;
        temFundo = true;
      }
    }
    char kf[12];
    snprintf(kf, sizeof(kf), "%s_fs", TOF[i].nome);
    if (temFundo) { prefs.putUShort(k0, (uint16_t)fundoMin[i]); prefs.putUShort(k1, (uint16_t)fundoMax[i]); }
    else { fundoMin[i] = fundoMax[i] = 0; prefs.remove(k0); prefs.remove(k1); }
    // sinal: leituras falsas fora do fundo e dentro do alcance (com o robô no centro do dojô, dentro do dojô: o que
    // fica além da borda é gente ou parede, não ruído)
    int16_t lim = alcance[i];
    if (apCentro) { float b = tof_ate_circulo(TOF[i], DOHYO_DIAMETRO_MM / 2.0f) - 20; if (b > 0 && b < lim) lim = (int16_t)b; }
    uint16_t nF = 0; float sMax = 0;
    for (uint16_t k = 0; k < m; k++) {
      int16_t c = apC[AP(i, k)];
      if (c > lim) continue;
      if (temFundo && c >= fundoMin[i] && c <= fundoMax[i]) continue;
      tmp[nF++] = c;
      float s = apS[AP(i, k)] * 0.001f;
      if (s > sMax) sMax = s;
    }
    uint16_t nLonge = 0;
    for (uint16_t k = 0; k < m; k++) if (apC[AP(i, k)] > lim) nLonge++;
    apFalsas[i] = nF; apSinalMax[i] = sMax; apFixo[i] = 0; apCopiado[i] = false; apFixoFundo[i] = false;
    bool fixo = false;
    int16_t fp10 = 0, fp90 = 0;
    if (nF >= 10 && nF * 2 >= apT[i]) {
      ordena(tmp, nF);
      int16_t p10 = tmp[nF / 10], p90 = tmp[nF - 1 - nF / 10];
      if (p90 - p10 <= FUNDO_ESPALHA_MM) { fixo = true; apFixo[i] = tmp[nF / 2]; fp10 = p10; fp90 = p90; }
    }
    // Com o robô no centro do dojô (tofcal vazio), uma leitura firme até FUNDO_FIXO_MAX_MM (o chão com o sensor um pouco
    // inclinado, a quina da rampa, um fio longe) só pode ser ruído, porque o dojô está vazio e o que fica além da borda
    // já foi deixado de lado: ela vira fundo, e o sinal sai das leituras falsas que sobram fora da faixa. Fora do centro
    // (comando fundo), ou mais longe, ou com o sensor já com um fundo perto, ela pode ser uma pessoa ou parede perto do
    // robô e continua sem aprender nada.
    if (apCentro && ok[i] && fixo && !temFundo && apFixo[i] <= FUNDO_FIXO_MAX_MM) {
      int16_t a = fp10 - FUNDO_TOL_MM, b = fp90 + FUNDO_TOL_MM;
      fundoMin[i] = a < 1 ? 1 : a;
      fundoMax[i] = b;
      temFundo = true;
      prefs.putUShort(k0, (uint16_t)fundoMin[i]); prefs.putUShort(k1, (uint16_t)fundoMax[i]);
      nF = 0; sMax = 0;
      for (uint16_t k = 0; k < m; k++) {
        int16_t c = apC[AP(i, k)];
        if (c > lim || (c >= fundoMin[i] && c <= fundoMax[i])) continue;
        nF++;
        float sk = apS[AP(i, k)] * 0.001f;
        if (sk > sMax) sMax = sk;
      }
      apFalsas[i] = nF; apSinalMax[i] = sMax; apFixo[i] = 0; apFixoFundo[i] = true;
      fixo = false;
    }
    // sinal do fundo: a leitura mais forte dentro da faixa (o oponente perto devolve várias vezes isso)
    fundoSinal[i] = 0;
    if (temFundo) {
      float sf = 0;
      for (uint16_t k = 0; k < m; k++) {
        int16_t c = apC[AP(i, k)];
        if (c >= fundoMin[i] && c <= fundoMax[i]) { float sk = apS[AP(i, k)] * 0.001f; if (sk > sf) sf = sk; }
      }
      fundoSinal[i] = sf;
      if (sf > 0) prefs.putFloat(kf, sf); else prefs.remove(kf);
    } else prefs.remove(kf);
    if (ok[i] && !fixo && nF >= 3) {
      float s = sMax * TOF_SINAL_MARGEM;
      sinalMin[i] = s > TOF_SINAL_TETO_MCPS ? TOF_SINAL_TETO_MCPS : s;
      prefs.putFloat(ks, sinalMin[i]);
    } else if (ok[i] && !fixo) {
      sinalMin[i] = 0;
      prefs.remove(ks);
      apCopiado[i] = nLonge * 4 >= apT[i] && nLonge > 0;   // decidido depois de todos os sensores
    }                                                  // objeto fixo na frente: o sinal aprendido antes continua
  }
  // sensor sem leitura falsa que via algo além do alcance: usa o maior sinal aprendido pelos outros (nesta medida; só
  // para um sensor, o gravado nos outros)
  float sGeral = 0;
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (apSo >= 0) { if (i != apSo && sinalMin[i] > sGeral) sGeral = sinalMin[i]; }
    else if (!apCopiado[i] && sinalMin[i] > sGeral && apFalsas[i] >= 3) sGeral = sinalMin[i];
  }
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (apSo >= 0 && i != apSo) continue;
    if (!apCopiado[i]) continue;
    if (sGeral <= 0) { apCopiado[i] = false; continue; }
    char ks[12];
    snprintf(ks, sizeof(ks), "%s_s", TOF[i].nome);
    sinalMin[i] = sGeral;
    prefs.putFloat(ks, sGeral);
  }
  // progresso da calibração no dojô: o tofcal vazio marca o passo feito nos sensores da rodada
  if (apCentro)
    for (uint8_t i = 0; i < N_TOF; i++)
      if ((apSo < 0 || i == apSo) && !(tcProg[i] & TC_VAZIO)) { tcProg[i] |= TC_VAZIO; tcGrava(i); }   // sem resposta também:
                                                                     // o passo foi feito e o perto mostra o problema
  prefs.end();
  for (uint8_t i = 0; i < N_TOF; i++) { cAnt[i] = cAnt2[i] = -1; nSeg[i] = 0; }
  liberaAmostras();
  return true;
}
void tof_fundo_zera() {
  aprendendo = false;
  prefs.begin("tofcal", false);
  for (uint8_t i = 0; i < TOF_MAX; i++) {
    char k[12];
    snprintf(k, sizeof(k), "%s_f0", TOF[i].nome); prefs.remove(k);
    snprintf(k, sizeof(k), "%s_f1", TOF[i].nome); prefs.remove(k);
    snprintf(k, sizeof(k), "%s_fs", TOF[i].nome); prefs.remove(k);
    snprintf(k, sizeof(k), "%s_s", TOF[i].nome);  prefs.remove(k);
    snprintf(k, sizeof(k), "%s_k", TOF[i].nome);  prefs.remove(k);
    snprintf(k, sizeof(k), "%s_p", TOF[i].nome);  prefs.remove(k);   // sem calibração, a rodada recomeça
    tcProg[i] = 0;
    fundoMin[i] = fundoMax[i] = 0;
    fundoSinal[i] = 0;
    sinalMin[i] = 0;
    kAlvo[i] = 0;
  }
  prefs.remove("tc_alvo");
  tcAlvo = -1;
  prefs.end();
}
uint16_t tof_fundo_falsas(uint8_t i)    { return i < N_TOF ? apFalsas[i] : 0; }
float    tof_fundo_sinal_max(uint8_t i) { return i < N_TOF ? apSinalMax[i] : 0.0f; }
int16_t  tof_fundo_fixo(uint8_t i)      { return i < N_TOF ? apFixo[i] : 0; }
bool     tof_fundo_copiado(uint8_t i)   { return i < N_TOF && apCopiado[i]; }
bool     tof_fundo_fixo_virou(uint8_t i){ return i < N_TOF && apFixoFundo[i]; }

static void ordenaF(float* v, uint16_t n) {
  for (uint16_t a = 1; a < n; a++) { float x = v[a]; int16_t b = a; while (b > 0 && v[b - 1] > x) { v[b] = v[b - 1]; b--; } v[b] = x; }
}
// Fim de uma medida do adversário (tofcal perto ou longe) no sensor alvoI. Cada amostra é uma leitura que passou no
// status, caiu na janela de distância da medida e, na longe, veio mais forte que o ruído do passo 1 (sinal mínimo /
// TOF_SINAL_MARGEM) e fora do fundo dele. Valem as medianas da distância, do sinal e do retorno (sinal x distância²).
//   perto: confere que o sensor vê o adversário encostado e a distância (o erro só é mostrado: a calibração de distância
//          continua sendo a de 2 pontos, comando cal, porque o adversário posto à mão não fica a 5 cm exatos).
//   longe: o retorno vira kAlvo (NVS). Se o sinal mínimo esconderia esse adversário antes do alcance do sensor, ele baixa
//          para ALVO_FOLGA vezes o sinal do adversário no alcance, sem ficar abaixo de ALVO_RUIDO_MIN vezes o ruído.
bool tof_alvo_terminou() {
  if (!aprendendo || (apModo != 2 && apModo != 3) || (int32_t)(millis() - aprendeFim) < 0) return false;
  aprendendo = false;
  __sync_synchronize();
  tof_i2c_pega();
  tof_i2c_solta();
  if (!apC || !apS) return true;
  const uint8_t i = alvoI;
  const bool longe = apModo == 3;
  uint16_t m = apM[i] < AP_AMOSTRAS ? apM[i] : AP_AMOSTRAS;
  alvoN[i] = m;
  if (m >= 10 && ok[i]) {
    int16_t dist[AP_AMOSTRAS];
    float sv[AP_AMOSTRAS];
    for (uint16_t j = 0; j < m; j++) { dist[j] = apC[AP(i, j)]; sv[j] = apS[AP(i, j)] * 0.001f; }
    ordena(dist, m);
    ordenaF(sv, m);
    int16_t dMed = dist[m / 2];
    float sMed = sv[m / 2];
    prefs.begin("tofcal", false);
    if (!longe) {
      alvoPertoMm[i] = dMed; alvoPertoS[i] = sMed;
    } else {
      alvoLongeMm[i] = dMed; alvoLongeS[i] = sMed;
      float d = dMed * 0.001f, kk = sMed * d * d;
      char kn[12], ks[12];
      snprintf(kn, sizeof(kn), "%s_k", TOF[i].nome);
      snprintf(ks, sizeof(ks), "%s_s", TOF[i].nome);
      kAlvo[i] = kk;
      prefs.putFloat(kn, kk);
      float D = alcance[i] * 0.001f, sD = kk / (D * D);   // sinal do adversário no alcance do sensor
      alvoRes[i] = 1;
      if (sinalMin[i] > 0 && sinalMin[i] > ALVO_FOLGA * sD) {
        float ruido = sinalMin[i] / TOF_SINAL_MARGEM, novo = ALVO_FOLGA * sD;
        if (novo < ALVO_RUIDO_MIN * ruido) { novo = ALVO_RUIDO_MIN * ruido; alvoRes[i] = 3; } else alvoRes[i] = 2;
        if (novo < sinalMin[i]) { sinalMin[i] = novo; prefs.putFloat(ks, novo); }
      }
    }
    // progresso da calibração no dojô: o passo deste sensor fica feito
    const uint8_t bit = longe ? TC_LONGE : TC_PERTO;
    if (!(tcProg[i] & bit)) { tcProg[i] |= bit; tcGrava(i); }
    prefs.end();
  } else if (longe) alvoRes[i] = adFundo > 0 && 2 * adFundo >= adVal ? 4 : 0;
  for (uint8_t k = 0; k < N_TOF; k++) { cAnt[k] = cAnt2[k] = -1; nSeg[k] = 0; }
  liberaAmostras();
  return true;
}
uint8_t  tof_alvo_sensor()              { return alvoI; }
float    tof_alvo_k(uint8_t i)          { return i < N_TOF ? kAlvo[i] : 0.0f; }
uint16_t tof_alvo_leituras(uint8_t i)   { return i < N_TOF ? alvoN[i] : 0; }
int16_t  tof_alvo_perto_mm(uint8_t i)   { return i < N_TOF ? alvoPertoMm[i] : 0; }
float    tof_alvo_perto_sinal(uint8_t i){ return i < N_TOF ? alvoPertoS[i] : 0.0f; }
int16_t  tof_alvo_longe_med(uint8_t i)  { return i < N_TOF ? alvoLongeMm[i] : 0; }
float    tof_alvo_longe_sinal(uint8_t i){ return i < N_TOF ? alvoLongeS[i] : 0.0f; }
uint8_t  tof_alvo_resultado(uint8_t i)  { return i < N_TOF ? alvoRes[i] : 0; }
void tof_alvo_diag(TofAlvoDiag& d) {
  const uint8_t i = alvoI;
  d.medidas = apT[i]; d.semAlvo = adSem; d.status = adStatus; d.validas = adVal;
  d.fora = adFora; d.fundo = adFundo; d.fraco = adFraco; d.aceitas = alvoN[i];
  d.dMedia = adVal ? (int16_t)lroundf(adSomaC / adVal) : 0;
  d.sMedia = adVal ? adSomaS / adVal : 0.0f;
  d.jan0 = alvoJan0; d.jan1 = alvoJan1;
}
int16_t  tof_alcance(uint8_t i)         { return i < N_TOF ? alcance[i] : 0; }
float    tof_ruido_sinal(uint8_t i)     { return i < N_TOF && sinalMin[i] > 0 ? sinalMin[i] / TOF_SINAL_MARGEM : 0.0f; }
// Até onde (mm da face) o sensor vê o adversário medido no tofcal longe, com o sinal exigido agora e o limite do chip;
// 0 sem medida. No máximo o alcance do sensor.
int16_t tof_alvo_alcance(uint8_t i) {
  if (i >= N_TOF || kAlvo[i] <= 0) return 0;
  float lim = escuroAtual ? ESCURO_SINAL_MCPS : 0.25f;
  float T = filtroLigado && limiarSinal(i) > lim ? limiarSinal(i) : lim;
  float d = sqrtf(kAlvo[i] / T) * 1000.0f;
  return d >= alcance[i] ? alcance[i] : (int16_t)lroundf(d);
}
uint16_t tof_fundo_medidas(uint8_t i)   { return i < N_TOF ? apT[i] : 0; }
int16_t  tof_fundo_min(uint8_t i)      { return i < N_TOF ? fundoMin[i] : 0; }
int16_t  tof_fundo_max(uint8_t i)      { return i < N_TOF ? fundoMax[i] : 0; }
float    tof_fundo_sinal(uint8_t i)    { return i < N_TOF ? fundoSinal[i] : 0.0f; }
uint16_t tof_fundo_leituras(uint8_t i) { return i < N_TOF ? apN[i] : 0; }
uint16_t tof_fundo_perto(uint8_t i)    { return i < N_TOF ? apK[i] : 0; }

// gravação da calibração calculada no debug.cpp (comando "cal"), que já passa a valer
void tof_cal_define(uint8_t i, float ganho, float offset) {
  if (i >= N_TOF) return;
  char kg[12], ko[12];
  snprintf(kg, sizeof(kg), "%s_g", TOF[i].nome);
  snprintf(ko, sizeof(ko), "%s_o", TOF[i].nome);
  prefs.begin("tofcal", false);
  prefs.putFloat(kg, ganho);
  prefs.putFloat(ko, offset);
  prefs.end();
  calGanho[i] = ganho; calOffset[i] = offset; calNvs[i] = true;
  hist[i][0] = hist[i][1] = hist[i][2] = -1;   // o histórico antigo não vale mais
}

// remoção da calibração de um sensor (comando "calzera")
void tof_cal_zera(uint8_t i) {
  if (i >= N_TOF) return;
  char kg[12], ko[12];
  snprintf(kg, sizeof(kg), "%s_g", TOF[i].nome);
  snprintf(ko, sizeof(ko), "%s_o", TOF[i].nome);
  prefs.begin("tofcal", false);
  prefs.remove(kg);
  prefs.remove(ko);
  prefs.end();
  calGanho[i] = 1.0f; calOffset[i] = TOF[i].offset_mm; calNvs[i] = false;
  hist[i][0] = hist[i][1] = hist[i][2] = -1;
}

float tof_cal_ganho(uint8_t i)  { return i < N_TOF ? calGanho[i] : 1.0f; }
float tof_cal_offset(uint8_t i) { return i < N_TOF ? calOffset[i] : 0.0f; }
bool  tof_cal_gravada(uint8_t i){ return i < N_TOF && calNvs[i]; }

// ==================== I2C compartilhado com o terminal ====================
void tof_i2c_pega() {
#if COM_TAREFA
  if (mutexI2C) xSemaphoreTake(mutexI2C, portMAX_DELAY);
#endif
}
void tof_i2c_solta() {
#if COM_TAREFA
  if (mutexI2C) xSemaphoreGive(mutexI2C);
#endif
}

static void avisaCaiu(uint8_t i)   { TRAVA_EV(); evCaiu |= (1u << i); evVoltou &= ~(1u << i); DESTRAVA_EV(); }
static void avisaTravou(uint8_t i) { TRAVA_EV(); evTravou |= (1u << i); evVoltou &= ~(1u << i); DESTRAVA_EV(); }
static void avisaVoltou(uint8_t i) { TRAVA_EV(); evVoltou |= (1u << i); evCaiu &= ~(1u << i); evTravou &= ~(1u << i); DESTRAVA_EV(); }
static void avisaChute(uint8_t i)  { TRAVA_EV(); evChute |= (1u << i); evMediu &= ~(1u << i); DESTRAVA_EV(); }
static void avisaMediu(uint8_t i)  { TRAVA_EV(); evMediu |= (1u << i); DESTRAVA_EV(); }

// Chip que responde no I2C e parou de medir: primeiro passo, só a medida contínua recomeça (uns 2 ms de barramento; o
// endereço, o perfil e a calibração ficam). O segundo passo, se ele seguir sem medir, é o XSHUT (derruba).
static void reiniciaMedida(uint8_t i) {
  sensor[i].writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 0x01);
  sensor[i].stopContinuous();
  sensor[i].startContinuous(0);
}

// Sensor fora: XSHUT em LOW (ele volta para o 0x29 e larga o barramento) e marcado como FALHOU, para a nova tentativa
// religar. travou: respondia no I2C, mas parou de medir ou congelou no mesmo resultado.
static void i2cErroRapido(bool caiu);
static void derruba(uint8_t i, bool travou) {
  if (!travou) i2cErroRapido(true);
  ok[i] = false;
  xshutDesliga(i);
  zeraLeitura(i);
  nFalhaRetry[i] = 0; tProxRetry[i] = 0;
  if (travou) avisaTravou(i); else avisaCaiu(i);
}

// Religamento de um sensor com a duração anotada; na luta, quem não volta espera o dobro na próxima (até TOF_RETRY_MAX_MS)
static bool religa(uint8_t i) {
  uint32_t t0 = millis();
  if (iniciaUm(i)) {
    zeraLeitura(i); ok[i] = true; nFalhaRetry[i] = 0; tProxRetry[i] = 0; barramentoAvisado = false;
    uint32_t d = millis() - t0; msVolta[i] = (uint16_t)(d > 65535 ? 65535 : d);
    avisaVoltou(i);
    return true;
  }
  if (nFalhaRetry[i] < 8) nFalhaRetry[i]++;
  uint32_t espera = (uint32_t)TOF_RETRY_LUTA_MS << (nFalhaRetry[i] - 1);
  tProxRetry[i] = millis() + (espera > TOF_RETRY_MAX_MS ? TOF_RETRY_MAX_MS : espera);
  return false;
}

// Barramento I2C do zero, para quando nenhum sensor volta: nove pulsos no SCL soltam um escravo preso no meio de um
// byte, a condição de parada fecha a transação e o periférico do ESP32 recomeça. Os pinos só vão a LOW ou ficam soltos
// (dreno aberto), como o XSHUT, porque os módulos têm pull-up para a própria tensão.
// ==================== velocidade do I2C (comando i2c) ====================
// Teste do modo rápido: n leituras do registrador de identificação do chip (0xC0, que sempre vale 0xEE) em cada sensor
// ligado. O retorno é o número de leituras erradas (sem resposta ou com outro valor). O teste para em I2C_TESTE_PARA
// erros: uma leitura sem resposta espera o tempo limite do barramento (20 ms), e o barramento ruim não precisa de mais.
static uint16_t testaI2C(uint16_t n, uint32_t* usPorLeitura) {
  uint16_t erros = 0;
  uint32_t leituras = 0, t0 = micros();
  for (uint8_t i = 0; i < N_TOF && erros < I2C_TESTE_PARA; i++) {
    if (!ok[i]) continue;
    for (uint16_t k = 0; k < n && erros < I2C_TESTE_PARA; k++) {
      uint8_t v = sensor[i].readReg(VL53L0X::IDENTIFICATION_MODEL_ID);
      leituras++;
      if (sensor[i].last_status != 0 || v != 0xEE) erros++;
    }
  }
  if (usPorLeitura) *usPorLeitura = leituras ? (micros() - t0) / leituras : 0;
  return leituras ? erros : 65535;                   // sem sensor ligado não há o que testar
}
static void i2cNormal() { Wire.setClock(I2C_CLOCK_HZ); i2cHz = I2C_CLOCK_HZ; i2cErros = 0; }
static bool i2cTentaRapido(uint16_t n) {
  Wire.setClock(I2C_RAPIDO_HZ);
  uint32_t us = 0;
  uint16_t e = testaI2C(n, &us);
  i2cTesteErros = e; i2cTesteUs = us;
  if (e != 0) { i2cNormal(); return false; }
  i2cHz = I2C_RAPIDO_HZ; i2cErros = 0;
  return true;
}
// Erro de I2C com o modo rápido em uso: I2C_ERROS_VOLTA erros com menos de 10 s entre um e outro, ou um sensor que
// para de responder, devolvem o barramento aos 100 kHz na hora. O loop avisa e grava a volta com o robô parado.
static void i2cErroRapido(bool caiu) {
  if (i2cHz == I2C_CLOCK_HZ) return;
  uint32_t agora = millis();
  if (agora - tI2cErro > 10000) i2cErros = 0;
  tI2cErro = agora;
  if (caiu || ++i2cErros >= I2C_ERROS_VOLTA) { i2cNormal(); i2cAviso = 3; i2cCaiu = true; }
}
uint32_t tof_i2c_hz() { return i2cHz; }
bool     tof_i2c_rapido_gravado() { return i2cGravado; }
bool     tof_i2c_caiu() { return i2cCaiu; }
void     tof_i2c_pede(bool rapido) { i2cPedido = rapido ? 1 : 2; }
static void i2cGrava(bool rapido) {
  prefs.begin("tofcal", false);
  if (rapido) prefs.putUChar("i2c_rapido", 1); else prefs.remove("i2c_rapido");
  prefs.end();
  i2cGravado = rapido;
}

static void reiniciaBarramento() {
  Wire.end();
  pinMode(PINO_SDA, INPUT_PULLUP);
  pinMode(PINO_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(PINO_SCL, HIGH);
  for (uint8_t k = 0; k < 9 && digitalRead(PINO_SDA) == LOW; k++) {
    digitalWrite(PINO_SCL, LOW);  delayMicroseconds(5);
    digitalWrite(PINO_SCL, HIGH); delayMicroseconds(5);
  }
  pinMode(PINO_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(PINO_SDA, LOW);  delayMicroseconds(5);
  digitalWrite(PINO_SDA, HIGH); delayMicroseconds(5);
  Wire.begin(PINO_SDA, PINO_SCL);
  Wire.setClock(I2C_CLOCK_HZ);
  Wire.setTimeOut(20);
  if (i2cHz != I2C_CLOCK_HZ) { i2cHz = I2C_CLOCK_HZ; i2cErros = 0; i2cAviso = 3; i2cCaiu = true; }   // nenhum sensor voltou: o modo rápido sai
  if (!barramentoAvisado) { evBarramento = true; barramentoAvisado = true; }
}

// ==================== tarefa dos sensores ====================
static void tofCiclo();
#if COM_TAREFA
static void tarefaSensores(void*) {
  for (;;) {
    xSemaphoreTake(mutexI2C, portMAX_DELAY);
    tofCiclo();
    xSemaphoreGive(mutexI2C);
    vTaskDelay(1);                     // 1 ms: deixa o núcleo 0 respirar (cão de guarda do FreeRTOS)
  }
}
#endif

// Inicialização dos ToF, chamada no percepcao_init (núcleo 1, antes de a tarefa existir).
uint8_t tof_init() {
  calCarrega();
  i2cNormal();                         // os sensores sempre ligam a 100 kHz; o modo rápido gravado entra depois do teste
  for (uint8_t i = 0; i < N_TOF; i++) alcance[i] = (int16_t)rastreador_alcance_sensor(i);
  // etapa 1: todos desligados, assim só um sensor responde no 0x29 de cada vez
  for (uint8_t i = 0; i < N_TOF; i++) { xshutDesliga(i); ok[i] = false; zeraLeitura(i); }
  // sensor da tabela fora de uso (TE e TD com 5 em uso): se estiver montado, fica em reset e não atende no 0x29
  for (uint8_t i = N_TOF; i < TOF_MAX; i++) { xshutDesliga(i); ok[i] = false; zeraLeitura(i); }
  delay(20);

  // etapa 2: o laço liga um sensor por vez, inicia no 0x29 e troca o endereço
  uint8_t nOk = 0;
  for (uint8_t i = 0; i < N_TOF; i++) {
    ok[i] = iniciaUm(i);
    zeraLeitura(i);
    if (ok[i]) nOk++;
    Log.printf("# %-3s XSHUT=GPIO%-2d end=0x%02X  %s\n", TOF[i].nome, TOF[i].xshut, TOF[i].endereco,
                  ok[i] ? "OK" : MOTIVO);
  }

  // ordem das tentativas na luta: do ângulo mais perto de 0 (frente) para o maior (trás)
  for (uint8_t i = 0; i < N_TOF; i++) ordemRetry[i] = i;
  for (uint8_t a = 1; a < N_TOF; a++)
    for (uint8_t b = a; b > 0 && abs(TOF[ordemRetry[b]].ang) < abs(TOF[ordemRetry[b - 1]].ang); b--) {
      uint8_t t = ordemRetry[b]; ordemRetry[b] = ordemRetry[b - 1]; ordemRetry[b - 1] = t;
    }
  // Ordem da leitura: o passo do mapa vem logo depois da passada pelos sensores, e a 100 kHz cada medida lida ocupa o
  // barramento por uns 2,4 ms. Lidos por último, os sensores da frente (o central no fim) chegam ao passo com a medida
  // mais nova possível; os de trás e os laterais, lidos antes, esperam as outras leituras.
  for (uint8_t j = 0; j < N_TOF; j++) ordemLeitura[j] = TOF_LE_FRENTE_NO_FIM ? ordemRetry[N_TOF - 1 - j] : j;

  // modo rápido do I2C gravado (comando i2c 400): só vale depois de um teste curto sem erro neste boot
  if (i2cGravado && nOk > 0) {
    if (i2cTentaRapido(I2C_TESTE_BOOT_N))
      Log.printf("# I2C dos ToF a %lu kHz (modo rapido gravado; teste do boot sem erro, %lu us por leitura)\n",
                 (unsigned long)(i2cHz / 1000), (unsigned long)i2cTesteUs);
    else
      Log.printf("! I2C: o modo rapido esta gravado, mas o teste do boot teve %u erro(s): os ToF ficam a %lu kHz ate o proximo boot\n",
                 (unsigned)i2cTesteErros, (unsigned long)(I2C_CLOCK_HZ / 1000));
  }

  // o sensor central é o de ângulo mais perto de 0 (Blackbook, capítulo 2: ele decide o ataque)
  int16_t menor = 999;
  for (uint8_t i = 0; i < N_TOF; i++)
    if (abs(TOF[i].ang) < menor) { menor = abs(TOF[i].ang); idxCentro = i; }

#if FUSAO_BAYES
  // o rastreador é criado só uma vez; num segundo tof_init o mapa apenas recomeça. Com o Wi-Fi ligado no boot, o pedido
  // de devolver a memória já chegou (telemetria_init vem antes): o mapa fica para a largada, depois do rádio desligar
  if (!usaBayes && mapaPedido == 0) {
    mapaPedido = -1;
    Log.println(F("# rastreador: mapa guardado enquanto o Wi-Fi esta ligado (a memoria fica para a rede; ele volta no aperto do botao, 5 s antes da largada)"));
  } else if (!usaBayes) {
    uint32_t t0 = millis();
    usaBayes = rastreador_init();
    if (usaBayes) Log.printf("# rastreador bayesiano: oponente %d mm, mapa %dx%d pronto em %lu ms\n",
                             OPONENTE_LADO_MM, RAST_NB, RAST_NR, (unsigned long)(millis() - t0));
    else          Log.println(F("! rastreador: sem memoria, usando a fusao simples"));
  } else rastreador_zera();
#endif
#if COM_TAREFA
  if (!tarefa) {
    mutexI2C = xSemaphoreCreateMutex();
    // prioridade 2, acima da tarefa ociosa; o núcleo 0 divide o tempo com o rádio só com USAR_WIFI 1 (e o rádio
    // desliga no start com a opção "Wi-Fi na luta desliga ao largar").
    // Pilha de 8 KB: as cópias da localização (Arena, 0,5 KB cada) e o mapa do rastreador passam
    // por ela, além do printf do Log.
    if (!mutexI2C || xTaskCreatePinnedToCore(tarefaSensores, "sensores", 8192, nullptr, 2, &tarefa, SENSORES_NUCLEO) != pdPASS) {
      tarefa = nullptr;
      Log.println(F("! tarefa dos sensores nao criada: leitura dentro do loop"));
    } else Log.printf("# ToF e rastreador no nucleo %d, loop no nucleo %d\n", SENSORES_NUCLEO, xPortGetCoreID());
  }
#endif
  return nOk;
}

// Na luta, nova tentativa em um sensor que falhou e já pode tentar, o próximo da fila (os da frente primeiro), para o
// barramento parar só por um religamento
static void reiniciaUmFalho() {
  static uint8_t prox = 0;
  uint32_t agora = millis();
  for (uint8_t k = 0; k < N_TOF; k++) {
    uint8_t j = (prox + k) % N_TOF, i = ordemRetry[j];
    if (ok[i] || (int32_t)(agora - tProxRetry[i]) < 0) continue;
    prox = (j + 1) % N_TOF;
    religa(i);
    return;
  }
}

// nova tentativa em todos os sensores que falharam (com o I2C já reservado)
static uint8_t reiniciaFalhos() {
  uint8_t recuperados = 0;
  for (uint8_t j = 0; j < N_TOF; j++) {
    uint8_t i = ordemRetry[j];
    if (ok[i]) continue;
    if (religa(i)) recuperados++;
  }
  return recuperados;
}

// Todos fora: tentativa em todos de uma vez (sem leitura nenhuma, o barramento parado não custa nada) e, depois de
// TOF_BARRAMENTO_TENTATIVAS rodadas sem nenhum voltar, o barramento I2C do zero
static void reiniciaTodosFora() {
  static uint8_t rodadas = 0;
  if (reiniciaFalhos()) { rodadas = 0; return; }
  if (++rodadas >= TOF_BARRAMENTO_TENTATIVAS) { rodadas = 0; reiniciaBarramento(); }
}

// comando "init" do terminal: tentativa imediata, com o I2C reservado
uint8_t tof_reinicia_falhos() {
  tof_i2c_pega();
  uint8_t n = reiniciaFalhos();
  tof_i2c_solta();
  return n;
}

// o loop libera a nova tentativa automática só com o robô parado (religar bloqueia uns 20 ms por sensor)
void tof_libera_manutencao(bool sim) { manutencaoLiberada = sim; }

// pedido de perfil (núcleo 1); a tarefa aplica no próximo ciclo
void tof_perfil(bool escuro) { escuroPedido = escuro; }
static volatile bool ignoraTras = false;   // largada: TE e TD não contam (a tarefa dos sensores lê, o loop escreve)
void tof_ignora_tras(bool sim) { ignoraTras = sim; }
bool tof_perfil_escuro() { return escuroAtual; }

bool oponente_borda_tras_recente() { return trasBrancoJa && millis() - tTrasBranco < T_TRAS_BRANCO_MS; }
void oponente_borda_frente(float nx, float ny, float L) { memNx = nx; memNy = ny; memL = L; __sync_synchronize(); memPedido = true; }
void oponente_borda_frente_reta(float nx, float ny, float L) { memNx = nx; memNy = ny; memL = L; }
void oponente_borda_frente_apaga() { memPedido = false; memAtiva = false; }
bool oponente_borda_frente_ativa() { return memAtiva || memPedido; }
void oponente_borda_tras(bool branco) {
  if (branco) { tTrasBranco = millis(); trasBrancoJa = true; }
}

// mediana de 3 valores com três trocas, sem ordenar vetor
static int16_t mediana3(int16_t a, int16_t b, int16_t c) {
  if (a > b) { int16_t t = a; a = b; b = t; }
  if (b > c) { int16_t t = b; b = c; c = t; }
  if (a > b) { int16_t t = a; a = b; b = t; }
  return b;
}

// Leitura dos sensores que já têm medida nova (uma passada por todos).
static void leSensores() {
  Tm& T = tm[tmJ];
  for (uint8_t j = 0; j < N_TOF; j++) {
    const uint8_t i = ordemLeitura[j];
    if (!ok[i]) continue;
    // a hora é lida em cada sensor: a 100 kHz a passada inteira leva mais de 15 ms, e a hora do começo dela deixava a
    // marca da medida (tUlt) dos últimos sensores atrasada nesse tanto
    uint32_t agora = millis();
    uint32_t desde = agora - tUlt[i];

    // leitura escalonada: o sensor só é consultado perto da hora de ter medida nova,
    // o que economiza o barramento I2C
    if (desde + 3 < periodoMs) continue;

    uint32_t u0 = micros();
    uint8_t st = sensor[i].readReg(VL53L0X::RESULT_INTERRUPT_STATUS);
    if (sensor[i].last_status != 0) {               // o sensor não respondeu no I2C
      if (errI2C[i] < 255) errI2C[i]++;
      i2cErroRapido(false);
      if (desde > TOF_TIMEOUT_MS) { bruto[i] = -1; filtrado[i] = -1; ultZ[i] = -2; }
      // O sensor só vira FALHOU com erro repetido de verdade. Uma pausa longa (por exemplo,
      // religando outro sensor com o comando init) não derruba um sensor bom.
      if (errI2C[i] >= 10 && desde > TOF_PERDIDO_MS) derruba(i, false);   // volta desligado para o 0x29
      continue;
    }
    errI2C[i] = 0;
    if ((st & 0x07) == 0) {                         // o sensor respondeu, mas a medida nova ainda não saiu
      if (desde > TOF_TIMEOUT_MS) { bruto[i] = -1; filtrado[i] = -1; ultZ[i] = -2; }
      if (nSemMedida[i] < 255) nSemMedida[i]++;
#if TOF_TRAVADO_RELIGA
      // Chip travado: responde no I2C e não mede há TOF_TRAVADO_MS, com a tarefa consultando de verdade nesse tempo
      // (TOF_TRAVADO_CONSULTAS vezes; uma pausa longa da tarefa não conta). Primeiro a medida recomeça; se ele seguir
      // sem medir por mais TOF_TRAVADO_MS, o XSHUT desliga e a nova tentativa religa, como um sensor caído.
      if (nSemMedida[i] >= TOF_TRAVADO_CONSULTAS) {
        if (!tChute[i] && desde > TOF_TRAVADO_MS) {
          msChute[i] = (uint16_t)(desde > 65535 ? 65535 : desde);
          reiniciaMedida(i);
          tChute[i] = agora ? agora : 1; nSemMedida[i] = 0;
          avisaChute(i);
        } else if (tChute[i] && agora - tChute[i] > TOF_TRAVADO_MS) {
          derruba(i, true);
        }
      }
#endif
      continue;
    }
    nSemMedida[i] = 0;
    if (tChute[i]) { tChute[i] = 0; avisaMediu(i); }   // voltou a medir com a medida reiniciada
    // O resultado sai em 12 bytes a partir de RESULT_RANGE_STATUS, numa leitura só: status do chip (bits 3 a 6 do
    // primeiro byte), sinal do alvo e luz ambiente (MCPS em ponto fixo 9.7, bytes 6-7 e 8-9) e a distância (bytes
    // 10-11, o mesmo registrador que a biblioteca da Pololu lê). Depois a interrupção é limpa.
    uint8_t b[12];
    sensor[i].readMulti(VL53L0X::RESULT_RANGE_STATUS, b, 12);
    if (sensor[i].last_status != 0) { if (errI2C[i] < 255) errI2C[i]++; i2cErroRapido(false); continue; }
    sensor[i].writeReg(VL53L0X::SYSTEM_INTERRUPT_CLEAR, 0x01);
    tUlt[i] = agora;
    {                                               // tempos (comando tempo): I2C desta medida e intervalo desde a anterior
      uint32_t du = micros() - u0;
      T.med++; T.usMed += du;
      if (du > T.usMedMax) T.usMedMax = du;
      if (T.n[i]++ && desde > T.intMax[i]) T.intMax[i] = (uint16_t)(desde > 65535 ? 65535 : desde);
    }
    // Chip congelado: o mesmo resultado, byte a byte, em TOF_CONGELADO_N medidas seguidas com distância. Um sensor bom
    // sempre muda o sinal e a luz ambiente de uma medida para a outra.
    {
      uint32_t h = 2166136261u;
      for (uint8_t k = 0; k < 12; k++) { h ^= b[k]; h *= 16777619u; }
      uint16_t rr = (uint16_t)((b[10] << 8) | b[11]);
#if TOF_CONGELADO_N > 0
      if (rr > 0 && rr < 8000 && h == hashUlt[i]) {
        if (++nIgual[i] >= TOF_CONGELADO_N) { derruba(i, true); continue; }
      } else nIgual[i] = 0;
#else
      (void)rr;
#endif
      hashUlt[i] = h;
    }
    uint8_t  stChip = (b[0] & 0x78) >> 3;
    float    sinal  = (uint16_t)((b[6] << 8) | b[7]) / 128.0f;
    float    amb    = (uint16_t)((b[8] << 8) | b[9]) / 128.0f;
    uint16_t r      = (uint16_t)((b[10] << 8) | b[11]);
    ultSt[i] = stChip; ultSinal[i] = sinal; ultAmb[i] = amb;
    dgTot[i]++; dgSt[i][stChip & 15]++; dgAmb[i] += amb;

    // motivo da medida: 0 vale, 1 inválida pelo status, 2 sinal fraco, 3 fundo, 4 esperando confirmação
    int16_t c = -1;
    uint8_t motivo = 0;
    bool confirmou = false;
    int16_t antes1 = cAnt[i], antes2 = cAnt2[i];
    if (r > 0 && r < 8000) {                                // 8190 e 8191 significam nada à frente
      bruto[i] = r;
      c = (int16_t)lroundf(calGanho[i] * r + calOffset[i]); // aplicação da calibração
      dgAlvo[i]++;
      bool stOk = statusValido(stChip, c);
      if (aprendendo && apModo >= 2) {                      // adversário perto ou longe: só o sensor medido, e nada é escondido
        int16_t* vc = apC; uint16_t* vs = apS;
        // na longe, o que cai no fundo do sensor (ruído do tofcal vazio) ou vem mais fraco que o ruído não é o adversário
        const bool longe = apModo == 3;
        float ruido = longe && sinalMin[i] > 0 ? sinalMin[i] / TOF_SINAL_MARGEM : 0.0f;
        bool noFundo = longe && fundoMax[i] > 0 && c >= fundoMin[i] && c <= fundoMax[i];
        if (i == alvoI && vc && vs) {
          if (!stOk) adStatus++;
          else {
            adVal++; adSomaC += c; adSomaS += sinal;
            if (c < alvoJan0 || c > alvoJan1) adFora++;
            else if (noFundo) adFundo++;
            else if (sinal <= ruido) adFraco++;
            else if (apM[i] < AP_AMOSTRAS) {
              float sv = sinal * 1000.0f;
              vc[AP(i, apM[i])] = c; vs[AP(i, apM[i])] = (uint16_t)(sv > 65535 ? 65535 : sv); apM[i]++;
            }
          }
        }
      } else if (aprendendo) {                              // medida do aprendizado: a leitura conta, e nada é escondido
        if (apN[i] < 65535) apN[i]++;
        if (c <= FUNDO_MAX_MM) { if (apK[i] < 65535) apK[i]++; if (c < apMin[i]) apMin[i] = c; if (c > apMax[i]) apMax[i] = c; }
        int16_t* vc = apC; uint16_t* vs = apS;
        if (stOk && vc && vs && apM[i] < AP_AMOSTRAS) {
          float s = sinal * 1000.0f;
          vc[AP(i, apM[i])] = c; vs[AP(i, apM[i])] = (uint16_t)(s > 65535 ? 65535 : s); apM[i]++;
        }
      } else if (filtroLigado && !stOk) motivo = 1;
      else if (c > 0 && fundoMax[i] > 0 && c >= fundoMin[i] && c <= fundoMax[i] && !fundoForte(i, sinal)) motivo = 3;
      else if (filtroLigado && limiarSinal(i) > 0 && sinal < limiarSinal(i)) motivo = 2;
      else if (filtroLigado && TOF_CONFIRMA > 1) {
        nSeg[i] = mesmaDistancia(c, antes1) ? (nSeg[i] < 255 ? nSeg[i] + 1 : 255) : 1;
        if (nSeg[i] < TOF_CONFIRMA) motivo = 4;
        else confirmou = nSeg[i] == TOF_CONFIRMA;
      }
      if (motivo == 0 || motivo == 4) { cAnt2[i] = antes1; cAnt[i] = c; }
      else { cAnt[i] = cAnt2[i] = -1; nSeg[i] = 0; }
      if (motivo == 0) { dgOk[i]++; dgSinOk[i] += sinal; } else dgSinFalso[i] += sinal;
      if (motivo == 1) dgStatus[i]++;
      else if (motivo == 2) dgFraca[i]++;
      else if (motivo == 3) dgFundo[i]++;
      else if (motivo == 4) dgPulo[i]++;
    } else {
      cAnt[i] = cAnt2[i] = -1; nSeg[i] = 0;
      if (aprendendo && apModo >= 2 && i == alvoI) adSem++;   // tofcal perto/longe: o sensor medido não viu nada à frente
    }
    if (aprendendo && apT[i] < 65535) apT[i]++;

    if (ignoraTras && tof_de_tras(TOF[i])) {
      // Largada (pedido do Felipe, 02/12): o adversário larga sempre na frente, e a leitura falsa dos ToF de trás puxava
      // o rastreador para trás. Na contagem e no começo da luta (estados_ignora_tras) a medida deles vira "sem
      // informação": nem oponente nem espaço livre. Os sensores continuam ligados e medindo.
      ultZ[i] = -2; c = -1; obstruido[i] = false;
    }
    else if (motivo == 1 || motivo == 2) {
      // o chip marcou a medida como inválida, ou o retorno é mais fraco que o do chão: nada à vista
      ultZ[i] = -1; c = -1; obstruido[i] = false;
    }
    else if (motivo == 3 || motivo == 4) {
      // peça do próprio robô na faixa do fundo, ou alvo novo ainda sem confirmação: "sem informação"
      ultZ[i] = -2; c = -1; obstruido[i] = false;
    }
    else if (r > 0 && r < 8000) {
      ultZ[i] = c > alcance[i] ? -1 : c;
      if (c < TOF_MIN_MM) {
        // Leitura abaixo do mínimo do VL53L0X: algo encostado no sensor. Com o robô parado antes
        // da luta não existe oponente a menos de 10 cm (linha Shikiri), então ali é obstrução e
        // o sensor perde só esse tipo de leitura até ler normal de novo. Na luta, é o oponente
        // colado naquele lado: a leitura entra no rastreador como TOF_MIN_MM, e o robô sabe onde
        // ele está mesmo sem distância medida.
        if (manutencaoLiberada) obstruido[i] = true;
        if (obstruido[i]) ultZ[i] = -2;
        else { ultZ[i] = TOF_MIN_MM; tColado[i] = marca_ms(agora); c = TOF_MIN_MM; }
      } else obstruido[i] = false;
    }
    else { bruto[i] = -1; ultZ[i] = r == 0 ? -2 : -1; if (r != 0) obstruido[i] = false; }

    // histórico circular de 3 leituras: a mediana some com uma leitura falsa isolada. Quando um alvo novo acaba de ser
    // confirmado, as medidas que esperavam a confirmação entram no histórico no lugar do "sem informação".
    if (confirmou && c > 0) {
      uint8_t p1 = (hIdx[i] + 2) % 3, p2 = (hIdx[i] + 1) % 3;
      if (hist[i][p1] < 0 && antes1 > 0) hist[i][p1] = antes1;
      if (TOF_CONFIRMA >= 3 && hist[i][p2] < 0 && antes2 > 0) hist[i][p2] = antes2;
    }
    hist[i][hIdx[i]] = c;
    hIdx[i] = (hIdx[i] + 1) % 3;
    int16_t m = mediana3(hist[i][0], hist[i][1], hist[i][2]);
    filtrado[i] = (m >= TOF_MIN_MM && m <= alcance[i]) ? m : -1;
    __sync_synchronize();                           // leitura pronta antes do contador mudar
    seq[i]++;
  }
}

// Uma leitura vale como oponente só se cair dentro do dojô. Quando todas as hipóteses da
// localização (arena.h) colocam o ponto além da borda, a leitura vira "sem informação" (nem
// confirma nem desmente nada). Sem essa concordância, vale a regra simples: com a borda de trás no branco há pouco tempo, os ToF de
// trás não podem ver oponente a mais de 120 mm (atrás da faixa só existe o lado de fora).
static bool foraDoDojo(uint8_t i, int16_t z, const Arena& a, uint32_t agora) {
  float ang = TOF[i].ang * (float)DEG_TO_RAD;
  float qx = TOF[i].x + z * cosf(ang), qy = TOF[i].y + z * sinf(ang);
  if (arena_fora(a, qx, qy)) return true;
  if (trasBrancoJa && agora - tTrasBranco < T_TRAS_BRANCO_MS && abs(TOF[i].ang) >= 120 && z > 120) return true;
  return false;
}

// Memória da borda da frente: a leitura cai além da faixa da última batida de frente. O sensor enxergou através do
// pedaço do dojô até a faixa sem achar nada ali, então a leitura vale como "nada no alcance" (o que está além é de
// fora), e a crença no oponente empurrado para fora some do mapa em vez de ficar parada perto da faixa.
static bool alemDaBorda(uint8_t i, int16_t z) {
  if (!memAtiva) return false;
  float ang = TOF[i].ang * (float)DEG_TO_RAD;
  float qx = TOF[i].x + z * cosf(ang), qy = TOF[i].y + z * sinf(ang);
  float c = cosf(memTh), s = sinf(memTh);
  float X = memX + qx * c - qy * s, Y = memY + qx * s + qy * c;
  return X * memNx + Y * memNy > memL + BORDA_MEM_MARGEM_MM;
}

// Passo do rastreador a cada medida nova (PERIODO): cada sensor entra com "está a z mm" ou
// "no meu cone não tem nada", menos as leituras de fora do dojô.
static void passoRastreador() {
  uint32_t agora = millis();
  uint32_t desde = agora - tPasso;
#if TOF_PASSO_ESPERA_MS > 0
  // O passo fica preso à medida do sensor central: ele espera essa medida (até TOF_PASSO_ESPERA_MS além do período) e
  // sai logo depois dela. Só pelo relógio, o passo saía com a medida do central lida de 0 a 20 ms antes (10 ms em
  // média, 16 ms no perfil escuro), esperando o passo seguinte. Com o barramento ocupado o tempo todo (100 kHz e 7
  // sensores), o central já é o último lido da passada e nada muda; sem o central, vale só o relógio, como antes.
  if (idxCentro >= 0 && ok[idxCentro]) {
    bool nova = seq[idxCentro] != seqUsado[idxCentro];
    if (nova ? desde + TOF_PASSO_ADIANTA_MS < periodoMs : desde < periodoMs + TOF_PASSO_ESPERA_MS) return;
  } else
#endif
  if (desde < periodoMs) return;
  float dt = desde * 0.001f;
  tPasso = agora;
  Tm& T = tm[tmJ];
  if (T.passos) { T.somaPassoMs += desde; if (desde > T.passoMax) T.passoMax = (uint16_t)(desde > 65535 ? 65535 : desde); }
  if (idxCentro >= 0 && ok[idxCentro]) {
    uint32_t id = agora - tUlt[idxCentro];
    T.nIdade++; T.somaIdade += id;
    if (id > T.idadeMax) T.idadeMax = (uint16_t)(id > 65535 ? 65535 : id);
  }
  // memória da borda: batida nova zera a pose; a pose anda com a cinemática e a memória acaba com o tempo ou a distância
  if (memPedido) { memPedido = false; memX = memY = memTh = 0; memT0 = agora; memAtiva = true; }
  if (memAtiva) {
#if USAR_MOTORES
    float v = cinematica_v_mms(), w = cinematica_w_dps() * (float)DEG_TO_RAD;
#else
    float v = 0, w = 0;
#endif
    memTh += w * dt;
    memX += v * cosf(memTh) * dt; memY += v * sinf(memTh) * dt;
    if (agora - memT0 > BORDA_MEM_MS || memL - (memX * memNx + memY * memNy) > BORDA_MEM_DIST_MM) memAtiva = false;
  }
  Arena a;
  arena_le(a);
  int16_t z[TOF_MAX];
  bool novo[TOF_MAX];
  for (uint8_t i = 0; i < N_TOF; i++) {
    novo[i] = ok[i] && seq[i] != seqUsado[i] && ultZ[i] != -2;
    seqUsado[i] = seq[i];
    z[i] = (ok[i] && ultZ[i] > 0) ? ultZ[i] : -1;
    if (z[i] > 0 && novo[i] && alemDaBorda(i, z[i])) { z[i] = -1; descartes++; }
    else if (z[i] > 0 && foraDoDojo(i, z[i], a, agora)) { novo[i] = false; z[i] = -1; descartes++; }
  }
  uint32_t u0 = micros();
#if USAR_MOTORES
  // com motores, o giro e o avanço vêm do modelo do acionamento (cinematica.cpp), que já
  // conta a rampa e o atraso das rodas, e o mapa gira junto
  rastreador_passo(z, novo, cinematica_w_dps(), true, cinematica_v_mms(), dt, &a);
#else
  // na bancada o robô é girado na mão, sem aviso, e esse giro entra como incerteza
  rastreador_passo(z, novo, 0, false, 0, dt, &a);
#endif
  uint32_t du = micros() - u0;
  T.passos++; T.usPasso += du;
  if (du > T.usPassoMax) T.usPassoMax = du;
}

// Atendimento do pedido de mapa (tof_mapa), entre dois ciclos da tarefa dos sensores: nada do rastreador está rodando e o
// loop só lê as cópias publicadas. Com o rascunho emprestado ao aprendizado dos ToF, o pedido espera o fim dele.
static void atendeMapa() {
#if FUSAO_BAYES
  int8_t pm = mapaPedido;
  if (pm < 0 || aprendendo || apEmprestado) return;
  mapaPedido = -1;
  if (pm == 1 && !usaBayes) {
    uint32_t t0 = millis();
    usaBayes = rastreador_init();
    if (usaBayes) { rastreador_zera(); tPasso = millis(); }
    if (usaBayes) Log.printf("# rastreador: mapa montado em %lu ms (radio desligado)\n", (unsigned long)(millis() - t0));
    else          Log.println(F("! rastreador: sem memoria para o mapa, usando a fusao simples"));
  } else if (pm == 0 && usaBayes) {
    usaBayes = false;
    rastreador_libera();
    Log.println(F("# rastreador: mapa guardado, memoria livre para o Wi-Fi (fusao simples ate o radio desligar)"));
  }
#endif
}
void tof_mapa(bool ligado) { mapaPedido = ligado ? 1 : 0; }
bool tof_mapa_ativo() { return usaBayes; }

// Um ciclo completo da tarefa dos sensores (núcleo 0), com o I2C reservado.
static void tofCiclo() {
  // janela dos tempos: a da luta recomeça quando o robô sai da ESPERA e fica guardada depois que ele volta
  {
    uint32_t agora = millis();
    uint8_t j = manutencaoLiberada ? 0 : 1;
    if (j != tmJ) { tmJ = j; if (j == 1) memset(&tm[1], 0, sizeof(Tm)); }
    else if (tmAnt) tm[tmJ].ms += agora - tmAnt;
    if (tmZera) { tmZera = false; memset(&tm[0], 0, sizeof(Tm)); }
    tmAnt = agora ? agora : 1;
  }
  if (i2cPedido) {                                 // comando i2c: o teste e a troca acontecem aqui, com o barramento parado
    uint8_t pd = i2cPedido;
    i2cPedido = 0;
    if (pd == 1) { i2cAviso = i2cTentaRapido(I2C_TESTE_N) ? 1 : 2; if (i2cAviso == 1) i2cCaiu = false; }
    else { i2cNormal(); i2cAviso = 4; }
  }
  atendeMapa();
  if (escuroPedido != escuroAtual) {              // troca de perfil pedida pela chave DIP 4
    bool e = escuroPedido;
    for (uint8_t i = 0; i < N_TOF; i++) {
      if (!ok[i]) continue;
      sensor[i].stopContinuous();
      aplicaPerfilChip(i, e);
      sensor[i].startContinuous(0);
      zeraLeitura(i);
    }
    escuroAtual = e;
    periodoMs = (e ? ESCURO_TIMING_US : TOF_TIMING_US) / 1000;
    perdeMs = e ? ESCURO_PERDE_MS : FUSAO_PERDE_MS;
    if (usaBayes) { rastreador_perfil(e); rastreador_zera(); }
  }
  {
    uint32_t u0 = micros();
    leSensores();
    tm[tmJ].usI2C += micros() - u0;
  }
  if (usaBayes) {
    // parado enquanto o aprendizado usa o rascunho dele; na volta, mapa novo e passo sem o tempo parado no meio
    static bool estavaEmprestado = false;
    if (apEmprestado) estavaEmprestado = true;
    else {
      if (estavaEmprestado) { estavaEmprestado = false; rastreador_zera(); tPasso = millis(); }
      passoRastreador();
    }
  }
  if (manutencaoLiberada && millis() - tRetry >= TOF_RETRY_MS) {
    tRetry = millis();
    bool falta = false;
    for (uint8_t i = 0; i < N_TOF; i++) if (!ok[i]) falta = true;
    if (falta) {
      bool algum = false;
      for (uint8_t i = 0; i < N_TOF; i++) if (ok[i]) algum = true;
      if (algum) reiniciaFalhos(); else reiniciaTodosFora();
    }
  } else if (!manutencaoLiberada && TOF_RETRY_LUTA_MS > 0 && millis() - tRetry >= TOF_RETRY_LUTA_MS) {
    // na luta: um sensor por vez (config.h, TOF_RETRY_LUTA_MS); com TOF_RETRY_TODOS_ATE ou menos funcionando, todos
    tRetry = millis();
    uint8_t nOk = 0;
    for (uint8_t i = 0; i < N_TOF; i++) if (ok[i]) nOk++;
    if (nOk == N_TOF) {}
    else if (nOk == 0) reiniciaTodosFora();
    else if (nOk <= TOF_RETRY_TODOS_ATE) reiniciaFalhos();
    else reiniciaUmFalho();
  }
}

// Chamada em toda volta do loop. Com a tarefa no núcleo 0 não faz nada; sem ela, o ciclo roda aqui.
void tof_atualiza() {
#if COM_TAREFA
  if (tarefa) return;
#endif
  tofCiclo();
}

// Tempos da tarefa dos sensores para o comando tempo. A cópia sai sem trava: são contadores, e um valor pego no meio
// de uma soma muda o resultado em uma medida.
static_assert(TOF_MAX <= TOF_TEMPOS_N, "TofTempos: aumente TOF_TEMPOS_N no oponente.h");
bool tof_tempos(bool luta, TofTempos& t) {
  Tm c = tm[luta ? 1 : 0];
  memset(&t, 0, sizeof(t));
  if (c.ms < 50) return false;
  t.ms = c.ms;
  t.medidas = c.med;
  t.usMedida = c.med ? c.usMed / c.med : 0;
  t.usMedidaMax = c.usMedMax;
  uint32_t pct = c.usI2C / (c.ms * 10);
  t.i2cPct = (uint8_t)(pct > 100 ? 100 : pct);
  for (uint8_t i = 0; i < N_TOF; i++) { t.hz[i] = c.n[i] * 1000.0f / c.ms; t.intMaxMs[i] = c.intMax[i]; }
  t.passos = c.passos;
  t.passoMs = c.passos > 1 ? (uint16_t)(c.somaPassoMs / (c.passos - 1)) : 0;
  t.passoMaxMs = c.passoMax;
  t.usPasso = c.passos ? c.usPasso / c.passos : 0;
  t.usPassoMax = c.usPassoMax;
  t.idadeMs = c.nIdade ? (uint16_t)(c.somaIdade / c.nIdade) : 0;
  t.idadeMaxMs = c.idadeMax;
  return true;
}
void tof_tempos_zera() { tmZera = true; }

bool     tof_ok(uint8_t i)    { return i < N_TOF && ok[i]; }
int16_t  tof_mm(uint8_t i)    { return i < N_TOF ? filtrado[i] : -1; }
int16_t  tof_bruto(uint8_t i) { return i < N_TOF ? bruto[i] : -1; }
int16_t  tof_cru(uint8_t i)   { return i < N_TOF ? ultZ[i] : -2; }
uint16_t tof_seq(uint8_t i)   { __sync_synchronize(); return i < N_TOF ? seq[i] : 0; }
int8_t   tof_centro()         { return idxCentro; }
uint16_t tof_descartes()      { return descartes; }
uint16_t tof_obstruidos() {
  uint16_t m = 0;
  for (uint8_t i = 0; i < N_TOF; i++) if (obstruido[i]) m |= (1u << i);
  return m;
}
uint16_t tof_colados(uint16_t janela_ms) {
  uint16_t m = 0;
  uint32_t agora = millis();
  for (uint8_t i = 0; i < N_TOF; i++) {
    uint32_t t = tColado[i];
    if (t && agora - t <= janela_ms) m |= (1u << i);
  }
  return m;
}

// máscara de bits com os sensores que estão OK (usada na saúde da percepção)
uint16_t tof_mascara_ok() {
  uint16_t m = 0;
  for (uint8_t i = 0; i < N_TOF; i++) if (ok[i]) m |= (1u << i);
  return m;
}

// busca de um sensor pelo nome, sem diferenciar maiúscula de minúscula (usada nos comandos)
int8_t tof_indice(const char* nome) {
  for (uint8_t i = 0; i < N_TOF; i++) if (strcasecmp(nome, TOF[i].nome) == 0) return i;
  return -1;
}

// Mensagens da tarefa, impressas pelo loop (núcleo 1).
static void imprimeAvisos() {
  TRAVA_EV();
  uint16_t c = evCaiu, v = evVoltou, tr = evTravou, ch = evChute, me = evMediu;
  bool bar = evBarramento;
  evCaiu = evVoltou = evTravou = evChute = evMediu = 0; evBarramento = false;
  DESTRAVA_EV();
  if (bar) Log.println(F("! nenhum ToF voltou: barramento I2C reiniciado"));
  // velocidade do I2C: resultado do comando i2c e volta aos 100 kHz por erro (a gravação na NVS espera o robô parado)
  uint8_t av = i2cAviso;
  if (av == 1) {
    i2cAviso = 0; i2cGrava(true);
    Log.printf("# I2C dos ToF a %lu kHz: teste sem erro (%u leituras por sensor, %lu us cada). Gravado no robo; com erro de I2C na luta ele volta sozinho para %lu kHz\n",
               (unsigned long)(I2C_RAPIDO_HZ / 1000), (unsigned)I2C_TESTE_N, (unsigned long)i2cTesteUs, (unsigned long)(I2C_CLOCK_HZ / 1000));
  } else if (av == 2) {
    i2cAviso = 0;
    if (i2cTesteErros == 65535) Log.println(F("! I2C: nenhum ToF ligado para testar o modo rapido"));
    else Log.printf("! I2C a %lu kHz: %u leitura(s) errada(s) no teste%s. O barramento continua a %lu kHz (fio longo ou emenda frouxa no SDA ou no SCL)\n",
                    (unsigned long)(I2C_RAPIDO_HZ / 1000), (unsigned)i2cTesteErros, i2cTesteErros >= I2C_TESTE_PARA ? " (parou ai)" : "",
                    (unsigned long)(I2C_CLOCK_HZ / 1000));
  } else if (av == 3 && manutencaoLiberada) {
    i2cAviso = 0; i2cGrava(false);
    Log.printf("! I2C a %lu kHz teve erro com o robo em uso: os ToF voltaram para %lu kHz, e ficou gravado assim (i2c 400 testa de novo)\n",
               (unsigned long)(I2C_RAPIDO_HZ / 1000), (unsigned long)(I2C_CLOCK_HZ / 1000));
  } else if (av == 4) {
    i2cAviso = 0; i2cGrava(false);
    Log.printf("# I2C dos ToF a %lu kHz (gravado no robo)\n", (unsigned long)(I2C_CLOCK_HZ / 1000));
  }
  for (uint8_t i = 0; i < N_TOF; i++) {
    if (c & (1u << i))  Log.printf("! %s parou de responder\n", TOF[i].nome);
    if (ch & (1u << i)) Log.printf("! %s responde no I2C, mas esta sem medida nova ha %u ms: medida reiniciada\n", TOF[i].nome, (unsigned)msChute[i]);
    if (me & (1u << i)) Log.printf("# %s voltou a medir (medida reiniciada, sem desligar o sensor)\n", TOF[i].nome);
    if (tr & (1u << i)) Log.printf("! %s travou (responde no I2C, mas parou de medir ou congelou): religando pelo XSHUT\n", TOF[i].nome);
    if (v & (1u << i))  Log.printf("# %s recuperado (0x%02X) em %u ms\n", TOF[i].nome, TOF[i].endereco, (unsigned)msVolta[i]);
  }
}

// ==================== fusão simples (FUSAO_BAYES 0) ====================
// Cada leitura vira um ponto (x,y) no referencial do robô. Leituras do mesmo objeto
// (distância parecida e sensores vizinhos) viram um ponto médio, com peso maior para quem
// está mais perto, e esse ponto dá um ângulo. Como a origem é o centro de giro, esse ângulo
// é exatamente o quanto o robô precisa girar.
static void fundeSimples(Oponente& op) {
  uint32_t agora = millis();
  float px[TOF_MAX], py[TOF_MAX];
  int16_t f[TOF_MAX];
  int8_t perto = -1;
  int16_t dPerto = 32767;

  // primeiro laço: converte as leituras em pontos e acha o sensor que vê mais perto
  for (uint8_t i = 0; i < N_TOF; i++) {
    int16_t d = f[i] = filtrado[i];
    if (d <= 0) continue;
    float a = TOF[i].ang * DEG_TO_RAD;
    px[i] = TOF[i].x + d * cosf(a);
    py[i] = TOF[i].y + d * sinf(a);
    if (d < dPerto) { dPerto = d; perto = i; }
  }

  if (perto >= 0) {
    float sx = 0, sy = 0, sw = 0;
    uint16_t mask = 0;
    // segundo laço: média ponderada só dos sensores que veem o mesmo objeto
    for (uint8_t i = 0; i < N_TOF; i++) {
      if (f[i] <= 0) continue;
      // mesmo objeto: distância parecida e sensores vizinhos (frente e lateral ficam separadas)
      bool distParecida = abs(f[i] - dPerto) <= FUSAO_CLUSTER_MM;
      bool vizinho      = abs(TOF[i].ang - TOF[perto].ang) <= FUSAO_CLUSTER_DEG;
      if (distParecida && vizinho) {
        float w = 1.0f / (f[i] + 30.0f);               // quem está perto pesa mais
        sx += w * px[i]; sy += w * py[i]; sw += w;
        mask |= (1u << i);
      }
    }
    op.visto   = true;
    op.angulo  = atan2f(sy / sw, sx / sw) * RAD_TO_DEG;
    op.dist_mm = dPerto;
    op.mascara = mask;
    // centro do oponente aproximado: ponto visto mais meio lado na mesma direção
    float rr = sqrtf(sx * sx + sy * sy) / sw + OPONENTE_LADO_MM / 2;
    op.x = rr * cosf(op.angulo * DEG_TO_RAD);
    op.y = rr * sinf(op.angulo * DEG_TO_RAD);
    op.sigma = 0;
    op.confianca = 1;
    op.existe = 1;
    op.busca_ganho = 0;
    // Centrado exige o sensor central vendo. Com o central com defeito, o critério cai para
    // "ângulo pequeno" e o robô continua conseguindo atacar.
    bool centroOk = idxCentro >= 0 && ok[idxCentro];
    bool centroVe = centroOk ? (mask & (1u << idxCentro)) != 0 : true;
    op.centrado = centroVe && fabsf(op.angulo) <= CENTRO_DEG;
    ultAng = op.angulo;
    ultLado = op.angulo >= 0 ? 1 : -1;
    tVisto = agora;
    jaViu = true;
  } else if (jaViu && agora - tVisto <= perdeMs) {
    op.visto = true;                                   // o alvo fica segurado um instante se o sensor piscar
    op.angulo = ultAng;
    op.centrado = false;
    op.mascara = 0;
  } else {
    op.visto = false;
    op.centrado = false;
    op.mascara = 0;
    op.confianca = 0;
    op.existe = 0;
    op.busca_ganho = 0;                                // a fusão simples não tem mapa, então a busca usa o último lado
  }
  if (!op.mascara) op.dist_mm = -1;
  op.lado_ultimo = ultLado;
  op.ms_sem_ver  = jaViu ? (op.mascara ? 0 : agora - tVisto) : 0xFFFFFFFF;
}

// ==================== fusão com o rastreador bayesiano (FUSAO_BAYES 1) ====================
// O passo do mapa roda na tarefa dos sensores (passoRastreador); aqui, no núcleo 1, entra só a
// leitura da última estimativa pronta.
static void fundeBayes(Oponente& op) {
  uint32_t agora = millis();
  Estimativa e = rastreador_estimativa();        // última estimativa pronta (calculada no outro núcleo)
  bool existe  = e.existe >= FUSAO_EXISTE_MIN;   // oponente de verdade, e não leitura falsa nem arena vazia
  if (e.mascara && existe) { tVisto = agora; jaViu = true; }
  op.angulo    = e.angulo;
  op.x         = e.x;
  op.y         = e.y;
  op.sigma     = e.sigma;
  op.existe    = e.existe;
  op.busca_ang   = e.buscaAng;
  op.busca_ganho = e.buscaGanho;
  op.confianca = e.existe * e.massa;
  op.mascara   = existe ? e.mascara : 0;
  op.dist_mm   = existe ? e.distSensor : -1;
  op.visto     = jaViu && existe && e.massa >= FUSAO_MASSA_MIN && agora - tVisto <= perdeMs;
  bool centroOk = idxCentro >= 0 && ok[idxCentro];
  bool centroVe = centroOk ? (op.mascara & (1u << idxCentro)) != 0 : true;
  op.centrado  = op.visto && centroVe && fabsf(e.angulo) <= CENTRO_DEG;
  // O lado para procurar é onde o mapa diz que ele está, mesmo sem ver. Bem na frente
  // (menos de 3 graus) qualquer lado serve e o anterior fica, para não ficar trocando.
  // Com a arena vazia (existe baixo) o lado também não muda.
  if (jaViu && e.existe >= 0.3f && fabsf(e.angulo) >= 3.0f) ultLado = e.angulo > 0 ? 1 : -1;
  else if (jaViu && ultLado == 0) ultLado = 1;
  op.lado_ultimo = ultLado;
  op.ms_sem_ver  = jaViu ? (e.mascara ? 0 : agora - tVisto) : 0xFFFFFFFF;
  // Velocidade com que o oponente se aproxima (mm/s): queda da distância até o centro dele a
  // cada passo do mapa, menos a parte que vem do avanço do próprio robô, com filtro de 1a ordem.
  // Colado no oponente a distância não muda e a conta só junta ruído, então ela fica em zero.
  if (e.passo != passoAnt) {
    float dt = (agora - tRhoAnt) * 0.001f;
    if (op.visto && passoAnt != 0 && dt > 0.005f && dt < 0.2f && e.rho > 260) {
      float v = -(e.rho - rhoAnt) / dt - cinematica_v_mms() * cosf(e.angulo * (float)DEG_TO_RAD);
      v = constrain(v, -1500.0f, 1500.0f);
      aprox += 0.25f * (v - aprox);
    } else if (!op.visto || e.rho <= 260) aprox = 0;
    passoAnt = e.passo; rhoAnt = e.rho; tRhoAnt = agora;
  }
  op.aproximacao = aprox;
}

bool oponente_bayes() { return usaBayes; }

// escolha da fusão; a percepcao_atualiza chama esta função em toda volta do loop
void oponente_funde(Oponente& op) {
  imprimeAvisos();
  if (usaBayes) fundeBayes(op);
  else          { fundeSimples(op); op.aproximacao = 0; }
}
