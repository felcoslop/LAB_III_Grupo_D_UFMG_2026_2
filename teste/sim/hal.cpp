#include <cstdlib>
// hal.cpp
// Implementação do Arduino.h, Wire.h e VL53L0X.h de mentira em cima do mundo simulado.
#include <cstring>
#include <cmath>
#include "Arduino.h"
#include "Wire.h"
#include "VL53L0X.h"
#include "config.h"
#include "hal.h"

namespace sim { Hal H; }
using sim::H;

HardwareSerial Serial;
TwoWire Wire;

// ==================== relógio ====================
uint32_t micros() { return (uint32_t)H.us; }
uint32_t millis() { return (uint32_t)(H.us / 1000); }
void delay(uint32_t ms) { H.us += (uint64_t)ms * 1000; }      // só usado no boot (robô parado)
void delayMicroseconds(uint32_t us) { H.us += us; }
void yield() {}

// ==================== pinos ====================
// o pino XSHUT que acabou de virar entrada (sensor ligando) diz qual ToF vai responder no init
static int xshutLigado = -1;
void pinMode(uint8_t pino, uint8_t modo) {
  if (modo != INPUT_PULLUP) return;
  for (uint8_t i = 0; i < N_TOF; i++) if (TOF[i].xshut == pino) xshutLigado = i;
}
void digitalWrite(uint8_t, uint8_t) {}
int digitalRead(uint8_t pino) {
  if (pino == PINO_START) return H.botao == (bool)START_ATIVO_ALTO ? HIGH : LOW;
  // chave DIP: cada via liga o pino no 3V3 (nível alto com a via ligada)
  const uint8_t dips[4] = {PINO_DIP1, PINO_DIP2, PINO_DIP3, PINO_DIP4};
  for (int i = 0; i < 4; i++) if (pino == dips[i]) return (H.dip >> i) & 1 ? HIGH : LOW;
#ifdef PINO_DIP1_ALT
  if (pino == PINO_DIP1_ALT) return LOW;          // segunda entrada da via 1 (GPIO 33), sem fio: pull-down
#endif
  return HIGH;
}
void analogReadResolution(uint8_t) {}
uint32_t analogReadMilliVolts(uint8_t pino) {
  for (uint8_t i = 0; i < N_BORDA; i++)
    if (BORDA[i].pino == pino) {
      // CEGO_FRENTE=MS: frente levantada pela rampa do oponente, os sensores de linha da frente leem preto enquanto os
      // robôs se encostam e por MS ms depois (teste do empurrão que sai do dojô sem ver a faixa)
      static double tCont = -1;
      if (H.mundo->contato) tCont = H.mundo->t;
      if (BORDA[i].frente && getenv("CEGO_FRENTE") && tCont >= 0 && H.mundo->t - tCont <= atof(getenv("CEGO_FRENTE")) / 1000.0) return 1300;
      return (uint32_t)H.mundo->bordaMv(BORDA[i].x, BORDA[i].y);
    }
  return 0;
}
uint16_t analogRead(uint8_t pino) { return (uint16_t)(analogReadMilliVolts(pino) * 4095 / 3300); }

// ==================== PWM (LEDC) ====================
#if ESP_ARDUINO_VERSION_MAJOR >= 3
bool ledcAttach(uint8_t pin, uint32_t, uint8_t) { H.duty[pin] = 0; return true; }
bool ledcWrite(uint8_t pin, uint32_t duty) { H.duty[pin] = (int)duty; return true; }
#else
uint32_t ledcSetup(uint8_t, uint32_t freq, uint8_t) { return freq; }
void ledcAttachPin(uint8_t pin, uint8_t ch) { H.pinoDoCanal[ch] = pin; H.duty[pin] = 0; }
void ledcWrite(uint8_t ch, uint32_t duty) { H.duty[H.pinoDoCanal[ch]] = (int)duty; }
#endif

namespace sim {
static double frac(int d) { return d >= 256 ? 1.0 : d / 255.0; }   // 256 é o "tudo ligado" do LEDC
double tensaoMotorEsq(double vDisp) {
  int a = TROCA_MOTORES ? PINO_IN3 : PINO_IN1, b = TROCA_MOTORES ? PINO_IN4 : PINO_IN2;
  double v = (frac(H.duty[a]) - frac(H.duty[b])) * vDisp;
  return INVERTE_ESQ ? -v : v;
}
double tensaoMotorDir(double vDisp) {
  int a = TROCA_MOTORES ? PINO_IN1 : PINO_IN3, b = TROCA_MOTORES ? PINO_IN2 : PINO_IN4;
  double v = (frac(H.duty[a]) - frac(H.duty[b])) * vDisp;
  return INVERTE_DIR ? -v : v;
}
}  // namespace sim

