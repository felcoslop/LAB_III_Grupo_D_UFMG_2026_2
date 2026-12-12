// percepcao.cpp
// Este módulo junta todos os sensores em uma foto só, a struct P declarada no percepcao.h.
// A cada volta do loop ele lê a chave DIP, pega a estimativa do oponente (oponente.cpp, que
// roda a leitura dos ToF e o rastreador no núcleo 0), calcula o rumo, lê a linha branca
// (borda.cpp), atualiza a localização no dojô (arena.cpp) e a saúde dos sensores. Um sensor
// novo no futuro (IMU, encoder) entra criando o módulo dele e preenchendo um campo novo de P aqui.

#include "percepcao.h"
#include "config.h"
#include "telemetria.h"
#include "oponente.h"
#include "borda.h"
#include "arena.h"
#include "chave.h"
#include "cinematica.h"
#include "estados.h"
#include <Wire.h>
#include "botao.h"

Percepcao P;   // foto do mundo, lida pela máquina de estados (estados.cpp) e pelo debug.cpp

static FiltroBotao botaoStart;       // filtro do botão de início (botao.h)
static BotaoBoot botaoBoot;          // aperto aceito durante o boot, guardado para o loop (botao.h)
static volatile bool botaoBootAtivo = false;   // amostragem do boot ligada
#ifdef ARDUINO_ARCH_ESP32
#include <esp_timer.h>
static esp_timer_handle_t tmBotaoBoot = nullptr;
#endif
static bool botaoApertado() { return digitalRead(PINO_START) == (START_ATIVO_ALTO ? HIGH : LOW); }
static void configuraBotao() {
  // botão ao 3,3 V com o pull-down interno, ou ao GND com o pull-up; os GPIO 34 a 39 não têm nenhum dos dois (resistor externo)
  pinMode(PINO_START, PINO_START >= 34 ? INPUT : (START_ATIVO_ALTO ? INPUT_PULLDOWN : INPUT_PULLUP));
}
// uma amostra do boot (tarefa do esp_timer, a cada 2 ms): o mesmo filtro e a mesma regra do loop (só depois de ver o botão
// solto, aperto de START_SEGURA_MS); o primeiro aperto aceito fica guardado para o loop
static void amostraBotaoBoot(void*) {
  if (botaoBootAtivo) botaoBoot.amostra(botaoApertado(), millis(), START_SEGURA_MS);
}
void percepcao_botao_boot_inicia() {
  configuraBotao();
  botaoBoot.f = &botaoStart;
#ifdef ARDUINO_ARCH_ESP32
  esp_timer_create_args_t a = {};
  a.callback = amostraBotaoBoot;
  a.name = "botao_boot";
  if (esp_timer_create(&a, &tmBotaoBoot) == ESP_OK) {
    botaoBootAtivo = true;
    if (esp_timer_start_periodic(tmBotaoBoot, 2000) != ESP_OK) botaoBootAtivo = false;
  }
#else
  botaoBootAtivo = true;                 // no computador, o teste chama a amostra à mão (percepcao_botao_boot_amostra)
#endif
}
void percepcao_botao_boot_fim() {
  botaoBootAtivo = false;
#ifdef ARDUINO_ARCH_ESP32
  if (tmBotaoBoot) {
    esp_timer_stop(tmBotaoBoot);
    delay(3);                            // uma amostra que já tinha começado termina antes de o loop usar o filtro
    esp_timer_delete(tmBotaoBoot);
    tmBotaoBoot = nullptr;
  }
#endif
}
bool percepcao_start_no_boot() { return botaoBoot.guardado; }
void percepcao_botao_boot_amostra() { amostraBotaoBoot(nullptr); }   // testes no computador
static bool     avisouBotao = false;
static uint32_t tCicloAnt = 0;      // início da volta anterior do loop, para medir o ciclo
static uint32_t tContato = 0;       // última vez em que o oponente estava colado na frente
static bool     teveContato = false;
static uint32_t tBordaSem = 0;      // última vez sem nenhuma borda confirmada

