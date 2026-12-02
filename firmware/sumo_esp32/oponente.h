// oponente.h
// Interface do módulo dos sensores de oponente (VL53L0X). O oponente.cpp liga os sensores,
// lê as distâncias, aplica a calibração e entrega tudo para a fusão, que transforma as
// leituras (5 ou 7, conforme o QTD_TOF) em um único "sensor de oponente" dentro de P.op. Quem chama essas funções é o
// percepcao.cpp (leitura e fusão) e o debug.cpp (comandos de teste e calibração).

#pragma once
#include <Arduino.h>
#include "percepcao.h"

uint8_t  tof_init();                  // ligação dos sensores um por um pelo XSHUT e troca de endereço; o retorno é quantos responderam
                                      // (no fim, a tarefa dos sensores começa no núcleo SENSORES_NUCLEO)
uint8_t  tof_reinicia_falhos();       // nova tentativa nos que falharam (bloqueia uns 20 ms por sensor)
void     tof_atualiza();              // sem a tarefa do núcleo 0, faz a leitura e o passo do rastreador no loop
void     tof_libera_manutencao(bool sim);   // nova tentativa automática nos sensores que caíram (só parado)
void     tof_perfil(bool escuro);     // perfil do oponente pedido pela chave DIP 4 (aplicado pela tarefa)
bool     tof_perfil_escuro();         // perfil já aplicado nos sensores
void     tof_ignora_tras(bool sim);   // true: as leituras do TE e do TD viram "sem informação" (largada, estados_ignora_tras)
void     oponente_borda_tras(bool branco);  // borda de trás no branco: os ToF de trás ignoram o que fica além dela
bool     oponente_borda_tras_recente();     // borda de trás vista há menos de T_TRAS_BRANCO_MS
// Memória da borda da frente (BORDA_MEM_* no config.h). A reta é dada no referencial do robô na hora da batida: um
// ponto p está além dela quando nx*px + ny*py > L (n de comprimento 1, apontando para fora). oponente_borda_frente
// marca uma batida nova (o referencial começa ali); oponente_borda_frente_reta só corrige a reta da mesma batida.
void     oponente_borda_frente(float nx, float ny, float L);
void     oponente_borda_frente_reta(float nx, float ny, float L);
void     oponente_borda_frente_apaga();
bool     oponente_borda_frente_ativa();
void     tof_i2c_pega();              // reserva do I2C para comandos do terminal (scan, init)
void     tof_i2c_solta();
uint16_t tof_descartes();             // leituras descartadas por cair fora do dojô (contador)
// Sensores com leitura abaixo de TOF_MIN_MM nos últimos janela_ms (bit i = TOF[i]): algo
// encostado no robô daquele lado. O rastreador não usa essa leitura (fica abaixo do mínimo do
// VL53L0X), mas ela indica contato, e com contato o movimento das rodas não é confiável.
uint16_t tof_colados(uint16_t janela_ms);
// Sensores com leitura colada antes da luta (obstrução): o aviso aparece no comando "tof"
uint16_t tof_obstruidos();
bool     tof_ok(uint8_t i);           // true quando o sensor i está respondendo
uint16_t tof_mascara_ok();            // bit i ligado quando TOF[i] está OK
int16_t  tof_mm(uint8_t i);           // leitura corrigida e filtrada em mm (-1 quando não tem nada)
int16_t  tof_bruto(uint8_t i);        // leitura crua do chip (-1 quando não tem nada)
uint16_t tof_seq(uint8_t i);          // contador de medidas novas, usado nas médias da calibração
int8_t   tof_indice(const char* nome);// índice da tabela TOF para um nome como "FC" (-1 quando não existe)
int8_t   tof_centro();                // índice do sensor central (ângulo mais perto de 0)

// calibração de 2 pontos, gravada na memória do ESP32
void     tof_cal_define(uint8_t i, float ganho, float offset);
void     tof_cal_zera(uint8_t i);
float    tof_cal_ganho(uint8_t i);
float    tof_cal_offset(uint8_t i);
bool     tof_cal_gravada(uint8_t i);

// fundo: faixa de distância de uma peça do próprio robô no cone do sensor (FUNDO_* no config.h), gravada na NVS
bool     tof_fundo_aprende(bool centro = false, int8_t so = -1);   // começa a medir por FUNDO_APRENDE_MS (só parado em
                                      // ESPERA); false sem memória livre ou com outra medida em curso. Uma leitura firme até
                                      // FUNDO_FIXO_MAX_MM também vira fundo. centro: robô no centro do dojô (tofcal vazio), o
                                      // que cai além da borda do dojô não conta como ruído. so >= 0: só esse sensor grava o
                                      // resultado (tofcal vazio NOME); os outros ficam como estavam
int8_t   tof_fundo_so();              // sensor da última medida do fundo feita só para ele (-1: todos)

