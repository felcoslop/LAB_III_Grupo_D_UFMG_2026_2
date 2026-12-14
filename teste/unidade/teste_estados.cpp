// teste_estados.cpp
// Testes da máquina de estados junto com a cinemática, no computador. A percepção P é montada à
// mão em cada passo, como se fosse a foto dos sensores, e o teste confere o estado e o PWM que
// chega nos motores. O foco é a borda: ela precisa ganhar de qualquer outro estado na hora. Os
// testes do fim conferem as estratégias da chave DIP (Rush, Flank e Fan out), a fuga lateral, o
// ataque de ré e o contato segurado.
// Uso (uma linha só):
//   g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I . teste/unidade/teste_estados.cpp estados.cpp cinematica.cpp arena.cpp chave.cpp -o t
//   ./t
#include <cstdio>
#include <cstdlib>
#include "estados.h"
#include "percepcao.h"
#include "cinematica.h"
#include "telemetria.h"
#include "arena.h"
#include "chave.h"
#include "antitrava.h"

uint32_t relogio_us = 0;
Percepcao P;
static int16_t pwmE = 0, pwmD = 0;
void motores(int16_t esq, int16_t dir) { pwmE = esq; pwmD = dir; }
void motores_para() { motores(0, 0); }
static bool mostraLog = false;
size_t Saida::write(uint8_t c) { if (mostraLog) putchar(c); return 1; }
size_t Saida::write(const uint8_t* b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
Saida Log;

// chave DIP de mentira (bit 0 = DIP 1 ... bit 3 = DIP 4) e perfil dos sensores aplicado na hora
static uint8_t dip = 0;
int digitalRead(int pino) {
  const int pinos[4] = {PINO_DIP1, PINO_DIP2, PINO_DIP3, PINO_DIP4};
  for (int i = 0; i < 4; i++) if (pino == pinos[i]) return (dip >> i) & 1;
#ifdef PINO_DIP1_ALT
  if (pino == PINO_DIP1_ALT) return 0;            // segunda entrada da via 1 (GPIO 33), sem fio: pull-down
#endif
  return 1;
}
static bool perfilEscuro = false;
void tof_perfil(bool escuro) { perfilEscuro = escuro; }
bool tof_perfil_escuro() { return perfilEscuro; }
static bool trasRecente = false;
bool oponente_borda_tras_recente() { return trasRecente; }
void oponente_borda_frente(float, float, float) {}
void oponente_borda_frente_reta(float, float, float) {}
void oponente_borda_frente_apaga() {}

static int falhas = 0;
static void confere(bool ok, const char* oque, double valor) {
  printf("%s  %-66s %9.1f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}
// uma volta do loop a cada 2 ms, com a foto atual em P
static void passo(int ms = 2) {
  for (int t = 0; t < ms; t += 2) { relogio_us += 2000; P.t_ms = millis(); chave_atualiza(); estados_passo(); P.start = false; }
}
static void semBorda() { P.borda = Borda{}; }
// Saída para dentro depois da fuga (BORDA_SAIDA_MM): o AVANCO_BORDA reto, sem borda, até a BUSCA
static void passaSaida() { uint32_t t0 = millis(); while (estado_atual() == AVANCO_BORDA && millis() - t0 < 1500) passo(); }
// sensores de borda no branco, com a máscara montada a partir da tabela BORDA do config.h
static void borda(bool fe, bool fd, bool te, bool td) {
  P.borda = Borda{};
  for (uint8_t i = 0; i < N_BORDA; i++) {
    bool b = BORDA[i].frente ? (BORDA[i].lado < 0 ? fe : fd) : (BORDA[i].lado < 0 ? te : td);
    if (b) P.borda.mascara |= (1u << i);
  }
  P.borda.cru = P.borda.mascara;
  P.borda.detectada = P.borda.mascara != 0;
  P.borda.frente = fe || fd; P.borda.tras = te || td;
  bool esq = fe || te, dir = fd || td;
  P.borda.lado = (esq && dir) ? 0 : esq ? -1 : dir ? 1 : 0;
}
static void bordaFrente(int8_t lado) { borda(lado <= 0, lado >= 0, false, false); }
static void bordaTras(int8_t lado)   { borda(false, false, lado <= 0, lado >= 0); }
// oponente visto no ângulo ang, com a face a dist mm do sensor (centro a dist + 76 mm)
static void oponente(bool visto, float ang, float dist = 300) {
  P.op.visto = visto; P.op.angulo = ang; P.op.centrado = visto && fabsf(ang) <= CENTRO_DEG;
  P.op.dist_mm = visto ? (int16_t)dist : -1;
  P.op.existe = visto ? 1.0f : 0.0f;
  P.op.aproximacao = 0; P.op.contato = false;
  P.rumo.modo = visto ? (P.op.centrado ? RUMO_ATACAR : RUMO_MIRAR) : RUMO_PROCURAR;
  P.rumo.angulo = visto ? ang : 90;
  P.rumo.dist_mm = visto ? dist + 76 : 0;
}
// começa a luta: start, contagem de 5 s e entrada na BUSCA
static void luta() {
  estados_parar(); semBorda(); oponente(false, 0);
  P.arena = Arena{};
  passo(40);                                     // a chave DIP passa pelo filtro de 30 ms
  P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
  P.arena = Arena{};                             // sem localização confiável, a não ser que o teste diga
}
// a luta já passou da trava da largada (LARGADA_SEM_RE_MS): ataque de ré, ré da DESTRAVA e manobras liberados
static void lutaSemTrava() {
  luta();
  passo(LARGADA_SEM_RE_MS + 10);
  P.arena = Arena{};
}

int main() {
  memset(&P, 0, sizeof(P));
  cinematica_init(); estados_init(); chave_init(); arena_init();
#if ANTI_TRAVA
  confere(ANTI_TRAVA_MANOBRA == MT_RECUA, "de fabrica, o empurrao travado sai com a recua (manobra 6)", ANTI_TRAVA_MANOBRA);
  antitrava_define(MT_NENHUMA);                  // os testes de cada manobra escolhem a deles
  estados_arrancada(false);                      // a arrancada do Rush tem o bloco dela, mais abaixo
  estados_rush_frente(false);                    // a largada do Rush pela frente também
  estados_flanco_linha(false);                   // a abertura do Flank até a linha também
#endif
  estados_procura_largada(false);                // e a procura em pulsos da largada do Fan out (bloco dela, mais abaixo)

  luta();
  confere(estado_atual() == BUSCA, "start + 5 s: entra na BUSCA", estado_atual());
  passo(300);
  confere(pwmE < 0 && pwmD > 0, "BUSCA sem pista: gira no eixo para a esquerda (rumo +90)", pwmD);

  // MIRA: oponente a 30 graus na esquerda faz curva para a esquerda (roda direita mais rápida)
  oponente(true, 30); passo(300);
  confere(estado_atual() == MIRA, "oponente a 30 graus: MIRA", estado_atual());
  confere(pwmD > pwmE && pwmD > 0, "MIRA a +30: roda direita mais rapida (curva para a esquerda)", pwmD - pwmE);
  confere(cinematica_v_mms() > 50, "MIRA a +30: o robo tambem avanca (curva, nao giro no eixo)", cinematica_v_mms());
  // oponente a 70 graus na direita: giro no eixo para a direita
  oponente(true, -70); passo(300);
  confere(pwmE > 0 && pwmD < 0 && fabsf(cinematica_v_mms()) < 20, "MIRA a -70: giro no eixo para a direita", cinematica_w_dps());

  // ATAQUE: centrado, velocidade máxima
  oponente(true, 2); passo(400);
  confere(estado_atual() == ATAQUE, "oponente centrado: ATAQUE", estado_atual());
  confere(pwmE > 230 && pwmD > 230, "ATAQUE: as duas rodas perto do maximo", pwmE);

  // borda na frente em pleno ataque: RECUO com tensão toda para trás na mesma volta
  bordaFrente(-1); passo();
  confere(estado_atual() == RECUO, "ATAQUE + borda na frente: RECUO na mesma volta", estado_atual());
  confere(pwmE == -255 && pwmD == -255, "RECUO: PWM -255 nas duas rodas ja na primeira volta", pwmE);
  // a borda continua enquanto houver branco, e o oponente centrado não tira o robô do RECUO
  passo(100);
  confere(estado_atual() == RECUO && pwmE == -255, "RECUO continua enquanto a frente ve branco (mesmo com oponente)", pwmE);
  // o branco some: a ré continua por RECUO_MIN_MM (cinemática) e só então GIRO_BORDA para a direita (borda na esquerda)
  semBorda(); oponente(false, 0); passo(8);
  confere(estado_atual() == RECUO, "branco sumiu: RECUO continua (re minima)", estado_atual());
  {
    // a entrada no GIRO_BORDA zera a odometria: a ré é medida até a última volta do RECUO
    float d0 = cinematica_dist(), dAnt = d0; uint32_t tr = millis();
    while (estado_atual() == RECUO && millis() - tr < 600) { dAnt = cinematica_dist(); passo(); }
    float re = d0 - dAnt;
    confere(estado_atual() == GIRO_BORDA, "re minima cumprida: GIRO_BORDA", estado_atual());
    confere(re >= RECUO_MIN_MM - 15 && re < RECUO_MIN_MM + 40, "re depois do branco perto de RECUO_MIN_MM (mm)", re);
  }
  passo(100);
  confere(pwmE > 0 && pwmD < 0, "GIRO_BORDA com a borda na esquerda: gira para a direita", pwmE);
  // borda volta na frente no meio do giro: RECUO de novo (a borda é vigiada no giro)
  bordaFrente(+1); passo();
  confere(estado_atual() == RECUO, "borda de novo no meio do GIRO_BORDA: volta ao RECUO", estado_atual());
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 600) passo(); }
  passo(20);
  // giro termina pelo ângulo estimado (135 graus), e não por tempo fixo
  uint32_t t0 = millis();
  while (estado_atual() == GIRO_BORDA && millis() - t0 < 2000) passo();
  // o comando para 10 graus antes do alvo, porque a roda ainda gira um pouco no atraso do motor
  confere(fabsf(cinematica_giro()) >= ANG_GIRO_BORDA - 11 && fabsf(cinematica_giro()) < 180, "giro de recuperacao com cerca de 135 graus estimados", fabsf(cinematica_giro()));
  confere(millis() - t0 < T_GIRO_BORDA_MAX_MS, "giro acaba pelo angulo, antes do tempo de seguranca", millis() - t0);
#if BORDA_SAIDA_MM > 0
  // saída para dentro (pedido do Felipe, 10/11): giro feito sem o oponente à vista, e o robô avança reto BORDA_SAIDA_MM
  // antes de procurar, para a busca não começar colada na faixa
  confere(estado_atual() == AVANCO_BORDA, "GIRO_BORDA termina sem oponente: avanco para dentro (AVANCO_BORDA)", estado_atual());
  {
    float d0 = cinematica_dist(), g0s = cinematica_giro();
    uint32_t ts = millis();
    passo(150);
    confere(estado_atual() == AVANCO_BORDA && pwmE > 0 && pwmD > 0, "saida para dentro: as duas rodas para a frente", pwmE);
    confere(cinematica_v_mms() > 30, "saida para dentro: nunca de re", cinematica_v_mms());
    passaSaida();
    float d = cinematica_dist() - d0;
    confere(estado_atual() == BUSCA, "saida para dentro feita: BUSCA", estado_atual());
    confere(d >= BORDA_SAIDA_MM - 5 && d < BORDA_SAIDA_MM + 60, "saida para dentro: avanco de BORDA_SAIDA_MM pela cinematica (mm)", d);
    confere(millis() - ts < T_BORDA_SAIDA_MAX_MS, "saida para dentro acaba pela distancia, antes do tempo de seguranca", millis() - ts);
    confere(fabsf(cinematica_giro() - g0s) < 25, "saida para dentro: reto, sem giro (graus)", cinematica_giro() - g0s);
  }
  // oponente visto no meio da saída: decisão normal na hora; borda da frente no meio dela: fuga normal (RECUO)
  luta(); bordaFrente(-1); passo(40); semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 600) passo(); }
  { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
  passo(60);
  confere(estado_atual() == AVANCO_BORDA, "saida para dentro (de novo): AVANCO_BORDA", estado_atual());
  oponente(true, 30, 300); passo(10);
  confere(estado_atual() == MIRA, "saida para dentro com o oponente visto a 30 graus: MIRA na hora", estado_atual());
  oponente(false, 0);
  luta(); bordaFrente(-1); passo(40); semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 600) passo(); }
  { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
  passo(60);
  bordaFrente(1); passo(6);
  confere(estado_atual() == RECUO, "saida para dentro com a frente no branco: fuga normal (RECUO)", estado_atual());
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 600) passo(); }
  { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
  passaSaida();
#endif
  confere(estado_atual() == BUSCA, "fuga da borda sem oponente: termina na BUSCA", estado_atual());

  // empurrão por trás: AVANCO_BORDA com tensão toda para a frente
  bordaTras(0); passo();
  confere(estado_atual() == AVANCO_BORDA && pwmE == 255 && pwmD == 255, "borda atras: AVANCO_BORDA com PWM 255 na hora", pwmE);
  semBorda(); passo(20);
#if BORDA_SAIDA_MM > 0
  confere(estado_atual() == AVANCO_BORDA && pwmE > 0 && pwmD > 0, "branco atras sumiu: o avanco continua para dentro", estado_atual());
  passaSaida();
#endif
  confere(estado_atual() == BUSCA, "branco atras sumiu: volta para a BUSCA", estado_atual());

  // frente e trás juntas (robô de lado na linha): GIRO_BORDA direto e fica nele
  bordaFrente(0); P.borda.tras = true; passo(10);
  confere(estado_atual() == GIRO_BORDA, "borda na frente e atras: GIRO_BORDA", estado_atual());

  // comando mov em ESPERA: anda e para sozinho; borda interrompe na hora
  estados_parar(); semBorda(); passo(400);
  estados_teste_mov(300, 0, 500); passo(250);
  confere(pwmE > 0 && pwmD > 0, "mov 300 0 500: as duas rodas para a frente", pwmE);
  passo(300);
  confere(pwmE == 0 && pwmD == 0, "mov: para sozinho no fim do tempo", pwmE);
  // com o controle remoto mexendo as rodas (e até START_ANDANDO_FOLGA_MS depois), o aperto que larga vira o longo
  // (percepcao.cpp): o ruído dos motores no fio do botão não larga a luta nem derruba o rádio (12/12)
  estados_parar(); semBorda(); passo(START_ANDANDO_FOLGA_MS + 50);
  confere(!estados_rodas_no_controle(P.t_ms), "parado na ESPERA: aperto curto do botao vale (60 ms)", 0);
  estados_teste_mov(300, 0, 400); passo(100);
  confere(estados_rodas_no_controle(P.t_ms), "controle remoto andando: o botao pede o aperto longo (250 ms)", 1);
  passo(400 + START_ANDANDO_FOLGA_MS / 2);
  confere(estados_rodas_no_controle(P.t_ms), "logo depois do controle parar: ainda o aperto longo", 1);
  passo(START_ANDANDO_FOLGA_MS);
  confere(!estados_rodas_no_controle(P.t_ms), "START_ANDANDO_FOLGA_MS depois: o aperto curto volta a valer", 0);

  // controle remoto (mov com a flag quieto, 13/12): a troca seca de frente e ré em velocidade máxima não põe tensão de
  // ré com o robô ainda andando para a frente (a corrente da inversão derrubava a tensão e reiniciava o ESP32): o comando
  // freia até zero, espera CTRL_PAUSA_MS e só então inverte. O mov do terminal (sem a flag) segue como antes.
  {
    const uint8_t RC = TESTE_IGNORA_BORDA | TESTE_QUIETO;
    auto frente = [&](int ms) { for (int i = 0; i < ms; i += 100) { estados_teste_mov(480, 0, 300, RC); passo(100); } };
    // volta: ms até a primeira tensão de ré numa roda, e quantos ms as duas ficaram sem tensão antes disso
    auto re = [&](int& zeros) {
      int tRe = -1; zeros = 0;
      for (int ms = 0; ms < 1200; ms += 2) {
        if (ms % 100 == 0) estados_teste_mov(-480, 0, 300, RC);
        passo(2);
        if (tRe < 0 && (pwmE < 0 || pwmD < 0)) tRe = ms;
        if (tRe < 0 && pwmE == 0 && pwmD == 0) zeros += 2;
      }
      return tRe;
    };
    estados_parar(); semBorda(); passo(1500);
    frente(1200);
    confere(pwmE > 150 && pwmD > 150, "controle remoto a 480 mm/s: as duas rodas para a frente", pwmE);
    int zeros = 0;
    const int tRe = re(zeros);
    const int esperado = (int)(480.0f / CTRL_FREIO_MMS2 * 1000.0f) + CTRL_PAUSA_MS;
    confere(tRe >= esperado - 20, "frente para re de uma vez: a tensao de re so vem depois de frear ate zero e da pausa", tRe);
    confere(zeros >= CTRL_PAUSA_MS - 10, "as rodas ficam sem tensao na pausa antes de inverter", zeros);
    confere(pwmE < -100 && pwmD < -100, "depois da pausa, as duas rodas para tras", pwmE);
    // soltar a frente (o mov 0 0 60 do controle) e apertar a ré logo depois: a ré também espera o robô parar
    estados_parar(); passo(1500);
    frente(1200);
    estados_teste_mov(0, 0, 60, RC); passo(80);
    const int tRe2 = re(zeros);
    confere(tRe2 >= 200, "soltar a frente e apertar a re logo depois: a re espera o robo parar", tRe2);
    // giro no lugar de um lado para o outro (joystick de direção): a roda que girava para trás não recebe tensão para a
    // frente antes da pausa
    estados_parar(); passo(1500);
    for (int i = 0; i < 10; i++) { estados_teste_mov(0, 220, 300, RC); passo(100); }
    confere(pwmE < 0 && pwmD > 0, "giro para a esquerda: roda esquerda para tras e direita para a frente", pwmE);
    int tTroca = -1;
    for (int ms = 0; ms < 1200; ms += 2) {
      if (ms % 100 == 0) estados_teste_mov(0, -220, 300, RC);
      passo(2);
      if (tTroca < 0 && (pwmE > 0 || pwmD < 0)) tTroca = ms;
    }
    confere(tTroca >= CTRL_PAUSA_MS, "giro de um lado para o outro: a roda so inverte depois de parar e da pausa", tTroca);
    confere(pwmE > 0 && pwmD < 0, "depois, giro para a direita", pwmE);
    estados_parar(); passo(1500);
  }
  estados_teste_mov(300, 0, 2000); passo(100); bordaFrente(0); passo();
  confere(pwmE == 0 && pwmD == 0, "mov: borda vista para o teste na hora", pwmE);

  // comando pwm: PWM direto em cada roda, sem cinemática, e parada no fim do tempo
  estados_parar(); semBorda(); passo(100);
  estados_teste_pwm(40, -100, 300); passo(100);
  confere(pwmE == 102 && pwmD == -255, "pwm 40 -100 300: PWM 102 na esquerda e -255 na direita", pwmE);
  confere(estados_teste_ativo(), "pwm: teste ativo durante o tempo pedido", estados_teste_ativo());
  passo(250);
  confere(pwmE == 0 && pwmD == 0 && !estados_teste_ativo(), "pwm: para sozinho no fim do tempo", pwmE);

  // ===================== estratégias, fugas novas e contato =====================
  // borda em um lado inteiro (frente e trás na esquerda): curva para dentro, roda direita parada
  luta();
  borda(true, false, true, false); passo();
  confere(estado_atual() == SAIDA_LATERAL, "borda na lateral esquerda: SAIDA_LATERAL", estado_atual());
  confere(pwmE == 255 && abs(pwmD) <= 5, "SAIDA_LATERAL: roda esquerda no maximo e direita parada", pwmD);
  semBorda(); passo(20);
  confere(estado_atual() == GIRO_BORDA || estado_atual() == BUSCA, "lateral livre: segue para o giro de recuperacao", estado_atual());

  // borda de trás nunca vira giro para trás: AVANCO_BORDA e depois BUSCA
  luta(); bordaTras(0); passo(4);
  confere(estado_atual() == AVANCO_BORDA, "borda atras: AVANCO_BORDA (nunca giro para tras)", estado_atual());
  semBorda(); passo(20);
  passaSaida();
  confere(estado_atual() == BUSCA, "fim do AVANCO_BORDA: BUSCA, ja de frente para dentro", estado_atual());

  // giro da borda para o centro do dojô quando a localização é confiável
  luta(); oponente(false, 0); bordaFrente(0); passo(4);
  P.arena = Arena{}; P.arena.valida = P.arena.confiavel = true; P.arena.ang = 100; P.arena.dist = 260; P.arena.sigma = 20;
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 600) passo(); }
  confere(estado_atual() == GIRO_BORDA, "recuo terminado (re minima): GIRO_BORDA", estado_atual());
  passo(60);
  confere(pwmD > 0 && pwmE < 0, "GIRO_BORDA com o centro a +100 graus: gira para a esquerda", pwmD);

  // volta ao centro na busca, com a localização confiável e o robô longe do meio
  luta(); P.arena = Arena{}; P.arena.valida = P.arena.confiavel = true; P.arena.ang = 0; P.arena.dist = 280; P.arena.sigma = 20;
  passo(300);
  confere(estado_atual() == BUSCA && pwmE > 50 && pwmD > 50, "BUSCA longe do centro: anda para o centro", pwmE);

  // antes do contato: o oponente some por um instante e o ataque segue reto por ATAQUE_SEGURA_MS, sem virar
  luta(); oponente(true, 2, 300); passo(100);
  confere(estado_atual() == ATAQUE, "oponente centrado a 30 cm: ATAQUE", estado_atual());
  oponente(false, 0); P.rumo.modo = RUMO_PROVAVEL; P.rumo.angulo = 40; passo(ATAQUE_SEGURA_MS - 60);
  confere(estado_atual() == ATAQUE && pwmE > 200 && abs(pwmE - pwmD) < 20, "oponente sumiu antes do contato: ataque reto por ATAQUE_SEGURA_MS", pwmE - pwmD);
  oponente(true, 1, 260); passo(20);
  confere(estado_atual() == ATAQUE, "oponente de volta na frente: o ataque continua", estado_atual());
  oponente(false, 0); passo(ATAQUE_SEGURA_MS + 40);
  confere(estado_atual() == BUSCA, "oponente sumido mais que ATAQUE_SEGURA_MS: BUSCA", estado_atual());
  // oponente fora do centro: mira só depois de ATAQUE_ABERTO_MS seguidos, ou na hora se estiver aberto demais
  luta(); oponente(true, 2, 300); passo(100);
  oponente(true, 20, 280); passo(ATAQUE_ABERTO_MS / 2);
  confere(estado_atual() == ATAQUE, "leitura solta a 20 graus no ataque: segue o ataque", estado_atual());
  oponente(true, 2, 270); passo(20); oponente(true, 20, 260); passo(ATAQUE_ABERTO_MS + 20);
  confere(estado_atual() == MIRA, "oponente a 20 graus por mais de ATAQUE_ABERTO_MS: MIRA", estado_atual());
  luta(); oponente(true, 2, 300); passo(100);
  oponente(true, ATAQUE_ABERTO_DEG + 15, 250); passo(4);
  confere(estado_atual() == MIRA, "oponente aberto demais no ataque: MIRA na hora", estado_atual());

  // contato segurado: o ToF perde o alvo colado na frente, e o empurrão continua
  luta(); oponente(true, 0, 30); passo(100);
  confere(estado_atual() == ATAQUE, "oponente colado e centrado: ATAQUE", estado_atual());
  oponente(false, 0); P.op.contato = true; passo(200);
  confere(estado_atual() == ATAQUE && pwmE > 200, "sem leitura mas em contato: o ATAQUE continua", pwmE);
  P.op.contato = false; passo(4);
  confere(estado_atual() == ATAQUE && pwmE > 200, "contato acabou: o empurrão segue até a borda por EMPURRA_SEGURA_MS", pwmE);
  passo(EMPURRA_SEGURA_MS);
  confere(estado_atual() == BUSCA, "depois de EMPURRA_SEGURA_MS sem contato e nada visto: BUSCA", estado_atual());

