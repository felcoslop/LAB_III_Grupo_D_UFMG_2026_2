// config.h
// Todas as configurações que dependem do hardware ficam neste arquivo: pinos, posição dos
// sensores, limiares, velocidades e tempos. O resto do código só lê estes valores.
// As tabelas TOF_TABELA[] e BORDA[] definem os sensores; o tamanho delas é calculado com sizeof,
// então um sensor a mais é só uma linha a mais na tabela. O resto do código usa TOF[i], os sensores
// em uso (tof_em_uso(), mais abaixo), que é a TOF_TABELA na ordem da escolha feita no painel.
//
// Identidade dos ToF: o ESP32 não sabe qual sensor está em qual lugar. Quem define o nome
// é o fio XSHUT, ou seja, o sensor ligado no pino XSHUT da linha "FC" passa a ser o FC.
// O comando "id" no terminal ajuda a conferir isso.

#pragma once
#include <Arduino.h>

// Marca de tempo das esperas: 0 quer dizer "sem marca", então a marca nunca é 0. A forma antiga, "t | 1", ficava 1 ms
// no futuro em todo ms par, e "agora - marca" dava 4294967295 no mesmo ms: a espera acabava na hora. No empurrão
// travado, qualquer salto curto da caixa do rastreador zerava a janela, e a recua quase nunca saía com o ToF perdendo
// leituras do oponente colado (perfil claro com oponente escuro, 03/11).
inline uint32_t marca_ms(uint32_t t) { return t ? t : 1; }

// ============================================================================
// Barramento I2C, compartilhado por todos os ToF
// ============================================================================
#define PINO_SDA        21
#define PINO_SCL        22
#define I2C_CLOCK_HZ    100000   // 100 kHz é mais tolerante a fios longos de protoboard
                                 // na placa final, com fios curtos, o valor pode ir para 400000
// Modo rápido escolhido no robô, sem regravar (comando "i2c 400", gravado na NVS; "i2c 100" volta). A 100 kHz, ler
// uma medida de um VL53L0X (consulta, 12 bytes do resultado e limpeza da interrupção) ocupa o barramento por uns
// 2,4 ms, e os 7 sensores somam uns 17 ms a cada 22 ms de medida; a 400 kHz, o modo rápido do chip, a mesma leitura
// leva menos de 1 ms. O comando só liga o modo rápido depois de I2C_TESTE_N leituras sem erro em cada sensor, o boot
// repete um teste curto (I2C_TESTE_BOOT_N) e, com o robô em uso, I2C_ERROS_VOLTA erros de I2C com menos de 10 s entre
// eles, ou um sensor que para de responder, devolvem o barramento a I2C_CLOCK_HZ na hora.
#define I2C_RAPIDO_HZ    400000
#define I2C_TESTE_N      200
#define I2C_TESTE_BOOT_N 20
#define I2C_TESTE_PARA   5        // o teste para nesse número de erros
#define I2C_ERROS_VOLTA  4

// ============================================================================
// Sensores de oponente: VL53L0X (ToF), placas CJVL53L0XV2 / GY-530
// Referencial (o mesmo dos gabaritos em doc/pdf/): origem no centro de giro (na bancada, o
// centro da protoboard), x em mm para a frente, y em mm para a esquerda, ang em graus
// (0 é frente, positivo é esquerda). As coordenadas x,y são da lente de cada sensor.
// O offset_mm só vale enquanto o sensor não foi calibrado com o comando "cal"; a
// calibração de 2 pontos fica gravada na memória do ESP32 (NVS) e substitui esse valor.
// ============================================================================
struct CfgToF {
  const char* nome;
  uint8_t     xshut;      // pino do ESP32 ligado ao XSHUT deste sensor
  uint8_t     endereco;   // endereço I2C que o sensor recebe no boot
  int16_t     x, y, ang;
  int16_t     offset_mm;
};

// GEOMETRIA_BANCADA vale 0: o robô montado (STL do chassi) é a única geometria em uso. O valor 1 (bancada,
// protoboard 165 x 54,7 mm) sobrou só porque os geradores dos gabaritos em doc/pdf/ leem a tabela da bancada
// abaixo; não grave o robô com 1. O painel não mostra mais essa chave.
// O valor também pode vir da compilação (-DGEOMETRIA_BANCADA=0), como o simulador de luta faz.
#ifndef GEOMETRIA_BANCADA
#define GEOMETRIA_BANCADA 0
#endif

// Quantidade de sensores de oponente: 5 (montagem original) ou 7, com um par a mais atrás do eixo
// (TE e TD: a ±160 graus, olhando para trás, nas quinas da bancada e no meio da traseira do robô montado,
// nos suportes de pé colados na base). A frente continua com os 3 sensores de antes e o FC segue
// sozinho no centro, decidindo o ataque, como pede o capítulo 2 do Sumo Robot Blackbook (número
// ímpar de sensores, com um no centro). Na simulação com o rastreador, o par de trás reduziu os
// ataques que chegam sem ser vistos de 36% para 8% e o tempo médio de busca de 206 para 35 ms,
// sem piorar a precisão na frente (detalhes no README e no guia de 7 sensores).
// O par novo fica no fim da tabela para os 5 sensores antigos manterem o mesmo endereço, cor no
// painel e calibração gravada.
// QTD_TOF é só o valor de fábrica: os sensores em uso são uma das opções do painel, gravada na memória do robô
// (comando "ajuste tof 5|5t|7", ajustes.cpp), então trocar não pede regravar o firmware. São três escolhas:
//   5   FE, FC e FD na frente e LE e LD nas laterais (a montagem original);
//   5t  FE, FC e FD na frente e TE e TD atrás, sem as laterais (TOF5_FRENTE_TRAS 1 como valor de fábrica);
//   7   todos.
// As tabelas abaixo trazem sempre os sete sensores; os que ficam de fora não entram em nada e o XSHUT deles é
// mantido em LOW, para um sensor montado e desligado não atender no endereço padrão.
// Os valores de fábrica também podem vir da compilação (-DQTD_TOF=7, -DTOF5_FRENTE_TRAS=1), como o CI faz.
// Com 7 sensores, o I2C a 100 kHz fica ocupado boa parte do tempo; na placa definitiva, com
// fios curtos, o I2C_CLOCK_HZ pode subir para 400000.
#ifndef QTD_TOF
#define QTD_TOF 5
#endif
#if QTD_TOF != 5 && QTD_TOF != 7
#error "QTD_TOF precisa ser 5 ou 7"
#endif
#ifndef TOF5_FRENTE_TRAS
#define TOF5_FRENTE_TRAS 0       // com 5 sensores: 0 usa as laterais (LE e LD), 1 usa o par de trás (TE e TD)
#endif

// Opções que o painel muda sem recompilar (ajustes.cpp grava na NVS e lê no boot). O valor de fábrica de cada
// uma vem das chaves deste arquivo (QTD_TOF, TOF5_FRENTE_TRAS, AUTO_START e WIFI_LEVE); as outras começam desligadas.
struct Ajustes {
  uint8_t tof;               // sensores de oponente em uso: 5 ou 7
  bool    autonomo;          // partida automática depois de ligar (AUTO_START)
  bool    borda_lateral;     // BFE e BFD colados de lado, 90 graus do encaixe do CAD (BORDA_LATERAL_*)
  bool    alinha_contagem;   // durante a contagem de 5 s o robô só gira até ficar de frente para o oponente
  bool    wifi_luta;         // o rádio fica ligado depois do start, mesmo sem painel conectado
  bool    wifi_leve;         // Wi-Fi leve: pelo rádio só o essencial (D, Q em taxa baixa, sem mapa); a USB não muda
  bool    tof_tras;          // com 5 sensores, o par de trás (TE e TD) no lugar das laterais (LE e LD)
  int8_t  dip;               // chave DIP virtual do painel: 0 a 15 (bit 0 = via 1 ... bit 3 = via 4) vale no lugar da chave física; -1 segue a chave
  uint8_t dipmap;            // fios da chave física (calibração do painel): bits 2v e 2v+1 = entrada (0 GPIO 12, 1 GPIO 14, 2 GPIO 32,
                             // 3 GPIO 15) ligada na via v+1; 0xE4 = cada via no seu pino (1234)
};
#define DIPMAP_PADRAO 0xE4   // via 1 no GPIO 12, via 2 no 14, via 3 no 32 e via 4 no 15
inline Ajustes& ajustes();

#if GEOMETRIA_BANCADA
// Protoboard 165 x 54,7 x 10,2 mm com a linha 63 na frente; a origem é o centro dela.
// Medidas da montagem real (01/10): FE e FD a 54,4 mm um do outro, FC a 31,6 mm do FE e a
// 29,9 mm do FD. Com essas três distâncias o FC fica cerca de 14 mm à frente dos cantos e
// 1 mm para a direita. LE e LD ficam a 59,3 mm um do outro, no meio da protoboard.
// TE e TD (7 sensores) ainda não foram montados: a posição abaixo é a prevista no gabarito
// (doc/pdf/guia_montagem_sensores_7.pdf), nas quinas de trás da protoboard, com o palito colado por
// fora para não atrapalhar os fios das linhas 1 a 4. Depois de montar, a posição medida
// substitui estes números.
static const CfgToF TOF_TABELA[] = {
  //  nome   xshut  endereço   x     y    ang   offset
  {  "LE",   17,    0x30,     -1,   30,   90,    0  },   // meio da lateral esquerda
  {  "FE",   23,    0x31,     73,   27,   20,    0  },   // canto frente esquerdo
  {  "FC",   19,    0x32,     87,   -1,    0,    0  },   // centro da frente, decide o ataque
  {  "FD",   18,    0x33,     73,  -27,  -20,    0  },   // canto frente direito
  {  "LD",    5,    0x34,     -2,  -30,  -90,    0  },   // meio da lateral direita
  // XSHUT conforme a pinagem da placa nova (Lab3-Liga). O GPIO 5 é pino de boot e precisa estar
  // em nível alto no boot, que é o nível do XSHUT com o sensor ligado (pull-up do módulo).
  {  "TE",   16,    0x35,    -80,   25,  160,    0  },   // quina traseira esquerda (prevista), só com 7 sensores
  {  "TD",    4,    0x36,    -80,  -25, -160,    0  },   // quina traseira direita (prevista), só com 7 sensores
};
// contorno do corpo em mm a partir da origem e altura das lentes, usados pelo painel
#define CORPO_FRENTE_MM   82.5f
#define CORPO_TRAS_MM     82.5f
#define CORPO_ESQ_MM      27.35f
#define CORPO_DIR_MM      27.35f
#define CORPO_ALTURA_MM   10.2f    // espessura da protoboard
#define LENTE_ALTURA_MM   23.0f    // centro das lentes, entre 21 e 24 mm acima da base
#define LENTE_TRAS_ALTURA_MM LENTE_ALTURA_MM
#define TOF_TRAS_DE_PE    0
#define GEOMETRIA_NOME    "BANCADA"
#else
// Robô montado, pelo chassi final LAB3-B (cad/stl/LAB3-B.stl, 16/11: base, rampa, laterais e os sete suportes impressos
// numa peça só; contas em cad/README.md). Até 02/12 a tabela era a do STEP de 20/10 (LAB3-Modelagem_2.step), com o FC
// 5 mm e o FE e o FD 6 mm mais para trás e as lentes deitadas 2 mm mais baixas. A origem fica no meio do eixo das rodas, que é o centro de giro, no chão, com x para a
// frente e y para a esquerda: a ponta da rampa fica 118 mm à frente dele, a traseira da base 31 mm atrás, e o corpo
// tem 149 mm de largura (o gabarito da largada é 152 mm).
// Cada VL53L0X fica num suporte de PLA (SS_* no CAD), com a lente atrás de uma janela de 6 x 3 mm numa parede de
// 1,5 mm; x e y abaixo são o centro dessa janela, e as placas dos sete suportes são verticais (feixe horizontal):
//   - FE, FC e FD na face da frente, atrás da rampa (FE e FD a 20 graus para fora);
//   - LE e LD nas laterais, alinhados um com o outro, 54 mm à frente do eixo, retos, a 90 graus;
//   - TE e TD juntos no meio da traseira, nos suportes altos (SS_TL e SS_TR) colados na base, olhando para trás a
//     160 graus (par atrás, como no estudo de 7 sensores). No CAD o direito fica 1 mm mais perto do centro (y de
//     12,5 e -11,5 mm); a tabela usa 12 e -12.
// Os cinco da frente e das laterais ficam com o módulo deitado (25 mm na horizontal) e a lente a 20,7 mm do chão
// (LENTE_ALTURA_MM); o TE e o TD ficam com o módulo de pé e a lente a 25 mm (LENTE_TRAS_ALTURA_MM). Só o painel usa
// as alturas; o firmware supõe todos os feixes horizontais.
static const CfgToF TOF_TABELA[] = {
  //  nome   xshut  endereço   x     y    ang   offset
  {  "LE",   17,    0x30,     54,    72,   90,    0  },   // lateral esquerda, 54 mm à frente do eixo
  {  "FE",   23,    0x31,     83,    33,   20,    0  },   // face da frente, lado esquerdo (LAB3-B: 82,8; 32,8; 19,9°)
  {  "FC",   19,    0x32,     90,     0,    0,    0  },   // face da frente, meio, decide o ataque (LAB3-B: 90,3; 0),
                                                           // 28 mm atrás da ponta da rampa
  {  "FD",   18,    0x33,     83,   -33,  -20,    0  },   // face da frente, lado direito (LAB3-B: 82,8; -32,8; -19,9°)
  {  "LD",    5,    0x34,     54,   -72,  -90,    0  },   // lateral direita, alinhado com o LE
  {  "TE",   16,    0x35,    -27,    12,  160,    0  },   // meio da traseira, de pé, para trás e para a esquerda
  {  "TD",    4,    0x36,    -27,   -12, -160,    0  },   // meio da traseira, de pé, para trás e para a direita
};
#define CORPO_FRENTE_MM   118.0f   // ponta da rampa
#define CORPO_TRAS_MM     31.0f    // face de trás da base
#define CORPO_ESQ_MM      74.5f
#define CORPO_DIR_MM      74.5f
#define CORPO_ALTURA_MM   56.5f    // quina de cima da rampa (LAB3-B), em relação ao chão
#define LENTE_ALTURA_MM   20.7f    // lentes da frente e das laterais (módulo deitado), no LAB3-B
#define LENTE_TRAS_ALTURA_MM 25.0f // lentes do TE e do TD (módulo de pé)
#define TOF_TRAS_DE_PE    1        // o TE e o TD ficam com o módulo de pé (só o desenho do painel muda)
#define GEOMETRIA_NOME    "ROBO"
#endif
#define TOF_MAX (sizeof(TOF_TABELA) / sizeof(TOF_TABELA[0]))  // sensores da tabela (7); tamanho dos vetores por sensor
#define N_TOF   (ajustes().tof)                 // sensores em uso agora (5 ou 7), escolhidos no painel
// Sensores em uso, na ordem em que o resto do firmware os vê (TOF[i], com i < N_TOF): com 7, a tabela inteira; com 5,
// a frente e as laterais (LE, FE, FC, FD e LD, como sempre) ou, com o par de trás no lugar das laterais
// (ajustes().tof_tras), FE, FC, FD, TE e TD. Os que ficam de fora vêm depois (i de N_TOF a TOF_MAX - 1), e o
// oponente.cpp mantém o XSHUT deles em LOW. Cada sensor leva junto o nome, o XSHUT, o endereço e a posição, e a
// calibração gravada é procurada pelo nome, então trocar a escolha não mistura os sensores. A tabela só é montada
// de novo quando a escolha muda (no boot).
inline bool tof_lateral(const CfgToF& s) { return abs(s.ang) >= 60 && abs(s.ang) <= 120; }
inline bool tof_de_tras(const CfgToF& s) { return abs(s.ang) > 120; }
inline bool tof_de_pe(const CfgToF& s) { return TOF_TRAS_DE_PE && tof_de_tras(s); }   // módulo de pé (só o painel usa)
inline float tof_lente_z(const CfgToF& s) { return tof_de_tras(s) ? LENTE_TRAS_ALTURA_MM : LENTE_ALTURA_MM; }
inline const CfgToF* tof_em_uso() {
  static CfgToF t[TOF_MAX];
  static int8_t montada = -1;
  const Ajustes& a = ajustes();
  const int8_t modo = a.tof == 7 ? 7 : (a.tof_tras ? 6 : 5);   // 6: cinco sensores com o par de trás
  if (modo != montada) {
    uint8_t n = 0;
    for (uint8_t passo = 0; passo < 2; passo++)                 // primeiro os ligados, depois os de fora
      for (uint8_t i = 0; i < TOF_MAX; i++) {
        const CfgToF& s = TOF_TABELA[i];
        const bool usa = modo == 7 || (modo == 5 ? !tof_de_tras(s) : !tof_lateral(s));
        if (usa == (passo == 0)) t[n++] = s;
      }
    montada = modo;
  }
  return t;
}
#define TOF (tof_em_uso())