// ==================== Serial (Log do firmware) ====================
static char linhaSerial[256];
static int  nSerial = 0;
int HardwareSerial::available() { return 0; }
int HardwareSerial::read() { return -1; }
size_t HardwareSerial::write(uint8_t c) {
  if (H.verboso) { if (c == '\n') ::printf("  [%8.3f s]\n", H.us * 1e-6); else ::putchar(c); }
  if (c == '\n') {
    linhaSerial[nSerial] = 0;
    if (strstr(linhaSerial, "# estado: ")) H.trocasEstado++;
    memcpy(H.ultimaLinha, linhaSerial, sizeof(H.ultimaLinha));
    if (H.aoLinha) H.aoLinha(linhaSerial);
    nSerial = 0;
  } else if (nSerial < (int)sizeof(linhaSerial) - 1) linhaSerial[nSerial++] = (char)c;
  return 1;
}

// ==================== I2C ====================
uint8_t TwoWire::endTransmission(bool) { return 0; }

// ==================== VL53L0X ====================
static int indiceToF(uint8_t endereco) {
  for (uint8_t i = 0; i < N_TOF; i++) if (TOF[i].endereco == endereco) return i;
  return -1;
}

// nome na lista separada por vírgulas (opção -j)
static bool naLista(const char* lista, const char* nome) {
  size_t n = strlen(nome);
  for (const char* p = lista; *p; ) {
    const char* f = strchr(p, ',');
    size_t m = f ? (size_t)(f - p) : strlen(p);
    if (m == n && !strncmp(p, nome, n)) return true;
    if (!f) break;
    p = f + 1;
  }
  return false;
}

// Falhas de teste: TOF_CAI=MASCARA,T0,T1 (hex, segundos): os ToF da máscara param de responder de T0 a T1 e voltam
// no 0x29, só com init de novo. TOF_MUDO=MASCARA,T0: respondem no I2C mas param de medir a partir de T0, até um init.
static bool falhaCai(int i, double t) {
  const char* v = getenv("TOF_CAI"); if (!v || i < 0) return false;
  unsigned m = 0; double t0 = 1e9, t1 = 1e9; sscanf(v, "%x,%lf,%lf", &m, &t0, &t1);
  return ((m >> i) & 1) && t >= t0 && t < t1;
}
static bool falhaMudo(int i, double t, double tIni) {
  const char* v = getenv("TOF_MUDO"); if (!v || i < 0) return false;
  unsigned m = 0; double t0 = 1e9; sscanf(v, "%x,%lf", &m, &t0);
  return ((m >> i) & 1) && t >= t0 && tIni < t0;
}
static bool falhaCongela(int i, double t, double tIni) {
  const char* v = getenv("TOF_CONGELA"); if (!v || i < 0) return false;
  unsigned m = 0; double t0 = 1e9; sscanf(v, "%x,%lf", &m, &t0);
  return ((m >> i) & 1) && t >= t0 && tIni < t0;
}
static double agoraS() { return H.mundo ? H.mundo->t : 0; }

bool VL53L0X::init(bool) {
  if (falhaCai(xshutLigado, agoraS())) return false;
  tIni = agoraS(); caido = false;
  // o sensor recém-ligado responde no 0x29; o firmware liga um de cada vez pelo XSHUT, então o
  // último XSHUT que virou entrada diz qual sensor está respondendo. Sensor falho não liga.
  if (xshutLigado >= 0 && (H.tofFalho >> xshutLigado) & 1) return false;
  sinal = 0.25f; vcselPre = 14; vcselFinal = 10; orcamento = 33000; continuo = false;
  return true;
}

void VL53L0X::startContinuous(uint32_t) {
  continuo = true;
  pronta = false;
  proxima = (uint32_t)H.us + orcamento + (uint32_t)H.mundo->uniforme(0, 2000);
}