#if FRENTE_LIVRE_MS > 0
  // empurrão às cegas com a frente livre (o oponente caiu do dojô): recuo da borda, em vez de seguir empurrando
  lutaSemTrava(); oponente(true, 2, 20); P.op.contato = true; passo(100);
  oponente(false, 0); P.op.contato = false; P.op.frente_livre = false; passo(60);
  confere(estado_atual() == ATAQUE && pwmE > 200, "empurrao as cegas sem a frente livre: continua empurrando", pwmE);
  P.op.contato = true; P.op.frente_livre = true; passo(4);   // o contato ainda segurado não segura o empurrão
  confere(estado_atual() == RECUO, "empurrao as cegas com a frente livre (oponente caiu), contato segurado: RECUO", estado_atual());
  P.op.contato = false;
  P.op.frente_livre = false; passo(600);
  luta(); oponente(true, 2, 20); P.op.contato = true; passo(100);
  oponente(false, 0); P.op.contato = false; P.op.frente_livre = true; passo(4);
  confere(estado_atual() == BUSCA && !(pwmE < 0 && pwmD < 0), "frente livre na trava da largada: para, sem re", estado_atual());
  P.op.frente_livre = false;
#endif

  // ataque de ré com o oponente colado atrás (7 sensores)
  lutaSemTrava(); oponente(true, 176, 100); passo(100);
  confere(estado_atual() == ATAQUE_RE, "oponente colado atras: ATAQUE_RE", estado_atual());
  confere(pwmE < -200 && pwmD < -200, "ATAQUE_RE: as duas rodas para tras", pwmE);
  oponente(true, 120, 300); passo(10);
  confere(estado_atual() == MIRA, "oponente saiu de tras: volta a MIRA", estado_atual());
  // oponente colado atrás a 140 graus (TE e TD virados 20 graus para fora): com o centro dele a até DIST_RE_PERTO_MM, a
  // tolerância sobe para ANG_RE_PERTO_DEG e o robô bate de ré sem girar; mais longe, a 140 graus, ele gira (MIRA)
  uint16_t mTras = 0;
  for (uint8_t i = 0; i < N_TOF; i++) if (abs(TOF[i].ang) >= 140) mTras |= (1u << i);
  if (__builtin_popcount(mTras) >= 2) {           // com 7 ToF ou com o 5t (os dois de trás)
    lutaSemTrava(); oponente(true, 140, 100); P.op.mascara = mTras; passo(80);
    confere(estado_atual() == ATAQUE_RE, "oponente colado a 140 graus nos dois de tras: ATAQUE_RE (tolerancia maior)", estado_atual());
    confere(pwmE + pwmD < -150, "ATAQUE_RE colado a 140 graus: re, corrigindo o giro para a traseira", pwmE + pwmD);
  }
  lutaSemTrava(); oponente(true, 140, 300); passo(40);
  confere(estado_atual() == MIRA, "oponente a 140 graus e longe: MIRA (gira para ele)", estado_atual());
  lutaSemTrava(); oponente(true, 140, 100); P.op.mascara = mTras & (mTras - 1); passo(40);  // um só (ou nenhum)
  confere(estado_atual() == MIRA, "oponente a 140 graus visto so por um ToF de tras: MIRA", estado_atual());
  P.op.mascara = 0;
  // 02/12 (competição): oponente atrás e um pouco para um lado. O robô dava uma batidinha de ré, a lente de trás ficava cega
  // com ele encostado e o robô saía girando. Depois do encosto, a ré segue com tudo por EMPURRA_SEGURA_MS sem ver nada.
  if (__builtin_popcount(mTras) >= 2) {
    uint16_t umTras = mTras & (~mTras + 1);       // só o ToF de trás de um lado
    lutaSemTrava(); oponente(true, 150, 140); P.op.mascara = umTras; passo(60);
    confere(estado_atual() == ATAQUE_RE, "oponente atras e 30 graus para um lado: ATAQUE_RE", estado_atual());
    oponente(true, 152, 40); P.op.mascara = umTras; passo(20);           // encostou
    oponente(false, 0); P.op.mascara = 0; passo(900);                     // lente cega, nada visto por 0,9 s
    confere(estado_atual() == ATAQUE_RE && pwmE < -200 && pwmD < -200, "encostado atras e cego por 0,9 s: re com tudo, sem girar", pwmE + pwmD);
    passo(EMPURRA_SEGURA_MS);
    confere(estado_atual() == BUSCA, "sem encostar de novo por EMPURRA_SEGURA_MS: BUSCA", estado_atual());
    // encostado de lado, a 45 graus da traseira: com o ToF colado a tolerância vale como a dos dois de trás
    lutaSemTrava(); oponente(true, 135, 60); P.op.mascara = umTras; P.op.colados = umTras; passo(40);
    confere(estado_atual() == ATAQUE_RE, "colado num ToF de tras a 45 graus da traseira: ATAQUE_RE", estado_atual());
    // no empurrão o oponente escorrega até 55 graus da traseira: continua de ré
    oponente(true, 125, 60); P.op.mascara = umTras; passo(100);
    confere(estado_atual() == ATAQUE_RE && pwmE + pwmD < -300, "empurrando de re, oponente escorrega a 55 graus: segue de re", pwmE + pwmD);
    // ele aparece claramente na frente: o empurrão de ré acaba
    P.op.colados = 0; oponente(true, 20, 250); passo(20);
    confere(estado_atual() != ATAQUE_RE, "oponente claramente na frente: sai do ATAQUE_RE", estado_atual());
    // a borda de trás no meio da ré encerra o empurrão (fuga)
    lutaSemTrava(); oponente(true, 176, 40); P.op.mascara = mTras; passo(40);
    oponente(false, 0); P.op.mascara = 0; bordaTras(0); passo(6);
    confere(estado_atual() != ATAQUE_RE && !(pwmE < 0 && pwmD < 0), "borda de tras no empurrao de re: fuga, sem re", estado_atual());
    semBorda(); passo(400);
    P.op.mascara = 0; P.op.colados = 0;
  }

#if RUSH_FRENTE
  {
    // Procura da largada em pulsos (02/12), no Rush e no Fan out: sem o oponente, só gira no eixo, em pulsos com pausas
    // em que os ToF medem parados, até PROCURA_VARRE_DEG para cada lado da linha de largada, sem sair do lugar
    estados_rush_frente(true); estados_arrancada(false);
    oponente(false, 0); dip = 0; luta();
    const float ref = cinematica_giro(), d0 = cinematica_dist();
    float relMin = 0, relMax = 0; bool parado = true, busca = true; int pausas = 0; bool girando = false;
    for (int k = 0; k < 3000; k++) {
      passo(2);
      float rel = cinematica_giro() - ref;
      if (rel > relMax) relMax = rel;
      if (rel < relMin) relMin = rel;
      if (pwmE * pwmD > 0) parado = false;       // as duas rodas no mesmo sentido: andando
      if (estado_atual() != BUSCA) busca = false;
      bool g = pwmE != 0 || pwmD != 0;
      if (girando && !g) pausas++;
      girando = g;
    }
    confere(busca, "procura da largada sem oponente: fica na BUSCA por 6 s", estado_atual());
    confere(parado && fabsf(cinematica_dist() - d0) < 15, "procura da largada: so gira no eixo, nao sai do lugar (mm)", cinematica_dist() - d0);
    confere(pausas >= 10, "procura da largada: pulsos separados por pausas", pausas);
    confere(relMax >= PROCURA_VARRE_DEG - 5 && relMax <= PROCURA_VARRE_DEG + 30 && relMin <= -(PROCURA_VARRE_DEG - 5) && relMin >= -(PROCURA_VARRE_DEG + 30),
            "procura da largada: varredura de PROCURA_VARRE_DEG para cada lado da linha de largada (graus)", relMax - relMin);
    // oponente no ponto cego, a 55 graus: pulsos de acerto parados até ele ficar reto na frente, e então o ataque do Rush
    oponente(false, 0); luta();
    float g0 = cinematica_giro(); parado = true; int k = 0;
    for (; k < 2000 && estado_atual() == BUSCA; k++) {
      oponente(true, 55 - (cinematica_giro() - g0), 300);
      passo(2);
      if (pwmE * pwmD > 0) parado = false;
    }
    confere(estado_atual() == ATAQUE && parado && fabsf(55 - (cinematica_giro() - g0)) <= PROCURA_TOL_DEG + 3,
            "Rush: oponente a 55 graus, alinha em pulsos sem andar e entao ataca (graus que sobraram)", 55 - (cinematica_giro() - g0));
    // oponente já reto na frente na largada: ataque direto
    estados_parar(); semBorda(); oponente(true, 2, 300); P.arena = Arena{}; passo(40);
    P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 6); P.arena = Arena{};
    confere(estado_atual() == ATAQUE, "Rush: oponente centrado na largada, ataque direto (sem pulso nenhum)", estado_atual());
    // encostado na frente: ataque na hora, sem terminar o alinhamento
    oponente(false, 0); luta(); oponente(true, 20, 60); passo(6);
    confere(estado_atual() == ATAQUE, "procura da largada: oponente a 6 cm na frente, ataque na hora", estado_atual());
    // Fan out: alinha em pulsos e só então o zigue-zague, com a linha até ele
    estados_procura_largada(true);
    oponente(false, 0); dip = 4; luta();
    confere(estado_atual() == BUSCA, "Fan out: a luta comeca na procura em pulsos", estado_atual());
    g0 = cinematica_giro(); parado = true;
    for (k = 0; k < 2000 && estado_atual() == BUSCA; k++) {
      oponente(true, -40 - (cinematica_giro() - g0), 400);
      passo(2);
      if (pwmE * pwmD > 0) parado = false;
    }
    confere(estado_atual() == LEQUE && parado && fabsf(-40 - (cinematica_giro() - g0)) <= PROCURA_TOL_DEG + 3,
            "Fan out: oponente a 40 graus, alinha sem andar e entao o zigue-zague (graus que sobraram)", -40 - (cinematica_giro() - g0));
    estados_procura_largada(false);
    // ToF de trás: não contam na contagem e por TRAS_IGNORA_*_MS da luta (3 s no Rush e no Fan out, 1,5 s no Flank)
    dip = 0; oponente(false, 0); luta();
    passo(TRAS_IGNORA_LARGADA_MS - 200);
    confere(estados_ignora_tras(), "Rush: ToF de tras ignorados ate 3 s de luta", 0);
    passo(400);
    confere(!estados_ignora_tras(), "Rush: depois de 3 s, os ToF de tras contam de novo", 0);
    estados_rush_frente(false); estados_flanco_linha(false);
    dip = 2; oponente(false, 0); luta();
    passo(TRAS_IGNORA_FLANK_MS - 200);
    confere(estados_ignora_tras(), "Flank: ToF de tras ignorados ate 1,5 s", 0);
    passo(400);
    confere(!estados_ignora_tras(), "Flank: depois de 1,5 s, contam de novo", 0);
    estados_parar(); passo(10);
    confere(!estados_ignora_tras(), "na ESPERA os ToF de tras contam", 0);
    dip = 0; oponente(false, 0);
  }