void     tof_fundo_cancela();
bool     tof_fundo_aprendendo();
bool     tof_fundo_terminou();        // true uma vez, quando a medida termina e o resultado foi gravado
void     tof_fundo_zera();            // apaga o fundo de todos os sensores
int16_t  tof_fundo_min(uint8_t i);    // começo da faixa ignorada em mm (0 = sem fundo)
int16_t  tof_fundo_max(uint8_t i);    // fim da faixa ignorada em mm
float    tof_fundo_sinal(uint8_t i);  // sinal (MCPS) do fundo no aprendizado; 0 = desconhecido (faixa de firmware anterior)
uint16_t tof_fundo_leituras(uint8_t i);   // da última medida: leituras do sensor
uint16_t tof_fundo_perto(uint8_t i);      // e quantas caíram a até FUNDO_MAX_MM
uint16_t tof_fundo_medidas(uint8_t i);    // medidas, contando as sem alvo
uint16_t tof_fundo_falsas(uint8_t i);     // leituras falsas no alcance (fora do fundo)
float    tof_fundo_sinal_max(uint8_t i);  // sinal mais forte delas (MCPS)
int16_t  tof_fundo_fixo(uint8_t i);       // > 0: objeto fixo visto a essa distância (nada aprendido para o sinal)
bool     tof_fundo_copiado(uint8_t i);    // sinal copiado dos outros sensores (este via algo além do alcance)
bool     tof_fundo_fixo_virou(uint8_t i);  // leitura firme longe (até FUNDO_FIXO_MAX_MM) que virou fundo
uint8_t  tof_aprende_modo();          // 0 nada, 1 aprendendo com nada na frente, 2 e 3 adversário perto e longe (tofcal)
bool     tof_aprende_centro();        // a medida do fundo em curso (ou a última) é o tofcal vazio

// Progresso da calibração no dojô (tofcal), gravado no robô (NVS) para o passo a passo continuar de onde parou depois de
// uma queda do Wi-Fi, de um refresh da página ou de reiniciar o robô. A rodada é de todos os sensores ou de um só; cada
// sensor guarda os passos feitos (vazio, perto, longe) e os pulados. As medidas marcam sozinhas o passo feito quando dão
// certo: o tofcal vazio marca o vazio dos sensores medidos; o perto e o longe, o do sensor medido.
#define TC_VAZIO       0x01
#define TC_PERTO       0x02
#define TC_LONGE       0x04
#define TC_PULA_VAZIO  0x08
#define TC_PULA_PERTO  0x10
#define TC_PULA_LONGE  0x20
int8_t   tof_tc_alvo();               // -1: rodada de todos os sensores; senão, o sensor da rodada
uint8_t  tof_tc_prog(uint8_t i);      // passos feitos e pulados do sensor na rodada (TC_*)
void     tof_tc_recomeca(int8_t alvo);   // rodada nova (-1 todos, ou um sensor): zera o progresso de quem entra nela;
                                         // a calibração gravada continua valendo até cada passo ser medido de novo
void     tof_tc_marca(uint8_t i, uint8_t bits);
uint8_t  tof_tc_proximo(int8_t* sensor);  // próximo passo da rodada: 0 vazio, 1 perto, 2 longe, 3 rodada pronta; sensor
                                          // do passo (-1 no vazio da rodada de todos)

// calibração no dojô com o adversário (tofcal, ALVO_* no config.h): perto (a ALVO_PERTO_MM) e longe (face de fora na
// linha onde começa a faixa branca), um sensor por vez, com o robô no centro do dojô
bool     tof_alvo_mede(uint8_t i, bool longe);   // começa a medir por ALVO_MEDE_MS (só parado em ESPERA)
bool     tof_alvo_terminou();         // true uma vez, quando a medida termina e o resultado foi gravado
uint8_t  tof_alvo_sensor();           // sensor da última medida
float    tof_alvo_k(uint8_t i);       // retorno do adversário: sinal x distância² (MCPS.m², 0 = não medido)
uint16_t tof_alvo_leituras(uint8_t i);    // da última medida: leituras do adversário
int16_t  tof_alvo_perto_mm(uint8_t i);    // medianas da medida perto e da longe: distância (mm) e sinal (MCPS)
float    tof_alvo_perto_sinal(uint8_t i);
int16_t  tof_alvo_longe_med(uint8_t i);
float    tof_alvo_longe_sinal(uint8_t i);
uint8_t  tof_alvo_resultado(uint8_t i);   // longe: 0 não viu, 1 sinal mantido, 2 sinal baixado, 3 baixado até o ruído,
                                          // 4 não viu porque o fundo do sensor fica na frente do adversário
// da última medida do adversário: o que aconteceu com cada medida do sensor medido (para dizer por que ele não viu)
struct TofAlvoDiag {
  uint16_t medidas;     // medidas do sensor durante a medida
  uint16_t semAlvo;     // sem distância (nada à frente)
  uint16_t status;      // status inválido do chip
  uint16_t validas;     // com distância e status válido; destas:
  uint16_t fora;        //   fora da janela de distância aceita
  uint16_t fundo;       //   dentro do fundo do sensor (só na longe)
  uint16_t fraco;       //   mais fracas que o ruído do tofcal vazio (só na longe)
  uint16_t aceitas;     //   do adversário
  int16_t  dMedia;      // média da distância das válidas (mm, 0 sem nenhuma)
  float    sMedia;      // e do sinal (MCPS)
  int16_t  jan0, jan1;  // janela de distância aceita (mm)
};
void     tof_alvo_diag(TofAlvoDiag& d);
float    tof_ruido_sinal(uint8_t i);      // ruído aprendido no passo 1 (MCPS, 0 = nada aprendido)
int16_t  tof_alcance(uint8_t i);          // maior leitura aceita do sensor (mm da face): o círculo de TOF_ALCANCE_MM e os limites
int16_t  tof_alvo_alcance(uint8_t i);     // até onde o sensor vê esse adversário agora (mm, 0 = não medido)