#define TOF_TIMING_US     20000   // 20 ms por medida no perfil de oponente claro (o escuro usa 33 ms)
#define DOHYO_DIAMETRO_MM 770     // dojô da CoRA: 77 cm, a faixa branca faz parte dele
// Alcance contado a partir do eixo das rodas; leitura mais longe vira "nada". Pior caso dentro do dojô: o robô com a
// traseira na borda de fora (eixo a 385 - 31 = 354 mm do centro) e o oponente encostado na borda oposta, com a face de
// dentro a 385 - 152 = 233 mm do centro: 354 + 233 = 587 mm do eixo. Com 600 mm sobravam 13 mm, menos que o erro do
// VL53L0X a 50 cm (2 a 3 cm), e no robô, em 30/10, o oponente nessa posição não aparecia mesmo de frente; com 650 mm
// sobram uns 6 cm. O que passa desse raio, ou cai fora do dojô pela localização (arena.cpp), não vira oponente.
#define TOF_ALCANCE_MM    650
// TOF_ALCANCE_LATERAL_MM vale para os laterais (LE e LD, |ângulo| de 80 a 120 graus) e TOF_ALCANCE_TRAS_MM para o par
// de trás (TE e TD, |ângulo| de 120 graus ou mais), a partir da face do sensor. Eles existem por causa da plateia e das
// leituras falsas: valores escolhidos pelo Felipe no robô em 30/10 (200 e 220 mm), depois de testar 400 e 450 mm. No
// simulador calibrado com o robô (teste/sim -R, 432 lutas e 400 posições paradas por caso), com a plateia a 60 cm ou
// mais: 80/200 viam o oponente parado em 34% das posições e levavam 0,61 s (mediana) até achar o oponente depois da largada,
// com 100 derrotas; 400/450, 56%, 0,15 s e 93 derrotas; 140/140 (e 500 na frente), 34% e 107 derrotas. Alcance curto
// nos lados e atrás quer dizer ver o oponente só quando ele já está perto; a busca compensa girando a frente, que
// enxerga mais longe. No simulador de combate com a largada sorteada (300 lutas), 200/220 perderam 71 lutas que
// 400/450 não perdiam, 70 delas com o robô de lado ou de costas na largada (o adversário bate antes de ser visto);
// largando de frente, nada mudou. COMO AJUSTAR: plateia a 60 cm ou mais e nenhuma leitura falsa, 400 e 450 detectam
// melhor; gente perto, 140 a 200.
// DISTÂNCIA DA PLATEIA AO DOJÔ: contada da borda de fora da faixa branca, com a plateia plana e de frente para o robô,
// nenhum ToF lê a plateia a mais de 53 cm com a ponta da rampa na linha olhando para fora (FC, pelo TOF_ALCANCE_MM de
// 650 mm em volta do eixo), 21 cm com a traseira na linha (TE e TD) e 26 cm com o robô de lado (FE ou FD, que apontam
// 20 graus para fora; LE e LD, 20 cm). Mudar os alcances muda esses números: a conta é o ferramentas/alcance_plateia.py
// (branch dev). Pessoa de verdade, mais estreita que uma parede, é lida de menos longe. Com a localização do dojô
// válida, o firmware ainda ignora leitura mais de ARENA_MARGEM_MM além do raio do dojô; a distância vale na largada,
// antes de a localização convergir, e se a incerteza passar de ARENA_SIGMA_DESCARTE.
#define TOF_ALCANCE_LATERAL_MM 200
#define TOF_ALCANCE_TRAS_MM 220
#define TOF_MIN_MM        15      // leitura menor que isso é descartada
// Fundo dos ToF: peça do próprio robô dentro do cone de um sensor (fio, parafuso, quina do chassi), que ele mede o tempo
// todo e o rastreador tomaria por oponente encostado (o sensor "alucina"). O comando "fundo" (botão "Aprender com
// nada na frente" no painel), com o robô parado em ESPERA e nada a menos de 1 m dele, mede cada sensor por FUNDO_APRENDE_MS:
// se pelo menos FUNDO_FRACAO das leituras caem a até FUNDO_MAX_MM da face, a faixa dessas leituras, com FUNDO_TOL_MM de
// folga de cada lado, fica gravada na memória do robô e passa a valer como "sem informação" para aquele sensor (nem
// oponente, nem vazio). O que aparecer mais perto que a peça (o oponente encostando) ou mais longe continua valendo.
// "fundo zera" apaga. FUNDO_MAX_MM fica abaixo dos 10 cm da linha Shikiri: na largada o oponente nunca está tão perto.
#define FUNDO_MAX_MM      90
#define FUNDO_TOL_MM      10
#define FUNDO_APRENDE_MS  3000
#define FUNDO_FRACAO      0.25f
// A peça do robô fica parada, então as leituras dela quase não variam. Só vira fundo o que fica numa faixa estreita
// (FUNDO_ESPALHA_MM entre os 10% mais perto e os 10% mais longe); leitura perto que pula muito é o chão (abaixo).
#define FUNDO_ESPALHA_MM  30
// Leitura firme mais longe que FUNDO_MAX_MM no aprendizado com nada na frente (mais da metade das medidas na mesma
// distância). Na calibração no dojô (tofcal vazio, robô no centro, dojô vazio), até FUNDO_FIXO_MAX_MM ela só pode ser o
// chão visto com o sensor um pouco inclinado para baixo, a quina da rampa ou um fio longe, e vira fundo do mesmo jeito (a
// faixa dessas leituras, com FUNDO_TOL_MM de folga). No comando fundo, fora do centro, ou mais longe, pode ser uma pessoa
// ou parede perto do robô: nada é aprendido, com aviso no terminal. Um oponente dentro da faixa some só para aquele
// sensor; os vizinhos continuam vendo.
#define FUNDO_FIXO_MAX_MM 250
// Dentro da faixa do fundo, uma leitura com sinal de pelo menos FUNDO_SINAL_FATOR vezes o mais forte do aprendizado
// (e no mínimo FUNDO_SINAL_MIN_MCPS) é um objeto de verdade, e vale. Sem isso, o chão aprendido a 8 a 11 cm do FE no
// robô (30/10) escondia o oponente justamente a essa distância, e o robô procurava com ele a 8 cm. O sinal do fundo é
// gravado no aprendizado (tofcal vazio ou "fundo"): faixa gravada por firmware anterior continua escondendo tudo até
// o aprendizado ser refeito. FUNDO_SINAL_FATOR 0 desliga.
#define FUNDO_SINAL_FATOR    5.0f
#define FUNDO_SINAL_MIN_MCPS 1.5f

// Calibração dos ToF no dojô, passo a passo (comando "tofcal", cartão Calibração do painel). O robô fica com o centro
// do corpo no centro do dojô, parado em ESPERA:
//   1. "tofcal vazio": ninguém dentro do dojô e nada perto. Como o "fundo", por FUNDO_APRENDE_MS, mas o que cada sensor
//      lê além da borda do dojô (gente em volta, parede) é ignorado; o resto é ruído e vira fundo ou sinal mínimo.
//   2. para cada sensor, "tofcal perto NOME": o adversário de frente para o sensor, a ALVO_PERTO_MM da face do chip e
//      centralizado no eixo dele; e "tofcal longe NOME": na mesma direção, com a face de fora na linha onde começa a
//      faixa branca (o centro dele a raio - faixa - meio lado do centro do dojô). Cada medida leva ALVO_MEDE_MS.
//      O retorno do adversário (sinal vezes distância ao quadrado, que não muda com a distância) sai da medida longe.
//      Se o sinal mínimo do passo 1 esconderia esse adversário antes do alcance do sensor, ele baixa para ALVO_FOLGA
//      vezes o sinal do adversário no alcance, sem ficar abaixo de ALVO_RUIDO_MIN vezes o ruído. A medida perto
//      confere que o sensor vê o adversário encostado; um erro de distância de mais de ALVO_ERRO_OFFSET_MM só é
//      mostrado (a calibração de distância continua sendo a de 2 pontos, comando cal: o adversário posto à mão não
//      fica a 5 cm exatos, e no FE e no FD ele encosta na quina da rampa antes disso).
#define ALVO_PERTO_MM       50
#define ALVO_MEDE_MS        2000
#define ALVO_FOLGA          0.80f
#define ALVO_RUIDO_MIN      1.10f
#define ALVO_ERRO_OFFSET_MM 5

// Filtro de leitura falsa dos ToF. Sem alvo no alcance, o VL53L0X ainda solta medidas: o retorno fraco do chão que
// entra pela borda de baixo do cone de 25 graus (robô inclinado, piso claro, faixa branca do dojô), reflexo de parede
// longe e ruído. Essas medidas pulam dezenas a centenas de mm de uma para a outra, enquanto um alvo de verdade varia
// poucos mm. Três camadas, nesta ordem (o comando "tofdiag" mostra quantas leituras cada uma jogou fora):
//   1. status do chip: só vale a medida que o próprio chip marca como completa (status 11). As de alvo perto demais
//      (8 e 10) valem só até TOF_STATUS_PERTO_MM, para o oponente encostado continuar aparecendo. TOF_FILTRO_STATUS 0
//      desliga esta camada.
//   2. força do retorno (sinal, em MCPS): o aprendizado com nada na frente (comando "fundo", botão "Aprender com nada
//      na frente" no painel), feito no chão onde o robô vai lutar, mede o sinal mais forte das leituras falsas de cada
//      sensor e passa a exigir TOF_SINAL_MARGEM vezes isso (no máximo TOF_SINAL_TETO_MCPS), gravado na memória do robô.
//      Sem aprendizado vale TOF_SINAL_MIN_MCPS (0 = só o limite do chip, 0,25 MCPS no perfil claro). Exigir mais sinal
//      encurta o alcance em oponente preto: o terminal mostra até onde ele continua visível.
//   3. confirmação: a medida só vale depois de TOF_CONFIRMA medidas seguidas na mesma distância (diferença de até
//      TOF_SALTO_MM + TOF_SALTO_FRAC vezes a distância); antes disso ela é "sem informação". Com 2, a primeira medida
//      de um alvo novo espera a seguinte (uns 20 ms). TOF_CONFIRMA 1 desliga esta camada. Com 3 (testado em 31/10), o
//      simulador com o chão no cone e sem o tofcal vazio aceitou leitura falsa em 41% do tempo, contra 66% com 2, mas no
//      robô ele passou a demorar para ver o adversário de lado durante o giro da busca, e voltou para 2: contra as
//      piscadas do chão vale o tofcal vazio.
// O comando "tofiltro 0" desliga as três camadas sem regravar (fica gravado; "tofiltro 1" liga de novo).
#define TOF_FILTRO_STATUS    1
#define TOF_STATUS_PERTO_MM  60
#define TOF_SINAL_MIN_MCPS   0.0f
#define TOF_SINAL_MARGEM     1.25f
#define TOF_SINAL_TETO_MCPS  1.2f
#define TOF_CONFIRMA         2      // 1 a 3
#define TOF_SALTO_MM         40
#define TOF_SALTO_FRAC       0.10f
// Ordem da leitura dos ToF em cada passada: 1 deixa os sensores da frente por último, com o central no fim (o passo do
// mapa vem logo depois da passada, e a medida deles chega nele sem esperar a leitura dos outros); 0 lê na ordem da
// tabela TOF[], como até a v2.2.0.
#ifndef TOF_LE_FRENTE_NO_FIM
#define TOF_LE_FRENTE_NO_FIM 1
#endif
// Passo do mapa preso à medida do sensor central: o passo espera a medida nova dele por até TOF_PASSO_ESPERA_MS além
// do período e sai logo depois dela, desde que o passo anterior tenha sido há pelo menos o período menos
// TOF_PASSO_ADIANTA_MS. No simulador, a medida do central chegava ao passo lida 10 ms antes, em média (16 ms no perfil
// escuro), e passou a chegar no mesmo milissegundo. 0 em TOF_PASSO_ESPERA_MS deixa o passo só pelo relógio, como até
// a v2.2.0.
#ifndef TOF_PASSO_ESPERA_MS
#define TOF_PASSO_ESPERA_MS  8
#endif
#define TOF_PASSO_ADIANTA_MS 6
#define TOF_TIMEOUT_MS    150     // sem medida nova por esse tempo, a leitura é descartada
#define TOF_PERDIDO_MS    500     // sem responder por esse tempo, o sensor fica marcado como FALHOU
#define TOF_RETRY_MS      500     // com o robô parado, nova tentativa de religar a cada 0,5 s (até 10/11, 2 s)
// Na luta, um sensor que cai (ruído dos motores travados no I2C, queda de tensão) volta sem esperar a ESPERA: uma
// tentativa a cada TOF_RETRY_LUTA_MS, um sensor por vez, com o barramento parado só durante o religamento (no núcleo dos
// sensores; a borda e os motores seguem no outro; o log "recuperado ... em N ms" mostra quanto). Até 04/11, o sensor
// caído ficava cego até o fim da luta. 0 desliga.
#define TOF_RETRY_LUTA_MS 250
// Quem não volta espera o dobro a cada tentativa, até TOF_RETRY_MAX_MS, para um fio solto não ocupar o barramento. Com
// TOF_RETRY_TODOS_ATE sensores ou menos funcionando, a tentativa pega todos os caídos de uma vez (com quase nada para
// ler, o barramento parado não custa nada); com todos fora por TOF_BARRAMENTO_TENTATIVAS rodadas, o I2C recomeça do zero.
#define TOF_RETRY_MAX_MS  2000
#define TOF_RETRY_TODOS_ATE 2
#define TOF_BARRAMENTO_TENTATIVAS 3
// Chip travado (TOF_TRAVADO_RELIGA, de volta desde 10/11): responde no I2C, mas fica sem medida nova por TOF_TRAVADO_MS,
// com a tarefa consultando o sensor pelo menos TOF_TRAVADO_CONSULTAS vezes nesse tempo (uma pausa longa da tarefa não
// conta). Primeiro só a medida contínua recomeça, sem desligar o sensor (uns 2 ms de barramento; endereço, perfil e
// calibração ficam). Se ele seguir sem medir por mais TOF_TRAVADO_MS, o XSHUT desliga e a nova tentativa religa, como um
// sensor caído. Sem isso, um chip travado ficava cego até o robô reiniciar. Um oponente colado não dispara o travado:
// colado, o chip continua entregando medida (distância mínima ou status de erro).
// Chip congelado (TOF_CONGELADO_N): o mesmo resultado, byte a byte, por N medidas seguidas com distância. Desligado desde
// 05/11: com o oponente colado o resultado pode sair idêntico várias vezes, e no robô os ToF da frente pararam de ver o oponente
// colado com as duas detecções ligadas (na época o travado religava direto pelo XSHUT, sem o primeiro passo).
#define TOF_CONGELADO_N   0
#define TOF_TRAVADO_RELIGA 1
#define TOF_TRAVADO_MS    600
#define TOF_TRAVADO_CONSULTAS 8
#define TOF_MINIMO_PARA_LUTAR 3   // com menos ToF funcionando o robô não inicia (segurança)

// Calibração de 2 pontos (comando "cal NOME"): distâncias padrão do alvo em mm, medidas
// da face do chip até o alvo
#define CAL_P1_MM         50
#define CAL_P2_MM         300

// Fusão (Blackbook, capítulos 2 e 10)
#define FUSAO_PERDE_MS    100     // sem confirmação de nenhum sensor por esse tempo, o alvo é perdido
#define CENTRO_DEG        7       // |ângulo| até esse valor, com o sensor central vendo, conta como centrado

// FUSAO_BAYES 1 liga o rastreador bayesiano em grade (rastreador.cpp): ele sabe que existe
// no máximo um oponente quadrado de OPONENTE_LADO_MM e usa também o que os sensores NÃO
// veem. FUSAO_BAYES 0 volta para a fusão simples (média ponderada dos sensores que veem).
#define FUSAO_BAYES       1
#define OPONENTE_LADO_MM  152     // regra RoboCore 1 kg: 15,2 x 15,2 cm
#define ALCANCE_PRETO_MM  550     // distância até onde o ToF vê um robô preto sem falhar
                                  // (medida afastando um objeto preto até a leitura começar a piscar)
#define OP_VEL_MAX_MMS    1500    // velocidade máxima considerada para o oponente (mm/s)
#define GIRO_DESCONHECIDO_DPS 200 // sem motores (bancada girada na mão): giro possível sem aviso (°/s)
                                  // com motores, o giro e o avanço vêm da cinemática (cinematica.cpp)
#define FUSAO_MASSA_MIN   0.25f   // concentração mínima do mapa (0 a 1) para contar como "visto"
#define FUSAO_EXISTE_MIN  0.5f    // chance mínima de existir oponente para contar como "visto"
                                  // (arena vazia e leitura falsa isolada ficam abaixo disso)
#define MAPA_MS           250     // intervalo de envio do mapa de probabilidade para o painel
// Divisão entre os dois núcleos do ESP32: a leitura dos ToF pelo I2C e o rastreador rodam numa
// tarefa do núcleo 0, e o loop do Arduino, no núcleo 1, fica só com a borda, a localização, a
// máquina de estados, a cinemática, os motores e a USB. Assim a borda é lida a cada poucos
// microssegundos, sem esperar o I2C. Com -1 tudo roda dentro do loop, como antes.
#define SENSORES_NUCLEO   0

// Valores usados apenas quando FUSAO_BAYES é 0
#define FUSAO_CLUSTER_MM  150     // leituras com diferença até esse valor são o mesmo objeto
#define FUSAO_CLUSTER_DEG 45      // e só entre sensores vizinhos, com até 45° entre eles

// ============================================================================
// Sensores de borda: 4 módulos TCRT5000 (com LM393, pinos VCC GND D0 A0)
// O código usa a saída analógica A0 (Blackbook, capítulo 9), porque o D0 do comparador
// não distingue arranhão de linha; o trimpot azul só mexe no D0. Os pinos 34, 35, 39 (VN) e
// 36 (VP) são entradas do ADC1, que funciona com o Wi-Fi ligado; são só entrada, e o sensor não precisa de mais nada. No esquema da placa nova o fio sai do D0: para a leitura analógica
// funcionar, o fio precisa sair do A0 do módulo. A alimentação é de 3,3 V, assim o A0 nunca passa de 3,3 V. Dohyo: 77 cm, laminado preto e borda branca de
// 2,5 cm. Altura boa do sensor ao chão: entre 3 e 8 mm.
// ============================================================================
#define USAR_BORDA        1

struct CfgBorda {
  const char* nome;
  uint8_t     pino;       // GPIO ligado ao A0 do módulo (pino S da placa de expansão)
  int16_t     x, y;       // posição em mm no mesmo referencial dos ToF, só para o painel
  int8_t      lado;       // -1 esquerda, +1 direita
  bool        frente;     // true na frente, false atrás
};

#if GEOMETRIA_BANCADA
// Sensores colados por fora das laterais da protoboard. Medidas (01/10): 68,3 mm entre os
// da frente e 68,2 mm entre os de trás, a cerca de 28/42 mm (frente) e 142/157 mm (trás)
// do início da protoboard e de 2,4 a 3 mm do chão.
static const CfgBorda BORDA[] = {
  //  nome    pino    x     y    lado  frente
  {  "BFE",   34,     40,   34,  -1,   true  },   // frente esquerda
  {  "BFD",   35,     55,  -34,  +1,   true  },   // frente direita
  {  "BTE",   39,    -75,   34,  -1,   false },   // trás esquerda (VN)
  {  "BTD",   36,    -60,  -34,  +1,   false },   // trás direita (VP)
};
#define BORDA_ALTURA_MM   2.7f     // altura da face do sensor ao chão, só para o painel 3D
#define BORDA_ATE_RODA_MM 40.0f    // menor distância em x entre um sensor de borda e o centro (rodas)
#else
// Os quatro TCRT5000 do STEP final (Linha_* em cad/stl), com a face do par infravermelho a 3 mm do chão: o par da
// frente fica nas janelas da base a 71 mm do eixo, à frente dos motores e atrás da face dos ToF; o par de trás fica
// nas pontas da traseira, 24 mm atrás do eixo e a 71 mm do centro. x e y são o centro do par infravermelho. O
// static_assert da cinemática confere que a distância de parada cabe na margem entre o sensor de trás e o eixo
// (BORDA_ATE_RODA_MM).
static const CfgBorda BORDA[] = {
  {  "BFE",   34,     71,   62,  -1,   true  },
  {  "BFD",   35,     71,  -62,  +1,   true  },
  {  "BTE",   39,    -24,   71,  -1,   false },   // VN
  {  "BTD",   36,    -24,  -71,  +1,   false },   // VP
};
#define BORDA_ALTURA_MM   3.0f
#define BORDA_ATE_RODA_MM 23.8f    // menor distância em x entre um sensor de borda e o eixo das rodas
#endif
#define N_BORDA  (sizeof(BORDA) / sizeof(BORDA[0]))