// O rumo é a seta do painel. Com o oponente visto, a seta aponta para ele; com o oponente
// perdido há pouco, aponta para onde o mapa diz que ele está; sem pista, aponta para o giro
// que faz os cones dos sensores varrerem os pontos cegos (valor calculado no rastreador.cpp).
static void atualizaRumo() {
  const Oponente& o = P.op;
  Rumo& r = P.rumo;
  r.dist_mm = sqrtf(o.x * o.x + o.y * o.y);
  if (o.visto)                                              { r.modo = o.centrado ? RUMO_ATACAR : RUMO_MIRAR; r.angulo = o.angulo; }
  else if (o.existe >= 0.3f && o.confianca >= 0.15f)        { r.modo = RUMO_PROVAVEL; r.angulo = o.angulo; }
  else {
    r.modo = RUMO_PROCURAR;
    r.dist_mm = 0;
    // quando o mapa não tem pista nenhuma (o giro quase não cobre nada novo), o robô
    // continua girando para o último lado em que o oponente apareceu
    if (o.busca_ganho >= 0.05f) r.angulo = o.busca_ang;
    else                        r.angulo = 90.0f * (o.lado_ultimo != 0 ? o.lado_ultimo : 1);
  }
}

// A saúde conta quantos ToF respondem; com menos de TOF_MINIMO_PARA_LUTAR o robô não inicia.
static void atualizaSaude() {
  P.saude.tof_total   = N_TOF;
  P.saude.tof_mascara = tof_mascara_ok();
  P.saude.tof_ok      = __builtin_popcount(P.saude.tof_mascara);   // contagem dos bits ligados
  P.saude.pronto      = P.saude.tof_ok >= TOF_MINIMO_PARA_LUTAR;
}

void percepcao_init() {
  memset(&P, 0, sizeof(P));
  configuraBotao();
  chave_init();                        // chave DIP: estratégia e perfil do oponente (chave.cpp)
  arena_init();                        // a localização começa no start (estados.cpp)

  Wire.begin(PINO_SDA, PINO_SCL);
  Wire.setClock(I2C_CLOCK_HZ);
  Wire.setTimeOut(20);                 // timeout curto: um sensor travado não trava o robô

  uint8_t n = tof_init();              // os ToF são ligados um por um (oponente.cpp)
  Log.printf("# ToF: %u de %u sensores OK\n", n, (unsigned)N_TOF);
  borda_init();                        // leitura da calibração da borda (borda.cpp)
  atualizaSaude();
  tCicloAnt = micros();
}