void VL53L0X::atualiza() {
  if (!continuo) return;
  int i = indiceToF(endereco);
  if (i < 0) return;
  while ((int32_t)((uint32_t)H.us - proxima) >= 0) {
    bool longo = sinal <= 0.15f || vcselPre >= 18;
    // limiar de sinal: preto fosco (refletância 0,05) some perto de 550 mm no modo padrão,
    // como medido na bancada (ALCANCE_PRETO_MM); o perfil de longo alcance enxerga ~30% mais
    // longe, com mais ruído e mais leitura falsa
    sim::PerfilToF pf = longo ? sim::PerfilToF{0.00165 / 1.7, 1.5, 0.008, 2000}
                              : sim::PerfilToF{0.00165, 1.0, 0.003, 1200};
    // -R: no tofMede, sinal = refletância x 0,01 / d², então K = 0,42 MCPS.m² vira 42 x sinal em MCPS, e a leitura
    // vale quando passa do limite do chip que o firmware escolheu (setSignalRateLimit)
    if (H.realista) pf.limiar = sinal / 42.0;
    double razao = 0;
    valor = (uint16_t)H.mundo->tofMede(TOF[i].x, TOF[i].y, TOF[i].ang, pf, nullptr, &razao);
    stChip = valor >= 8000 ? 4 : 11;
    // -D: o alvo no cone não volta nesta medida
    if (H.perdaFrac > 0 && valor < 8000 && H.mundo->uniforme(0, 1) < H.perdaFrac) { valor = 8190; razao = 0; stChip = 4; }
    // -B: onde a borda de baixo do cone pega o chão (uns 10 cm à frente da lente, no eixo do sensor)
    int chaoOnde = 0;                      // 0 preto, 1 faixa branca, 2 fora do dojô
    if (H.faixaBranca && H.chaoFrac > 0) {
      double wx, wy;
      H.mundo->nosso.paraMundo(TOF[i].x / 1000.0, TOF[i].y / 1000.0, wx, wy);
      double a = H.mundo->nosso.th + TOF[i].ang * M_PI / 180, px = wx + 0.10 * cos(a), py = wy + 0.10 * sin(a);
      double r = hypot(px, py);
      chaoOnde = r > sim::R_DOJO ? 2 : (r > sim::R_DOJO - sim::FAIXA ? 1 : 0);
    }
    if (H.realista && H.chaoFrac > 0 && valor >= 8000 && chaoOnde != 2 &&
        H.mundo->uniforme(0, 1) < (chaoOnde == 1 ? 0.9 : H.chaoFrac)) {
      // chão medido no robô: sinal de até chaoMax MCPS (tofcal vazio de 29/10: FC 0,46, FD 0,24, laterais e TE 0,46)
      const char* n = TOF[i].nome;
      double chaoMax = (!strcmp(n, "FD") ? 0.24 : 0.46) * H.chaoEscala;
      double s = H.mundo->uniforme(0.4, 1.0) * chaoMax * (chaoOnde == 1 ? 4.0 : 1.0);
      if (s >= sinal) {                    // abaixo do limite do chip o VL53L0X não dá distância
        int mu = 150, dp = 40;
        if (!strcmp(n, "LE") || !strcmp(n, "LD")) { mu = 60; dp = 16; }
        else if (!strcmp(n, "FE")) { mu = 308; dp = 92; }
        else if (!strcmp(n, "FC")) { mu = 361; dp = 104; }
        else if (!strcmp(n, "FD")) { mu = 111; dp = 44; }
        if (chaoOnde == 1) { mu = 100; dp = 15; }    // a faixa branca, onde o cone pega o chão
        int mm = (int)lround(mu + H.mundo->normal(dp));
        if (mm < 5) mm = 5;
        valor = (uint16_t)mm;
        razao = s / sinal;
        stChip = chaoOnde == 1 || H.mundo->uniforme(0, 1) >= 0.3 ? 11 : 6;
      }
    } else if (!H.realista && valor >= 8000 && H.chaoFrac > 0 && H.mundo->uniforme(0, 1) < H.chaoFrac) {
      // chão na borda de baixo do cone: retorno fraco, distância pulando em volta da de cada sensor
      int mu = 150, dp = 40;
      const char* n = TOF[i].nome;
      if (!strcmp(n, "LE") || !strcmp(n, "LD")) { mu = 60; dp = 16; }
      else if (!strcmp(n, "FE")) { mu = 308; dp = 92; }
      else if (!strcmp(n, "FC")) { mu = 361; dp = 104; }
      else if (!strcmp(n, "FD")) { mu = 111; dp = 44; }
      int mm = (int)lround(mu + H.mundo->normal(dp));
      if (mm < 5) mm = 5;
      valor = (uint16_t)mm;
      razao = H.mundo->uniforme(1.0, 1.6);
      stChip = H.mundo->uniforme(0, 1) < 0.3 ? 6 : 11;
    }
    // -j: chão firme no sensor; o chip fica com o retorno mais forte, e o alvo mais fraco que o chão some atrás dele
    if (H.chaoFirmeMm > 0 && H.chaoFirmeMcps >= sinal && naLista(H.chaoFirmeNomes, TOF[i].nome)) {
      double sAlvo = valor < 8000 ? razao * sinal : 0;
      if (sAlvo < H.chaoFirmeMcps) {
        int mm = H.chaoFirmeMm + (int)lround(H.mundo->uniforme(-H.chaoFirmeVar, H.chaoFirmeVar));
        valor = (uint16_t)(mm < 5 ? 5 : mm); razao = H.chaoFirmeMcps / sinal; stChip = 11;
      }
    }
    if (H.fioMm > 0 && !strcmp(TOF[i].nome, H.fioSensor) && H.mundo->uniforme(0, 1) < H.fioFrac) {
      int f = H.fioMm + (int)lround(H.mundo->uniforme(-H.fioVar, H.fioVar));
      if (f < (int)valor) { valor = (uint16_t)f; razao = 40; stChip = 11; }   // o fio fica entre o sensor e o resto
    }
    sinalMcps = (float)(razao * sinal);
    ambMcps = 0.02f;                       // sala à noite, só com lâmpada de LED
    pronta = true;
    proxima += orcamento + 1500;           // orçamento mais o tempo de troca de dados do chip
  }
}