// Sensores de linha da frente (BFE e BFD) colados de lado: provisoriamente o grupo colou os dois com cola quente
// virados para as laterais, 90 graus anti-horário do encaixe do CAD (o par infravermelho, que no CAD fica na ponta
// da frente da placa, passa para a ponta de fora). O painel escolhe entre as duas posições (comando "ajuste linha
// 0|1"). A posição abaixo foi medida no chassi provisório (21/10), olhando de cima com o robô para a frente: o centro do
// par de LEDs fica a 35 mm da ponta da rampa (118 - 35 = 83 mm do centro) e o sensor sai 16,3 mm (esquerdo) e 17,9 mm
// (direito) para fora do chassi (75,5 + 17 = 93 mm do centro, para os dois lados; o y muda de sinal). Só a localização no
// dojô (arena.cpp) e o desenho do painel usam esses números; a fuga da borda continua decidida por lado e frente. Se
// colar de novo, meça e corrija aqui.
#define BORDA_LATERAL_X_MM  83
#define BORDA_LATERAL_Y_MM  93
inline int16_t borda_x(uint8_t i) {
  return (ajustes().borda_lateral && BORDA[i].frente) ? (int16_t)BORDA_LATERAL_X_MM : BORDA[i].x;
}
inline int16_t borda_y(uint8_t i) {
  return (ajustes().borda_lateral && BORDA[i].frente) ? (int16_t)(-BORDA[i].lado * BORDA_LATERAL_Y_MM) : BORDA[i].y;
}

// Limiar fixo usado enquanto não existe calibração ("calborda"). No TCRT5000 o branco lê
// tensão baixa. Medida na bancada (01/10, sensores a 3 mm do chão, 3,3 V): preto entre 1070
// e 1530 mV e branco perto de 260 mV. O valor antigo de 1500 mV caía dentro do preto.
#define BORDA_LIMIAR_MV     600
#define BORDA_BRANCO_ABAIXO 1
// Com calibração: limiar = branco + FRACAO x (preto - branco). O limiar fica perto do
// branco (0,35) para arranhão e poeira, que dão valores intermediários, não dispararem.
#define BORDA_FRACAO        0.35f
#define BORDA_CONFIRMA_MS   3      // branco contínuo por 3 ms e pelo menos 2 leituras é linha de verdade
                                   // (a linha de 2,5 cm passa em 25 ms com o robô a 1 m/s)

// ============================================================================
// Motores: módulo HW-956 (v0.0.2), ponte H dupla de MOSFET de 10 A por canal (15 A de pico,
// 3 a 18 V), com as entradas GND, IN1, IN2, IN3 e IN4. O esquema da placa mostra um L298N, mas
// o módulo usado é este. O anúncio do módulo aceita sinal de 3,3 V, limita o PWM a 2 kHz e pede
// parada antes de inverter o sentido, por causa do pico de corrente. Com o JGB37-520 esse pico,
// na inversão em velocidade máxima, fica perto de 2,4 A por motor (12,4 V da bateria somados a
// uns 11,4 V gerados pelo motor, sobre os cerca de 10 ohms do enrolamento), bem abaixo dos 10 A
// do módulo. Por isso a fuga da borda inverte na hora, sem pausa.
// O PWM vai no próprio pino IN: para a frente o IN1 recebe o PWM e o IN2 fica em LOW, e para
// trás o contrário. O módulo aceita PWM de até 2 kHz. Com os dois IN em LOW o motor para.
// Na bancada, sem rodas, USAR_MOTORES 0. Desde a v2.1.0 o valor de fábrica é 1, o do robô da equipe.
// O valor também pode vir da compilação (-DUSAR_MOTORES=1), como o CI faz.
// ============================================================================
#ifndef USAR_MOTORES
#define USAR_MOTORES      1
#endif
#define PINO_IN1          25     // motor esquerdo (saída do motor A do módulo)
#define PINO_IN2          26
#define PINO_IN3          27     // motor direito (saída do motor B)
#define PINO_IN4          13
#define INVERTE_ESQ       0      // 1 quando o motor esquerdo gira ao contrário (0 no chassi novo, com o motor montado sem inverter)
#define INVERTE_DIR       0
#define TROCA_MOTORES     0      // 1 quando o motor da esquerda está ligado na saída do motor B
#define PWM_MOTOR_HZ      1000   // frequência do PWM nos pinos IN (o módulo aceita até 2000)

// ============================================================================
// Cinemática das rodas e modelo do acionamento (cinematica.cpp)
// Motor JGB37-520 de 12 V e 319 rpm, redução de 18,8:1. Tabela do fabricante para essa linha:
// 0,1 A livre, 1,2 A e 1,9 kgf.cm com o eixo travado e partida com 1,5 V. O anúncio fala em
// 21 kgf.cm, valor que não fecha com 1,2 A nem com a redução de 18,8:1 e por isso fica de fora.
// Roda com o pneu StickyMAX S20 de 32 mm. Bateria 3S de Li-ion: 11,1 V nominal e 12,6 V cheia.
// A ponte H de MOSFET perde só alguns décimos de volt; um L298N perderia de 1,8 a 3,2 V com 1 A.
// Os valores marcados com "medir" ficam certos só com o robô montado: o Blackbook (capítulo 11)
// manda medir a distância percorrida em um tempo fixo e o tempo de uma volta completa no eixo.
// ============================================================================
#define MOTOR_V_NOMINAL   12.0f    // V
#define MOTOR_RPM_LIVRE   319.0f   // rpm no eixo de saída a 12 V, sem carga
#define MOTOR_V_PARTIDA   1.5f     // V, menor tensão que tira o motor do lugar (kS do feed-forward)
#define MOTOR_KA          1.25f    // V por m/s² em cada roda (estimado pela inércia do rotor; medir)
#define MOTOR_TAU_MS      60.0f    // atraso de cada roda com o robô em cima (estimado; medir)
#define BATERIA_V         11.1f    // V, usado para transformar tensão em PWM
#define BATERIA_V_CHEIA   12.6f    // V, usado só na conta da distância de parada
#define PONTE_QUEDA_V     0.2f     // V perdidos na ponte H de MOSFET (estimado; medir)
#define RODA_DIAMETRO_MM  32.0f
#define RODA_LARGURA_MM   20.0f    // largura do pneu no STEP (só o desenho do painel usa)
// distância entre os centros dos pneus, medida no STEP LAB3-Modelagem (10/2026); conferir no chassi
#define BITOLA_MM         126.8f
// Giro de verdade dividido pelo giro do modelo das rodas. Girando no eixo, o pneu arrasta de lado e o robô gira menos que
// o modelo calcula; sem encoder, só a medida no dojô corrige. Com o modelo acima do real, a varredura da busca, o giro da
// borda e a diagonal da recua ficam curtos, e a caixa bayesiana gira mais que o robô. Medida: "mov 0 360 1000" no dojô,
// conferir quanto o robô girou de verdade e mandar "giro real GRAUS" (grava no robô); "giro" mostra o valor em uso.
#define GIRO_ESCALA       1.0f
#define ACEL_MAX_MMS2     6000.0f  // limite das manobras normais, abaixo da tração (atrito ~1)
#define FREIO_MIN_MMS2    4400.0f  // pior frenagem: roda patinando, atrito 0,7 e 80% do peso nas rodas
// Controle remoto (mov com a flag quieto, do controle do celular e das teclas do painel), desde 13/12: a troca seca de
// frente e ré em 480 mm/s, com o limite de ACEL_MAX_MMS2 e o termo de aceleração do feed-forward, punha tensão de ré com
// a roda ainda girando para a frente. A corrente é a da bateria somada à do motor girando, perto do dobro da de partida,
// e a queda de tensão reiniciava o ESP32 (o rádio caía e o celular perdia a rede). No controle remoto:
//  - o avanço e o giro sobem até CTRL_ACEL_MMS2 e descem até CTRL_FREIO_MMS2 (na roda);
//  - na troca de sentido, o comando vai primeiro a zero, espera CTRL_PAUSA_MS e só depois inverte;
//  - nenhuma roda recebe tensão contra o sentido em que ela gira (pelo comando ou pelo modelo do motor) acima de
//    CTRL_SEM_RE_MMS: a roda freia pela queda da tensão, sem inversão.
// A luta autônoma, as manobras e o mov do terminal (calibração do giro) não mudam.
#define CTRL_ACEL_MMS2    2000.0f
#define CTRL_FREIO_MMS2   2500.0f  // 480 mm/s até parar em 0,19 s, uns 5 cm
#define CTRL_SOLTO_MMS2   1200.0f  // entre os pacotes, sem tensão, o robô desliza: a conta supõe que ele para devagar
#define CTRL_PAUSA_MS     120
#define CTRL_SEM_RE_MMS   30.0f
#define BORDA_FAIXA_MM    25.0f    // largura da faixa branca da borda (regra RoboCore)
// Robô com o centro do corpo no centro do dojô (calibração "tofcal"): distância, ao longo do eixo do sensor s, da lente
// até o círculo de raio r em volta do centro do corpo. -1 se a lente já estiver fora do círculo.
inline float tof_ate_circulo(const CfgToF& s, float r) {
  const float cx = (CORPO_FRENTE_MM - CORPO_TRAS_MM) / 2.0f, cy = (CORPO_ESQ_MM - CORPO_DIR_MM) / 2.0f;
  const float px = s.x - cx, py = s.y - cy, a = s.ang * 3.14159265f / 180.0f, ux = cosf(a), uy = sinf(a);
  const float b = px * ux + py * uy, c = px * px + py * py - r * r;
  if (c > 0) return -1.0f;
  return -b + sqrtf(b * b - c);
}
// Distância da lente à face do adversário na medida longe: a face de fora dele na linha onde começa a faixa branca.
inline float tof_alvo_longe_mm(const CfgToF& s) {
  return tof_ate_circulo(s, DOHYO_DIAMETRO_MM / 2.0f - BORDA_FAIXA_MM) - OPONENTE_LADO_MM;
}

// ============================================================================
// Interface. A telemetria sai pela USB, para o Monitor Serial e para o painel (painel_sumo.html),
// e também pelo WiFi quando USAR_WIFI vale 1 (mais abaixo). O firmware nunca liga Bluetooth.
// ============================================================================
// Botão de início no GPIO 2 da extensora, só com jumper e sem resistor: uma perna no pino S do trio do 2 e a outra no
// pino V (3,3 V) do mesmo trio, como uma via da chave DIP (START_ATIVO_ALTO 1: nível alto = apertado, com o pull-down
// interno). O botão NÃO vai no GND: o GPIO 2 tem o LED azul do DevKit ligado ao GND, que puxa o pino para baixo e, com o
// pull-up interno, deixa a leitura no limite entre 0 e 1. Ligado ao 3,3 V, o LED ajuda: acende enquanto o botão está
// apertado. O GPIO 2 em nível alto só atrapalha a gravação pela USB, então não aperte o botão enquanto grava.
// O aperto só vale depois de START_SEGURA_MS seguidos e depois de o botão ter sido visto solto desde o boot (botao.h),
// então ruído curto dos fios dos motores e um botão em curto (ou o fio no pino errado) não dão a largada; nesse caso o
// terminal avisa uns 2 s depois do boot. Os GPIO 34 a 39 não servem para o botão sem um resistor externo (não têm pull-up
// nem pull-down interno), e por isso ficaram com os sensores de linha de trás. Antes o botão ficava no GPIO 0, em
// paralelo com o BOOT do DevKit: soldado na placa da ESP, ele travava a ESP no modo de gravação se estivesse apertado ao
// ligar, e o Monitor Serial da IDE, que mexe no GPIO 0, dava a largada sozinho. Com START_ATIVO_ALTO 0 o botão vai entre
// o pino e o GND, com o pull-up interno (por exemplo, no GPIO 33, que está livre). O comando "go" e o painel continuam
// valendo.
#define PINO_START        2      // S do trio do 2; a outra perna no V (3,3 V)
#define START_ATIVO_ALTO  1      // 1: botão entre o pino e o 3,3 V (pull-down interno); 0: entre o pino e o GND (pull-up)
// Aperto contínuo mínimo para valer na ESPERA, onde o aperto só começa a contagem. Era 20 ms até 02/12: na competição de
// 01/12, o ruído dos fios dos motores no GPIO 2 (sem resistor) deu largadas sem ninguém apertar, com o controle remoto
// andando; o robô entrava na contagem, parava de obedecer ao controle e o rádio desligava. Um aperto de dedo passa de
// 100 ms com folga.
#define START_SEGURA_MS   60
// Na contagem e na luta o aperto PARA o robô, e um aperto falso o desligaria no meio da luta (na competição, o robô parou
// sozinho depois de levantar na borda). Por isso o aperto que para exige bem mais tempo contínuo do que o que larga (era
// 80 ms até 02/12). O robô nunca para sozinho: só o botão de início, o stop e o go o levam à ESPERA.
#define START_PARA_SEGURA_MS 250
// Com o controle remoto andando (mov, pwm ou a manobra de borda) e até START_APOS_MOV_MS depois, o botão não larga (os
// motores ligados na ESPERA são a fonte do ruído). 0 desde 02/12 (pedido do Felipe): o botão de início larga na hora, até
// com o controle remoto andando, e a luta liga tudo (linha, os ToF todos e a estratégia), como em cima do dojô. Acima de
// 0, o aperto é ignorado nesse tempo, com aviso no terminal.
#define START_APOS_MOV_MS 0
// Com o controle remoto mexendo as rodas na ESPERA, e até START_ANDANDO_FOLGA_MS depois, o aperto que larga exige o mesmo
// tempo do que para (START_PARA_SEGURA_MS, 250 ms) em vez dos 60 ms de START_SEGURA_MS. Desde 12/12: com os gatilhos do
// controle em 480 mm/s e trocas de frente e ré, o ruído dos motores no GPIO 2 passava pelos 60 ms, a luta largava sozinha
// e o rádio desligava na hora, e o celular perdia a rede no meio do controle. O botão segurado continua largando.
#define START_ANDANDO_FOLGA_MS 500
// Aperto durante o boot (02/12: reiniciar a ESP e apertar logo em seguida não largava). O setup leva uns 2 s sem passar
// pelo loop; o botão é amostrado desde o começo do setup (percepcao_botao_boot_inicia), e o aperto aceito ali vale como
// start na primeira volta do loop. A contagem conta a partir do aperto, para o robô não largar atrasado, mas sempre com
// pelo menos T_CONTAGEM_MS - START_BOOT_RECUA_MAX_MS pela frente (o rádio desliga e o perfil dos ToF entra nesse tempo).
// Com o aperto antes do Wi-Fi subir, o rádio nem liga: ele volta 1 s depois da luta, como sempre.
#define START_BOOT_RECUA_MAX_MS 2500
// Reinício no meio da luta. Se o ESP32 reiniciar lutando por uma falha (queda de tensão, cão de guarda ou erro do
// firmware), a luta continua na hora, sem a contagem e sem o rádio, com a mesma escolha, até RETOMA_MAX vezes seguidas
// (contra um erro que se repete). Desligar e ligar na chave da lógica não retoma. 0 desliga (o robô acorda em ESPERA).
#define RETOMA_LUTA_APOS_REINICIO 1
#define RETOMA_MAX                3