#endif
#if 1
  // arrancada do Rush: reto com tudo na largada, sem girar com leitura solta de lado e sem parar para procurar
  estados_arrancada(true);
  dip = 0; luta();
  confere(estado_atual() == ATAQUE && estados_em_arrancada(), "Rush com a arrancada ligada: arrancada na largada, mesmo sem ver o oponente", estado_atual());
  passo(100);
  confere(pwmE > 200 && pwmD > 200 && abs(pwmE - pwmD) < 10, "arrancada: reto com tudo, sem giro", pwmE - pwmD);
#if RUSH_LIVRE_MM > 0
  {
    // sem ver o oponente, depois de RUSH_LIVRE_MM a arrancada segue reta na fração RUSH_VEL_FIM, para parar na faixa
    estados_arrancada(true); dip = 0; luta(); float d0 = cinematica_dist(); int k = 0;
    while (cinematica_dist() - d0 < RUSH_LIVRE_MM - 30 && k < 2000) { passo(2); k++; }
    confere(estado_atual() == ATAQUE && estados_em_arrancada() && pwmE > 200, "arrancada sem oponente: com tudo antes de RUSH_LIVRE_MM", pwmE);
    passo(200);
    confere(estado_atual() == ATAQUE && estados_em_arrancada() && pwmE < 200 && pwmE > 60 && abs(pwmE - pwmD) < 10,
            "arrancada sem oponente depois de RUSH_LIVRE_MM: reta mais devagar, para parar na faixa", pwmE);
    oponente(true, 2, 300); passo(60);
    confere(pwmE > 200, "arrancada com o oponente visto: com tudo de novo", pwmE);
    oponente(false, 0); estados_arrancada(true); dip = 0; luta();
  }
#endif
  oponente(true, 70, 300); passo(RUSH_CONFIRMA_MS / 2);
  confere(estado_atual() == ATAQUE && estados_em_arrancada() && abs(pwmE - pwmD) < 10, "arrancada: oponente de lado por pouco tempo nao vira giro", pwmE - pwmD);
  oponente(false, 0); passo(40);
  confere(estados_em_arrancada() && pwmE > 200 && pwmD > 200, "arrancada: oponente sumido, continua reto (nao para para procurar)", pwmE);
  oponente(true, 70, 300); passo(RUSH_CONFIRMA_MS + 40);
  confere(estado_atual() == MIRA && !estados_em_arrancada(), "arrancada: oponente confirmado de lado por RUSH_CONFIRMA_MS: MIRA", estado_atual());
  luta(); passo(100); oponente(true, 2, 20); P.op.contato = true; passo(10);
  confere(estado_atual() == ATAQUE && !estados_em_arrancada() && pwmE > 200, "arrancada: contato vira o empurrao normal", pwmE);
  P.op.contato = false;
  luta(); passo(200); bordaFrente(0); passo(4);
  confere(estado_atual() == RECUO && !estados_em_arrancada(), "arrancada: borda na frente, fuga normal (RECUO)", estado_atual());
  semBorda(); passo(600);
  confere(!estados_em_arrancada(), "depois da fuga da borda, a luta segue normal (sem arrancada)", estados_em_arrancada());
  luta(); passo(RUSH_ARRANCADA_MAX_MS + 20);
  confere(estado_atual() == BUSCA && !estados_em_arrancada(), "arrancada: tempo maximo sem achar nada, BUSCA", estado_atual());
  dip = 0x02; luta();
  confere(!estados_em_arrancada(), "Flank: sem arrancada", estados_em_arrancada());
  dip = 0; estados_arrancada(false);
#endif

#if LARGADA_SEM_RE_MS > 0
  // trava da largada: nos primeiros LARGADA_SEM_RE_MS o robô só vai para a frente ou gira parado, nunca de ré
  luta(); oponente(true, 176, 100); passo(100);
  confere(estado_atual() != ATAQUE_RE && !(pwmE < 0 && pwmD < 0), "trava da largada: oponente colado atras nao vira ATAQUE_RE", estado_atual());
  oponente(true, 70, 300); passo(60);
  confere(estado_atual() == MIRA && ((pwmE > 0 && pwmD < 0) || (pwmE < 0 && pwmD > 0)), "trava da largada: giro parado para alinhar com o oponente a 70 graus", pwmD - pwmE);
  oponente(true, 176, 100); passo(LARGADA_SEM_RE_MS);
  confere(estado_atual() == ATAQUE_RE, "fim da trava da largada: oponente colado atras vira ATAQUE_RE", estado_atual());
  luta(); oponente(true, 60, 10); passo(T_GIRO_TRAVA_MS + 100);
  confere(estado_atual() == DESTRAVA && pwmE > 0 && pwmD > 0, "trava da largada: DESTRAVA com avanco reto, sem re", pwmE);
#if ANTI_TRAVA
  antitrava_define(MT_RECUA);
  luta(); oponente(true, 2, 20); P.op.contato = true; P.op.x = 96; P.op.y = 3; passo(LARGADA_SEM_RE_MS - 200);
  confere(!antitrava_ativa() && pwmE > 0 && pwmD > 0, "trava da largada: empurrao travado continua empurrando", pwmE);
  passo(300);
  confere(antitrava_ativa() && pwmE < 0 && pwmD < 0, "fim da trava da largada: a recua sai na hora", pwmE);
  oponente(false, 0); P.op.contato = false; P.op.x = P.op.y = 0; passo(3000);
  antitrava_define(MT_NENHUMA);
#endif
#endif

  // giro preso: oponente encostado na lateral a +60 graus, a mira gira e o ângulo não muda
  lutaSemTrava(); oponente(true, 60, 10); passo(T_GIRO_TRAVA_MS + 100);
  confere(estado_atual() == DESTRAVA, "giro preso pelo oponente na lateral: DESTRAVA", estado_atual());
  confere(estados_travado() == 2 && estados_destravas() == 1, "giro preso: travamento 2 e uma manobra contada", estados_destravas());
  passo(20);
  confere(pwmE < -200 && pwmD < -200, "DESTRAVA com espaco atras: re reta", pwmE);
  passo(T_DESTRAVA_RE_MS);
  confere(estado_atual() == MIRA, "fim da DESTRAVA: volta a mirar", estado_atual());
  oponente(true, 20, 300); passo(200);
  confere(estado_atual() != DESTRAVA, "oponente mudando de angulo: nada de DESTRAVA", estado_atual());
  // sem espaço atrás (borda de trás vista há pouco): avanço reto
  lutaSemTrava(); oponente(true, 60, 10); trasRecente = true; passo(T_GIRO_TRAVA_MS + 100);
  confere(estado_atual() == DESTRAVA, "giro preso perto da borda de tras: DESTRAVA", estado_atual());
  passo(20);
  confere(pwmE > 200 && pwmD > 200, "DESTRAVA sem espaco atras: avanco reto", pwmE);
  trasRecente = false;
  // empurrão em contato longo: o robô continua empurrando, só o travamento 1 aparece
  lutaSemTrava(); oponente(true, 0, 30); passo(100);
  oponente(false, 0); P.op.contato = true; passo(T_TRAVA_MS + 100);
  confere(estado_atual() == ATAQUE && pwmE > 200 && estados_travado() == 1, "empurrao em contato longo: continua no ATAQUE (travamento 1)", pwmE);
  P.op.contato = false; passo(4);

#if ANTI_TRAVA
  // manobra 6 (recua): o empurrão travado vira ré reta com a tensão toda até a linha de trás; a borda de trás fica com
  // a manobra (sem AVANCO_BORDA), que faz a curva para a diagonal com a roda de dentro parada e sai reta com tudo
  antitrava_define(MT_RECUA);
  auto recuaTrava = [&]() {
    lutaSemTrava(); oponente(true, 2, 20); P.op.contato = true; P.op.x = 96; P.op.y = 3; passo(400);
    uint32_t t0 = millis();
    while (!antitrava_ativa() && millis() - t0 < ANTI_TRAVA_T_MS + 400) passo();
  };
  lutaSemTrava(); oponente(true, 2, 20); P.op.contato = true; P.op.x = 96; P.op.y = 3; passo(400);
  confere(estado_atual() == ATAQUE && !antitrava_ativa(), "recua: ataque em contato, ainda sem manobra", estado_atual());
  recuaTrava(); passo(20);
  confere(antitrava_ativa() && pwmE == -255 && pwmD == -255, "recua: empurrao travado vira re com PWM -255 nas duas rodas", pwmE);
  // o oponente não vem junto: a caixa dele se afasta e a ré segue até a borda
  oponente(true, 2, 120); P.op.x = 196; passo(300);
  confere(antitrava_ativa() && pwmE == -255 && pwmD == -255, "recua: sem borda, a re continua com tudo", pwmE);
  bordaTras(0); passo(4);
  confere(estado_atual() == ATAQUE && antitrava_ativa(), "recua: borda de tras fica com a manobra (sem AVANCO_BORDA)", estado_atual());
  // os dois de trás no branco e o oponente 2 graus para a esquerda: diagonal para a direita (roda esquerda com tudo)
  confere(pwmE == 255 && pwmD == 0, "recua: curva para a diagonal direita, roda direita parada", pwmE - pwmD);
  semBorda();
  float g0 = cinematica_giro();
  { uint32_t t0 = millis(); while (antitrava_ativa() && pwmD == 0 && millis() - t0 < ANTI_TRAVA_DIAG_MAX_MS + 20) passo(); }
  confere(fabsf(cinematica_giro() - g0 + ANTI_TRAVA_DIAG_DEG) < 12, "recua: curva de ANTI_TRAVA_DIAG_DEG para a direita (estimada)", cinematica_giro() - g0);
  confere(antitrava_ativa() && pwmE == 255 && pwmD == 255, "recua: saida reta com tudo depois da curva", pwmD);
  { uint32_t t0 = millis(); while (antitrava_ativa() && millis() - t0 < ANTI_TRAVA_SAIDA_MAX_MS + 20) passo(); }
  confere(!antitrava_ativa() && estado_atual() == ATAQUE, "recua: fim da manobra, o ATAQUE volta a comandar", estado_atual());
  // só o sensor de trás da direita no branco: a traseira está torta, e a curva vai para a esquerda (roda direita com tudo)
  recuaTrava(); oponente(true, 2, 120); P.op.x = 196; passo(20);
  bordaTras(1); passo(4);
  confere(antitrava_ativa() && pwmE == 0 && pwmD == 255, "recua: so o sensor de tras da direita: diagonal para a esquerda", pwmD - pwmE);
  // borda da frente no meio da manobra (oponente fora da vista): a fuga normal ganha
  oponente(false, 0); P.op.contato = false; bordaFrente(0); passo(2);
  confere(!antitrava_ativa() && estado_atual() == RECUO, "recua: borda da frente no meio da manobra vira a fuga normal", estado_atual());
  semBorda(); oponente(false, 0); P.op.contato = false; passo(400);
#if ANTI_TRAVA_RECUA_CONFERE
  // conferências (ANTI_TRAVA_RECUA_CONFERE 1): oponente que vem junto, colado durante a ré: a ré para em
  // ANTI_TRAVA_RECUA_SEGUE_MS, o robô volta a empurrar e a recua não sai mais nesta luta
  recuaTrava();
  confere(antitrava_ativa() && pwmE == -255, "recua: oponente colado, comeco da re", pwmE);
  passo(ANTI_TRAVA_RECUA_SEGUE_MS + 10);
  confere(!antitrava_ativa() && estado_atual() == ATAQUE, "recua: oponente veio junto na re: a re para no ATAQUE", estado_atual());
  passo(200);
  confere(!antitrava_ativa() && pwmE > 200 && pwmD > 200, "recua: ... e o robo volta a empurrar", pwmE);
  passo(ANTI_TRAVA_PAUSA_MS + ANTI_TRAVA_T_MS + 300);
  confere(!antitrava_ativa() && pwmE > 0 && antitrava_disparos() >= 2, "recua: depois disso, so o aviso nesta luta", antitrava_disparos());
  // borda de trás antes da conferência, com o oponente ainda colado: nada de curva; a fuga normal da borda (para a frente)
  recuaTrava(); passo(40);
  bordaTras(0); passo(4);
  confere(!antitrava_ativa() && estado_atual() == AVANCO_BORDA, "recua: borda de tras com o oponente colado: sem curva, AVANCO_BORDA", estado_atual());
#else
  // de fábrica (pedido do Felipe, 30/10): com o oponente colado durante a ré inteira, a ré continua com tudo até a linha
  // de trás, sai na diagonal e depois o robô volta ao normal
  recuaTrava();
  confere(antitrava_ativa() && pwmE == -255, "recua: oponente colado, comeco da re", pwmE);
  passo(ANTI_TRAVA_RECUA_SEGUE_MS + 400);
  confere(antitrava_ativa() && pwmE == -255 && pwmD == -255, "recua de fabrica: oponente colado, a re continua com tudo", pwmE);
  bordaTras(-1); passo(4);
  confere(antitrava_ativa() && pwmE == 255 && pwmD == 0, "recua de fabrica: linha no sensor de tras da esquerda: diagonal para a direita", pwmE - pwmD);
  semBorda();
  { uint32_t t0 = millis(); while (antitrava_ativa() && millis() - t0 < ANTI_TRAVA_DIAG_MAX_MS + ANTI_TRAVA_SAIDA_MAX_MS + 40) passo(); }
  confere(!antitrava_ativa(), "recua de fabrica: fim da manobra depois da diagonal", antitrava_ativa());
  passo(20);
  confere(estado_atual() == ATAQUE || estado_atual() == MIRA, "recua de fabrica: oponente a vista, volta a atacar", estado_atual());
  // sensor de trás que não vê a faixa: a ré acaba no tempo máximo, e a diagonal sai mesmo assim
  recuaTrava();
  passo(ANTI_TRAVA_RECUA_MAX_MS - 100);
  confere(antitrava_ativa() && pwmE == -255 && pwmD == -255, "recua de fabrica: sem linha, a re segue ate ANTI_TRAVA_RECUA_MAX_MS", pwmE);
  passo(140);
  confere(antitrava_ativa() && pwmE == 255 && pwmD == 0, "recua de fabrica: tempo maximo da re, curva para a diagonal", pwmE - pwmD);