void percepcao_atualiza() {
  tof_ignora_tras(estados_ignora_tras());   // largada: os ToF de trás não contam por um tempo (estados.cpp)
  // medição do tempo de cada volta do loop (aparece no comando "tempo")
  uint32_t us = micros();
  P.saude.ciclo_us = us - tCicloAnt;
  if (P.saude.ciclo_us > P.saude.ciclo_us_max) P.saude.ciclo_us_max = P.saude.ciclo_us;
  tCicloAnt = us;
  P.t_ms = millis();

  chave_atualiza();          // chave DIP com filtro de 30 ms (chave.cpp)
  tof_atualiza();            // sem a tarefa do núcleo 0: leitura dos ToF e passo do rastreador aqui
  oponente_funde(P.op);      // estimativa pronta do oponente (oponente.cpp + rastreador.cpp)
  // Contato: oponente visto colado na frente. Depois que ele cola, o ToF pode perder a leitura
  // (alvo encostado na lente), então o contato continua valendo por T_SEGURA_CONTATO_MS.
  if (P.op.visto && P.op.dist_mm >= 0 && P.op.dist_mm <= CONTATO_MM && fabsf(P.op.angulo) <= 30) {
    tContato = P.t_ms; teveContato = true;
  }
  P.op.contato = teveContato && P.t_ms - tContato <= T_SEGURA_CONTATO_MS;
  atualizaRumo();
  borda_atualiza(P.borda);   // leitura e confirmação da linha branca (borda.cpp)
  oponente_borda_tras(P.borda.tras);
  // Localização no dojô com o movimento estimado das rodas e a borda (arena.cpp). O modelo das
  // rodas não sabe se o robô está preso: com o oponente encostado em qualquer lado (visto pelo
  // rastreador ou colado num ToF, abaixo da leitura mínima), ou com a borda vista por mais de
  // 150 ms seguidos (fuga que não sai do lugar, robô travado entre a borda e o oponente), o
  // movimento entra como incerto.
  if (!P.borda.detectada) tBordaSem = P.t_ms;
  bool perto = P.op.existe >= 0.5f && P.rumo.dist_mm > 0 && P.rumo.dist_mm < 240;
  P.op.colados = tof_colados(150);
  // frente livre: todos os ToF da frente (até 30 graus) com medida válida e nada no alcance, há FRENTE_LIVRE_MS
#if FRENTE_LIVRE_MS > 0
  {
    static uint32_t tLivre = 0;
    bool livre = false, algum = false;
    for (uint8_t i = 0; i < N_TOF; i++) {
      if (abs(TOF[i].ang) > 30 || !tof_ok(i)) continue;
      algum = true;
      if (tof_cru(i) != -1) { algum = false; break; }   // -1 = medida válida sem nada no alcance
    }
    livre = algum;
    if (!livre) tLivre = 0;
    else if (!tLivre) tLivre = marca_ms(P.t_ms);
    P.op.frente_livre = tLivre && P.t_ms - tLivre >= FRENTE_LIVRE_MS;
  }
#else
  P.op.frente_livre = false;
#endif
  bool incerto = P.op.contato || perto || P.op.colados || P.t_ms - tBordaSem > 150;
  arena_atualiza(cinematica_v_mms(), cinematica_w_dps(), P.borda.cru, P.borda.mascara, incerto);
  arena_le(P.arena);
  atualizaSaude();

  // Botão de início: com START_ATIVO_ALTO, nível alto significa apertado; o evento P.start sai uma vez por aperto, depois
  // do filtro (botao.h).
  // na ESPERA o aperto só larga (START_SEGURA_MS); na contagem e na luta ele para o robô e exige mais (START_PARA_SEGURA_MS).
  // Com o controle remoto mexendo as rodas na ESPERA, o aperto que larga também exige START_PARA_SEGURA_MS (ruído dos
  // motores no fio do botão, config.h)
  const uint32_t segura = estado_atual() != ESPERA ? START_PARA_SEGURA_MS
                        : estados_rodas_no_controle(P.t_ms) ? START_PARA_SEGURA_MS : START_SEGURA_MS;
  P.start = botaoStart.atualiza(botaoApertado(), P.t_ms, segura);
  P.start_desde_ms = 0;
  // aperto aceito durante o boot (setup): vale como start na primeira volta, com a contagem a partir do aperto
  uint32_t tBoot;
  if (!botaoBootAtivo && botaoBoot.entrega(tBoot) && estado_atual() == ESPERA) {
    P.start = true; P.start_desde_ms = tBoot;
    Log.printf("# botao de inicio apertado durante o boot (%lu ms atras): vale como start\n", (unsigned long)(P.t_ms - tBoot));
  }
  if (!avisouBotao && botaoStart.presoDesdeOBoot() && P.t_ms > 2000) {
    avisouBotao = true;
    Log.printf("! botao de inicio (GPIO %d) lido como apertado desde o boot: %s. "
               "Ele so vale depois de ser visto solto; use o comando go ou o painel.\n", (int)PINO_START,
               START_ATIVO_ALTO ? "botao em curto ou fio no pino errado (uma perna no S do trio, a outra no V)"
                                : "botao em curto ou fio no pino errado (uma perna no S do trio, a outra no G)");
  }
}

// Nova tentativa automática nos sensores que caíram, liberada só com o robô parado, porque
// religar um sensor bloqueia o I2C por uns 20 ms. Quem faz a tentativa é a tarefa dos sensores.
void percepcao_manutencao(bool parado) {
  static bool ant = false;
  tof_libera_manutencao(parado);
  if (parado && !ant) tCicloAnt = micros();
  ant = parado;
}