// Partida automática, para o robô sem botão de início. Com AUTO_START 1, depois de AUTO_START_ESPERA_MS com
// os sensores de oponente prontos (pelo menos TOF_MINIMO_PARA_LUTAR funcionando) e o perfil do oponente já
// aplicado, a ESPERA pede o start sozinha e o robô faz a contagem de T_CONTAGEM_MS e luta, como se o botão
// tivesse sido apertado. Vale uma vez por ligada: o comando "stop" volta para a ESPERA e o robô fica lá, e o
// botão de início e o comando "go" continuam valendo. Sem a chave DIP ligada, a estratégia é Rush e o oponente é
// claro. O padrão é 0, para o robô não andar sozinho quando liga na bancada ou na USB (com os motores
// ativos); para a competição, ponha 1 (ou compile com -DAUTO_START=1). Um fio do GPIO 0 ao GND NÃO serve
// de start: com o GPIO 0 em LOW na hora de ligar, o ESP32 entra no modo de gravação.
#ifndef AUTO_START
#define AUTO_START        0
#endif
#define AUTO_START_ESPERA_MS 1000   // sensores prontos há esse tempo antes de pedir o start
// AUTO_START é o valor de fábrica do "modo autônomo" do painel (comando "ajuste auto 0|1", gravado na NVS): o painel liga e
// desliga sem regravar o firmware, e a escolha vale a partir da próxima vez que o robô ligar (não larga na hora do clique).
// Os outros ajustes do painel (menos o wifi_leve, acima) começam desligados:
//   borda_lateral    BFE e BFD colados de lado, no lugar do encaixe do CAD (posição BORDA_LATERAL_* abaixo)
//   alinha_contagem  na contagem de 5 s o robô só gira em pulsos até ficar de frente para o oponente, e o botão de início
//                    reinicia a contagem (também no meio da luta, com o modo autônomo ligado). ATENÇÃO: o regulamento
//                    da CoRA manda o robô ficar parado nos 5 s; use na demonstração e desmarque na competição.
//   wifi_luta        o rádio continua ligado depois do start sem painel conectado, para acompanhar a luta pelo Wi-Fi
//                    (o regulamento proíbe rádio durante a luta; só para demonstração e testes)
// WIFI_LEVE é o valor de fábrica do "Wi-Fi leve" (comando "ajuste leve 0|1"). Pelo rádio, a telemetria completa leva uns
// 10 a 13 KB/s (D, Q e A a 50 Hz, mais o mapa M a 4 Hz) e disputa os buffers do lwIP e o ar com cada comando do /cmd; no robô
// isso deixou o controle remoto e os ajustes lentos. Com o modo leve, só para o rádio (a USB segue completa): a linha D sai
// a cada WIFI_LEVE_D_MS, a Q e a A a cada WIFI_LEVE_QA_MS e o mapa de probabilidade M a cada WIFI_LEVE_M_MS (0 tira o mapa); os
// textos, a Z do alinhamento, as linhas do cabeçalho (G, I, C, R, B, E, K, X, F) e a J da calibração da pista (que só existe
// enquanto o assistente roda) passam como antes. As leituras de todos os sensores seguem em tempo real (10 Hz) e o mapa a 2 Hz
// (uns 1,6 KB/s a mais, uns 3,6 KB/s no total); ele é uma linha de dados, então é o primeiro a ser descartado quando a rede
// enche e não atrasa o controle remoto (WASD), os ajustes nem a demonstração de alinhamento.
#ifndef WIFI_LEVE
#define WIFI_LEVE 1
#endif
#define WIFI_LEVE_D_MS 100
#define WIFI_LEVE_QA_MS 250
#define WIFI_LEVE_M_MS  500   // 0 = sem o mapa de probabilidade no modo leve
// Demonstração de alinhamento (comando "alinha on", botão "Alinhar com o oponente" do painel). Com o robô parado em
// ESPERA ele só gira no eixo, em pulsos curtos separados por pausas em que os ToF medem sem o robô girando, até o
// oponente ficar a no máximo ALINHA_TOL_DEG do centro, e então fica parado e alinhado (a linha Z do painel mostra
// ALINHADO). Não anda para a frente nem para trás e a linha (borda) é ignorada: em ESPERA ela só encerra os testes
// mov e pwm. Como a linha está ignorada, o robô NÃO pode sair do lugar: a demonstração só acompanha o oponente que os
// ToF da frente enxergam (e, por ALINHA_SEGUE_MS depois de perdê-lo, a estimativa do rastreador). Sem oponente na
// frente ela fica parada, sem pulsos de busca às cegas, e o giro total desde o rumo em que o robô foi colocado e
// ligado nunca passa de ALINHA_GIRO_MAX_DEG para cada lado (0 tira o limite). Termina sozinho depois do tempo pedido,
// ao sair da ESPERA ou com "alinha off", e funciona com AUTO_START 0 ou 1 (com AUTO_START 1 o start automático fica
// suspenso enquanto o alinhamento roda). A busca em pulsos (ALINHA_BUSCA_*) fica só na contagem de 5 s com a opção
// "alinha" do painel (ajustes().alinha_contagem), que nunca anda e que o usuário escolhe de propósito.
#define ALINHA_TOL_DEG        3.0f   // alinhado: oponente visto a no máximo isso do centro do robô
#define ALINHA_SEGURA_MS      250    // dentro da tolerância por esse tempo (as pausas contam) para valer como alinhado
#define ALINHA_SAI_FATOR      1.7f   // alinhado só se desfaz com erro acima de ALINHA_TOL_DEG vezes isso (histerese)
#define ALINHA_PERDE_MS       600    // alinhado, sem ver o oponente por esse tempo: volta a procurar
#define ALINHA_K_DPS_GRAU     5.0f   // giro do pulso de acerto: graus/s para cada grau de erro
#define ALINHA_W_MIN_DPS      70     // giro mínimo do pulso (abaixo disso as rodas não vencem o atrito)
#define ALINHA_W_MAX_DPS      180    // giro máximo do pulso de acerto
#define ALINHA_FRACAO_PULSO   0.7f   // cada pulso gira essa fração do erro (o resto fica para o próximo, sem passar do ponto)
#define ALINHA_PULSO_MIN_MS   40
#define ALINHA_PULSO_MAX_MS   220
#define ALINHA_PAUSA_MS       160    // parado entre pulsos, para os ToF medirem
#define ALINHA_GIRO_MAX_DEG   90.0f  // demonstração: giro total máximo para cada lado desde o rumo inicial (0 = sem limite)
// Demonstração: só os ToF da frente contam (|ângulo do sensor| até ALINHA_SENSOR_FRENTE_DEG: FE, FC e FD). Com o oponente visto
// só por um lateral (LE, LD) ou por um traseiro (TE, TD), ou estimado a mais de ALINHA_FRENTE_MAX_DEG do centro, o robô fica
// parado. ALINHA_SO_FRENTE 0 volta a usar todos os sensores. A luta e a contagem de 5 s usam sempre todos.
#define ALINHA_SO_FRENTE      1
#define ALINHA_SENSOR_FRENTE_DEG 30   // sensor da frente: ângulo de montagem até isso (FE e FD a 20 graus, FC a 0)
#define ALINHA_FRENTE_MAX_DEG 35.0f  // campo dos três ToF da frente (20 graus + meio cone de 12,5) com folga
#define ALINHA_SEGUE_MS       500    // demonstração: depois de perder o oponente de vista, ainda segue a estimativa por esse tempo
#define ALINHA_BUSCA_W_DPS    130    // giro do pulso de busca (contagem de 5 s: oponente fora da vista)
#define ALINHA_BUSCA_PULSO_MS 230    // 30 graus por pulso, menos que o campo dos três ToF da frente
#define ALINHA_TEMPO_PADRAO_S 60     // "alinha on" sem tempo
#define ALINHA_TEMPO_MAX_S    600
// O GPIO 2, do LED azul do DevKit, é o botão de início (ligado ao 3,3 V), então o firmware não usa o LED de
// status: com o botão apertado e o pino em LOW, o 3V3 ficaria em curto com o pino. O valor -1 desliga o LED de
// status (o LED acende sozinho com o botão apertado). A chave DIP usa os GPIOs 12, 14, 32 e 15; cuidado no boot:
// DIP 1 (GPIO 12) desligada na hora de ligar o ESP32, porque nível alto no GPIO 12 muda a tensão da flash e a placa
// não liga.
#define PINO_LED          -1
// LED de robô travado (opcional, pode comprar depois): acende enquanto o empurrão estiver travado
// ou a manobra de destravar rodar, e apaga quando o robô se solta. Anodo no pino (resistor de
// 330 ohms em série) e catodo no GND. Com a pinagem atual o GPIO 33 é o único de saída livre (o GPIO 1, TX0,
// também serve, ao custo do terminal serial durante a luta); com 5 ToF e as laterais, os GPIO 16 e 4 do TE e do TD
// também ficam livres (no 5t são os 5 e 17 das laterais). -1 deixa o LED desligado e o código nem entra no binário.
#ifndef PINO_LED_TRAVA
#define PINO_LED_TRAVA    -1
#endif
#define SERIAL_BAUD       115200
#define STREAM_MS         20     // dados para o painel a 50 Hz, o mesmo ritmo dos sensores

// WiFi opcional, para o painel funcionar sem cabo (demonstração, calibração da linha e controle
// remoto com o robô solto no dojô). Desde a v2.1.0 o valor de fábrica é 1, o do robô da equipe. USAR_WIFI 0 NÃO compila nenhuma linha do rádio: o
// firmware fica idêntico ao de antes, com a RAM, a flash e o núcleo 0 inteiros para o robô. Com
// USAR_WIFI 1 o ESP32 cria a rede WIFI_AP_SSID (ou entra no roteador, se WIFI_STA_SSID estiver
// preenchido) e atende, na porta 80, /stream (dados em tempo real), /cmd?c=comando e /ping. O
// painel (painel_sumo.html) escolhe "Wi-Fi" na barra de conexão e usa o endereço 192.168.4.1.
// O custo do rádio é a pilha do WiFi disputando o núcleo 0 com o rastreador (foi o motivo da
// remoção em 78d843d): para medir no seu robô, rode o comando "tempo" com USAR_WIFI 0 e com 1 e
// compare o pior ciclo e o passo do rastreador. WIFI_DESLIGA_SEM_PAINEL 1 desliga o rádio sozinho
// na hora em que a luta começa (fim da contagem de 5 s) sem nenhum painel conectado, então o robô de
// competição pode até sair com USAR_WIFI 1 sem pagar o rádio durante a luta. O comando "wifi off"
// desliga na hora e "wifi" mostra a rede, o endereço e quantos painéis estão conectados.
#ifndef USAR_WIFI
#define USAR_WIFI         1
#endif
#define WIFI_AP_SSID      "SUMO-ROBO"
#define WIFI_AP_SENHA     "sumo1234"     // no mínimo 8 caracteres
#define WIFI_AP_CANAL     6
#define WIFI_STA_SSID     ""             // nome do roteador (vazio usa só a rede própria)
#define WIFI_STA_SENHA    ""
#define WIFI_NOME_MDNS    "sumo"         // endereço http://sumo.local quando o sistema suporta
// Potência do rádio: o robô fica a 1 ou 2 m do computador, e a potência baixa corta os picos de corrente do rádio, que
// com o USB e os ToF ligados derrubam a tensão e fazem a rede aparecer sem aceitar conexão (WIFI_POWER_19_5dBm é o máximo)
#define WIFI_TX_POTENCIA  WIFI_POWER_8_5dBm
// Alcance maior para o controle remoto (botão da página /controle, comando "wifi alcance 1"): 15 dBm, uns 6,5 dB acima,
// perto do dobro da distância, sem chegar nos 19,5 dBm que derrubavam a rede. Só na RAM e só com o rádio ligado (na luta
// o rádio desliga, então a detecção do oponente não muda); volta sozinho para WIFI_TX_POTENCIA quando nenhuma página do
// controle fica conectada por WIFI_ALCANCE_SOLTA_MS (se a potência maior atrapalhar a rede, a página cai e o robô volta
// ao normal sozinho), quando o rádio religa e quando o robô reinicia.
#define WIFI_TX_ALCANCE   WIFI_POWER_15dBm
#define WIFI_ALCANCE_SOLTA_MS 8000
// Por que a rede caiu (rádio desligado por largada, aparelho que saiu da rede ou reinício do ESP32 por queda de tensão):
// o primeiro painel ou controle que conectar até WIFI_AVISO_QUEDA_MS depois recebe o motivo num aviso (desde 12/12)
#define WIFI_AVISO_QUEDA_MS 600000
// Entrega do painel (página de 51 KB e vista 3D de 154 KB) aos poucos: WIFI_PAINEL_PEDACOS pedaços de 1436 bytes por volta, e só com mais de
// WIFI_HEAP_MIN bytes livres, para a pilha do Wi-Fi não ficar sem memória no meio (a rede caía ao abrir o painel)
#define WIFI_PAINEL_PEDACOS 2
// Conexão do /cmd e do /ping mantida (keep-alive) por até WIFI_VIVO_MS sem pedido novo: o controle remoto manda os
// comandos pela mesma conexão em vez de abrir uma por pacote.
#define WIFI_VIVO_MS      4000
// Linha U para a página do controle remoto (/controle), só com ela conectada: uma a cada CONTROLE_MS, com o radar (a medida
// de cada ToF). 10 por segundo desde 02/12 (eram 5): o radar acompanha o oponente sem pular; a linha tem uns 200 bytes
#define CONTROLE_MS       100
#define WIFI_HEAP_MIN     20000
// Fila de cada painel do /stream para as linhas de texto que a rede não aceitou na hora (o cabeçalho do s1, com os 7 ToF,
// tem uns 2 KB e sai de uma vez). Ela é criada quando o painel conecta, só com o rádio ligado (o mapa do rastreador
// está guardado nessa hora), e devolvida quando o rádio desliga.
#ifndef WIFI_FILA_TEXTO
#define WIFI_FILA_TEXTO   6144
#endif
#define WIFI_DESLIGA_SEM_PAINEL 1        // 1: a luta desliga o rádio (com WIFI_NA_LUTA 1, só sem painel conectado)
// Na luta o rádio sai sempre (Felipe, 05/11: nada de perder processamento nem precisão por causa do Wi-Fi): no fim da
// contagem ele desliga com painel conectado ou não e com qualquer opção gravada, e o núcleo 0 fica só com os ToF e o
// rastreador. Ele volta sozinho 1 s depois de o robô voltar para a ESPERA (WIFI_VOLTA_NA_ESPERA), para calibrar e gravar
// pelo Wi-Fi entre as lutas sem reiniciar. WIFI_NA_LUTA 1 (só para demonstração) volta ao jeito antigo: com painel
// conectado ou com "ajuste wifi 1", o rádio fica ligado na luta.
#ifndef WIFI_NA_LUTA
#define WIFI_NA_LUTA      0
#endif
// O desligamento do rádio segura o loop por alguns milissegundos (o driver para a rede), e o mapa do rastreador é montado
// logo depois (WIFI_LIBERA_MAPA): os dois acontecem WIFI_DESLIGA_ANTES_MS antes do fim da contagem, com o robô parado.
// Desde 09/11 (pedido da equipe), no aperto do botão: os 5 s inteiros de folga até a largada, e o rastreador acompanha o
// oponente a contagem toda. A contagem é medida a partir do aperto, então o tempo do desligamento não atrasa a largada.
// Até 09/11 era 1 s antes do fim, e até 05/11 na largada.
#ifndef WIFI_DESLIGA_ANTES_MS
#if WIFI_NA_LUTA
#define WIFI_DESLIGA_ANTES_MS 1000              // demonstração (rádio na luta com o painel): como antes de 09/11
#else
#define WIFI_DESLIGA_ANTES_MS T_CONTAGEM_MS     // no aperto do botão
#endif
#endif
#define WIFI_VOLTA_NA_ESPERA 1
// O próprio robô entrega o painel: com o computador ou o celular na rede SUMO-ROBO, é só abrir http://192.168.4.1 no
// navegador, sem copiar o painel_sumo.html e sem servidor no computador. A página já escolhe o Wi-Fi e conecta sozinha.
// Como a página e o robô ficam no mesmo endereço, o navegador não pede a permissão de acesso à rede local nem bloqueia a
// conexão, o que pode acontecer com o painel aberto do disco ou de outro computador. O painel vai comprimido no firmware
// (src/painel_gz.h, uns 205 KB de flash, gerado pelo ferramentas/gera_painel.py) e sai aos poucos, sem segurar o loop, só
// com o robô em ESPERA. Desde 09/11 a página sai sem o three.js (51 KB em vez de 204 KB: no robô, a rede caiu ao abrir a
// página inteira), e a vista 3D (/3d.js) só sai quando o botão da página pede. WIFI_SERVE_PAINEL 0 tira a página do
// firmware (o painel aberto do disco continua valendo).
#ifndef WIFI_SERVE_PAINEL
#define WIFI_SERVE_PAINEL 1
#endif
// Portal da rede (09/11): na rede própria, um DNS responde todo nome com o IP do robô, e o teste de internet do celular
// (generate_204 no Android, hotspot-detect.html no iPhone, connecttest.txt no Windows) recebe um redirecionamento para o
// painel. O celular mostra "Fazer login na rede" e abre o painel numa janela presa ao Wi-Fi, mesmo com os dados móveis
// ligados: no robô, o celular entrava na rede e o http://192.168.4.1 não abria, porque o Android manda o navegador pela
// operadora quando a rede Wi-Fi não tem internet. http://sumo.robo também abre o painel. Só fora da luta, como o resto do
// rádio. WIFI_DNS_PORTA muda só nos testes do computador (a porta 53 pede administrador).
#ifndef WIFI_DNS_PORTAL
#define WIFI_DNS_PORTAL   1
#endif
// Mapa do rastreador sob demanda (09/11): com o rádio ligado e o robô parado, a memória do mapa (uns 78 KB) fica para a
// rede. No robô, com o mapa e a localização na memória, sobravam 51 KB em pedaços de no máximo 6,6 KB, e a rede não
// entregava endereço ao PC (169.254.x.x) nem atendia o painel. O rádio desliga no aperto do botão e o mapa é
// montado nesse momento (uns 40 ms), então a luta é igual. Enquanto o mapa está guardado, os 7 ToF continuam na linha D
// e todas as calibrações funcionam; a estimativa do oponente usa a fusão simples e o radar fica sem a mancha do mapa.
// Pela USB, o painel conectado sem aparelho na rede Wi-Fi desliga o rádio e monta o mapa (modo USB, tudo completo);
// "wifi on" e "wifi off" trocam de modo. Com WIFI_NA_LUTA 1 (rádio na luta), o mapa fica sempre montado.
#ifndef WIFI_LIBERA_MAPA
#define WIFI_LIBERA_MAPA  (!WIFI_NA_LUTA && FUSAO_BAYES)
#endif
#ifndef WIFI_DNS_PORTA
#define WIFI_DNS_PORTA    53
#endif
// Gravação do firmware pelo Wi-Fi (OTA, biblioteca ArduinoOTA que já vem no core do ESP32), só com USAR_WIFI 1. Com o
// computador na rede do robô, a IDE mostra em Ferramentas > Porta uma porta de rede ("sumo at 192.168.4.1") e pede a
// senha OTA_SENHA ao carregar. O painel também grava (cartão "Gravar firmware pelo Wi-Fi"): ele manda o .bin de "Exportar
// binário compilado" num POST /ota, sem depender da porta de rede da IDE. Cuidados: o robô só atende o pedido em ESPERA (sem teste mov/pwm e sem o alinhamento; na
// luta o pedido nem é lido), os motores param no começo da gravação, e o firmware novo vai para a outra metade da memória:
// o robô só troca de firmware se ele chegar inteiro e conferido, senão continua com o antigo. Precisa de uma tabela de
// partições com duas metades para o programa (na IDE, Partition Scheme "Minimal SPIFFS (1.9MB APP with OTA)"; o padrão
// também serve). Com "Huge APP (No OTA)" o robô avisa no boot e segue sem a gravação pelo Wi-Fi. OTA_WIFI 0 tira a OTA.
#ifndef OTA_WIFI
#define OTA_WIFI          1
#endif
#define OTA_SENHA         "sumo-ota"     // a IDE pede esta senha a cada gravação pelo Wi-Fi
#define OTA_PORTA         3232           // porta padrão do ArduinoOTA