#endif
  semBorda(); oponente(false, 0); P.op.contato = false; P.op.x = P.op.y = 0; passo(400);
  antitrava_define(MT_NENHUMA);
#endif

  // Flank (DIP 2): oponente longe e na frente vira FLANCO, com o rumo desviado para um lado
  dip = 0x02; luta();
  confere(estados_estrategia() == FLANK, "DIP 2 ligada: estrategia FLANK travada no start", estados_estrategia());
  oponente(true, 10, 400); passo(60);
  confere(estado_atual() == FLANCO, "FLANK com oponente a 400 mm: FLANCO", estado_atual());
  // com o desvio de 25 graus a curva é suave e, na aceleração, as duas rodas saturam: o giro estimado diz o sentido
  confere(cinematica_w_dps() < 0 && pwmE >= pwmD, "FLANCO com oponente a +10 graus: curva para a direita (passa pelo lado dele)", cinematica_w_dps());
  oponente(true, 10, 150); passo(10);
  confere(estado_atual() == MIRA || estado_atual() == ATAQUE, "FLANCO perto do oponente: fecha o ataque", estado_atual());
  // investida: oponente vindo rápido de frente não recebe flanco, recebe o torque de frente
  luta(); oponente(true, 5, 400); P.op.aproximacao = 600; passo(40);
  confere(estado_atual() == ATAQUE || estado_atual() == MIRA, "FLANK com investida rapida: recebe de frente", estado_atual());

  // Fan out (DIP 3): sem pista, a busca oscila o rumo de um lado para o outro e avança devagar
  dip = 0x04; luta();
  confere(estados_estrategia() == FAN_OUT, "DIP 3 ligada: estrategia FAN_OUT", estados_estrategia());
#if ZIG_MODO >= 3
  // a largada do Fan out é o zigue-zague, com ou sem o oponente à vista; sem ele, a busca vem no tempo máximo
  confere(estado_atual() == LEQUE, "FAN_OUT: a luta comeca no zigue-zague", estado_atual());
  oponente(false, 0);
  for (int k = 0; k < 3000 && estado_atual() == LEQUE; k++) passo();
  confere(estado_atual() == BUSCA, "FAN_OUT sem oponente: depois do zigue-zague, a busca", estado_atual());
#endif
  oponente(false, 0); passo(100);
  int sinal1 = pwmD > pwmE ? 1 : -1;
  bool trocou = false, avancou = false;
  for (int k = 0; k < 400; k++) {
    passo(2);
    if ((pwmD > pwmE ? 1 : -1) != sinal1) trocou = true;
    if (pwmE + pwmD > 20) avancou = true;
  }
  confere(trocou, "FAN_OUT: o sentido do giro troca (leque de um lado para o outro)", trocou);
  confere(avancou, "FAN_OUT: o robo avanca devagar durante o leque", avancou);

  // Aberturas (abertura() em estados.cpp, com a largada do Rush pela frente e a abertura do Flank até a linha desligadas
  // neste ponto; as duas têm blocos próprios, antes e depois deste): com o oponente à vista quando os 5 s acabam, vindo
  // rápido de frente, cada estratégia chega de um jeito. Rush vai direto, Flank sai em arco largo, Fan out vai em
  // zigue-zague.
  auto largadaComOponente = [&](uint8_t chave, float aprox = 600) {
    dip = chave; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{};
    passo(40);
    oponente(true, 3, 300); P.op.aproximacao = aprox;
    P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
  };
  largadaComOponente(0x01); passo(20);
  confere(estado_atual() == ATAQUE || estado_atual() == MIRA, "abertura do Rush: vai direto no oponente", estado_atual());
  // oponente sumido por pouco, com a caixa ainda no mapa
  auto sumido = [&](uint32_t ms) {
    P.op.visto = false; P.op.centrado = false; P.op.dist_mm = -1; P.op.angulo = 3;
    P.rumo.modo = RUMO_PROVAVEL; P.rumo.angulo = 3; P.rumo.dist_mm = 376; P.op.ms_sem_ver = ms;
  };
  largadaComOponente(0x02); passo(20);
  confere(estado_atual() == FLANCO, "abertura do Flank: arco mesmo com o oponente vindo rapido", estado_atual());
#if FLANCO_LARGADA_LINHA
  estados_flanco_linha(true);
  largadaComOponente(0x02); passo(20);
  confere(estado_atual() == FLANCO, "abertura do Flank ate a linha: FLANCO na largada", estado_atual());
  // abertura até a linha: curva de saída para a esquerda com a roda de dentro parada, reta com tudo até a faixa, ré curta,
  // giro parado para o oponente e ataque; no caminho o oponente visto, perdido ou aberto não interrompe
  passo(100);
  confere(pwmD - pwmE > 100 && (pwmE < pwmD ? pwmE : pwmD) > -20, "Flank ate a linha: curva para a esquerda com a roda de dentro parada", pwmD - pwmE);
  oponente(true, 80, 200); P.op.aproximacao = 0; passo(4);
  confere(estado_atual() == FLANCO, "Flank ate a linha: oponente aberto no caminho nao interrompe", estado_atual());
  sumido(MANOBRA_PERDE_MS + 100); passo(300);
  confere(estado_atual() == FLANCO && pwmE > 200 && pwmD > 200, "Flank ate a linha: oponente sumido, reta com tudo", pwmE < pwmD ? pwmE : pwmD);
#if FLANCO_LARGADA_PELO_OPONENTE
  {
    // lado da abertura pelo adversário visto na contagem (13/12): visto à esquerda, a curva vai para a direita, mais
    // aberta (FLANCO_LARGADA_ABRE_DEG mais o ângulo dele); à direita, para a esquerda; visto só na contagem (a medida da
    // largada falhou) também vale; quase na frente, o lado de sempre (FLANCO_LARGADA_LADO)
    auto curva = [&](float ang, bool soContagem) {   // giro (graus) da curva de saída, positivo para a esquerda
      dip = 0x02; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
      oponente(true, ang, 350);
      P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS - 100);
      if (soContagem) oponente(false, 0);
      passo(110);
      const float g0 = cinematica_giro();
      for (int k = 0; k < 400 && !(pwmE > 200 && pwmD > 200); k++) {
        if (soContagem) oponente(false, 0); else oponente(true, ang - (cinematica_giro() - g0), 350);
        passo();
      }
      return cinematica_giro() - g0;
    };
    const float c1 = curva(20, false), c2 = curva(-15, false), c3 = curva(25, true), c4 = curva(2, false);
    printf("        abertura do Flank: oponente a +20 -> %+.0f graus, -15 -> %+.0f, +25 so na contagem -> %+.0f, +2 -> %+.0f\n", c1, c2, c3, c4);
    confere(c1 < 0 && fabsf(c1 + fminf(FLANCO_LARGADA_ABRE_DEG + 20, FLANCO_LARGADA_ABRE_MAX_DEG)) <= 12,
            "Flank: oponente a 20 graus na esquerda: abre para a direita, 70 + 20 graus", c1);
    confere(c2 > 0 && fabsf(c2 - fminf(FLANCO_LARGADA_ABRE_DEG + 15, FLANCO_LARGADA_ABRE_MAX_DEG)) <= 12,
            "Flank: oponente a 15 graus na direita: abre para a esquerda, 70 + 15 graus", c2);
    confere(c3 < 0 && fabsf(c3 + fminf(FLANCO_LARGADA_ABRE_DEG + 25, FLANCO_LARGADA_ABRE_MAX_DEG)) <= 12,
            "Flank: oponente visto so na contagem, a esquerda: abre para a direita", c3);
    confere(c4 * FLANCO_LARGADA_LADO > 0 && fabsf(fabsf(c4) - FLANCO_LARGADA_ABRE_DEG) <= 12,
            "Flank: oponente quase na frente: o lado de sempre, 70 graus", c4);
  }
#endif
#if CONTAGEM_LONGO
  {
    // contagem em longo alcance (13/12): os ToF no perfil longo até CONTAGEM_LONGO_FIM_MS antes do fim, e o perfil da
    // luta (claro com a DIP 2) na largada
    dip = 0x02; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
    P.saude.pronto = true; P.start = true; passo(); passo(1000);
    const bool longo = perfilEscuro;
    passo(T_CONTAGEM_MS - 1000 + 10);
    confere(longo && !perfilEscuro, "contagem: ToF em longo alcance no comeco, perfil da luta na largada", longo);
  }
#endif
  P.op.angulo = -120; bordaFrente(0); passo(4);
  confere(estado_atual() == FLANCO && pwmE < 0 && pwmD < 0, "Flank na linha: freio com re enquanto a frente ve o branco, sem virar RECUO", pwmE);
  semBorda();
#if FLANCO_LINHA_RE_MM == 0
  {
    float d0 = cinematica_dist(), dMin = d0; int k = 0;
    while (pwmE < 0 && pwmD < 0 && k < 150) { passo(2); k++; if (cinematica_dist() < dMin) dMin = cinematica_dist(); }
    confere(estado_atual() == FLANCO && k < 150 && d0 - dMin < 15, "Flank na linha: so o freio, sem o recuo de 5 cm (mm de re depois do branco)", d0 - dMin);
  }
#endif
  passo(300);
  confere(estado_atual() == FLANCO && pwmE > 0 && pwmD < 0, "Flank depois da re: giro parado para dentro (os dois sensores na faixa, meia volta para a direita)", pwmE - pwmD);
  oponente(true, 3, 200); P.op.ms_sem_ver = 0; passo(4);
  confere(estado_atual() == ATAQUE, "Flank: oponente visto a 3 graus, ataque na lateral", estado_atual());
  // sem ver o oponente na contagem: o arco sai do mesmo jeito
  dip = 0x02; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
  P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10); passo(100);
  confere(estado_atual() == FLANCO && pwmD - pwmE > 100, "Flank sem ver o oponente na largada: arco para a esquerda do mesmo jeito", pwmD - pwmE);
  // depois da ré, mapa velho (nenhum sensor vendo o oponente): giro para dentro do dojô (direita,
  // o contrário da curva) varrendo com os ToF da frente, e não para onde o mapa diz; sem achar, busca no lugar, sem a caixa
  largadaComOponente(0x02, 0); passo(300);
  bordaFrente(0); passo(4); semBorda(); sumido(MANOBRA_PERDE_MS + 100); P.op.angulo = 4; passo(400);
  confere(estado_atual() == FLANCO && pwmE > 0 && pwmD < 0, "Flank depois da re com o mapa velho: giro para dentro, e nao para o mapa", pwmE - pwmD);
  for (int k = 0; k < (FLANCO_MIRA_MAX_MS + 2000) / 2 && estado_atual() != BUSCA; k++) passo(2);
  confere(estado_atual() == BUSCA, "Flank: oponente nao achado no giro da linha, BUSCA", estado_atual());
  passo(60);
  confere(estado_atual() == BUSCA && pwmE * pwmD < 0, "busca depois do Flank: no lugar, sem ir ate a caixa velha", pwmE * pwmD);
#if FLANCO_DIRETO
  // depois da abertura até a linha, o oponente visto longe e de lado leva à mira (reto), e não ao arco do Flank
  oponente(true, 20, 400); P.op.aproximacao = 0; passo(6);
  confere(estado_atual() == MIRA, "Flank depois da linha: oponente visto de lado e longe, mira reta e nao o arco", estado_atual());