// filtro de leitura falsa (TOF_FILTRO_STATUS, TOF_SINAL_*, TOF_CONFIRMA no config.h)
struct TofDiag {
  uint32_t tot = 0, alvo = 0, status = 0, fraca = 0, fundo = 0, pulo = 0, ok = 0;
  uint32_t st[16] = {0};
  float    amb = 0, sinOk = 0, sinFalso = 0;     // somas, para a média
};
void     tof_filtro_liga(bool on);    // liga/desliga as três camadas (gravado na NVS)
bool     tof_filtro_ligado();
float    tof_sinal_min(uint8_t i);    // sinal mínimo aprendido (MCPS, 0 = não aprendido)
float    tof_sinal_limiar(uint8_t i); // sinal exigido agora (aprendido ou TOF_SINAL_MIN_MCPS; 0 com o filtro desligado)
float    tof_sinal_ult(uint8_t i);    // última medida: sinal e luz ambiente (MCPS) e status do chip
float    tof_ambiente_ult(uint8_t i);
uint8_t  tof_status_ult(uint8_t i);
void     tof_diag_le(uint8_t i, TofDiag& d);   // contadores desde o boot
int16_t  tof_alcance_preto(float sinal);       // até onde um oponente preto aparece exigindo esse sinal (mm)

// Velocidade do I2C dos ToF, escolhida no robô (comando i2c) e gravada na NVS. O modo rápido (I2C_RAPIDO_HZ) só entra
// depois de um teste de leitura sem erro em todos os sensores ligados, e o barramento volta sozinho para I2C_CLOCK_HZ
// quando aparece erro de I2C com o robô em uso.
uint32_t tof_i2c_hz();                // velocidade em uso (Hz)
bool     tof_i2c_rapido_gravado();    // modo rápido gravado na NVS
bool     tof_i2c_caiu();              // o modo rápido saiu por erro de I2C desde o boot (ou desde o último teste sem erro)
void     tof_i2c_pede(bool rapido);   // true: testa e liga o modo rápido; false: volta para I2C_CLOCK_HZ
// Tempos medidos na tarefa dos sensores (comando tempo), em duas janelas: com o robô parado, desde o último
// tof_tempos_zera, e na última luta, da contagem até a volta para a ESPERA (o rádio fica desligado na luta, então o
// comando só chega depois dela).
#define TOF_TEMPOS_N 8                 // tamanho dos vetores por sensor (a tabela TOF_TABELA do config.h tem 7)
struct TofTempos {
  uint32_t ms;                        // duração da janela
  uint32_t medidas;                   // medidas lidas, de todos os sensores
  uint32_t usMedida, usMedidaMax;     // tempo de I2C para ler uma medida: média e pior (us)
  uint8_t  i2cPct;                    // parte do tempo com a tarefa na leitura dos sensores (%)
  float    hz[TOF_TEMPOS_N];           // medidas por segundo de cada sensor
  uint16_t intMaxMs[TOF_TEMPOS_N];     // maior intervalo entre duas medidas do sensor (ms)
  uint32_t passos;                    // passos do mapa
  uint16_t passoMs, passoMaxMs;       // intervalo entre os passos: média e pior (ms)
  uint32_t usPasso, usPassoMax;       // custo do passo: média e pior (us)
  uint16_t idadeMs, idadeMaxMs;       // tempo entre a leitura da medida do sensor central e o começo do passo (ms)
};
bool     tof_tempos(bool luta, TofTempos& t);   // false: janela vazia (sem luta desde o boot, por exemplo)
void     tof_tempos_zera();                     // recomeça a janela do robô parado

void     oponente_funde(Oponente& op);// preenchimento de P.op a partir das leituras
bool     oponente_bayes();            // true quando o rastreador bayesiano está em uso (FUSAO_BAYES 1)
// Mapa do rastreador sob demanda: com o Wi-Fi ligado e o robô parado, a memória do mapa (uns 78 KB) fica para a rede;
// o rádio desliga antes da largada e o mapa volta na hora. O pedido sai do loop e a tarefa dos sensores atende entre
// dois ciclos (nunca no meio de um passo do rastreador nem com o rascunho emprestado ao aprendizado dos ToF).
void     tof_mapa(bool ligado);       // pede o mapa montado (true) ou a memória devolvida (false)
bool     tof_mapa_ativo();            // true com o mapa montado e em uso
int16_t  tof_cru(uint8_t i);          // última medida corrigida sem mediana (-1 nada, -2 sem medida)