// ============================================================================
// Estratégia: avanço em mm/s, giro em graus/s (positivo é para a esquerda) e tempos em ms.
// A cinemática transforma cada par (avanço, giro) na velocidade e no PWM de cada roda. O
// ataque e a fuga da borda usam a velocidade máxima (VEL_MAX_MMS, calculada no cinematica.h).
// ============================================================================
#define T_CONTAGEM_MS     5000   // regra RoboCore: 5 s depois do comando de início
#define VEL_BUSCA_MMS     240    // avanço curto da BUSCA, cerca de metade da velocidade máxima
#define GIRO_BUSCA_DPS    200    // giro da BUSCA, cerca de metade do giro máximo
#define K_MIRA            6.0f   // mira: graus/s de giro para cada grau de erro (erro cai a 37% em ~0,17 s)
// Ataque: o mesmo ganho, só que menor. Com o oponente centrado, o giro de correção tira avanço
// das rodas (a cinemática dá prioridade ao giro), e o ataque chega mais devagar: a bateria de 1000
// lutas de frente, só com o Rush, deu 704 vitórias com 6, 715 com 3 e com 2, 719 com 1 e 721 com 0
// (derrotas de 1 a 5 em todas), e com 2 melhorou de 8 a 26 lutas e piorou de 3 a 7 em cada condição
// de robustez (rumo desalinhado em 8 e 15 graus, atrito 0,8 e 1,2). Ver teste/README.md (dev), "Otimização do ataque".
#define K_ATAQUE          2.0f   // ataque: graus/s de giro para cada grau de erro do oponente (a mira usa K_MIRA)
#define ANG_MIRA_CURVA    40     // até esse ângulo a mira é uma curva; acima, giro no eixo
#define GIRO_MIRA_MAX_DPS 370    // giro máximo na mira, 90% do giro máximo do robô
#define GIRO_BORDA_DPS    370    // giro de recuperação depois da borda
#define ANG_GIRO_BORDA    135    // tamanho desse giro em graus, estimado pela cinemática
#define T_GIRO_BORDA_MAX_MS 900  // segurança: o giro termina mesmo se a estimativa não chegar lá
#define T_RECUO_EXTRA_MS  10     // folga depois que a borda some (Blackbook, capítulo 10)
#define T_RECUO_BLOQ_MS   300    // recuo que não sai do branco nesse tempo vira curva de ré
// Ré mínima depois que a frente sai do branco, antes do giro. Os sensores de linha da frente ficam a uns 11 cm do eixo
// das rodas (12,5 cm colados de lado): girando no eixo logo que saem da faixa, eles varrem para a frente e voltam ao
// branco, e o robô "se arrasta" pela linha, com uma ré curta e um giro de cada vez. Com RECUO_MIN_MM de ré a mais,
// medida pela cinemática, o giro inteiro cabe sem tocar a faixa. T_RECUO_MIN_MAX_MS é a segurança do tempo; a traseira
// no branco termina a ré na hora, como antes.
#define RECUO_MIN_MM      60
#define T_RECUO_MIN_MAX_MS 400
// Manobra de borda do controle remoto (comando "manobra borda", só em ESPERA): ré de MANOBRA_RE_MM pelo modelo (no máximo
// MANOBRA_RE_MAX_MS) e giro de ANG_GIRO_BORDA a GIRO_BORDA_DPS (no máximo MANOBRA_GIRO_MAX_MS), como a fuga da linha na luta.
#define MANOBRA_RE_MM       80
#define MANOBRA_RE_MAX_MS   300
#define MANOBRA_GIRO_MAX_MS 900
// Giro depois da borda sem localização confiável (com ela, o robô gira de frente para o centro do dojô, a direção de
// maior distância livre). Batendo de frente, os dois sensores da frente tocam o branco quase juntos e o lado oposto do
// dojô fica atrás: o giro é de 180 graus menos o ângulo da batida, calculado pela distância que o robô andou entre o
// toque do primeiro e o do segundo sensor (a borda é perpendicular à reta que passa pelo centro). Com um sensor só, o
// giro é de ANG_GIRO_BORDA, para longe dele. O giro para na hora em que algum ToF vê o oponente.
#define ANG_GIRO_FRENTE   180
// Saída para dentro depois da fuga (pedido do Felipe, 10/11). Com a fuga feita e o oponente fora de vista, a busca
// começava a poucos centímetros da faixa, e a varredura girando no eixo levava os sensores de linha de volta ao branco: o
// robô ficava agarrado na borda. Antes de procurar, ele avança BORDA_SAIDA_MM de frente, na velocidade
// BORDA_SAIDA_VEL_MMS. Depois do giro da fuga a frente aponta para dentro do dojô, o lado com mais pista livre (a reta
// perpendicular à faixa passa pelo centro). O avanço acaba antes com o oponente visto (decisão normal), com o contato
// (ataque), com a borda (fuga normal) e em T_BORDA_SAIDA_MAX_MS. Vale nas três estratégias: no fim do giro da fuga, na
// fuga pela traseira depois que ela sai do branco e no fim da abertura do Flank sem achar o oponente, em que a frente
// volta antes para o centro quando está a mais de BORDA_SAIDA_ALINHA_DEG dele. 0 em BORDA_SAIDA_MM desliga, e a busca
// começa onde o giro acabou, como até a v2.2.0.
#ifndef BORDA_SAIDA_MM
#define BORDA_SAIDA_MM         150
#endif
#define BORDA_SAIDA_VEL_MMS    VEL_MAX_MMS
#define T_BORDA_SAIDA_MAX_MS   700
#define BORDA_SAIDA_ALINHA_DEG 15
inline Ajustes& ajustes() {
  static Ajustes a = { QTD_TOF, AUTO_START != 0, false, false, false, WIFI_LEVE != 0, TOF5_FRENTE_TRAS != 0, -1, DIPMAP_PADRAO };
  return a;
}
#define T_BUSCA_GIRO_MS   1500   // BUSCA: tempo girando nos pontos cegos sem achar nada
#define T_BUSCA_AVANCO_MS 500    // BUSCA: avanço de uns 12 cm, de frente para o rumo central, depois de cada ida e volta
#define BUSCA_VARRE_DEG   100    // BUSCA sem pista: varredura de 100 graus para cada lado do rumo central, invertendo o sentido
#define BUSCA_CAIXA_DEG   30     // BUSCA atrás da caixa do rastreador: até esse ângulo o robô anda em curva, acima gira no eixo
#define BUSCA_PONTAS_VOLTA 6     // BUSCA sem pista: depois de tantas pontas da varredura (3 para cada lado), uma volta inteira
// Vigia com o dojô vazio (oponente caiu ou não existe). Na BUSCA, depois de VIGIA_SEM_VER_MS sem ver o oponente, de
// uma volta inteira de giro desde a última vez que ele foi visto (VIGIA_VARREDURA_DEG) e com o rastreador achando que
// não há oponente no alcance (existe abaixo de VIGIA_EXISTE_ENTRA, sem rumo provável), o robô para no lugar: nada de
// avanço curto nem de volta ao centro. Só o cone da frente se mexe: o robô varre um setor em volta do rumo em que a
// vigia começou, em pulsos curtos de VIGIA_PULSO_DEG no eixo separados por VIGIA_PAUSA_MS parado (os ToF medem sem
// o robô girando): VIGIA_LADO_PULSOS pulsos para a esquerda, depois o dobro para a direita, depois o dobro para a
// esquerda, e assim por diante (3, 6, 6, 6... com os valores abaixo, ou seja, de +45 a -45 graus). O fim de cada lado é
// conferido também pelo giro estimado, para o setor não escorregar. Sai da vigia na hora em que algum sensor vê o
// oponente ou o rastreador volta a achar que ele existe (VIGIA_EXISTE_SAI, histerese). A borda continua com
// prioridade. Com oponente no dojô a vigia quase nunca entra (ver a bateria no teste/README.md do dev). VIGIA_DOJO_VAZIO 0 desliga.
// Desligada de fábrica desde 30/10 (pedido do Felipe): o robô nunca para sozinho, nem depois de tirar o oponente;
// continua procurando até o botão de início ou o stop. 1 liga a vigia de novo.
#ifndef VIGIA_DOJO_VAZIO
#define VIGIA_DOJO_VAZIO     0
#endif
#define VIGIA_SEM_VER_MS     4000   // sem ver o oponente por esse tempo (contado desde a largada ou desde a última vez visto)
#define VIGIA_VARREDURA_DEG  360    // e girando pelo menos isso nesse tempo
#define VIGIA_EXISTE_ENTRA   0.15f  // chance de existir oponente abaixo disso para entrar
#define VIGIA_EXISTE_SAI     0.30f  // e acima disso para sair
#define VIGIA_PAUSA_MS       600    // parado entre os pulsos
#define VIGIA_PULSO_DEG      15     // tamanho de cada pulso
#define VIGIA_LADO_PULSOS    3      // pulsos do centro até cada ponta do setor (3 x 15 = 45 graus para cada lado)
#define VIGIA_GIRO_DPS       120    // velocidade do pulso (devagar: a roda não patina e o robô não sai do lugar)
#define VIGIA_PULSO_MAX_MS   500    // segurança: o pulso acaba nesse tempo mesmo se a estimativa não chegar ao ângulo
#define MODO_DEFENSIVO    0      // 1 faz o robô só mirar e nunca avançar

// ============================================================================
// Chave DIP de 4 vias: estratégia (DIP 1 a 3) e rastreio ou cor do oponente (DIP 4, conforme DIP4_FUNCAO)
// Cada via liga o pino no 3V3, e o pull-down interno deixa o pino em LOW com a via desligada.
// DIP 1 = Rush, DIP 2 = Flank, DIP 3 = Fan out; nenhuma via ligada também vale Rush, então a
// DIP 1 pode ficar sempre desligada (o GPIO 12 em nível alto na hora de ligar muda a tensão da
// flash e o ESP32 não liga). Mais de uma via de estratégia ligada é um erro de ajuste: vale a de
// menor número e o terminal mostra um aviso. A DIP 4 liga o rastreio (DIP4_FUNCAO 1, o padrão desde 17/11) ou o
// perfil de oponente escuro (DIP4_FUNCAO 0, como até 17/11).
// A escolha fica travada no start: mexer na chave durante a luta não muda nada.
// ============================================================================
#define PINO_DIP1         12
// A entrada 1 da chave também é lida no GPIO 33 (livre), somada ao GPIO 12: com o fio dessa via no 33, a chave pode
// ficar em qualquer posição na hora de ligar (o GPIO 12 em nível alto no boot muda a tensão da flash e o ESP32 não liga,
// nem o Wi-Fi). Com o fio no 12, nada muda. A calibração dos fios no painel vale para os dois.
#define PINO_DIP1_ALT     33
#define PINO_DIP2         14
#define PINO_DIP3         32     // antes no GPIO 2, que agora é o botão de início
#define PINO_DIP4         15
#define DIP_DEBOUNCE_MS   30
// O que a DIP 4 liga (pedido do Felipe, 17/11, e as combinações 0000 e 1111 de 24/11):
//   1 = RASTREIO, o ataque sem pulso cego (seção "Rastreio", mais abaixo). O perfil de oponente escuro sai pela chave
//       toda para baixo ou toda para cima, ou pelo comando "perfil escuro" (vale até desligar o robô):
//         DIP 1234   estratégia   perfil   ataque
//         0000       Rush         escuro   de sempre (pulso)
//         1000       Rush         claro    de sempre
//         0100       Flank        claro    de sempre
//         0010       Fan out      claro    de sempre
//         x..1       a das vias   claro    rastreio (1001 Rush, 0101 Flank, 0011 Fan out, 0001 Rush)
//         1111       Rush         escuro   rastreio
//       Fora de 0000 e 1111, mais de uma estratégia ligada vale a de menor número, com aviso no terminal.
//       A DIP 1 (GPIO 12) precisa estar para baixo na hora de ligar o ESP32: para usar 1000, 1001 ou 1111, a DIP 1
//       sobe depois de ligar, antes do botão de início.
//   0 = perfil de oponente escuro na DIP 4, como até 17/11 (0000 é Rush claro); o rastreio fica só no comando
//       "rastreio 1".
#ifndef DIP4_FUNCAO
#define DIP4_FUNCAO       1
#endif

// ============================================================================
// Perfis de oponente (DIP 4 com DIP4_FUNCAO 0, ou comando "perfil claro|escuro")
// Claro: os valores de sempre, ajustados na bancada para oponente claro (TOF_TIMING_US,
// ALCANCE_PRETO_MM e o modelo do rastreador ficam como estavam).
// Escuro (preto fosco): o VL53L0X vai para o modo de longo alcance da Pololu e da ST, com
// limite de sinal de 0,10 MCPS (o padrão é 0,25), pulsos do laser mais longos (18 e 14 PCLK) e
// 33 ms por medida. O chip passa a aceitar retornos mais fracos e enxerga o preto mais longe, em
// troca de mais ruído e de mais leitura falsa. O rastreador acompanha a troca: espera um alvo
// que some com mais frequência (chance de detecção menor e queda mais suave com a distância),
// conta mais leitura falsa e segura o oponente por mais tempo antes de dar como perdido.
//
// COMO AJUSTAR (um valor de cada vez, testando com o oponente de cada cor no dojô):
//   ESCURO_SINAL_MCPS   menor (0,05) = o chip aceita retorno mais fraco: vê o preto mais longe, mas
//                       passa a ver poeira, reflexo do piso e a parede. Maior (0,20) = menos leitura
//                       falsa, mas o preto some a distâncias menores. Não passe de 0,25 (é o claro).
//   ESCURO_TIMING_US    maior (40000) = medida mais limpa e alcance maior, mas o robô reage mais
//                       devagar (cada leitura leva esse tempo). Menor (25000) = reação mais rápida e
//                       mais ruído.
//   ESCURO_VCSEL_PRE / ESCURO_VCSEL_FINAL
//                       pulso do laser. Maior = mais alcance e mais consumo; o chip só aceita
//                       valores pares: pré 12 a 18 e final 8 a 14. Volte para 14 e 10 se o sensor
//                       travar em oponente claro.
//   ESCURO_ALCANCE_MM   até onde o rastreador acredita num alvo preto. Meça afastando um objeto
//                       preto até a leitura piscar e escreva aqui o valor medido. Alto demais = o
//                       robô persegue fantasma; baixo demais = ignora o oponente a meia distância.
//   ESCURO_PD_MAX       chance de ver o preto dentro do alcance. Maior (0,95) = o rastreador confia
//                       mais em cada leitura; menor (0,7) = confia menos e demora mais para decidir.
//   ESCURO_FALSA_FATOR  quantas leituras falsas esperar. Maior = ignora leitura solta e demora a
//                       reagir; menor = reage depressa e se engana mais com reflexo.
//   ESCURO_RUIDO_FATOR  erro de distância esperado. Maior = a caixa do oponente fica mais larga.
//   ESCURO_PERDE_MS     tempo sem ver o oponente até dar como perdido. Maior = continua mirando o
//                       último ponto por mais tempo (bom se o preto pisca); menor = volta a buscar
//                       antes (bom se o oponente sai depressa da frente).
// No perfil CLARO os mesmos ajustes estão em TOF_TIMING_US e ALCANCE_PRETO_MM (acima) e em
// FUSAO_PERDE_MS: mexa neles no mesmo sentido (menos sinal e mais tempo = mais alcance e mais ruído).
// Teste de bancada: comando "perfil claro|escuro" no terminal troca o perfil sem mexer na chave.
// ============================================================================
#define ESCURO_TIMING_US    33000
#define ESCURO_SINAL_MCPS   0.10f
#define ESCURO_VCSEL_PRE    18
#define ESCURO_VCSEL_FINAL  14
#define ESCURO_ALCANCE_MM   700     // alcance em alvo preto no longo alcance (medir como o ALCANCE_PRETO_MM)
#define ESCURO_PD_MAX       0.85f   // chance de ver o preto dentro do alcance (0,95 no perfil claro)
#define ESCURO_FALSA_FATOR  2.5f    // leituras falsas a mais em relação ao perfil claro
#define ESCURO_RUIDO_FATOR  1.5f    // ruído a mais na distância
#define ESCURO_PERDE_MS     180     // tempo sem confirmação até perder o alvo (100 ms no claro)

// ============================================================================
// Localização no dojô (arena.cpp): filtro de partículas do centro do dojô
// ============================================================================
#ifndef ARENA_N
#define ARENA_N              600    // partículas (com 300, o teste_arena achou 10% de "confiável" com erro acima de 10 cm)
#endif
#define ARENA_PASSO_MS       5      // intervalo entre passos do filtro
#define ARENA_D_MIN          120    // distância inicial do centro do robô ao centro do dojô (mm),
#define ARENA_D_MAX          300    // atrás da linha Shikiri e com os sensores de borda no preto
#define ARENA_RUIDO_MOV      0.12f  // erro de escala do modelo das rodas sem encoder (desvio no sorteio de cada partícula)
#define ARENA_SIGMA_OK       70     // incerteza (mm) abaixo da qual a localização guia o robô
#define ARENA_SIGMA_DESCARTE 150    // acima desta incerteza (mm) nenhuma leitura é descartada (trava de segurança;
                                    // quem decide o descarte é a concordância de todas as hipóteses, no arena.h)
#define ARENA_SORTEIO_ESCALA  0.04f  // sorteio na escala de cada partícula copiada na reamostragem
#ifndef ARENA_DISCORDA
#define ARENA_DISCORDA       0      // hipóteses (de 64) que podem discordar de "fora do dojô" no descarte
#endif
#ifndef ARENA_MARGEM_MM
#define ARENA_MARGEM_MM      30     // folga além da borda antes de uma leitura contar como fora
#endif
#define ARENA_CONTATO_MM     80     // leitura do oponente abaixo disso indica contato (movimento incerto)
#define T_TRAS_BRANCO_MS     400    // depois da borda traseira, os ToF de trás ignoram o que passa de 120 mm
// Memória da borda da frente. Depois de uma batida de frente na faixa, o oponente empurrado para fora (ou gente em volta)
// continua visível além dela: os ToF da frente o veem no começo do giro e, com 7 sensores, o TE e o TD o veem atrás
// depois do giro, e o robô voltava para cima da faixa. A batida guarda a reta da faixa (pelo sensor que tocou, e pelos
// dois quando o segundo toca; com um só, a reta fica inclinada BORDA_MEM_ANG_UM_DEG para o lado dele, o menor ângulo
// em que o segundo sensor não chega na faixa antes da ré: inclinar mais deixaria o oponente caído bem na frente
// dentro da reta) e, a partir da
// cinemática, toda leitura de qualquer ToF que cair além dela mais BORDA_MEM_MARGEM_MM vira "sem informação". A
// memória vale por BORDA_MEM_MS ou até o robô ficar a mais de BORDA_MEM_DIST_MM da reta; a localização do dojô, quando
// confiável, continua descartando o que fica fora em qualquer direção.
#define BORDA_MEM_MS          2500
#define BORDA_MEM_DIST_MM     300
#define BORDA_MEM_MARGEM_MM   5
#define BORDA_MEM_ANG_UM_DEG  10

