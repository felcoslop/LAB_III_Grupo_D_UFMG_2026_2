// VL53L0X.h de mentira do simulador, com a mesma interface da biblioteca da Pololu (1.3.1) na
// parte que o firmware usa. Cada objeto é um ToF do robô simulado: o endereço que o firmware
// define com setAddress diz qual sensor da tabela TOF[] ele é. No modo contínuo, uma medida
// nova fica pronta a cada orçamento de tempo (setMeasurementTimingBudget) e o valor vem do
// mundo simulado (hal.cpp), que lança raios no cone do sensor contra o oponente e contra os
// objetos fora do dojô. O perfil de sinal (setSignalRateLimit e setVcselPulsePeriod) muda o
// alcance em alvo escuro e o ruído, como no chip de verdade.
// O readMulti devolve os 12 bytes do resultado como o chip: status nos bits 3 a 6 do primeiro, sinal e luz ambiente
// em MCPS (ponto fixo 9.7) nos bytes 6-7 e 8-9 e a distância nos bytes 10-11.
#pragma once
#include "Arduino.h"
#include "Wire.h"

class VL53L0X {
public:
  enum regAddr {
    SYSTEM_INTERRUPT_CLEAR  = 0x0B,
    RESULT_INTERRUPT_STATUS = 0x13,
    RESULT_RANGE_STATUS     = 0x14,
    IDENTIFICATION_MODEL_ID = 0xC0,     // sempre 0xEE no chip de verdade (teste do I2C rápido)
  };
  enum vcselPeriodType { VcselPeriodPreRange, VcselPeriodFinalRange };
  uint8_t last_status = 0;
  bool    caido = false;        // TOF_CAI: o chip reiniciou no 0x29 e só volta com init
  double  tIni = -1;            // instante do init (TOF_MUDO: o chip trava depois de T0 até um init novo)
  uint8_t congBytes[12] = {0};  // TOF_CONGELA: o resultado preso desde T0
  bool    congTem = false;

  void     setBus(TwoWire*) {}
  void     setAddress(uint8_t a) { endereco = a; }
  uint8_t  getAddress() { return endereco; }
  bool     init(bool io_2v8 = true);
  void     writeReg(uint8_t reg, uint8_t value);
  uint8_t  readReg(uint8_t reg);
  uint16_t readReg16Bit(uint8_t reg);
  void     readMulti(uint8_t reg, uint8_t* dst, uint8_t count);   // resultado: status, sinal, ambiente e distância
  bool     setSignalRateLimit(float mcps) { sinal = mcps; return true; }
  float    getSignalRateLimit() { return sinal; }
  bool     setMeasurementTimingBudget(uint32_t us) { orcamento = us; return true; }
  uint32_t getMeasurementTimingBudget() { return orcamento; }
  bool     setVcselPulsePeriod(vcselPeriodType t, uint8_t p) { if (t == VcselPeriodPreRange) vcselPre = p; else vcselFinal = p; return true; }
  uint8_t  getVcselPulsePeriod(vcselPeriodType t) { return t == VcselPeriodPreRange ? vcselPre : vcselFinal; }
  void     startContinuous(uint32_t = 0);
  void     stopContinuous() { continuo = false; }
  uint16_t readRangeContinuousMillimeters();
  void     setTimeout(uint16_t) {}
  bool     timeoutOccurred() { return false; }

private:
  void     atualiza();
  uint8_t  endereco = 0x29;
  float    sinal = 0.25f;
  uint32_t orcamento = 33000;
  uint8_t  vcselPre = 14, vcselFinal = 10;
  bool     continuo = false;
  uint32_t proxima = 0;          // instante (us) da próxima medida pronta
  bool     pronta = false;
  uint16_t valor = 8190;
  uint8_t  stChip = 4;           // status do chip da última medida (11 = completa)
  float    sinalMcps = 0;        // sinal do alvo e luz ambiente da última medida, em MCPS
  float    ambMcps = 0.02f;
};