void VL53L0X::writeReg(uint8_t reg, uint8_t) { if (reg == SYSTEM_INTERRUPT_CLEAR) pronta = false; last_status = 0; }

uint8_t VL53L0X::readReg(uint8_t reg) {
  int i = indiceToF(endereco);
  if (falhaCai(i, agoraS())) caido = true;
  last_status = ((i >= 0 && (H.tofFalho >> i) & 1) || caido) ? 2 : 0;    // 2: endereço sem resposta
  if (last_status) return 0;
  // identificação do chip (teste do I2C rápido). I2C_RUIM=N: acima de 100 kHz, uma leitura em cada N sai errada,
  // como num barramento com fio longo demais para o modo rápido
  if (reg == IDENTIFICATION_MODEL_ID) {
    static unsigned nId = 0;
    const char* v = getenv("I2C_RUIM");
    if (v && Wire.clock > 100000 && atoi(v) > 0 && ++nId % (unsigned)atoi(v) == 0) return 0x00;
    return 0xEE;
  }
  atualiza();
  if (reg == RESULT_INTERRUPT_STATUS) return (pronta && !falhaMudo(i, agoraS(), tIni)) ? 0x07 : 0x00;
  return 0;
}

uint16_t VL53L0X::readReg16Bit(uint8_t reg) {
  last_status = 0;
  atualiza();
  if (reg == RESULT_RANGE_STATUS + 10) return valor;
  return 0;
}

void VL53L0X::readMulti(uint8_t reg, uint8_t* dst, uint8_t count) {
  int i = indiceToF(endereco);
  if (falhaCai(i, agoraS())) caido = true;
  last_status = ((i >= 0 && (H.tofFalho >> i) & 1) || caido) ? 2 : 0;
  for (uint8_t k = 0; k < count; k++) dst[k] = 0;
  if (last_status) return;
  atualiza();
  if (reg != RESULT_RANGE_STATUS || count < 12) return;
  uint16_t s = (uint16_t)(sinalMcps * 128 > 65535 ? 65535 : sinalMcps * 128), a = (uint16_t)(ambMcps * 128);
  dst[0] = (uint8_t)(stChip << 3);
  dst[6] = s >> 8; dst[7] = s & 0xFF;
  dst[8] = a >> 8; dst[9] = a & 0xFF;
  dst[10] = valor >> 8; dst[11] = valor & 0xFF;
  if (falhaCongela(i, agoraS(), tIni)) {
    if (!congTem) { for (int k = 0; k < 12; k++) congBytes[k] = dst[k]; congTem = true; }
    else for (int k = 0; k < 12; k++) dst[k] = congBytes[k];
  }
}

uint16_t VL53L0X::readRangeContinuousMillimeters() {
  atualiza();
  pronta = false;
  return valor;
}