// ============================================================================
// Estratégias (Rush, Flank e Fan out), baseadas na proposta do Grupo D e no Blackbook
// ============================================================================
// Comum às três: com o oponente vindo rápido de frente, o robô recebe de frente e empurra com
// o torque todo (o JGB37-520 tem redução alta, e um robô rápido costuma ter pouco torque).
#define APROX_RAPIDA_MMS     300    // oponente chegando acima disso conta como investida
#define APROX_RAPIDA_DEG     45     // e só vale dentro deste ângulo da frente
// Contato: com o oponente centrado e perto, o ToF da frente pode perder a leitura (alvo colado na
// lente); o ataque continua por este tempo sem confirmação, com a borda sempre em primeiro lugar.
#define CONTATO_MM           60
#define T_SEGURA_CONTATO_MS  400
#define EMPURRA_SEGURA_MS    1500   // depois do último contato, o ataque continua empurrando por até 1,5 s sem ver o oponente
// Antes do contato (Felipe, 05/11: o ataque andava um pouco, perdia o oponente e virava para o lado). Com o oponente
// visto na frente há até ATAQUE_SEGURA_MS, o ataque segue reto sem ver nada: nesse tempo o robô anda uns 12 cm, e um
// adversário de 1 kg com 15 cm de lado, saindo do repouso, desvia menos que a largura da frente. O oponente fora do
// centro só leva à mira depois de ATAQUE_ABERTO_MS seguidos (umas 3 medidas dos ToF), ou na hora acima de ATAQUE_ABERTO_DEG.
#ifndef ATAQUE_SEGURA_MS
#define ATAQUE_SEGURA_MS     250
#endif
#ifndef ATAQUE_ABERTO_MS
#define ATAQUE_ABERTO_MS     80
#endif
#define ATAQUE_ABERTO_DEG    35

// ============================================================================
// Rastreio: ataque sem pulso cego (DIP 4 com DIP4_FUNCAO 1, ou comando "rastreio 1"; pedido do Felipe, 17/11, a partir
// do robô de outro grupo). Toda entrada na MIRA, e toda entrada no ATAQUE com o oponente longe, vira o estado RASTREIO:
// o robô gira parado mantendo o oponente na frente e não avança enquanto ele muda de rumo (girando em volta, desviando).
// O ataque sai quando o rumo trava: o oponente alinhado (até RASTREIO_ALINHA_DEG da frente) e o rumo dele no dojô (giro
// do robô mais o ângulo medido) parado dentro de RASTREIO_RUMO_DEG por RASTREIO_TRAVA_MS, ou seja, o oponente parou ou
// vem (ou vai) em linha reta. O oponente a até RASTREIO_CORTA_DEG da frente sai na hora vindo a mais de RASTREIO_VINDO_MMS,
// a até RASTREIO_PERTO_MM ou nos primeiros RASTREIO_LARGADA_MS da luta (ele estava parado na contagem). No ataque, o oponente
// fora de RASTREIO_CORTA_DEG por RASTREIO_CORTA_MS, ou perdido de vista longe, corta o ataque: contrapulso nas rodas e
// volta ao rastreio. Perto (até RASTREIO_PERTO_MM), encostado ou empurrando, o ataque é o de sempre (contato e empurrão
// até a borda). A borda continua com prioridade sobre tudo. Com a DIP 4 desligada nada disso existe.
// COMO AJUSTAR:
//   RASTREIO_TRAVA_MS    maior = espera o oponente ficar parado por mais tempo (menos ataque em falso, mais lento para
//                        sair); menor = ataca antes, mais perto do pulso de sempre.
//   RASTREIO_RUMO_DEG    maior = aceita oponente andando de lado devagar como "parado"; menor = só o oponente parado de
//                        verdade (ruído dos ToF pode atrasar a trava).
//   RASTREIO_CORTA_DEG   maior = o ataque aguenta mais desvio antes de cortar; menor = corta com qualquer mexida.
//   RASTREIO_PACIENCIA_MS contra quem nunca para: depois desse tempo rastreando, o ataque sai no primeiro instante
//                        alinhado (o corte continua valendo). 0 desliga.
// ============================================================================
#ifndef RASTREIO_ALINHA_DEG
#define RASTREIO_ALINHA_DEG     6      // oponente a até isso da frente conta como alinhado
#endif
#ifndef RASTREIO_RUMO_DEG
#define RASTREIO_RUMO_DEG       6      // variação máxima do rumo do oponente no dojô durante a trava
#endif
#ifndef RASTREIO_TRAVA_MS
#define RASTREIO_TRAVA_MS       250    // tempo alinhado com o rumo parado até o ataque
#endif
#ifndef RASTREIO_VINDO_MMS
#define RASTREIO_VINDO_MMS      150    // oponente vindo na direção do robô acima disso: recebido de frente, sem corte
#endif
#ifndef RASTREIO_PERTO_MM
#define RASTREIO_PERTO_MM       250    // oponente a até isso do sensor: mira andando, ataque sem esperar a trava e sem corte
#endif
#ifndef RASTREIO_CORTA_DEG
#define RASTREIO_CORTA_DEG      35     // no ataque, oponente (ângulo filtrado) fora disso da frente ... (12 até 02/12, 20 até 13/12)
#endif
#ifndef RASTREIO_CORTA_MS
#define RASTREIO_CORTA_MS       250    // ... por esse tempo corta o ataque (50 até 02/12, 150 até 13/12)
#endif
#ifndef RASTREIO_FREIO_MAX_MS
#define RASTREIO_FREIO_MAX_MS   0      // contrapulso ao cortar o ataque: 0 desde 13/12, o corte só para (150 até 02/12, 80 até 13/12)
#endif
// Ataque firme no rastreio (13/12, pedido do Felipe: com a DIP 4 o robô "fazia loucuras, dando ré"). Contra um adversário
// preto, a medida falha por instantes e o ângulo pula entre o FE, o FC e o FD (+20, 0 e -20 graus); cada falha ("oponente
// sumiu") ou cada pulo além de 20 graus por 150 ms cortava o ataque com um contrapulso de ré em tensão cheia, e o robô
// mirava e atacava de novo: no teste com o adversário parado a 45 cm, 4 ou 5 cortes em 5 s, cada um com o tranco de ré.
// Agora, depois de mirar e sair, o ataque segue como na DIP 4 desligada: a falha de medida não corta (a perda de vista é a
// do ataque normal, ATAQUE_SEGURA_MS), o corte só vem com o ângulo filtrado (RASTREIO_FILTRO_MS) além de
// RASTREIO_CORTA_DEG (fora dos três ToF da frente) por RASTREIO_CORTA_MS, e o corte só para, sem contrapulso.
// Contra o vaivém (competição de 01/12: no rastreio as rodas iam para a frente e para trás muito rápido, parecendo travadas).
// O ângulo medido do oponente pula entre os sensores (0 e 20 graus), e cada pulo cortava o ataque com um contrapulso de ré
// em tensão cheia, que logo voltava a atacar. Agora o ataque dura pelo menos RASTREIO_ATAQUE_MIN_MS antes de poder ser
// cortado, e depois de um corte o robô fica pelo menos RASTREIO_PAUSA_MS mirando parado antes de atacar de novo (o
// contato e o oponente colado continuam valendo na hora).
// No RASTREIO, o ângulo do oponente passa por um filtro de RASTREIO_FILTRO_MS (a medida pula entre os sensores) e, alinhado
// (até RASTREIO_ALINHA_DEG), o robô fica parado em vez de girar de um lado para o outro.
#ifndef RASTREIO_FILTRO_MS
#define RASTREIO_FILTRO_MS      120
#endif
#ifndef RASTREIO_HISTERESE_DEG
#define RASTREIO_HISTERESE_DEG  4      // o giro começa além de RASTREIO_ALINHA_DEG + isso e para dentro de RASTREIO_ALINHA_DEG
#endif
#ifndef RASTREIO_ATAQUE_MIN_MS
#define RASTREIO_ATAQUE_MIN_MS  300
#endif
#ifndef RASTREIO_PAUSA_MS
#define RASTREIO_PAUSA_MS       300
#endif
#ifndef RASTREIO_LARGADA_MS
#define RASTREIO_LARGADA_MS     400    // começo da luta: o oponente estava parado na contagem; alinhado, ataque sem esperar a trava
#endif
#ifndef RASTREIO_PACIENCIA_MS
#define RASTREIO_PACIENCIA_MS   4000   // rastreando há mais que isso sem travar: ataca no primeiro instante alinhado
#endif

// Frente livre no empurrão às cegas (Felipe, 05/11: o robô empurrou o oponente para fora na borda oposta e saiu junto):
// os três ToF da frente medindo "nada no alcance" por FRENTE_LIVRE_MS, sem contato, indicam que o oponente saiu da frente
// (caiu do dojô). O empurrão às cegas acaba ali, e o robô faz o recuo da borda (ré curta e giro para o centro), porque
// provavelmente está nela; com a frente levantada pela rampa do oponente, os sensores de linha podem não ter visto a
// faixa. Vale mesmo com o contato ainda segurado (T_SEGURA_CONTATO_MS): nesses 400 ms o robô andaria uns 19 cm além da
// borda. Colado, o ToF lê distância curta ou fica sem medida, e não "nada no alcance". 0 desliga.
#ifndef FRENTE_LIVRE_MS
#define FRENTE_LIVRE_MS      90
#endif
// Ataque de ré: com o oponente colado atrás (centro dele a até DIST_RE_MM do centro do robô e a até
// ANG_RE_DEG da traseira), o robô empurra de ré em vez de girar 180 graus na frente dele.
#define DIST_RE_MM           260
// Oponente colado na traseira (centro dele a até DIST_RE_PERTO_MM do centro do robô): a tolerância do ângulo sobe para
// ANG_RE_PERTO_DEG. Com o TE e o TD virados 20 graus para fora, o mapa põe o oponente colado em uns 140 graus, além dos
// 35 graus de ANG_RE_DEG, e o robô girava antes de bater de ré (Felipe, 03/11, oponente a 5 a 8 cm atrás). Entre 03/11
// e 04/11 a ré também saía pela leitura direta de um ToF de trás até 10 cm, sem o rastreador; no simulador com o chão
// nos cones, isso dobrou as rés falsas (268 para 535 em 144 largadas de frente), e a regra saiu.
// A tolerância maior só vale com os dois ToF de trás vendo o oponente: um adversário de 15,2 cm colado atrás aparece nos
// dois, e a leitura falsa do chão costuma aparecer num só (no simulador com o chão nos cones, a tolerância maior sem essa
// condição aumentou as rés falsas em 20%).
#define DIST_RE_PERTO_MM     200
#define ANG_RE_PERTO_DEG     50
// Trava da largada (pedido do Felipe, 03/11): o robô sempre larga de frente para o adversário, então nos primeiros
// LARGADA_SEM_RE_MS da luta, nas três estratégias, ele só anda para a frente ou gira. Sem ataque de ré (o oponente
// "atrás" na largada é leitura falsa do chão ou da faixa nos ToF de trás: no simulador com o chão nos cones, o robô
// dava esse pulso de ré em metade das largadas de frente), sem a ré da DESTRAVA (vira avanço) e sem as manobras do
// empurrão travado (a janela continua contando, e a manobra sai quando a trava acaba). A fuga da borda continua com
// ré: na largada o robô está longe da faixa, e cair do dojô é pior. 0 desliga.
// 1 s cobre as rés falsas da largada (no simulador, entre 0,16 e 0,25 s depois dos 5 s) e deixa menos tempo para um
// adversário que contorna chegar atrás com o robô impedido de empurrar de ré (com 2 s, até 04/11, sobrava 1 s).
#define LARGADA_SEM_RE_MS    1000
#define ANG_RE_DEG           35
// Volta ao centro: depois da fuga da borda (ou sempre que a localização mostra o robô longe do
// meio), a busca leva o robô de volta para o centro do dojô, girando e procurando no caminho.
#define RETORNO_DIST_MM      150    // abaixo disso o robô já está no meio
// Localização conferida com cada borda: centro do dojô do lado de onde veio a borda (frente no branco e o centro na
// frente, por exemplo) indica a localização errada, e a máquina de estados não a usa por ARENA_DUVIDA_MS
#define ARENA_COERENCIA_DEG  20     // folga do ângulo nessa conferência (90 graus mais ou menos isso)
#define ARENA_DUVIDA_MS      4000
#define VEL_RETORNO_MMS      320
// Flank: em vez de ir reto, o robô mira ao lado do oponente e chega pela lateral dele, numa curva
// que fecha conforme a distância cai (espiral). O lado escolhido é o que tem mais espaço até a
// borda; perto o bastante, aberto demais ou depois do tempo máximo, o robô ataca direto.
// Desvio de 25 graus (antes 35): os ToF da frente enxergam até uns 32 graus para cada lado, então o oponente continua
// visto durante a curva (pedido do Felipe, 03/11: com 35 graus o robô perdia o oponente e voltava a procurar).
#define FLANCO_DESVIO_DEG    25
#define FLANCO_FECHA_MM      180    // distância do sensor até a face do oponente para fechar o ataque
#define FLANCO_ABRE_DEG      75     // oponente além deste ângulo: o robô já passou do lado dele
#define T_FLANCO_MAX_MS      1500
#define FLANCO_LIVRE_MIN_MM  220    // espaço mínimo até a borda na direção da curva
#define FLANCO_POS_CONTATO_MS 4000  // depois de encostar no oponente, o Flank só flanqueia de novo após 4 s sem contato
// Oponente que some por pouco tempo no Flank ou no zigue-zague do Fan out (pivô rápido, face inclinada): com o mapa
// ainda sabendo onde ele está (caixa do rastreador), o robô segue para a caixa por até MANOBRA_PERDE_MS, em vez de
// voltar para a busca e girar procurando com o oponente na frente (pedido do Felipe, 03/11).
#define MANOBRA_PERDE_MS     500
// Fan out: a busca oscila o rumo de um lado para o outro e avança devagar, varrendo com os
// sensores da frente uma faixa larga; a chegada no oponente é em zigue-zague (abaixo).
#define FAN_AMPL_DEG         45     // sem uso: a amplitude da oscilação vem de BUSCA_VARRE_DEG
#define FAN_GIRO_DPS         260
#define FAN_VEL_MMS          140
#define FAN_LIVRE_MIN_MM     200    // com menos espaço que isso à frente, o leque não avança
// Aberturas: quando os 5 s acabam com o oponente à vista, cada estratégia chega nele de um jeito. De fábrica, as três têm
// largada própria, mais abaixo (RUSH_FRENTE no Rush, FLANCO_LARGADA_LINHA no Flank, ZIG_MODO 3 no Fan out). As aberturas
// descritas aqui (abertura() em estados.cpp) só valem com essas largadas desligadas: o arco do Flank, por exemplo, só com
// FLANCO_LARGADA_LINHA 0.
// O Rush vai direto. O Flank sai num arco em velocidade alta, mirando ABERTURA_FLANCO_DEG ao lado do oponente,
// mesmo com ele vindo rápido, e fecha pela lateral dele a FLANCO_FECHA_MM. Até 03/11 o arco mirava 75 graus ao
// lado: com o rumo tão aberto, a velocidade caía para 35% e o giro ia no máximo, o robô praticamente girava no lugar,
// o oponente saía dos ToF da frente em uns 0,2 s e o robô voltava a procurar (no simulador, partindo a 59 cm, ele
// chegou só 5 cm mais perto em 0,6 s). Com 25 graus o oponente fica na beira do cone do FE ou do FD e o robô anda.
// O Fan out abre em zigue-zague (estado LEQUE, abaixo). No dojô de 77 cm os dois robôs se veem logo na largada,
// então sem as aberturas as três estratégias faziam a mesma coisa.
#define ABERTURA_ANG_MAX_DEG  60    // oponente além deste ângulo na largada: a mira vem antes
// Arrancada do Rush (pedido do Felipe, 04/11), desligada desde 10/11: no lugar dela vale a largada pela frente, abaixo.
// Com RUSH_ARRANCADA 1, como o robô sempre larga de frente para o adversário, no Rush, quando os 5 s acabam, ele vai
// reto com tudo, sem girar e sem parar, até encostar no oponente, até a borda (a fuga normal) ou
// até um oponente ficar confirmado sem interrupção por RUSH_CONFIRMA_MS (qualquer sensor; leitura solta de lado ou de
// trás não vira giro). A correção de giro só vale com o sensor central vendo o oponente centrado (até 7 graus). Depois de
// qualquer uma dessas, a luta segue normal. Antes, um oponente não visto nos 5 s levava à busca (giro no eixo) e uma
// leitura falsa de lado levava à mira (giro), e o ataque que perdia o oponente parava para procurar. 0 desliga.
#ifndef RUSH_ARRANCADA
#define RUSH_ARRANCADA        0     // 0 desde 10/11 (pedido do Felipe): no lugar da arrancada cega, a largada pela frente, abaixo
#endif
// Largada do Rush pela frente (RUSH_FRENTE, pedido do Felipe em 10/11, com os 7 sensores): quando os 5 s acabam, o robô
// primeiro acha o adversário, acerta a frente nele (a mira) e vai reto. O adversário larga sempre na frente: só conta o
// oponente visto a até RUSH_FRENTE_ANG_DEG da linha de largada, e leitura de trás não vira giro para trás. Sem ele à
// vista, a procura é uma varredura parada, sem sair do lugar, de RUSH_VARRE_DEG para cada lado da linha de largada: com
// os ToF da frente a 20 graus e o cone de 25, os 60 graus cobrem uns 180 graus de visão na frente. Depois de
// RUSH_FRENTE_MAX_MS sem achar ninguém na frente, a busca normal assume. 0 desliga.
#ifndef RUSH_FRENTE
#define RUSH_FRENTE           1
#endif
#define RUSH_VARRE_DEG        60
#define RUSH_FRENTE_ANG_DEG   90
#define RUSH_FRENTE_MAX_MS    8000
// Procura da largada em pulsos, no Rush (com RUSH_FRENTE) e no Fan out (PROCURA_LARGADA_FAN), pedido do Felipe em 02/12:
// a primeira coisa da luta é achar o adversário sem sair do lugar. O robô só gira no eixo (v = 0), em pulsos curtos e
// devagar separados por pausas em que os ToF medem parados, como na demonstração de alinhamento (ALINHA_*): sem ver o
// oponente, pulsos de PROCURA_W_DPS por PROCURA_PULSO_MS (uns 20 graus), de PROCURA_VARRE_DEG para cada lado da linha
// de largada, começando pelo lado em que ele foi visto por último (o ponto cego fica entre o ToF da frente, a 20 graus, e
// o lateral, a 90); vendo o oponente a até PROCURA_ANG_MAX_DEG da frente, pulsos de acerto proporcionais ao erro
// (ALINHA_K_DPS_GRAU, ALINHA_W_*, ALINHA_PULSO_*) até ele ficar a PROCURA_TOL_DEG do centro, medido parado. Alinhado, a
// estratégia de sempre: o Rush ataca reto e o Fan out começa o zigue-zague com a linha até ele. O oponente encostado ou a
// até PROCURA_PERTO_MM na frente encerra a procura na hora, com o ataque. Sem achar ninguém em PROCURA_MAX_MS, a estratégia
// segue (Rush: busca normal; Fan out: zigue-zague para a frente). O Flank não muda.
#ifndef PROCURA_LARGADA_FAN
#define PROCURA_LARGADA_FAN   1
#endif
#define PROCURA_VARRE_DEG     70
#define PROCURA_ANG_MAX_DEG   110
#define PROCURA_TOL_DEG       5.0f
#define PROCURA_W_DPS         110
#define PROCURA_PULSO_MS      180
#define PROCURA_PERTO_MM      80
#define PROCURA_MAX_MS        8000
// ToF de trás ignorados na largada (pedido do Felipe, 02/12): o adversário larga sempre na frente, e a leitura falsa do TE ou
// do TD puxava o rastreador para trás. Na contagem e nos primeiros TRAS_IGNORA_LARGADA_MS da luta no Rush e no Fan out
// (TRAS_IGNORA_FLANK_MS no Flank) a medida deles vira "sem informação"; os sensores seguem ligados e medindo.
#define TRAS_IGNORA_LARGADA_MS 3000
// Contagem em longo alcance (13/12, pedido do Felipe): com o robô parado, a contagem usa nos ToF o perfil de longo
// alcance (o mesmo do perfil escuro: ESCURO_SINAL_MCPS, ESCURO_VCSEL_*, ESCURO_TIMING_US), que vê um robô preto até uns
// 70 cm (ESCURO_ALCANCE_MM) em vez de 55 (ALCANCE_PRETO_MM); CONTAGEM_LONGO_FIM_MS antes do fim volta o perfil da luta,
// com tempo de sobra para o rastreador achar de novo o adversário parado (a troca zera o rastreador). Onde o adversário
// foi visto na contagem fica guardado: o lado da procura em pulsos e o lado do Flank usam essa medida se a da largada
// falhar. 0 deixa a contagem com o perfil da luta.
#define CONTAGEM_LONGO          1
#define CONTAGEM_LONGO_FIM_MS   1200
#define TRAS_IGNORA_FLANK_MS   1500
#define RUSH_CONFIRMA_MS      250
#define RUSH_ARRANCADA_MAX_MS 2000   // segurança: a arrancada acaba nesse tempo (o dojô de 77 cm cruza em uns 1,6 s)
// Fim da arrancada sem oponente à frente: depois de RUSH_LIVRE_MM sem ver o oponente, a fração RUSH_VEL_FIM da velocidade,
// para o robô parar na faixa do outro lado. Largando atrás da linha Shikiri, de frente para o centro, a faixa do outro
// lado fica a uns 43 a 55 cm de andar; 20 cm com tudo deixam folga para a frenagem. Com o oponente visto, segue com tudo.
#ifndef RUSH_LIVRE_MM
#define RUSH_LIVRE_MM         200   // 200 (eram 300 até 10/11, 30% a menos): no dojô, com 300 o robô chegava na faixa com tudo
#endif
#define RUSH_VEL_FIM          0.5f
#define ABERTURA_FLANCO_DEG   25
#define T_ABERTURA_FLANCO_MS  700
// Abertura do Flank até a linha (pedido do Felipe, 04/11 e 05/11): na largada, esteja o oponente onde estiver, curva de
// FLANCO_LARGADA_ABRE_DEG para FLANCO_LARGADA_LADO (1 esquerda, -1 direita, 0 o lado com mais espaço), com a roda de
// dentro parada, e reta com tudo até um sensor de linha da frente ver a faixa. No caminho o robô não reage ao oponente
// visto nem perdido (só ao contato na frente e à borda de trás): a posição dele, que o rastreador continua estimando com
// o giro e o avanço das rodas, serve só para mirar o último movimento. Na linha, freio com ré só até a frente sair do
// branco (FLANCO_LINHA_RE_MM a mais, 0 de fábrica), giro para dentro, sempre para o lado contrário ao da curva, e ataque
// no oponente achado. 0 volta ao arco de 25 graus acima.
#ifndef FLANCO_LARGADA_LINHA
#define FLANCO_LARGADA_LINHA     1
#endif
#define FLANCO_LARGADA_LADO      1      // 1 esquerda (pedido do Felipe), -1 direita, 0 o lado com mais espaço
#define FLANCO_LARGADA_ABRE_DEG  70     // 70 (eram 50 até 10/11): no dojô, com 50 a reta ia quase até o outro lado
// Lado da abertura pelo adversário visto na contagem (13/12, pedido do Felipe): visto à esquerda, o Flank abre para a
// direita, e vice-versa, para sair do caminho dele; a curva soma ao FLANCO_LARGADA_ABRE_DEG o ângulo em que ele estava, até
// FLANCO_LARGADA_ABRE_MAX_DEG (com ele a 20 graus de um lado, 90 graus para o outro). Visto a menos de FLANCO_LADO_MIN_DEG
// da frente, ou não visto, vale o FLANCO_LARGADA_LADO. 0 volta ao lado fixo de sempre.
#define FLANCO_LARGADA_PELO_OPONENTE 1
#define FLANCO_LADO_MIN_DEG      4
#define FLANCO_LARGADA_ABRE_MAX_DEG 90
#define FLANCO_LARGADA_ABRE_MS   600    // segurança da curva (70 graus levam uns 0,35 s com a roda de dentro parada)
#define FLANCO_LARGADA_RETA_MS   1200   // segurança: a reta acaba nesse tempo mesmo sem ver a linha
#define FLANCO_LINHA_RE_MM       0      // ré a mais depois de a frente sair da faixa (até 05/11, 50: atrapalhava o giro)
#define FLANCO_LINHA_RE_MAX_MS   400    // segurança da ré curta
#define FLANCO_MIRA_TOL_DEG      8      // oponente visto a até isso da frente no giro da linha: ataque direto
// Giro na linha (Felipe, 05/11): depois da ré curta, o robô gira parado até ficar perpendicular à borda com a frente para
// dentro, de frente para o centro do dojô (pela localização; sem ela, pelo sensor da linha que tocou primeiro), e varre
// FLANCO_VARRE_LADO_DEG para cada lado: da borda de um círculo, o dojô inteiro fica a até 90 graus da frente. Com o
// oponente visto, o robô gira parado até ele ficar na frente (FLANCO_MIRA_TOL_DEG) e ataca reto com tudo. O mapa sem
// o oponente à vista não decide o giro (no robô, com o oponente parado no centro, o mapa velho mirou para trás e o robô
// foi procurar lá). Sem achar, a busca começa no lugar, sem ir até a caixa do mapa por FLANCO_SEM_CAIXA_MS.
#define FLANCO_ALINHA_TOL_DEG    10     // fim do giro para o centro
#define FLANCO_VARRE_LADO_DEG    60     // varredura para cada lado da direção do centro
#define FLANCO_MIRA_MAX_MS       3000   // segurança do giro e da varredura (meia volta e os dois lados levam uns 1,4 s)
#define FLANCO_VARRE_DPS         200    // giro da varredura (até 10/11, GIRO_MIRA_MAX_DPS: a 370 graus/s o cone de um ToF
                                        // passava pelo oponente em 3 medidas, e no dojô ele não era confirmado)