#endif
  // com a localização: giro para dentro (direita) até o centro do dojô, 100 graus pela localização, depois a varredura de
  // FLANCO_VARRE_LADO_DEG para cada lado e, sem achar, a busca antes da segurança de tempo; a localização que põe o
  // centro do lado de fora da curva não vale, e o giro fica nos 135 graus para dentro
  for (int caso = 0; caso < 2; caso++) {
    largadaComOponente(0x02, 0); passo(300);
    bordaFrente(0); passo(4); semBorda(); sumido(MANOBRA_PERDE_MS + 100); P.op.lado_ultimo = 0;
    P.arena = Arena{}; P.arena.valida = P.arena.confiavel = true; P.arena.ang = caso == 0 ? -100 : 90; P.arena.dist = 300; P.arena.sigma = 20;
    P.op.existe = 0;
    float alvo = caso == 0 ? -100 : -ANG_GIRO_BORDA;
    float g0 = cinematica_giro();
    for (int k = 0; k < 250 && !(pwmE * pwmD < 0); k++) passo(2);   // fim do freio
    confere(estado_atual() == FLANCO && pwmE > 0 && pwmD < 0,
            caso == 0 ? "Flank na linha com a localizacao: giro para dentro (direita)" : "Flank com a localizacao do lado de fora: giro para dentro mesmo assim", pwmE - pwmD);
    float gMax = -999, gMin = 999, gFim = 0; int ms = 0;
    while (estado_atual() == FLANCO && ms < FLANCO_MIRA_MAX_MS + 200) {
      float g = cinematica_giro() - g0; if (g > gMax) gMax = g; if (g < gMin) gMin = g;
      gFim = g;                                    // o giro de volta ao centro zera a odometria: vale a última do FLANCO
      passo(10); ms += 10;
    }
#if BORDA_SAIDA_MM > 0
    // sem achar: a frente volta para o centro (GIRO_BORDA, uns FLANCO_VARRE_LADO_DEG de volta), o robô sai para dentro
    // (AVANCO_BORDA reto) e só então procura
    confere(estado_atual() == GIRO_BORDA && ms < FLANCO_MIRA_MAX_MS - 100, "Flank de frente para o centro sem achar: giro de volta para o centro", ms);
    { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
    confere(cinematica_giro() < -(FLANCO_VARRE_LADO_DEG - 25) && cinematica_giro() > -(FLANCO_VARRE_LADO_DEG + 25),
            "Flank sem achar: a frente volta uns FLANCO_VARRE_LADO_DEG, ate o centro", cinematica_giro());
    confere(estado_atual() == AVANCO_BORDA, "Flank sem achar: avanco para dentro depois de voltar ao centro", estado_atual());
    passaSaida();
#endif
    confere(estado_atual() == BUSCA && ms < FLANCO_MIRA_MAX_MS - 100, "Flank de frente para o centro sem achar: busca no fim da varredura", ms);
    // sem mapa, a varredura começa pelo lado de dentro (direita) e termina do outro lado do centro
    confere(gMin > alvo - FLANCO_VARRE_LADO_DEG - 40 && gMin < alvo - FLANCO_VARRE_LADO_DEG + 25,
            "Flank: varredura vai FLANCO_VARRE_LADO_DEG para a direita do centro", gMin);
    float fim = gFim;
    confere(fim > alvo + FLANCO_VARRE_LADO_DEG - 25 && fim < alvo + FLANCO_VARRE_LADO_DEG + 40,
            "Flank: e depois FLANCO_VARRE_LADO_DEG para a esquerda do centro", fim);
    (void)gMax;
  }
  // sem a localização, só o sensor da esquerda na faixa: 135 graus para a direita (longe da borda)
  {
    largadaComOponente(0x02, 0); passo(300);
    bordaFrente(-1); passo(4); semBorda(); sumido(MANOBRA_PERDE_MS + 100); P.op.lado_ultimo = 0;
    for (int k = 0; k < 250 && !(pwmE * pwmD < 0); k++) passo(2);   // fim da ré curta
    float g0 = cinematica_giro();
    confere(estado_atual() == FLANCO && pwmE > 0 && pwmD < 0, "Flank com o sensor da esquerda na faixa: giro para a direita", pwmE - pwmD);
    float g = 0;
    for (int k = 0; k < 70; k++) { passo(10); float x = cinematica_giro() - g0; if (x < g) g = x; }
    confere(g < -(ANG_GIRO_BORDA - 25) && g > -(ANG_GIRO_BORDA + 40), "Flank sem localizacao: giro de uns 135 graus para longe da borda", g);
  }
  // achou no giro com os ToF da frente: ataque
  largadaComOponente(0x02, 0); passo(300);
  bordaFrente(0); passo(4); semBorda(); sumido(MANOBRA_PERDE_MS + 100); passo(400);
  oponente(true, -20, 250); P.op.ms_sem_ver = 0; passo(150);
  confere(estado_atual() == FLANCO && cinematica_w_dps() < 0 && cinematica_w_dps() > -200 && pwmE * pwmD < 0,
          "Flank no giro da linha: oponente visto a -20 graus, giro parado para ele (sem arco)", cinematica_w_dps());
  oponente(true, -4, 250); P.op.ms_sem_ver = 0; passo(4);
  confere(estado_atual() == ATAQUE, "Flank no giro da linha: alinhado com o oponente visto, ataque reto", estado_atual());
  // borda de trás no caminho (empurrado): fuga normal
  largadaComOponente(0x02, 0); passo(300); bordaTras(0); passo(4);
  confere(estado_atual() == AVANCO_BORDA, "Flank ate a linha empurrado para a borda de tras: AVANCO_BORDA", estado_atual());
  semBorda();
  estados_flanco_linha(false);
#else
  passo(150);
  confere(abs(pwmE - pwmD) > 100, "arco do Flank: uma roda bem mais rapida que a outra", abs(pwmE - pwmD));
  oponente(true, 80, 200); P.op.aproximacao = 0; passo(4);
  confere(estado_atual() == MIRA, "Flank passou do lado do oponente: vira para ele", estado_atual());
#endif
  // arco do meio da luta: oponente sumido por pouco segue para a caixa; sumido por mais de MANOBRA_PERDE_MS, a busca
  dip = 0x02; luta(); oponente(true, 10, 400); passo(200);
  confere(estado_atual() == FLANCO, "Flank no meio da luta: arco", estado_atual());
  sumido(100); passo(40);
  confere(estado_atual() == FLANCO && pwmE + pwmD > 200, "Flank com o oponente sumido ha 100 ms: segue a caixa, andando", pwmE + pwmD);
  sumido(MANOBRA_PERDE_MS + 100); passo(4);
  confere(estado_atual() == BUSCA, "Flank com o oponente sumido ha mais de MANOBRA_PERDE_MS: busca", estado_atual());
  P.op.ms_sem_ver = 0;
  // Fan out: zigue-zague (LEQUE). O oponente fica parado no mundo a +3 graus do rumo inicial; o rumo do robô é o giro
  // estimado pela cinemática (o ângulo visto sai dele).
  largadaComOponente(0x04, 0);
  confere(estado_atual() == LEQUE, "abertura do Fan out: zigue-zague (LEQUE)", estado_atual());
#if ZIG_MODO == 4
  {
    // Modo 4 (15/11): o robô anda num mundo plano (posição pela cinemática) e o oponente fica num ponto do mundo, parado
    // ou andando; o ângulo e a distância vistos saem da geometria a cada volta. Sem a escala do zigue-zague (1), o mundo
    // do teste é o próprio modelo das rodas.
    struct Mundo { float x, y, h0, ox, oy, vx, vy; bool ve; };
    auto anda = [&](Mundo& m, float& dAnt) {     // posição do robô (mm) pela cinemática, rumo em graus
      float d = cinematica_dist(), h = cinematica_giro() * (float)DEG_TO_RAD;
      m.x += (d - dAnt) * cosf(h); m.y += (d - dAnt) * sinf(h); dAnt = d;
      m.ox += m.vx * 0.002f; m.oy += m.vy * 0.002f;
    };
    auto ve = [&](Mundo& m) {                    // oponente visto pelos ToF: ângulo no referencial do robô e distância da face
      float dx = m.ox - m.x, dy = m.oy - m.y, a = atan2f(dy, dx) * (float)RAD_TO_DEG - cinematica_giro();
      while (a > 180) a -= 360;
      while (a < -180) a += 360;
      float dist = sqrtf(dx * dx + dy * dy) - 80;
      if (m.ve && fabsf(a) <= 120) {
        oponente(true, a, dist > 0 ? dist : 1); P.op.aproximacao = 0;
        P.op.contato = dist <= CONTATO_MM && fabsf(a) <= 30;   // encostou na frente (o mundo do teste não tem batida)
      } else oponente(false, 0);
    };
    auto comeca = [&](Mundo& m, float ang, float dist) {   // largada com o oponente a ang graus e dist mm (da face)
      dip = 0x04; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
      m.x = m.y = 0; m.h0 = cinematica_giro();
      m.ox = (dist + 80) * cosf((m.h0 + ang) * (float)DEG_TO_RAD); m.oy = (dist + 80) * sinf((m.h0 + ang) * (float)DEG_TO_RAD);
      ve(m);
      P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
    };
    // posição do robô no referencial da largada: para a frente e para o lado (+ esquerda)
    auto posFrente = [&](const Mundo& m) { float h = m.h0 * (float)DEG_TO_RAD; return m.x * cosf(h) + m.y * sinf(h); };
    auto posLado = [&](const Mundo& m) { float h = m.h0 * (float)DEG_TO_RAD; return -m.x * sinf(h) + m.y * cosf(h); };
    estados_zig_escala(1.0f);

    // 1. Sem oponente: ZIG4_DIAG_DEG para a esquerda e meia perna, a diagonal da direita e perna inteira (de volta à linha e o mesmo
    // tanto para o outro lado), e assim por diante, ZIG4_PERNAS pernas para a frente; depois, a busca
    {
      Mundo m{}; m.ve = false; comeca(m, 0, 0);
      confere(estado_atual() == LEQUE, "Fan out sem oponente: zigue-zague", estado_atual());
      float dAnt = cinematica_dist(), vMin = 0, rumoMax = 0, ext[8] = {0}, rumo1 = 0;
      int pernas = 0, ladoAnt = 0; bool cheio = true;
      for (int k = 0; k < 8000 && estado_atual() == LEQUE; k++) {
        passo(); anda(m, dAnt);
        float r = cinematica_giro() - m.h0;
        if (fabsf(r) > rumoMax) rumoMax = fabsf(r);
        if (cinematica_v_mms() < vMin) vMin = cinematica_v_mms();
        if (pwmE > 0 && pwmD > 0) {
          cheio = cheio && pwmE >= 200 && pwmD >= 200;
          int lado = r > 0 ? 1 : -1;
          if (lado != ladoAnt) { pernas++; ladoAnt = lado; if (pernas == 1) rumo1 = r; }
          if (pernas <= 8) ext[pernas - 1] = posLado(m);
        }
      }
      printf("        sem oponente: %d pernas, lados %.0f %.0f %.0f %.0f mm, %.0f mm para a frente, primeira perna a %+.0f graus\n",
             pernas, ext[0], ext[1], ext[2], ext[3], posFrente(m), rumo1);
      const float meia = ZIG4_PERNA_MM / 2.0f * sinf(ZIG4_DIAG_DEG * (float)DEG_TO_RAD);
      confere(fabsf(rumo1 - ZIG_LADO * ZIG4_DIAG_DEG) <= 6, "LEQUE sem oponente: primeiro giro de ZIG4_DIAG_DEG para o lado ZIG_LADO (graus)", rumo1);
      confere(pernas == ZIG4_PERNAS, "LEQUE sem oponente: ZIG4_PERNAS pernas", pernas);
      confere(fabsf(ext[0] - ZIG_LADO * meia) <= 8, "LEQUE sem oponente: a primeira (meia) perna sai meia perna na diagonal (mm de lado)", ext[0]);
      confere(fabsf(ext[1] + ZIG_LADO * meia) <= 0.15f * meia && fabsf(ext[2] - ZIG_LADO * meia) <= 0.15f * meia,
              "LEQUE sem oponente: as outras cruzam a linha e saem o mesmo tanto do outro lado (mm)", ext[1]);
      confere(rumoMax <= ZIG4_DIAG_DEG + 8, "LEQUE sem oponente: o rumo fica nas diagonais da largada (graus)", rumoMax);
      confere(cheio, "LEQUE sem oponente: retas com as duas rodas quase em 100%", cheio);
      confere(vMin > -30, "LEQUE sem oponente: nunca de re (mm/s)", vMin);
      const float avanco = ZIG4_PERNA_MM * cosf(ZIG4_DIAG_DEG * (float)DEG_TO_RAD) * (ZIG4_PERNAS - 0.5f);
      confere(fabsf(posFrente(m) - avanco) <= 0.2f * avanco, "LEQUE sem oponente: o robo avanca o que as pernas somam (mm)", posFrente(m));
      confere(estado_atual() == BUSCA, "LEQUE sem oponente: depois das pernas, a busca", estado_atual());
    }
    // 2. Oponente parado, 20 graus para a esquerda e a 600 mm: giro parado até ele, e o zigue-zague vai até ele, em várias
    // pernas, até ele ficar a menos de ZIG4_ATACA_MM; então o giro parado até ele e o ataque
    {
      Mundo m{}; m.ve = true; comeca(m, 20, 600);
      confere(estado_atual() == LEQUE, "Fan out com o oponente a 20 graus: zigue-zague", estado_atual());
      float dAnt = cinematica_dist(), vMin = 0, desvioMax = 0, rumo1 = 0;
      int pernas = 0, ladoAnt = 0, perto20 = 0; bool andou = false;
      const float linha = atan2f(m.oy, m.ox);    // linha da largada até o oponente, no mundo
      for (int k = 0; k < 6000 && estado_atual() == LEQUE; k++) {
        ve(m); passo(); anda(m, dAnt);
        if (cinematica_v_mms() < vMin) vMin = cinematica_v_mms();
        float r = cinematica_giro() - m.h0;
        if (pwmE > 0 && pwmD > 0) {
          if (!andou) { andou = true; }
          int lado = r - 20 > 0 ? 1 : -1;
          if (lado != ladoAnt) { pernas++; ladoAnt = lado; if (pernas == 1) rumo1 = r; }
        } else if (!andou && fabsf(r - 20) <= 3) perto20++;
        float desvio = -m.x * sinf(linha) + m.y * cosf(linha);   // lado do robô na linha até o oponente
        if (fabsf(desvio) > desvioMax) desvioMax = fabsf(desvio);
      }
      float dx = m.ox - m.x, dy = m.oy - m.y, dFim = sqrtf(dx * dx + dy * dy) - 80;
      printf("        oponente a 20 graus: %d ms de frente para ele antes das pernas, primeira perna a %+.0f, %d pernas, ate %.0f mm da linha, fim a %.0f mm\n",
             2 * perto20, rumo1, pernas, desvioMax, dFim);
      confere(perto20 >= 10, "LEQUE com o oponente: primeiro gira parado e para de frente para ele (ms a 20 graus / 2)", perto20);
      confere(fabsf(rumo1 - (20 + ZIG_LADO * ZIG4_DIAG_DEG)) <= 8, "LEQUE com o oponente: primeira perna na diagonal da linha ate ele (graus)", rumo1);
      confere(pernas >= 3, "LEQUE com o oponente a 600 mm: zigue-zague de varias pernas ate ele (pernas)", pernas);
      confere(desvioMax <= ZIG4_PERNA_MM / 2.0f * sinf(ZIG4_DIAG_DEG * (float)DEG_TO_RAD) + 20, "LEQUE com o oponente: o robo fica em volta da linha ate ele (mm)", desvioMax);
      confere(dFim <= ZIG4_ATACA_MM + 30, "LEQUE com o oponente: so acaba perto dele (mm)", dFim);
      confere(estado_atual() == ATAQUE, "LEQUE com o oponente perto: gira parado ate ele e ataca", estado_atual());
      // com as pernas de 32 cm (02/12), a perna pode passar a menos de ZIG_PERTO_MM do oponente ainda de lado: o ataque
      // sai na hora, com ele a até 30 graus da frente (antes, com 16 cm, o fim era sempre de frente, a até 10 graus)
      confere(fabsf(P.op.angulo) <= 30, "LEQUE com o oponente perto: ataque com ele na frente, a ate 30 graus (graus)", P.op.angulo);
      confere(vMin > -30, "LEQUE com o oponente: nunca de re (mm/s)", vMin);
    }
    // 3. Oponente de frente, andando para a direita a 80 mm/s: a linha vai atrás dele no fim de cada perna
    {
      Mundo m{}; m.ve = true; comeca(m, 0, 650);
      float h = m.h0 * (float)DEG_TO_RAD;
      m.vx = 80 * sinf(h); m.vy = -80 * cosf(h);
      float dAnt = cinematica_dist();
      for (int k = 0; k < 6000 && estado_atual() == LEQUE; k++) { ve(m); passo(); anda(m, dAnt); }
      float dx = m.ox - m.x, dy = m.oy - m.y, dFim = sqrtf(dx * dx + dy * dy) - 80;
      printf("        oponente andando para a direita: fim a %.0f mm, estado %d\n", dFim, (int)estado_atual());
      confere(dFim <= ZIG4_ATACA_MM + 40 && estado_atual() == ATAQUE,
              "LEQUE com o oponente andando de lado: a linha segue e o zigue-zague chega nele (mm)", dFim);
    }
    // 3b. Oponente perto, como no dojô de verdade (13/12): depois de mirar, o zigue-zague sempre sai até ele, com as
    // pernas do tamanho da distância (ZIG4_MIRA_PERNAS pernas, 2 para cada lado), e só depois o ataque
    const float dists[] = {180.0f, 250.0f, 350.0f}, angs[] = {0.0f, 12.0f};
    for (const float dist : dists) {
      for (const float ang : angs) {
        Mundo m{}; m.ve = true; comeca(m, ang, dist);
        float dAnt = cinematica_dist(), vMin = 0;
        int pernas = 0, ladoAnt = 0, pernasNoAtaque = -1;
        for (int k = 0; k < 6000 && (estado_atual() == LEQUE || estado_atual() == MIRA); k++) {
          ve(m); passo(); anda(m, dAnt);
          if (cinematica_v_mms() < vMin) vMin = cinematica_v_mms();
          if (estado_atual() == LEQUE && pwmE > 0 && pwmD > 0) {
            float r = cinematica_giro() - m.h0 - ang;
            int lado = r > 0 ? 1 : -1;
            if (lado != ladoAnt) { pernas++; ladoAnt = lado; }
          }
        }
        pernasNoAtaque = pernas;
        float dx = m.ox - m.x, dy = m.oy - m.y, dFim = sqrtf(dx * dx + dy * dy) - 80;
        printf("        oponente a %.0f mm e %+.0f graus: %d pernas no zigue-zague, fim a %.0f mm, estado %d\n", dist, ang, pernasNoAtaque, dFim, (int)estado_atual());
        char t[160];
        snprintf(t, sizeof(t), "LEQUE mirado no oponente a %.0f mm e %+.0f graus: zigue-zague de %d pernas ate ele (pernas)", dist, ang, (int)ZIG4_MIRA_PERNAS);
        confere(pernasNoAtaque >= ZIG4_MIRA_PERNAS, t, pernasNoAtaque);
        snprintf(t, sizeof(t), "LEQUE mirado no oponente a %.0f mm e %+.0f graus: depois, o ataque perto dele (mm)", dist, ang);
        confere(estado_atual() == ATAQUE && dFim <= ZIG4_ATACA_MM, t, dFim);
        confere(vMin > -30, "LEQUE mirado: nunca de re (mm/s)", vMin);
      }
    }
    // 3c. Adversário no ponto cego na largada (14/12): só os três ToF da frente (até 32 graus) e os laterais (90 graus,
    // até 20 cm) o veem. A procura em pulsos acha e alinha, e o zigue-zague mirado sai até ele com pelo menos
    // ZIG4_MIRA_BALANCO_MM para cada lado da linha (perto, a diagonal abre), e só depois o ataque
    {
      estados_procura_largada(true);              // a procura em pulsos da largada, como no robô
      const float cDist[] = {150.0f, 200.0f, 260.0f}, cAng[] = {50.0f, -55.0f};
      for (const float dist : cDist) for (const float ang : cAng) {
        Mundo m{}; m.ve = false; comeca(m, ang, dist);
        float dAnt = cinematica_dist(), balanco = 0, linha = 0; bool achou = false;
        int pernas = 0, ladoAnt = 0;
        for (int k = 0; k < 8000 && estado_atual() != ATAQUE && estado_atual() != ESPERA; k++) {
          float dx = m.ox - m.x, dy = m.oy - m.y, a = atan2f(dy, dx) * (float)RAD_TO_DEG - cinematica_giro();
          while (a > 180) a -= 360;
          while (a < -180) a += 360;
          const float d = sqrtf(dx * dx + dy * dy) - 80;
          m.ve = fabsf(a) <= 32 || (fabsf(fabsf(a) - 90) <= 12 && d <= 200);
          ve(m); passo(); anda(m, dAnt);
          if (estado_atual() == LEQUE && !achou) { achou = true; linha = cinematica_giro(); m.h0 = linha; m.x = m.y = 0; }
          if (achou && estado_atual() == LEQUE) {
            const float r = cinematica_giro() - linha;
            if (pwmE > 0 && pwmD > 0) { int lado = r > 0 ? 1 : -1; if (lado != ladoAnt) { pernas++; ladoAnt = lado; } }
            if (fabsf(posLado(m)) > balanco) balanco = fabsf(posLado(m));
          }
        }
        printf("        ponto cego: oponente a %+.0f graus e %.0f mm: %d pernas, %.0f mm para cada lado, estado %d\n", ang, dist, pernas, balanco, (int)estado_atual());
        char t[170];
        snprintf(t, sizeof(t), "Fan out com o oponente no ponto cego (%+.0f graus, %.0f mm): a procura acha e o zigue-zague sai", ang, dist);
        confere(achou && pernas >= (dist >= 180 ? (int)ZIG4_MIRA_PERNAS : 2), t, pernas);
        snprintf(t, sizeof(t), "Fan out do ponto cego (%+.0f graus, %.0f mm): pernas visiveis, pelo menos %d mm para cada lado", ang, dist, (int)ZIG4_MIRA_BALANCO_MM - 8);
        confere(balanco >= ZIG4_MIRA_BALANCO_MM - 8, t, balanco);
        confere(estado_atual() == ATAQUE, "Fan out do ponto cego: depois do zigue-zague, o ataque", estado_atual());
      }
      estados_procura_largada(false);
    }
    // 4. Leitura falsa atrás na largada (o chão, a faixa, a mão de quem apertou o botão): sem giro para trás, zigue-zague
    // para a frente como sem oponente
    {
      dip = 0x04; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
      oponente(true, 170, 120);
      P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
      const float ref = cinematica_giro();
      bool sempre = true; float giroMax = 0;
      for (int k = 0; k < (LARGADA_SEM_RE_MS + 400) / 2 && estado_atual() == LEQUE; k++) {
        oponente(true, 170 - (cinematica_giro() - ref), 120); P.op.aproximacao = 0; passo();
        if (estado_atual() != LEQUE) sempre = false;
        if (fabsf(cinematica_giro() - ref) > giroMax) giroMax = fabsf(cinematica_giro() - ref);
      }
      confere(sempre, "LEQUE com leitura de tras na largada: o zigue-zague segue", sempre);
      confere(giroMax <= ZIG4_DIAG_DEG + 8, "LEQUE com leitura de tras: sem giro para tras (graus)", giroMax);
    }
    // 5. Contato e medida a até ZIG_PERTO_MM na frente do robô: ataque na hora; perto de lado (60 graus), segue
    {
      Mundo m{}; m.ve = false; comeca(m, 0, 0); passo(150);
      oponente(true, 10, 500); P.op.contato = true; passo(4);
      confere(estado_atual() == ATAQUE, "LEQUE com contato: ataque", estado_atual());
      P.op.contato = false;
      comeca(m, 0, 0); passo(150);
      oponente(true, 10, ZIG_PERTO_MM - 20); passo(4);
      confere(estado_atual() == ATAQUE, "LEQUE com medida a menos de ZIG_PERTO_MM na frente do robo: ataque", estado_atual());
      comeca(m, 0, 0); passo(150);
      oponente(true, 60, ZIG_PERTO_MM - 20); passo(6);
      confere(estado_atual() == LEQUE, "LEQUE com medida perto de lado (60 graus do robo): segue", estado_atual());
    }
    // 6. Escala do zigue-zague: com 2, a meia perna sai metade do lado no modelo (o robô de verdade anda o dobro)
    {
      estados_zig_escala(2.0f);
      Mundo m{}; m.ve = false; comeca(m, 0, 0);
      float dAnt = cinematica_dist(), yMax = 0;
      int pernas = 0, ladoAnt = 0;
      for (int k = 0; k < 5000 && estado_atual() == LEQUE && pernas < 2; k++) {
        passo(); anda(m, dAnt);
        float r = cinematica_giro() - m.h0;
        if (pwmE > 0 && pwmD > 0) { int lado = r > 0 ? 1 : -1; if (lado != ladoAnt) { pernas++; ladoAnt = lado; } }
        if (pernas == 1 && fabsf(posLado(m)) > yMax) yMax = fabsf(posLado(m));
      }
      const float meia = ZIG4_PERNA_MM / 2.0f * sinf(ZIG4_DIAG_DEG * (float)DEG_TO_RAD) / 2;
      confere(fabsf(yMax - meia) <= 0.12f * meia, "LEQUE com escala 2: a meia perna anda metade no modelo (mm de lado)", yMax);
      estados_zig_escala(0.1f);                  // fora da faixa: não muda
      confere(fabsf(estados_zig_escala_atual() - 2.0f) < 0.01f, "zig: escala fora de 0,3 a 5 nao muda", estados_zig_escala_atual());
      estados_zig_escala(ZIG4_ESCALA);
    }
  }
#elif ZIG_MODO == 3
  {
    // Zigue-zague em volta da linha de largada. O oponente fica longe (500 mm) e visto, com o ângulo oscilando 15 graus
    // para cada lado a cada volta (a medida ruidosa que fazia o modo 2 girar sem parar): nas viradas cegas o rumo não
    // pode segui-lo. A posição sai da cinemática, projetada na linha da largada (+3 graus, o oponente visto na largada).
    const float ref = cinematica_giro() + 3;
    float x = 0, y = 0, dAnt = cinematica_dist(), yMax = 0, yMin = 0, primeiraY = 0, rumoMax = 0;
    int pernas = 0, ladoAnt = 0, k = 0; bool cheio = true, voltou = false;
    float extremos[8] = {0};
    for (; k < 3000 && estado_atual() == LEQUE; k++) {
      oponente(true, (k % 2 ? 15.0f : -15.0f), 500); P.op.aproximacao = 0;
      passo();
      float d = cinematica_dist(), a = (cinematica_giro() - ref) * (float)DEG_TO_RAD;
      x += (d - dAnt) * cosf(a); y += (d - dAnt) * sinf(a); dAnt = d;
      float rumo = fabsf(cinematica_giro() - ref);
      if (rumo > rumoMax) rumoMax = rumo;
      // perna: as duas rodas para a frente; o lado da perna é o sinal do rumo em relação à linha
      if (pwmE > 0 && pwmD > 0) {
        cheio = cheio && pwmE >= 200 && pwmD >= 200;
        int lado = cinematica_giro() - ref > 0 ? 1 : -1;
        if (lado != ladoAnt) { if (ladoAnt && pernas < 8) extremos[pernas - 1] = y; pernas++; ladoAnt = lado; if (pernas == 1) primeiraY = 0; }
      }
      if (y > yMax) yMax = y;
      if (y < yMin) yMin = y;
      if (pernas >= 2 && fabsf(y) < 10) voltou = true;
      if (pernas == 1) primeiraY = y;
    }
    printf("        zigue-zague: %d pernas, lado de %.0f a %.0f mm, %.0f mm para a frente, rumo ate %.0f graus\n", pernas, yMin, yMax, x, rumoMax);
    // as ZIG_PERNAS pernas saem inteiras, com o oponente longe visto o tempo todo
    const int cabem = ZIG_PERNAS;
    confere(pernas >= cabem, "LEQUE: oponente longe e visto nao interrompe as ZIG_PERNAS pernas (pernas)", pernas);
    const float paraLado = ZIG_LADO > 0 ? yMax : -yMin, outroLado = ZIG_LADO > 0 ? -yMin : yMax;
    confere(fabsf(extremos[0] - ZIG_LADO * ZIG_LATERAL1_MM) <= 12 && fabsf(paraLado - ZIG_LATERAL_MM) <= 20,
            "LEQUE: primeira perna vai ZIG_LATERAL1_MM para o lado da ZIG_LADO (mm)", extremos[0]);
    confere(fabsf(outroLado - ZIG_LATERAL_MM) <= 20, "LEQUE: segunda perna cruza a linha e vai ZIG_LATERAL_MM para o outro lado (mm)", outroLado);
    confere(voltou, "LEQUE: o robo passa pela linha de largada entre as pernas", voltou);
    confere(rumoMax <= ZIG_DIAG_DEG + 8, "LEQUE: o rumo fica nas diagonais da linha, sem seguir o oponente (graus)", rumoMax);
    confere(cheio, "LEQUE: retas com as duas rodas quase em 100%", cheio);
    confere(x > ZIG_LATERAL_MM, "LEQUE: o robo avanca na linha da largada (mm)", x);
    confere(x < ZIG_FRENTE_MAX_MM + 60, "LEQUE: o zigue-zague nao passa muito de ZIG_FRENTE_MAX_MM para a frente (mm)", x);
    confere(estado_atual() == MIRA || estado_atual() == ATAQUE, "LEQUE: com as pernas feitas, o oponente visto leva a mira", estado_atual());
    (void)primeiraY;
  }
  // sem oponente visto na largada: zigue-zague assim mesmo (o robô larga de frente para ele)
  dip = 0x04; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
  P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
  confere(estado_atual() == LEQUE, "Fan out sem oponente visto na largada: zigue-zague", estado_atual());
  passo(300);
  confere(estado_atual() == LEQUE, "Fan out sem oponente visto: o zigue-zague segue", estado_atual());
  // medida de sensor a menos de ZIG_PERTO_MM na frente do robô, no meio das pernas: ataque na hora
  largadaComOponente(0x04, 0);
  {
    const float ref = cinematica_giro() + 3;     // linha de largada: até o oponente visto a +3 graus
    passo(100);
    (void)ref;
    oponente(true, 10, ZIG_PERTO_MM - 20); P.op.aproximacao = 0; passo(ZIG_CONFIRMA_MS + 6);
    confere(estado_atual() == ATAQUE, "LEQUE com medida a menos de ZIG_PERTO_MM na frente do robo: ataque", estado_atual());
  }
  // medida perto, mas de lado (60 graus da frente do robô): não é a frente, o zigue-zague segue
  largadaComOponente(0x04, 0);
  {
    passo(100);
    oponente(true, 60, ZIG_PERTO_MM - 20); P.op.aproximacao = 0; passo(ZIG_CONFIRMA_MS + 6);
    confere(estado_atual() == LEQUE, "LEQUE com medida perto de lado (60 graus do robo): o zigue-zague segue", estado_atual());
  }
  // Trava da frente (10/11): leitura de trás, perto, desde a contagem (o chão ou a faixa nos ToF de trás, a mão de quem
  // apertou o botão). A largada é o zigue-zague assim mesmo, e nada de trás acaba com ele, nem depois da trava da largada
  {
    dip = 0x04; estados_parar(); semBorda(); oponente(false, 0); P.arena = Arena{}; passo(40);
    oponente(true, 170, 120);
    P.saude.pronto = true; P.start = true; passo(); passo(T_CONTAGEM_MS + 10);
    confere(estado_atual() == LEQUE, "Fan out com leitura de tras perto na largada: zigue-zague mesmo assim", estado_atual());
    const float ref = cinematica_giro();
    bool sempre = true; float giroMax = 0, vMin = 0;
    for (int k = 0; k < (LARGADA_SEM_RE_MS + 400) / 2 && estado_atual() == LEQUE; k++) {
      // o oponente falso fica atrás do ponto de largada: 170 graus da linha, no referencial do robô que gira
      oponente(true, 170 - (cinematica_giro() - ref), 120); P.op.aproximacao = 0; passo();
      if (estado_atual() != LEQUE) sempre = false;
      if (cinematica_v_mms() < vMin) vMin = cinematica_v_mms();   // o contrapulso só freia: velocidade nunca para trás
      if (fabsf(cinematica_giro() - ref) > giroMax) giroMax = fabsf(cinematica_giro() - ref);
    }
    confere(sempre && estado_atual() == LEQUE, "LEQUE com leitura de tras perto: o zigue-zague segue (sem mira e sem ataque de re)", estado_atual());
    confere(vMin > -30, "LEQUE com leitura de tras perto: nunca de re (mm/s)", vMin);
    confere(giroMax <= ZIG_DIAG_DEG + 10, "LEQUE com leitura de tras perto: a frente fica nas diagonais da linha (graus)", giroMax);
#if ZIG_CONFIRMA_MS > 0
    // leitura curta na frente (menos de ZIG_CONFIRMA_MS): o zigue-zague segue; firme, ataque
    oponente(true, 0, 150); P.op.aproximacao = 0; passo(ZIG_CONFIRMA_MS / 2);
    oponente(false, 0); passo(4);
    confere(estado_atual() == LEQUE, "LEQUE com o oponente perto na frente por menos de ZIG_CONFIRMA_MS: segue", estado_atual());
#endif
    // o oponente perto e centrado na frente da linha acaba com o zigue-zague na hora
    oponente(true, 0, ZIG_PERTO_MM - 10); P.op.aproximacao = 0; passo(ZIG_CONFIRMA_MS + 6);
    confere(estado_atual() == ATAQUE, "LEQUE com o oponente perto e centrado na frente, firme: ataque", estado_atual());
  }
  // contato na frente: ataque na hora
  largadaComOponente(0x04, 0); passo(100);
  oponente(true, 10, 500); P.op.contato = true; passo(4);
  confere(estado_atual() == ATAQUE, "LEQUE com contato: ataque", estado_atual());
  P.op.contato = false;
  // oponente longe e centrado nas viradas cegas: o zigue-zague continua
  largadaComOponente(0x04, 0); passo(100);
  oponente(true, 0, ZIG_PERTO_MM + 150); P.op.aproximacao = 0; passo(100);
  confere(estado_atual() == LEQUE, "LEQUE com o oponente centrado e longe nas viradas cegas: continua", estado_atual());
  // vindo rápido, mas longe: o zigue-zague independente não olha a medida
  P.op.aproximacao = APROX_RAPIDA_MMS + 200; passo(4);
  confere(estado_atual() == LEQUE, "LEQUE com o oponente longe vindo rapido: o zigue-zague segue", estado_atual());
  largadaComOponente(0x04, 0); passo(100);
  oponente(true, 0, ZIG_PERTO_MM - 30); passo(4);
  confere(estado_atual() == ATAQUE, "LEQUE com o oponente centrado perto: ataque", estado_atual());
  // a largada nunca dá ré: nenhuma roda para trás com o robô andando para trás
  {
    largadaComOponente(0x04, 0);
    float vMin = 0;
    for (int k = 0; k < 600 && estado_atual() == LEQUE; k++) {
      oponente(true, 0, 600); P.op.aproximacao = 0; passo();
      if (cinematica_v_mms() < vMin) vMin = cinematica_v_mms();
    }
    confere(vMin > -30, "LEQUE: o robo nunca anda de re no zigue-zague (mm/s)", vMin);
  }
#elif ZIG_MODO == 2
  {
    // pernas fechadas: a frente vai de um lado para o outro do oponente, nunca mais aberta que ZIG_DESVIO_DEG, e cada
    // perna acaba pela distância andada (a primeira tem a metade)
    const float g0 = cinematica_giro();
    float pior = 0, avanco = 0, d0 = cinematica_dist(), primeira = -1;
    int lado = 0, trocas = 0, n = 0;
    for (int k = 0; k < 1000 && estado_atual() == LEQUE; k++) {
      float e = 3 - (cinematica_giro() - g0);
      oponente(true, e, 300); P.op.aproximacao = 0;
      passo();
      if (fabsf(e) > pior) pior = fabsf(e);
      int l = pwmD > pwmE ? 1 : pwmE > pwmD ? -1 : lado;
      if (lado && l != lado) { trocas++; if (primeira < 0) primeira = cinematica_dist() - d0; }
      lado = l; avanco += cinematica_v_mms(); n++;
    }
    confere(trocas >= 3, "LEQUE: o rumo vai de um lado para o outro do oponente (trocas de lado)", trocas);
    confere(pior <= ZIG_DESVIO_DEG + 5, "LEQUE: a frente nunca abre mais que o desvio do zigue-zague (graus)", pior);
    confere(primeira > ZIG_PERNA_MM / 2 - 25 && primeira < ZIG_PERNA_MM / 2 + 25, "LEQUE: a primeira perna tem meia perna (mm até a troca)", primeira);
    confere(avanco / (n ? n : 1) > 150, "LEQUE: o robô avança enquanto ziguezagueia (mm/s em média)", avanco / (n ? n : 1));
    confere(estado_atual() != LEQUE, "LEQUE: depois do tempo máximo, a escolha normal (mira ou ataque)", estado_atual());
  }
#else
  {
    const float g0 = cinematica_giro(), d0 = cinematica_dist();
    char seq[16] = {0}; int ns = 0; bool cheio = true;
    float rumoPivo[2] = {0, 0}, reta[2] = {0, 0}, dReta0 = 0; int nPivo = 0, nReta = 0; char ant = 0;
    char cand = 0; int nCand = 0; float candGiro = 0, candDist = 0;
    for (int k = 0; k < 1000 && estado_atual() == LEQUE; k++) {
      oponente(true, 3 - (cinematica_giro() - g0), 300);
      P.op.aproximacao = 0;
      passo();
      // primitiva desta volta pelo PWM: F contrapulso (alguma roda empurrada contra o sentido em que gira), E e D pivô
      // (rodas opostas), R reta (as duas para a frente)
      bool contra = (float)pwmE * cinematica_roda_esq() < 0 || (float)pwmD * cinematica_roda_dir() < 0;
      char c = contra ? 'F' : (pwmE > 0 && pwmD > 0) ? 'R' : (pwmE < 0 && pwmD > 0) ? 'E' : (pwmE > 0 && pwmD < 0) ? 'D' : 'F';
      if (c == 'F') { cand = 0; continue; }
      cheio = cheio && abs(pwmE) == 255 && abs(pwmD) == 255;
      // uma primitiva conta com 3 voltas seguidas (no fim do contrapulso uma roda pode passar do zero numa volta)
      if (c != cand) { cand = c; nCand = 0; candGiro = cinematica_giro(); candDist = cinematica_dist(); }
      if (++nCand == 3 && c != ant) {
        // o rumo vale no começo da reta (pivô e contrapulso já feitos); a reta vale no começo do pivô seguinte
        if (c == 'R') { if (nPivo < 2) rumoPivo[nPivo] = candGiro - g0; nPivo++; dReta0 = candDist; }
        else if (ant == 'R') { if (nReta < 2) reta[nReta] = candDist - dReta0; nReta++; }
        if (ns < 15) seq[ns++] = c;
        ant = c;
      }
    }
    if (ant == 'R' && nReta < 2) reta[nReta++] = cinematica_dist() - dReta0;
    (void)d0;
    bool formato = ns == 4 && seq[1] == 'R' && seq[3] == 'R' && ((seq[0] == 'E' && seq[2] == 'D') || (seq[0] == 'D' && seq[2] == 'E'));
    printf("        primitivas do zigue-zague: %s\n", seq);
    confere(formato, "LEQUE: pivô, reta, pivô para o outro lado, reta", ns);
    confere(cheio, "LEQUE: pivôs e retas com as duas rodas em 100% (primitivas do livro)", cheio);
    int S = seq[0] == 'E' ? 1 : -1;
    // com o contrapulso descontado, o ângulo e a distância caem no alvo
    confere(fabsf(rumoPivo[0] - (3 + S * ZIG_GIRO1_DEG)) <= 1.5f, "LEQUE: primeiro pivô a ZIG_GIRO1_DEG do oponente, para o lado sorteado", rumoPivo[0]);
    confere(fabsf(reta[0] - ZIG_RETA1_MM) <= 3, "LEQUE: primeira reta, com o contrapulso (mm)", reta[0]);
    confere(fabsf(rumoPivo[1] - (3 - S * ZIG_GIRO2_DEG)) <= 1.5f, "LEQUE: segundo pivô até ZIG_GIRO2_DEG além do oponente, do outro lado", rumoPivo[1]);
    confere(fabsf(reta[1] - ZIG_RETA2_MM) <= 3, "LEQUE: segunda reta, com o contrapulso (mm)", reta[1]);
    confere(estado_atual() != LEQUE, "LEQUE: depois da segunda reta, a escolha normal (mira ou ataque)", estado_atual());
  }
#endif
#if ZIG_MODO == 1 && ZIG_INVESTIDA_MM > 0
  // investida perto no começo do zigue-zague: vira de frente em vez de mostrar a lateral
  largadaComOponente(0x04, 600);
  confere(estado_atual() == MIRA || estado_atual() == ATAQUE, "LEQUE com o oponente vindo rápido e perto: vira de frente", estado_atual());
#endif
  // centrado perto no meio do zigue-zague: ataque na hora
  largadaComOponente(0x04, 0);
  oponente(true, 40, 400); P.op.aproximacao = 0; passo(60);
  confere(estado_atual() == LEQUE, "LEQUE: oponente de lado e longe, o zigue-zague continua", estado_atual());
  oponente(true, 2, ZIG_PERTO_MM - 10); passo(4);
  confere(estado_atual() == ATAQUE, "LEQUE perto do oponente: ataque direto", estado_atual());
#if ZIG_MODO == 2
  // oponente sumido por pouco no zigue-zague, com a caixa ainda no mapa: segue para a caixa; sumido demais, busca
  largadaComOponente(0x04, 0); passo(40);
  sumido(100); passo(4);
  confere(estado_atual() == LEQUE && pwmE + pwmD > 150, "LEQUE com o oponente sumido ha 100 ms: segue a caixa, andando", pwmE + pwmD);
  sumido(MANOBRA_PERDE_MS + 100); passo(4);
  confere(estado_atual() == BUSCA, "LEQUE com o oponente sumido ha mais de MANOBRA_PERDE_MS: busca", estado_atual());
  P.op.ms_sem_ver = 0;
#endif
  // borda no meio do zigue-zague: fuga na hora, como em qualquer estado
  largadaComOponente(0x04, 0);
  passo(60); bordaFrente(0); passo(4);
  confere(estado_atual() == RECUO, "LEQUE com a borda na frente: RECUO na hora", estado_atual());
  semBorda();
  P.op.aproximacao = 0; dip = 0;

  // batida de frente (os dois sensores da frente juntos), sem localização e sem oponente: giro de 180 graus e BUSCA
  luta(); oponente(true, 2); passo(400);
  borda(true, true, false, false); oponente(false, 0); passo(60);
  confere(estado_atual() == RECUO, "batida de frente: RECUO", estado_atual());
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 800) passo(); }
  confere(estado_atual() == GIRO_BORDA, "batida de frente: GIRO_BORDA depois da re minima", estado_atual());
  { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
  confere(fabsf(cinematica_giro()) >= ANG_GIRO_FRENTE - 12, "batida de frente: giro de cerca de 180 graus (estimado)", fabsf(cinematica_giro()));
  passaSaida();
  confere(estado_atual() == BUSCA, "batida de frente sem oponente: volta a procurar", estado_atual());

  // batida torta: o sensor da esquerda toca, o robô ainda anda no embalo e o da direita toca depois; o giro fica
  // entre o de um sensor (135) e o de frente (180), para a direita
  luta(); oponente(true, 2); passo(400);
  bordaFrente(-1); oponente(false, 0); passo(20);
  borda(true, true, false, false); passo(40);
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 800) passo(); }
  passo(60);
  confere(estado_atual() == GIRO_BORDA && pwmE > 0 && pwmD < 0, "batida torta pela esquerda: giro para a direita", pwmE);
  { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
  confere(fabsf(cinematica_giro()) > ANG_GIRO_BORDA - 5 && fabsf(cinematica_giro()) < ANG_GIRO_FRENTE - 5,
          "batida torta: giro entre 135 e 180 graus (180 menos o angulo da batida)", fabsf(cinematica_giro()));

  // giro da borda com o oponente aparecendo no meio: o giro para e o robô vai atrás dele
  luta(); oponente(true, 2); passo(400);
  bordaFrente(-1); oponente(false, 0); passo(40);
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 800) passo(); }
  passo(60);
  oponente(true, 5); passo(4);
  confere(estado_atual() == ATAQUE || estado_atual() == MIRA, "oponente visto no meio do giro da borda: o giro para", estado_atual());

  // o robô nunca para sozinho (pedido do Felipe, 17/11): com o oponente encostado na frente e um sensor da frente (ou os
  // dois) no branco, a fuga termina na BUSCA e a luta segue; só o botão de início, o stop e o go levam à ESPERA
  for (uint8_t dois = 0; dois <= 1; dois++) {
    luta(); oponente(true, 2, 20); P.op.contato = true; passo(400);
    if (dois) borda(true, true, false, false); else bordaFrente(-1);
    passo(40);
    confere(estado_atual() == RECUO, dois ? "dois sensores da frente com o oponente: a batida comeca com o RECUO" : "um sensor da frente com o oponente: a batida comeca com o RECUO", estado_atual());
    semBorda(); oponente(false, 0); P.op.contato = false;
    { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 800) passo(); }
    { uint32_t tg = millis(); while (estado_atual() == GIRO_BORDA && millis() - tg < 2000) passo(); }
    passaSaida();
    confere(estado_atual() == BUSCA, dois ? "dois sensores da frente com o oponente: volta a procurar" : "um sensor da frente com o oponente: volta a procurar", estado_atual());
    passo(1000);
    confere(estado_atual() != ESPERA, dois ? "dois sensores da frente com o oponente: continua em luta, nunca para sozinho" : "um sensor da frente com o oponente: continua em luta, nunca para sozinho", estado_atual());
  }

  // BUSCA sem pista (Rush), varredura de BUSCA_VARRE_DEG para cada lado da frente de quando ela começou, com ou sem a
  // localização: com o centro do dojô estimado atrás (120 graus), a varredura continua em volta da frente, onde o
  // oponente sumiu (de 30/10 à tarde até a noite ela ficou centrada no centro do dojô)
  for (int loc = 0; loc <= 1; loc++) {
    luta(); oponente(false, 0);
    if (loc) { P.arena.valida = P.arena.confiavel = true; P.arena.dist = 100; P.arena.ang = 120; P.arena.sigma = 30; }
    float g0 = cinematica_giro(), gMin = 0, gMax = 0;
    for (int k = 0; k < 2000; k++) {
      passo(2);
      float g = cinematica_giro() - g0;
      if (g < gMin) gMin = g;
      if (g > gMax) gMax = g;
    }
    confere(gMax > BUSCA_VARRE_DEG - 10 && gMax < BUSCA_VARRE_DEG + 30, loc ? "BUSCA localizada: primeira ponta da varredura a +BUSCA_VARRE_DEG"
                                                                              : "BUSCA sem localizacao: ponta da varredura a +BUSCA_VARRE_DEG", gMax);
    confere(gMin < -BUSCA_VARRE_DEG + 10 && gMin > -BUSCA_VARRE_DEG - 30, loc ? "BUSCA localizada: a varredura fica em volta da frente"
                                                                              : "BUSCA sem localizacao: a varredura fica na metade da frente", gMin);
  }
  P.arena = Arena{};

  // depois de BUSCA_PONTAS_VOLTA pontas da varredura sem achar nada (3 para cada lado), uma volta inteira no eixo
  luta(); oponente(false, 0);
  {
    float g0 = cinematica_giro(), gMin = 0, gMax = 0;
    int k = 0;
    for (; k < 8000 && gMax - gMin < 450; k++) {
      passo(2);
      float g = cinematica_giro() - g0;
      if (g < gMin) gMin = g;
      if (g > gMax) gMax = g;
    }
    confere(gMax - gMin >= 450, "BUSCA sem pista: depois de 3 pontas para cada lado, volta inteira no eixo", gMax - gMin);
    confere(k * 2 > 5000, "... e so depois das 6 pontas (mais de 5 s de varredura)", k * 2);
  }
  // escala do giro (comando giro): com o robô girando metade do que o modelo calcula, a estimativa cai pela metade
  luta(); oponente(false, 0); passo(300);
  { float w1 = cinematica_w_dps(); cinematica_giro_escala(0.5f); float w2 = cinematica_w_dps(); cinematica_giro_escala(1.0f);
    confere(fabsf(w2 - 0.5f * w1) < 1 && fabsf(w1) > 100, "escala do giro 0,5: giro estimado pela metade", w2); }

  // BUSCA atrás da caixa do rastreador (rumo provável, sem sensor confirmando): giro proporcional ao ângulo, como na
  // mira, andando em curva até BUSCA_CAIXA_DEG e girando no eixo acima disso
  auto caixa = [&](float ang) {
    oponente(false, 0);
    P.op.angulo = ang; P.op.existe = 0.8f; P.op.confianca = 0.5f;
    P.rumo.modo = RUMO_PROVAVEL; P.rumo.angulo = ang; P.rumo.dist_mm = 200;
  };
  luta(); caixa(10); passo(300);
  confere(estado_atual() == BUSCA && pwmE > 0 && pwmD > pwmE, "BUSCA com a caixa a +10 graus: curva para a esquerda, andando", pwmD - pwmE);
  float w10 = cinematica_w_dps();
  caixa(20); passo(300);
  confere(cinematica_w_dps() > w10 * 1.5f, "BUSCA com a caixa a +20 graus: giro maior (proporcional ao angulo)", cinematica_w_dps() - w10);
  caixa(-60); passo(300);
  confere(pwmE > 0 && pwmD < 0 && fabsf(cinematica_v_mms()) < 30, "BUSCA com a caixa a -60 graus: giro no eixo para a direita", cinematica_w_dps());
  caixa(0); passo(300);
  confere(pwmE > 100 && abs(pwmE - pwmD) <= 4, "BUSCA com a caixa na frente: anda reto", pwmE - pwmD);

  // ATAQUE às cegas depois do contato: empurrão reto até EMPURRA_SEGURA_MS, mesmo com a caixa do rastreador pulando para o
  // lado (com o oponente colado ela pula; seguir a caixa virava toquinho no robô em 31/10)
  luta(); oponente(true, 0, 30); P.op.contato = true; passo(200);
  confere(estado_atual() == ATAQUE, "contato de frente: ATAQUE", estado_atual());
  caixa(45); passo(200);
  confere(estado_atual() == ATAQUE && pwmE > 230 && pwmD > 230, "ATAQUE sem ver, caixa pulando a +45 graus: segue empurrando reto", pwmE - pwmD);

  // localização conferida na borda: a frente no branco com o centro do dojô estimado na frente é localização errada; por
  // ARENA_DUVIDA_MS o giro da borda vai para longe da faixa, como sem localização, e não para o centro estimado
  luta(); oponente(false, 0);
  P.arena = Arena{}; P.arena.valida = P.arena.confiavel = true; P.arena.ang = 170; P.arena.dist = 300; P.arena.sigma = 20;
  bordaFrente(0); passo(4);
  confere(estados_arena_ok(), "frente no branco com o centro atras: localizacao continua valendo", estados_arena_ok());
  semBorda(); passo(1000);
  luta(); oponente(false, 0);
  P.arena = Arena{}; P.arena.valida = P.arena.confiavel = true; P.arena.ang = 10; P.arena.dist = 300; P.arena.sigma = 20;
  bordaFrente(-1); passo(4);
  confere(!estados_arena_ok(), "frente no branco com o centro estimado na frente: localizacao fora de uso", estados_arena_ok());
  semBorda();
  { uint32_t tr = millis(); while (estado_atual() == RECUO && millis() - tr < 800) passo(); }
  confere(estado_atual() == GIRO_BORDA, "localizacao errada: GIRO_BORDA", estado_atual());
  passo(60);
  confere(pwmE > 0 && pwmD < 0, "localizacao errada, borda na esquerda: gira para a direita, longe da faixa", pwmE - pwmD);
  passo(ARENA_DUVIDA_MS);
  confere(estados_arena_ok(), "depois de ARENA_DUVIDA_MS a localizacao volta a valer", estados_arena_ok());
  P.arena = Arena{};

