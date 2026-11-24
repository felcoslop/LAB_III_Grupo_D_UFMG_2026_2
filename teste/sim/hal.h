// hal.h
// Ligação entre o firmware e o mundo simulado: relógio, pinos, ToF, borda e motores.
#pragma once
#include <stdint.h>
#include "mundo.h"

namespace sim {

struct Hal {
  Mundo*   mundo = nullptr;
  uint64_t us = 0;              // relógio da simulação em microssegundos
  bool     verboso = false;     // Log do firmware no stdout
  uint8_t  dip = 0;             // chave DIP: bit 0 é a DIP 1 (GPIO 12) ... bit 3 é a DIP 4 (GPIO 15)
  bool     botao = false;       // botão de start apertado
  uint16_t tofFalho = 0;        // bit i: ToF i não responde (teste de robustez)
  // fio na frente de um ToF (opção -w): o sensor de nome fioSensor lê o fio, a fioMm mm da face (±fioVar mm), em
  // fioFrac das medidas, sempre que o fio estiver mais perto que o que ele veria sem o fio
  const char* fioSensor = "LE";
  int      fioMm = 0;
  int      fioVar = 8;
  double   fioFrac = 1.0;
  // chão no cone (opção -g): em chaoFrac das medidas sem alvo, o ToF lê o retorno fraco do chão, que pula em volta de
  // uma distância de cada sensor (medida no robô do Grupo D em 28/10: LE 60 ± 16 mm, FE 308 ± 92, FC 361 ± 104,
  // FD 111 ± 44), com sinal de 1 a 1,6 vezes o limite do chip e status de fase inválida em 30% delas
  double   chaoFrac = 0;
  // modelo medido no robô (opção -R, 29/10): o sinal do ToF sai em MCPS físicos, sinal = K x refletância / d² com
  // K = 0,42 MCPS.m² (o branco de 88% fica no limite de 0,1 MCPS a 2 m, como na folha de dados, e o adversário
  // escuro do tofcal no robô deu 0,022 a 0,037 MCPS.m²), e o limite do chip (0,25 ou 0,10 MCPS) decide se há leitura.
  // O chão no cone (-g) sai com o sinal medido no tofcal vazio do robô: até chaoMaxMcps de cada sensor.
  bool     realista = false;
  // com -g: o chão visto pela borda de baixo do cone (uns 10 cm à frente da lente) na faixa branca devolve 4 vezes mais
  // sinal e quase sempre, e além da borda (o chão de fora fica 2,5 cm mais baixo) não devolve nada (opção -B)
  bool     faixaBranca = false;
  double   chaoEscala = 1.0;    // -N: fator no sinal do chão (0,3 imita uma aba abaixo da lente cortando o chão do cone)
  // chão firme (opção -j, 30/10): nos sensores da lista chaoFirmeNomes (ex.: "FE,FC,FD"), a borda de baixo do cone pega
  // o chão a chaoFirmeMm ± chaoFirmeVar mm, com chaoFirmeMcps MCPS (o FE do robô lia firme de 84 a 107 mm sem nada na
  // frente). O VL53L0X devolve uma distância só, a do retorno mais forte: o alvo com menos sinal que o chão fica atrás
  int      chaoFirmeMm = 0;
  int      chaoFirmeVar = 11;
  double   chaoFirmeMcps = 0.45;
  char     chaoFirmeNomes[64] = {0};
  double   perdaFrac = 0;       // -D: parte das medidas em que o alvo no cone não volta (face inclinada ou escura)
  int      duty[40] = {0};      // duty de 0 a 255 em cada GPIO (ledcWrite)
  int      pinoDoCanal[16] = {0};
  // contadores tirados do Log do firmware
  int      trocasEstado = 0;
  char     ultimaLinha[256] = {0};
  void   (*aoLinha)(const char* linha) = nullptr;   // cada linha completa do Log
};
extern Hal H;

// tensão média em cada motor a partir do duty nos pinos IN (ponte HW-956: PWM no IN do sentido)
double tensaoMotorEsq(double vDisp);
double tensaoMotorDir(double vDisp);

}  // namespace sim