#define FLANCO_DIRETO            1      // depois da abertura até a linha, o oponente visto leva à mira e ao ataque reto;
                                        // o arco do meio da luta só volta depois do primeiro contato (Felipe, 10/11)
#define FLANCO_SEM_CAIXA_MS      1500
// Zigue-zague do Fan out (estado LEQUE): a abertura preferida do autor do Sumo Robot Blackbook (capítulo 11), feita de
// primitivas medidas, com os sensores lidos o tempo todo (capítulo 10). O lado da primeira perna vem de ZIG_LADO (esquerda
// de fábrica; 0 sorteia na largada, para o caminho não ser previsível). Três jeitos (ZIG_MODO); os modos 1 e 2 foram
// comparados no simulador de combate contra o firmware anterior, 300 lutas largando de frente (teste/README.md, 30/10):
//   2 (padrão até 09/11) pernas fechadas: em cada perna o rumo pedido é o oponente mais ZIG_DESVIO_DEG para um lado,
//     corrigido a cada volta do loop, e a perna acaba pela distância andada (a primeira tem meia perna, para o caminho ficar
//     simétrico em volta da linha até o oponente). A frente nunca abre mais que o desvio, e perto dele o ataque é
//     direto. Com 15 graus e ataque a 200 mm: 148 vitórias e nenhuma derrota (o Fan out anterior, de 30 graus trocando
//     a cada 200 ms: 125 e 1; o Rush: 156 e 0). Quanto menor o desvio, mais perto do Rush: 30 graus, 123 vitórias;
//     20, 134; 10, 149. Desde 05/11 (Felipe: rápido e sem perna curta, senão não atrapalha o adversário e só ajuda),
//     30 graus, pernas de 100 mm e velocidade máxima: cada perna tira a frente uns 5 cm da linha do adversário (com 15
//     graus e 70 mm, menos de 2 cm). No simulador de combate, contra o firmware congelado e largando de frente (200
//     lutas de 90 s), 131 vitórias e 68 derrotas, contra 134 e 64 dos valores antigos, dentro do erro; o adversário
//     do simulador acompanha o robô sem se confundir, então o ganho contra um adversário de sensores simples não aparece.
//   1 primitivas do JSumo Genesis 2 (a placa do autor): pivô de ZIG_GIRO1_DEG para um lado da linha até o oponente,
//     contrapulso, reta de ZIG_RETA1_MM, contrapulso, pivô para o outro lado até ZIG_GIRO2_DEG além do oponente (medido
//     de novo), contrapulso e reta de ZIG_RETA2_MM, com as rodas em 100%. Cada primitiva acaba pelo ângulo ou pela
//     distância da cinemática, descontado o que o robô ainda anda no contrapulso. No dojô de 77 cm o adversário chega
//     em ~0,45 s, no meio do pivô, e pega a lateral: a sequência do Genesis 2 com pivôs de 45 graus fez 78 vitórias e
//     77 derrotas; com estes valores (pivô de 25 graus, retas de 40 e 100 mm e virando de frente para a investida),
//     111 e 4. Fica para o teste no dojô de verdade (#define ZIG_MODO 1, ou -DZIG_MODO=1 na compilação).
//   3 (padrão desde 09/11, pedido do Felipe) zigue-zague em volta da linha de largada, como o livro descreve: o robô larga
//     mais ou menos no centro, de frente para o adversário, e a linha da largada é a referência. Se o oponente é visto na
//     largada a até ZIG_REF_MAX_DEG da frente, a linha de referência aponta para ele (o zigue-zague se fecha em volta do
//     caminho até o adversário); sem oponente visto, a linha é o rumo da largada e o zigue-zague sai igual, para a frente.
//     Pivô para a diagonal da frente de um lado (ZIG_DIAG_DEG da linha), reta até ficar ZIG_LATERAL1_MM (a primeira perna)
//     ou ZIG_LATERAL_MM para esse lado, contrapulso, pivô para a diagonal do outro lado, reta que volta à linha e passa
//     ZIG_LATERAL_MM para o outro lado, e assim por diante, sempre com as rodas em 100%. O rumo de cada perna é fixo (a
//     linha mais ou menos a diagonal, medida uma vez só, na largada): no modo 2 ele seguia o ângulo medido do oponente a
//     cada volta, e no robô a oscilação dessa medida deixava a frente virando sem parar. As ZIG_PERNAS pernas saem
//     inteiras, sem olhar o oponente visto nem a caixa do mapa (10/11, pedido do Felipe: o zigue-zague completo, sem
//     depender do oponente durante as pernas; ele só entra na linha de referência, na largada); só o contato, um ToF
//     colado na frente ou uma medida de sensor a até ZIG_PERTO_MM na frente levam ao ataque antes. Com as pernas feitas,
//     o oponente visto leva à mira e ao ataque e, sem ele, à busca. Seguranças: ZIG3_T_MAX_MS, ZIG_FRENTE_MAX_MM à frente
//     da largada e a borda a menos de ZIG_LIVRE_MIN_MM na frente. No modo 3 não há zigue-zague no meio da luta
//     (ZIG_NA_LUTA vale só para os modos 1 e 2).
//   4 (padrão desde 15/11, pedido do Felipe) o zigue-zague do modo 3 com pernas medidas na diagonal e seguindo o
//     adversário. Sem oponente visto, o robô (largando no centro do dojô, o mais atrás possível) gira ZIG4_DIAG_DEG graus
//     para a esquerda e anda meia perna (ZIG4_PERNA_MM / 2), gira para a diagonal da direita e anda uma perna inteira (de
//     volta à linha e o mesmo tanto para o outro lado), gira para a diagonal da esquerda e anda outra perna inteira, e assim
//     por diante, ZIG4_PERNAS pernas, sempre para a frente; depois, a busca. Com o oponente visto na largada (a até ZIG4_ALINHA_MAX_DEG
//     da frente), o robô primeiro gira parado até ficar de frente para ele (o rastreador já acompanha o oponente durante
//     os 5 s da contagem) e faz o mesmo zigue-zague em volta da linha até ele; no fim de cada perna, com o oponente firme
//     na frente, a linha volta a apontar para ele (o centro do zigue-zague até o oponente), e o zigue-zague continua até
//     o oponente ficar a menos de ZIG4_ATACA_MM, quando vêm o giro parado até ele e o ataque. Um oponente que aparece no meio do
//     zigue-zague sem oponente também passa a ser seguido. As pernas acabam pela distância do modelo das rodas corrigida
//     pela escala do zigue-zague (ZIG4_ESCALA, comando zig no terminal ou no painel, gravada no robô): no dojô, em retas
//     curtas com as rodas em 100%, o robô anda bem mais que o modelo calcula. O modo 3 continua no código (#define
//     ZIG_MODO 3) como volta rápida para o zigue-zague testado em 10/11.
#ifndef ZIG_MODO
#define ZIG_MODO              4
#endif
#ifndef ZIG_DIAG_DEG
#define ZIG_DIAG_DEG          45    // modo 3: ângulo de cada perna com a linha de largada (45: diagonal da frente)
#endif
#ifndef ZIG_LATERAL_MM
#define ZIG_LATERAL_MM        40    // modo 3: quanto o robô sai para cada lado da linha (a primeira perna só sai dela).
                                    // 40 (eram 100 até 10/11): as 4 pernas a 45 graus andam 15 + 55 + 80 + 80 = 230 mm
                                    // para a frente, e cabem antes da faixa do outro lado
#endif
#ifndef ZIG_LATERAL1_MM
#define ZIG_LATERAL1_MM       15    // modo 3: quanto a primeira perna sai da linha. 15 (era ZIG_LATERAL_MM até 10/11): no
                                    // dojô a primeira perna andava uns 15 cm para a frente, bem mais que os 6 cm do modelo
#endif
#ifndef ZIG_PERNAS
#define ZIG_PERNAS            4     // modo 3: pernas do zigue-zague, 2 para cada lado, feitas sem olhar o oponente
#endif
#ifndef ZIG_PERTO_MM
#define ZIG_PERTO_MM          80    // modo 3: medida de um sensor da frente (até 30 graus) a menos disso, do sensor até
                                    // a face do oponente: ataque na hora. 80 (eram 250 até 10/11): o contato vale até
                                    // CONTATO_MM (60), e a 480 mm/s o robô anda 1 cm por medida, o que dá 2 medidas de folga
#endif
#define ZIG_REF_MAX_DEG       30    // modo 3: oponente visto na largada a até isso da frente: a linha vai até ele
// Trava da frente do zigue-zague (10/11, pedido do Felipe: o robô sempre larga de frente para o adversário). No LEQUE só
// conta o oponente visto na metade da frente da linha de largada (até ZIG_FRENTE_ANG_DEG dela, medido na linha e não na
// frente do robô, que está na diagonal); leitura de trás (o chão ou a faixa nos ToF de trás, a mão de quem apertou o
// botão) não acaba com o zigue-zague, não leva à mira nem ao ataque de ré. Os ToF de trás ficam a 115 graus ou mais da
// linha nas duas diagonais. Até 10/11, uma leitura falsa de trás a menos de 25 cm acabava com o zigue-zague logo na
// largada e a mira girava o robô para trás. ZIG_CONFIRMA_MS > 0 exige o oponente da frente visto sem interrupção por esse
// tempo; no simulador de combate, 60 ms deram 115 vitórias e 122 derrotas em 240 lutas, contra 130 e 108 sem a espera
// (o adversário de verdade chega antes), e por isso fica 0.
#ifndef ZIG_FRENTE_ANG_DEG
#define ZIG_FRENTE_ANG_DEG    90
#endif
#ifndef ZIG_CONFIRMA_MS
#define ZIG_CONFIRMA_MS       0
#endif
#ifndef ZIG_FRENTE_MAX_MM
#define ZIG_FRENTE_MAX_MM     350   // modo 3: o zigue-zague acaba depois de andar isso para a frente da largada (a faixa
#endif                              // do outro lado fica a uns 40 cm na largada mais perto do centro)
#define ZIG_LIVRE_MIN_MM      180   // modo 3: borda (pela localização) mais perto que isso na frente: fim do zigue-zague
#define ZIG3_T_MAX_MS         4000  // modo 3: segurança, o zigue-zague inteiro não passa disso
#define ZIG3_PIVO_MAX_MS      500   // modo 3: segurança de cada pivô (90 graus levam uns 0,25 s)
#define ZIG3_RETA_MAX_MS      1200  // modo 3: segurança de cada reta (a maior perna, 80 mm para o lado, anda uns 113 mm em uns 0,3 s)
#define ZIG3_CORRIGE_DPS      60    // modo 3: correção máxima de giro na reta, para manter o rumo da perna
// Modo 4 (usa também ZIG_LADO, ZIG_PERTO_MM, ZIG_FRENTE_ANG_DEG, ZIG_LIVRE_MIN_MM, ZIG3_RETA_MAX_MS e ZIG3_CORRIGE_DPS)
#ifndef ZIG4_PERNA_MM
#define ZIG4_PERNA_MM         320   // modo 4: perna inteira na diagonal, de 14 cm de um lado da linha a 14 cm do outro (a
#endif                              // primeira perna sai da linha e tem a metade). 320 desde 02/12 (pedido do Felipe depois
                                    // da competição: o dobro de 160, para dar tempo de ir para a frente e desviar); 160 até
                                    // 01/12; 100 até 15/11, com 45 graus: no dojô, curto demais, quase só virando