#if DIP4_FUNCAO == 0
  // DIP 4 (DIP4_FUNCAO 0): perfil escuro pedido aos sensores e travado no start; duas estratégias ligadas valem a de menor número
  dip = 0x08 | 0x06; luta();
  confere(estados_escuro() && perfilEscuro && !estados_rastreio(), "DIP4_FUNCAO 0, DIP 4 ligada: perfil escuro, sem rastreio", estados_escuro());
  { uint8_t d0 = dip; dip = 0; luta(); confere(!estados_escuro() && !perfilEscuro, "DIP4_FUNCAO 0, 0000: Rush claro, como até 17/11", estados_escuro());
    dip = 0x0F; luta(); confere(estados_escuro() && !estados_rastreio() && chave_conflito(), "DIP4_FUNCAO 0, 1111: escuro, sem rastreio, com aviso de conflito", estados_escuro());
    dip = d0; luta(); }
  confere(estados_estrategia() == FLANK, "DIP 2 e 3 ligadas juntas: vale a DIP 2 (FLANK)", estados_estrategia());
  dip = 0; passo(100);
  confere(estados_estrategia() == FLANK && estados_escuro(), "chave mexida durante a luta: nada muda", estados_estrategia());
  dip = 0;
#else
  // DIP 4 (DIP4_FUNCAO 1, o padrão desde 17/11): rastreio travado no start; o perfil escuro só pelo comando "perfil escuro"
  dip = 0x08 | 0x06; luta();
  confere(estados_rastreio() && !estados_escuro() && !perfilEscuro, "DIP 4 ligada: rastreio, perfil claro", estados_rastreio());
  confere(estados_estrategia() == FLANK, "DIP 2 e 3 ligadas juntas: vale a DIP 2 (FLANK)", estados_estrategia());
  dip = 0; passo(100);
  confere(estados_estrategia() == FLANK && estados_rastreio(), "chave mexida durante a luta: nada muda", estados_estrategia());
  // o comando vale até a chave mexer (desde 02/12): primeiro a chave, depois o comando
  dip = 0x01; passo(40); chave_forca_escuro(1); luta();
  confere(estados_escuro() && perfilEscuro && !estados_rastreio(), "comando perfil escuro com a DIP 1: escuro, sem rastreio", estados_escuro());
  dip = 0x02; luta();
  confere(!estados_escuro() && !perfilEscuro && estados_estrategia() == FLANK, "chave mexida depois do comando: o comando sai, vale a chave (Flank, claro)", estados_escuro());
  chave_forca_escuro(-1); dip = 0;

  // combinações da chave com DIP4_FUNCAO 1 (24/11): 0000 e 1111 ligam o perfil escuro, as duas com o Rush
  {
    struct { uint8_t bits; Estrategia e; bool esc, rast, conf; const char* nome; } C[] = {
      {0x00, RUSH,    true,  false, false, "0000: Rush, escuro, ataque de sempre"},
      {0x01, RUSH,    false, false, false, "1000: Rush, claro, ataque de sempre"},
      {0x02, FLANK,   false, false, false, "0100: Flank, claro"},
      {0x04, FAN_OUT, false, false, false, "0010: Fan out, claro"},
      {0x08, RUSH,    false, true,  false, "0001: Rush, claro, rastreio"},
      {0x09, RUSH,    false, true,  false, "1001: Rush, claro, rastreio"},
      {0x0A, FLANK,   false, true,  false, "0101: Flank, claro, rastreio"},
      {0x0C, FAN_OUT, false, true,  false, "0011: Fan out, claro, rastreio"},
      {0x0F, RUSH,    true,  true,  false, "1111: Rush, escuro, rastreio, sem aviso de conflito"},
      {0x07, RUSH,    false, false, true,  "1110: Rush (a de menor número), claro, com aviso de conflito"},
      {0x0E, FLANK,   false, true,  true,  "0111: Flank, claro, rastreio, com aviso de conflito"},
    };
    for (auto& c : C) {
      dip = c.bits; luta();
      confere(estados_estrategia() == c.e && estados_escuro() == c.esc && perfilEscuro == c.esc && estados_rastreio() == c.rast &&
              chave_conflito() == c.conf, c.nome, c.bits);
    }
    dip = 0x00; passo(40); chave_forca_escuro(0); luta();
    confere(!estados_escuro() && !perfilEscuro, "comando perfil claro com 0000: claro (o comando passa por cima da chave)", estados_escuro());
    chave_forca_escuro(-1); dip = 0;
  }

  // Rastreio (DIP 4): o oponente simulado tem um rumo no dojô; o ângulo visto é esse rumo menos o giro do robô
  {
    float rumoOp = 0, distOp = 400;
    auto mundo = [&](int ms, float giroOp) {            // giroOp: graus/s com que o oponente muda de rumo no dojô
      for (int k = 0; k < ms; k += 2) {
        rumoOp += giroOp * 0.002f;
        float a = rumoOp - cinematica_giro();
        oponente(true, a, distOp);
        passo();
      }
    };
    auto vMax = [&](int ms, float giroOp) { float m = 0; for (int k = 0; k < ms; k += 10) { mundo(10, giroOp); m = fmaxf(m, fabsf(cinematica_v_mms())); } return m; };
    estados_rush_frente(false);
    // começo da luta: o oponente estava parado na contagem, então alinhado ele é atacado sem esperar a trava
    dip = 0x08; luta(); rumoOp = cinematica_giro() + 3; distOp = 400; mundo(4, 0);
    confere(estado_atual() == ATAQUE, "rastreio: na largada, oponente parado e alinhado: ATAQUE sem esperar", estado_atual());
    // depois da largada (RASTREIO_LARGADA_MS), o oponente que aparece precisa travar o rumo antes do ataque
    auto lutaRast = [&]() { dip = 0x08; luta(); oponente(false, 0); passo(RASTREIO_LARGADA_MS + 20); };
    lutaRast(); rumoOp = cinematica_giro() + 2; distOp = 400;
    mundo(20, 0);
    confere(estado_atual() == RASTREIO, "rastreio: oponente centrado a 40 cm vira RASTREIO, e nao ATAQUE direto", estado_atual());
    confere(fabsf(cinematica_v_mms()) < 30, "rastreio: no RASTREIO o robo nao avanca", cinematica_v_mms());
    { uint32_t t0 = millis(); while (estado_atual() == RASTREIO && millis() - t0 < 1000) mundo(2, 0);
      confere(estado_atual() == ATAQUE && millis() - t0 >= RASTREIO_TRAVA_MS - 30 && millis() - t0 <= RASTREIO_TRAVA_MS + 150,
              "rastreio: oponente parado, rumo travado: ATAQUE depois de ~RASTREIO_TRAVA_MS", millis() - t0); }

    // oponente girando em volta a 60 graus/s: o robo acompanha girando parado e nao ataca
    lutaRast(); rumoOp = cinematica_giro() + 30; distOp = 400;
    float giro0 = cinematica_giro();
    float vm = vMax(1500, 60);
    confere(estado_atual() == RASTREIO && vm < 40, "rastreio: oponente girando em volta por 1,5 s: segue em RASTREIO, sem avancar", vm);
    confere(cinematica_giro() - giro0 > 50, "rastreio: o robo acompanha o oponente girando no lugar", cinematica_giro() - giro0);
    confere(fabsf(rumoOp - cinematica_giro()) < 20, "rastreio: o oponente continua perto da frente", rumoOp - cinematica_giro());
    // o oponente para: o ataque sai
    { uint32_t t0 = millis(); while (estado_atual() == RASTREIO && millis() - t0 < 1500) mundo(2, 0);
      confere(estado_atual() == ATAQUE && millis() - t0 <= 700, "rastreio: o oponente parou: ATAQUE em menos de 0,7 s", millis() - t0); }
    // no ataque, longe, ele volta a andar de lado (salto de 25 graus): o ataque é desfeito e o robô mira de novo, parado
    mundo(100, 0);
    confere(estado_atual() == ATAQUE && cinematica_v_mms() > 300, "rastreio: atacando, o robo ganha velocidade", cinematica_v_mms());
    rumoOp += 25;
    { uint32_t t0 = millis(); while (estado_atual() == ATAQUE && millis() - t0 < 500) mundo(2, 0);
      confere(estado_atual() == RASTREIO && millis() - t0 <= RASTREIO_CORTA_MS + 30, "rastreio: oponente mudou de rumo no ataque: o ataque acaba em ~RASTREIO_CORTA_MS", millis() - t0); }
    mundo(250, 0);
    confere(fabsf(cinematica_v_mms()) < 120, "rastreio: depois do ataque desfeito o robo para e mira", cinematica_v_mms());
    // o oponente some por um instante no meio de um ataque já firme (o adversário preto falha na medida): desde 13/12 o
    // ataque segue reto, sem corte e sem a ré do contrapulso; a perda de vista é a do ataque normal (ATAQUE_SEGURA_MS)
    { uint16_t c0 = estados_rastreio_cortes();
      lutaRast(); rumoOp = cinematica_giro() + 2; distOp = 400;
      { uint32_t t0 = millis(); while (estado_atual() != ATAQUE && millis() - t0 < 1500) mundo(2, 0); }
      mundo(RASTREIO_ATAQUE_MIN_MS + 20, 0);
      confere(estado_atual() == ATAQUE, "rastreio: ataque firme depois de RASTREIO_ATAQUE_MIN_MS", estado_atual());
      int16_t pMin = 255;
      for (int k = 0; k < 60; k++) { oponente(false, 0); passo(); if (pwmE < pMin) pMin = pwmE; if (pwmD < pMin) pMin = pwmD; }
      confere(estado_atual() == ATAQUE && pMin > 0, "rastreio: oponente sumiu 120 ms no ataque firme: o ataque segue, sem re", pMin);
      mundo(100, 0);
      confere(estado_atual() == ATAQUE && estados_rastreio_cortes() == c0, "rastreio: a falha de medida nao conta corte", estados_rastreio_cortes());
      // de lado de verdade (45 graus, fora dos três ToF da frente): o ataque é desfeito e o robô para, sem contrapulso
      // (o giro parado até ele põe uma roda para trás; as duas para trás seria a ré do contrapulso)
      rumoOp += 45; int reMs = 0;
      { uint32_t t0 = millis(); while (estado_atual() == ATAQUE && millis() - t0 < 800) { mundo(2, 0); if (pwmE < -40 && pwmD < -40) reMs += 2; } }
      for (int k = 0; k < 100; k++) { mundo(2, 0); if (pwmE < -40 && pwmD < -40) reMs += 2; }
      confere(estado_atual() == RASTREIO, "rastreio: oponente de lado a 45 graus no ataque: o robo para e mira de novo", estado_atual());
      confere(reMs == 0, "rastreio: o ataque desfeito para sem o contrapulso de re (ms com as duas rodas para tras)", reMs); }

    // vaivém (competição de 01/12): no RASTREIO, esperando o oponente, as rodas iam e voltavam muito rápido, parecendo
    // travadas. O ângulo medido de um oponente quase na frente pula entre os sensores (-20, 0 e +20 graus), e o giro parado
    // seguia cada pulo: cada roda trocava de sentido a cada medida, com o tranco do feed-forward. O ângulo agora passa por
    // um filtro (RASTREIO_FILTRO_MS) e, dentro de RASTREIO_ALINHA_DEG, o robô não gira.
    { lutaRast(); rumoOp = cinematica_giro();
      const float pulo[3] = {20.0f, 0.0f, -20.0f};
      int trocas = 0, sinalAnt = 0;
      for (int k = 0; k < 1250; k++) {           // 0,5 s para acertar a frente e 2 s contados
        float a = rumoOp - cinematica_giro() + pulo[(k / 15) % 3];
        oponente(true, a, 600); passo();
        int s = pwmE > 30 ? 1 : pwmE < -30 ? -1 : 0;
        if (k >= 250 && s && s != sinalAnt) { if (sinalAnt) trocas++; }
        if (s) sinalAnt = s;
        if (estado_atual() != RASTREIO) break;
      }
      printf("        vaivem: %d trocas de sentido da roda esquerda no RASTREIO em 2 s (estado final %d)\n", trocas, (int)estado_atual());
      confere(trocas <= 2, "rastreio: angulo pulando entre -20, 0 e +20 graus: sem vaivem das rodas (trocas em 2 s)", trocas); }

    // oponente vindo de frente: ataque na hora, sem esperar a trava
    lutaRast(); rumoOp = cinematica_giro() + 1; distOp = 450;
    mundo(4, 0); P.op.aproximacao = 400; passo(10);
    confere(estado_atual() == ATAQUE, "rastreio: oponente vindo de frente a 400 mm/s: ATAQUE em 14 ms", estado_atual());
    // longe e sumido de vista no ataque: segue reto por ATAQUE_SEGURA_MS, como na DIP 4 desligada, e sem pista vai para
    // a BUSCA (desde 13/12; antes cortava na hora, com o contrapulso de ré)
    passo(RASTREIO_ATAQUE_MIN_MS);
    oponente(false, 0); passo(4);
    confere(estado_atual() == ATAQUE, "rastreio: oponente sumiu longe no meio do ataque: segue reto um instante", estado_atual());
    passo(300);
    confere(estado_atual() == BUSCA, "rastreio: sem pista do oponente, BUSCA", estado_atual());

    // perto (a ate RASTREIO_PERTO_MM) ou encostado: ataque de sempre, sem trava nem corte
    lutaRast(); rumoOp = cinematica_giro() + 8; distOp = 120;
    mundo(6, 0);
    confere(estado_atual() == ATAQUE, "rastreio: oponente a 12 cm e 8 graus: ATAQUE direto", estado_atual());
    { uint16_t c0 = estados_rastreio_cortes(); rumoOp += 20; mundo(400, 0);
      confere(estado_atual() == ATAQUE && estados_rastreio_cortes() == c0,
              "rastreio: perto, oponente a 28 graus: sem corte, mira de novo e volta ao ATAQUE", estado_atual()); }
    dip = 0x08; luta(); oponente(true, 25, 300); P.op.contato = true; passo(4);
    confere(estado_atual() == ATAQUE, "rastreio: oponente encostado: ATAQUE direto", estado_atual());
    P.op.contato = false;

    // a borda continua com prioridade no RASTREIO
    lutaRast(); rumoOp = cinematica_giro() + 20; distOp = 400; mundo(20, 0);
    confere(estado_atual() == RASTREIO, "rastreio: oponente a 20 graus: RASTREIO", estado_atual());
    bordaFrente(-1); passo();
    confere(estado_atual() == RECUO, "rastreio: borda na frente no RASTREIO: RECUO na mesma volta", estado_atual());
    semBorda(); oponente(false, 0); passo(1500); passaSaida();

    // DIP 4 desligada: o mesmo oponente parado e centrado vai direto para o ATAQUE, como sempre
    dip = 0; luta(); oponente(true, 2, 400); passo(4);
    confere(estado_atual() == ATAQUE && !estados_rastreio(), "DIP 4 desligada: oponente centrado, ATAQUE direto (sem rastreio)", estado_atual());
    // comando "rastreio 1" liga sem a chave, e "rastreio chave" volta a seguir a DIP
    chave_forca_rastreio(1); dip = 0; luta();
    confere(estados_rastreio(), "comando rastreio 1 com a DIP 4 desligada: rastreio ligado", estados_rastreio());
    chave_forca_rastreio(-1); dip = 0; luta();
    confere(!estados_rastreio(), "comando rastreio chave: volta a seguir a DIP 4 (desligada)", estados_rastreio());
    oponente(false, 0); semBorda();
  }