#ifndef ZIG4_DIAG_DEG
#define ZIG4_DIAG_DEG         60    // modo 4: ângulo de cada perna com a linha (60: zigue-zague aberto, cada perna anda
#endif                              // 8 cm para a frente e 14 cm de um lado ao outro; eram 45 até 15/11)
#ifndef ZIG4_PERNAS
#define ZIG4_PERNAS           4     // modo 4: pernas sem oponente, 2 para cada lado (eram 8 até 01/12, com a perna de 160;
#endif                              // 4 até 15/11); para a frente, 8 + 3 x 16 = 56 cm, o que cabe largando do centro, o
                                    // mais atrás possível
#define ZIG4_FRENTE_MAX_MM    750   // modo 4: segurança sem oponente, o máximo para a frente da largada
#define ZIG4_PIVO_MAX_MS      700   // modo 4: segurança de cada pivô (120 graus levam uns 0,35 s)
#define ZIG4_T_SEM_OP_MS      9000  // modo 4: segurança do zigue-zague sem oponente (4 pernas de 32 cm levam uns 5 s)
#ifndef ZIG4_ESCALA
#define ZIG4_ESCALA           2.5f  // modo 4: distância real / distância do modelo nas pernas, até o comando zig gravar a
#endif                              // medida do robô. 2,5: em 10/11 a primeira perna andou uns 15 cm, e o modelo dava uns 6
#define ZIG4_ALINHA_TOL_DEG   5     // modo 4: oponente visto na largada mais aberto que isso: giro parado até ele antes
#define ZIG4_ALINHA_MAX_DEG   90    // modo 4: só o oponente na metade da frente conta na largada (leitura de trás não gira)
#define ZIG4_ATACA_MM         150   // modo 4: oponente firme na frente da linha a menos disso: fim do zigue-zague, mira e ataque
// Modo 4 com o oponente achado e mirado na largada (desde 13/12, pedido do Felipe): depois de mirar, o robô sempre vai em
// zigue-zague até ele, rápido. As pernas saem do tamanho que a distância medida pede para caberem ZIG4_MIRA_PERNAS pernas
// (2 para cada lado) até uns ZIG_PERTO_MM dele, entre ZIG4_PERNA_MIN_MM e ZIG4_PERNA_MM; e o fim por ZIG4_ATACA_MM só vale
// depois delas. No dojô, o adversário fica a uns 15 a 25 cm na largada: com as pernas fixas de 32 cm e o ataque a 15 cm,
// o robô mirava, saía na primeira perna e já voltava de frente para atacar, sem zigue-zague. O contato e a medida a até
// ZIG_PERTO_MM na frente continuam levando ao ataque na hora.
#define ZIG4_MIRA_PERNAS      4
#define ZIG4_PERNA_MIN_MM     60    // perna mais curta (sai 2,6 cm para cada lado da linha a 60 graus)
// Balanço mínimo do zigue-zague mirado (14/12, pedido do Felipe): com o adversário achado pela procura em pulsos, no
// ponto cego, ele fica perto (15 a 20 cm), e as 4 pernas a 60 graus saíam só 3 cm para cada lado da linha, o que no robô
// parecia um ataque reto. Agora cada perna sai pelo menos ZIG4_MIRA_BALANCO_MM para cada lado: perto, a diagonal abre
// além de ZIG4_DIAG_DEG, até ZIG4_MIRA_DIAG_MAX_DEG, para caberem as ZIG4_MIRA_PERNAS pernas com esse balanço; se nem assim
// couberem, ficam menos, pelo menos 2 (uma para cada lado). A 20 cm: 4 pernas a 67 graus, 4 cm para cada lado.
#define ZIG4_MIRA_BALANCO_MM  40
#define ZIG4_MIRA_DIAG_MAX_DEG 72
#define ZIG4_FIRME_MS         60    // modo 4: oponente visto sem interrupção por isso antes de a linha ir até ele ou do ataque
#define ZIG4_SEGUE_MAX_DEG    45    // modo 4: no fim de cada perna, a linha gira no máximo isso para apontar para o oponente
#define ZIG4_PERDE_MS         1500  // modo 4: oponente seguido e sumido por mais que isso, com as ZIG4_PERNAS feitas: busca
#define ZIG4_PERNAS_MAX       24    // modo 4: segurança, pernas seguindo o oponente
#define ZIG4_T_MAX_MS         15000 // modo 4: segurança do zigue-zague seguindo o oponente (sem ele, ZIG4_T_SEM_OP_MS)
#define ZIG_DESVIO_DEG        30    // modo 2: rumo de cada perna, para um lado do oponente
#define ZIG_PERNA_MM          100   // modo 2: comprimento de cada perna (a primeira tem a metade)
#define ZIG_VEL               1.0f  // modo 2: fração da velocidade máxima
#define ZIG_ANG_MAX_DEG       70    // modo 2: oponente aberto além disso, mira
#define ZIG_ATAQUE_MM         200   // os dois: oponente a menos disso (no modo 1, centrado), ataque direto
#ifndef ZIG_LADO
#define ZIG_LADO              1     // lado da primeira perna: 1 esquerda (Felipe, 09/11), -1 direita, 0 sorteado na
#endif                              // largada, 2 longe do lado do oponente, 3 para o lado do oponente
#define ZIG_NA_LUTA           1     // modos 1 e 2: o zigue-zague volta no meio da luta, com o oponente longe e na frente
#define ZIG_LUTA_MIN_MM       260   // distância mínima até o oponente para o zigue-zague no meio da luta
#define T_ZIG_MAX_MS          1500  // segurança: o zigue-zague inteiro não passa disso
#define ZIG_GIRO1_DEG         25    // modo 1: primeiro pivô, a partir da linha até o oponente
#define ZIG_RETA1_MM          40    // modo 1: primeira reta
#define ZIG_GIRO2_DEG         15    // modo 1: segundo pivô, até este ângulo além do oponente, do outro lado
#define ZIG_GIRO2_SEGUE       1     // modo 1: o alvo do segundo pivô acompanha o oponente visto durante o pivô
#define ZIG_RETA2_MM          100   // modo 1: segunda reta (no Genesis 2, o dobro do tempo da primeira)
#define ZIG_FREIO_MAX_MS      60    // modos 1 e 3: contrapulso até as rodas pararem, no máximo isso (o Genesis 2 usa 30 ms)
#ifndef ZIG_INVESTIDA_MM
#define ZIG_INVESTIDA_MM      400   // modos 1 e 3: oponente vindo rápido (APROX_RAPIDA_MMS) mais perto que isso: vira de
#endif
                                    // frente e recebe com o torque todo; 0 desliga

// ============================================================================
// Travamento (estados.cpp) e aquecimento dos motores (cinematica.cpp)
// ============================================================================
// Sem encoder e sem medida de corrente, o firmware reconhece dois travamentos:
//   - giro travado: a mira pede giro, a cinemática estima que o robô girou mais de
//     GIRO_TRAVA_DEG em T_GIRO_TRAVA_MS, e o ângulo do oponente quase não mudou. É o oponente
//     encostado na lateral, que segura o giro; o robô se solta (ré curta, ou avanço reto sem
//     espaço atrás) e volta a mirar com a quina livre;
//   - empurrão travado: o ataque em contato passa de T_TRAVA_MS sem a luta acabar. O robô continua
//     empurrando: nas lutas simuladas, soltar ou girar no meio do empurrão entregou o lugar ao
//     oponente e transformou vitórias em derrotas, contra oponentes de força igual ou maior.
#define T_GIRO_TRAVA_MS      600
#define GIRO_TRAVA_DEG       90     // giro estimado na janela, quase todo travado
#define GIRO_TRAVA_GANHO_DEG 15     // melhora mínima do ângulo do oponente para o giro valer
#define T_DESTRAVA_RE_MS     250    // ré para soltar a quina presa
#define T_DESTRAVA_AVANCO_MS 250    // avanço reto para soltar a quina, sem espaço atrás
#define DESTRAVA_LIVRE_MM    140    // espaço mínimo atrás (localização) para a ré
#define T_TRAVA_MS           1600   // empurrão em contato por mais disso aparece como travado
// ----------------------------------------------------------------------------------------------
// O QUE FAZER QUANDO O EMPURRÃO TRAVAR (caixa do rastreador parada no ataque, antitrava.h)
// Descomente UMA linha só. Com todas comentadas, o robô só avisa: o terminal, o painel e o LED
// (PINO_LED_TRAVA, abaixo) mostram "robô travado" e o robô continua empurrando. Nas lutas
// simuladas contra um oponente de 319 rpm nenhuma manobra ganhou mais de uma luta a mais que o
// aviso: a Lateral e o Giro entregaram o lugar ao oponente e as outras três não mudaram nada. A
// Recua (ré sempre até a linha de trás) perdeu 141 de 300 lutas contra o firmware igual, que vem
// colado na ré e empurra o robô para fora na curva; com ANTI_TRAVA_RECUA_CONFERE 1, 19 derrotas
// contra 17 do aviso. Contra quem não vem junto na ré, a Recua tira o robô da linha dele. Só vale a
// pena ligar uma delas depois de testar no dojô.
//   Só avisa  -> nenhuma linha descomentada (padrão)
//   Lateral   -> ré em arco e volta pela lateral do oponente
//   Torque    -> continua empurrando com um giro suave (desequilibra o oponente)
//   Zigue     -> empurra com giro alternando de lado a cada ANTI_TRAVA_ZIGUE_MS
//   Giro      -> giro no eixo com tensão toda por ANTI_TRAVA_GIRO_MS
//   Pulso     -> solta as rodas por ANTI_TRAVA_SOLTA_MS e empurra de novo, em ciclos
//   Recua     -> ré reta com 100% até um sensor de linha de trás ver a faixa branca, curva de 45
//                graus para a diagonal e saída reta fora da linha do oponente; depois o robô volta
//                ao normal (pedido do Felipe, 30/10, para o motor não ficar travado esquentando)
// Com o motor quente no modelo térmico (MOTOR_QUENTE_K, abaixo), a manobra escolhida sai depois de
// ANTI_TRAVA_T_QUENTE_MS de empurrão travado, e não de ANTI_TRAVA_T_MS.
// ANTI_TRAVA 0 (logo abaixo) tira o módulo inteiro, inclusive o aviso. O comando "trava N" do
// terminal troca a manobra sem gravar (0 só avisa, 1 lateral, 2 torque, 3 zigue, 4 giro, 5 pulso,
// 6 recua).
// ----------------------------------------------------------------------------------------------
//#define ANTI_TRAVA_MANOBRA   1   // Lateral
//#define ANTI_TRAVA_MANOBRA   2   // Torque
//#define ANTI_TRAVA_MANOBRA   3   // Zigue
//#define ANTI_TRAVA_MANOBRA   4   // Giro
//#define ANTI_TRAVA_MANOBRA   5   // Pulso
#ifndef ANTI_TRAVA
#define ANTI_TRAVA           1
#endif
#ifndef ANTI_TRAVA_MANOBRA
#define ANTI_TRAVA_MANOBRA   6     // Recua, de fábrica desde 31/10 (pedido do Felipe); 0 só avisa
#endif
// Tempo da recua inteira contra a regra (RoboCore 9.4.1 e CoRA 2026: robôs presos sem progresso por 5 s encerram o
// round): reconhecimento em ANTI_TRAVA_T_MS (1 s), ré até a linha de trás em no máximo ANTI_TRAVA_RECUA_MAX_MS (1,6 s,
// o dojô inteiro de ré), curva em até ANTI_TRAVA_DIAG_MAX_MS (0,35 s) e saída reta em até ANTI_TRAVA_SAIDA_MAX_MS
// (0,4 s): no pior caso o robô volta a buscar e atacar 3,35 s depois de travar, com 1,65 s de folga, e os robôs
// já se separam quando a ré começa, 1 s depois de travar.
#define ANTI_TRAVA_T_MS      1000   // caixa parada no ataque por mais disso: travado
#define ANTI_TRAVA_T_QUENTE_MS 600  // o mesmo com o motor quente (limite térmico ligado)
#define ANTI_TRAVA_TOL_MM    25     // tolerância da distância da caixa (erro do rastreador perto de 10 mm)
#define ANTI_TRAVA_TOL_DEG   12     // tolerância do lado da caixa (erro do rastreador de 3 a 8 graus na frente)
// Menor leitura do oponente até ANTI_TRAVA_PERTO_MM (ou contato) conta como encostado. O FC fica 31 mm atrás da ponta
// da rampa, e no robô o VL53L0X ainda soma o erro de distância do alvo escuro e a face do oponente fica atrás da rampa
// dele: com 60 mm, o empurrão de frente do Rush e do Flank às vezes nem contava como encostado, e a recua só saía no
// Fan out, que encosta pela quina (Felipe, 05/11). 100 mm cobre a rampa e o erro sem pegar oponente solto à frente.
#ifndef ANTI_TRAVA_PERTO_MM
#define ANTI_TRAVA_PERTO_MM  100
#endif
#define ANTI_TRAVA_FORA_MS   150    // saída da tolerância mais curta que isso (salto da estimativa) não zera a janela
#define ANTI_TRAVA_PAUSA_MS  1000   // depois de uma manobra, tempo até a próxima detecção
#define ANTI_TRAVA_LIVRE_MM  150    // espaço mínimo atrás para a ré da manobra lateral
#define ANTI_TRAVA_RE_MS     200    // lateral: ré em arco
#define ANTI_TRAVA_RE_GIRO_DPS 220
#define ANTI_TRAVA_ARCO_MS   400    // lateral: volta em arco pela lateral do oponente
#define ANTI_TRAVA_ARCO_DEG  60
#define ANTI_TRAVA_TORQUE_MS 500    // torque e zigue: empurrão com giro
#define ANTI_TRAVA_TORQUE_DPS 150
#define ANTI_TRAVA_ZIGUE_MS  125    // zigue: tempo de cada lado
#define ANTI_TRAVA_GIRO_MS   200    // giro strike: giro no eixo com tensão toda (sem a rampa de aceleração)
#define ANTI_TRAVA_PULSO_MS  300    // pulso: ciclo de solta e empurra
#define ANTI_TRAVA_SOLTA_MS  20     // rodas soltas em cada pulso
// Recua: ré reta com a tensão toda (100%) até um dos sensores de linha de trás (BTE ou BTD) ver a faixa branca, curva
// para a diagonal e saída reta; depois o robô volta ao normal (pedido do Felipe, 30/10). ANTI_TRAVA_RECUA_MAX_MS é só a
// segurança para sensor de trás que não vê a faixa.
#define ANTI_TRAVA_RECUA_MAX_MS 1600  // recua: tempo máximo da ré (o dojô inteiro tem 77 cm, uns 1,6 s de ré)
// ANTI_TRAVA_RECUA_CONFERE 1 liga as conferências do simulador (desligadas de fábrica, porque cortam a ré): a ré para
// e o robô volta a empurrar quando o oponente vem colado (no simulador, o adversário igual vem junto e derruba o robô
// na curva: sem conferência, 141 derrotas em 300 lutas largando de frente; com ela, 19, contra 17 sem a manobra),
// quando a localização mostra a borda a ANTI_TRAVA_RECUA_LIVRE_MM, quando falta espaço atrás e quando o oponente já
// está na beirada com o motor frio.
#ifndef ANTI_TRAVA_RECUA_CONFERE
#define ANTI_TRAVA_RECUA_CONFERE 0
#endif
#define ANTI_TRAVA_RECUA_LIVRE_MM 90  // conferência: com a localização confiável, a ré acaba com a borda a isso do eixo
#define ANTI_TRAVA_RECUA_FRENTE_MM 280 // conferência: com a borda a menos disso na frente (oponente na beirada), segue
                                       // empurrando enquanto o motor estiver frio
#ifndef ANTI_TRAVA_RECUA_SEGUE_MS
#define ANTI_TRAVA_RECUA_SEGUE_MS 160  // conferência: oponente colado a ré inteira até aqui (ele segue): volta a empurrar e a
                                       // recua fica desligada na luta
#endif
#define ANTI_TRAVA_RECUA_SOLTO_MM 30   // conferência: caixa do oponente mais longe que isso do começo da ré...
#define ANTI_TRAVA_RECUA_FIRME_MS 30   // ...por esse tempo: ele ficou para trás (em 160 ms de ré o robô anda uns 5 cm)
#define ANTI_TRAVA_RECUA_ATRAS_MM 250  // conferência: com a localização confiável, menos espaço que isso atrás: segue empurrando
#define ANTI_TRAVA_DIAG_DEG  45     // recua: giro da curva para a diagonal
#define ANTI_TRAVA_DIAG_MAX_MS 350  // recua: tempo máximo da curva
#define ANTI_TRAVA_SAIDA_MM  120    // recua: saída reta na diagonal, fora da linha do oponente
#define ANTI_TRAVA_SAIDA_MAX_MS 400 // recua: tempo máximo da saída reta
// Modelo térmico de cada motor: corrente = (tensão aplicada - força contraeletromotriz) /
// resistência, com resistência de 12 V / 1,2 A = 10 ohms (tabela do motor) e força
// contraeletromotriz zero com a roda travada. Aquecimento de primeira ordem com capacidade e
// resistência térmicas estimadas para um motor de 37 mm (medir com termômetro no robô montado).
// Acima de MOTOR_QUENTE_K de elevação, as manobras normais ficam limitadas a MOTOR_PWM_QUENTE;
// a fuga da borda nunca é limitada.
#define MOTOR_I_TRAVADO_A    1.2f
#define MOTOR_C_TERM_JK      40.0f  // J/K (estimado; medir)
#define MOTOR_R_TERM_KW      6.0f   // K/W (estimado; medir)
#define MOTOR_QUENTE_K       60.0f  // elevação de temperatura que liga o limite
#define MOTOR_FRIO_K         45.0f  // elevação abaixo da qual o limite sai
#define MOTOR_PWM_QUENTE     0.7f