#endif

  // Aperto do botão durante o boot (02/12): a percepção entrega o start na primeira volta com o momento do aperto, e a
  // contagem conta a partir dele, para o robô não largar atrasado; no máximo START_BOOT_RECUA_MAX_MS para trás
  {
    dip = 0; estados_parar(); semBorda(); oponente(false, 0); passo(400);
    P.saude.pronto = true; P.start = true; P.start_desde_ms = millis() - 1500; passo(); P.start_desde_ms = 0;
    confere(estado_atual() == CONTAGEM, "aperto no boot ha 1,5 s: contagem", estado_atual());
    passo(T_CONTAGEM_MS - 1500 - 40);
    confere(estado_atual() == CONTAGEM, "aperto no boot: ainda parado 40 ms antes de 5 s depois do aperto", estado_atual());
    passo(80);
    confere(estado_atual() != CONTAGEM && estado_atual() != ESPERA, "aperto no boot: a luta comeca 5 s depois do aperto", estado_atual());
    estados_parar(); passo(400);
    P.start = true; P.start_desde_ms = millis() - 4000; passo(); P.start_desde_ms = 0;
    passo(T_CONTAGEM_MS - START_BOOT_RECUA_MAX_MS - 40);
    confere(estado_atual() == CONTAGEM, "aperto no boot ha 4 s: ainda sobra T_CONTAGEM_MS - START_BOOT_RECUA_MAX_MS", estado_atual());
    passo(80);
    confere(estado_atual() != CONTAGEM && estado_atual() != ESPERA, "aperto no boot ha 4 s: luta depois do tempo minimo", estado_atual());
    estados_parar(); passo(400);
    // aperto normal (sem o momento do boot): 5 s inteiros, como sempre
    P.start = true; passo(); passo(T_CONTAGEM_MS - 40);
    confere(estado_atual() == CONTAGEM, "aperto normal: 5 s inteiros de contagem", estado_atual());
    passo(80);
    confere(estado_atual() != CONTAGEM && estado_atual() != ESPERA, "aperto normal: luta depois de 5 s", estado_atual());
    estados_parar(); passo(400);
  }

  printf("\n%s: %d falha(s)\n", falhas ? "ERRO" : "OK", falhas);
  return falhas ? 1 : 0;
}
