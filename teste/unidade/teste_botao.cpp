// teste_botao.cpp
// Testes do filtro do botão de início (firmware/sumo_esp32/botao.h), no computador, e da pinagem do config.h. O loop
// do firmware é imitado com uma leitura por milissegundo ("apertado" é o nível de START_ATIVO_ALTO). Confere que um
// aperto de verdade dá exatamente um start, que pulsos curtos (ruído dos motores nos jumpers, ou os pulsos de 80 ns do
// ESP32 nos GPIO 36 e 39) nunca dão start, que um pino preso em "apertado" desde o boot (botão em curto ou fio no lugar
// errado) não dá a largada e é reconhecido, e que o botão trepidando ao ser apertado ainda dá um start só. Na pinagem,
// confere que nenhum GPIO tem dois usos e que cada função está num pino que dá conta dela (sensor de linha no ADC1,
// botão e chave DIP com resistor interno, saídas fora dos GPIO 34 a 39, nada nos pinos da flash e da USB).
// Uso: g++ -std=c++11 -Wall -Wextra -I teste/unidade/stub -I firmware/sumo_esp32 teste/unidade/teste_botao.cpp -o t && ./t
#include <cstdio>
#include <cstdlib>
#include "botao.h"
#include "config.h"

static const uint32_t SEGURA = START_SEGURA_MS;
static int falhas = 0;
static void confere(bool ok, const char* oque, double valor = 0) {
  printf("%s  %-80s %8.0f\n", ok ? "ok   " : "FALHA", oque, valor);
  if (!ok) falhas++;
}

struct Loop {
  FiltroBotao f;
  uint32_t t = 0;
  int starts = 0;
  // roda ms voltas com o pino em "baixo" (apertado) ou não
  void roda(uint32_t ms, bool baixo) { for (uint32_t i = 0; i < ms; i++) { if (f.atualiza(baixo, t, SEGURA)) starts++; t++; } }
};

int main() {
  // 1. boot com o botão solto, depois um aperto de 150 ms e outro de 300 ms
  {
    Loop l; l.roda(500, false);
    confere(l.starts == 0 && !l.f.presoDesdeOBoot(), "boot com o botão solto: nenhum start e o botão visto solto");
    l.roda(150, true);
    confere(l.starts == 1, "aperto de 150 ms: exatamente um start", l.starts);
    l.roda(400, false); l.roda(300, true); l.roda(100, false);
    confere(l.starts == 2, "segundo aperto: o segundo start (segurar não repete)", l.starts);
  }
  // 2. o start sai SEGURA ms depois de apertar, não antes
  {
    Loop l; l.roda(200, false);
    uint32_t t0 = l.t; int quando = -1;
    for (uint32_t i = 0; i < 100; i++) { if (l.f.atualiza(true, l.t, SEGURA) && quando < 0) quando = (int)(l.t - t0); l.t++; }
    confere(quando == (int)SEGURA && SEGURA >= 5 && SEGURA <= 100, "o start sai depois de START_SEGURA_MS de aperto contínuo (ms)", quando);
  }
  // 3. pulsos falsos: uma leitura de "apertado" a cada 3 a 40 ms, por 10 minutos, e grupos de até 5 leituras seguidas
  {
    Loop l; l.roda(300, false);
    srand(7);
    uint32_t fim = l.t + 600000;
    int pulsos = 0;
    while (l.t < fim) {
      l.roda(3 + rand() % 38, false);
      int n = 1 + (rand() % 100 < 10 ? rand() % 5 : 0);
      l.roda(n, true); pulsos++;
    }
    confere(l.starts == 0, "pulsos falsos de 1 a 5 ms em 10 minutos: nenhum start", pulsos);
    l.roda(100, true);
    confere(l.starts == 1, "e logo depois um aperto de verdade ainda funciona", l.starts);
  }
  // 3b. aperto que PARA o robô (contagem e luta): exige START_PARA_SEGURA_MS, um pouco mais que o aperto que larga, então
  // pulsos de ruído de até 60 ms no meio da luta não desligam o robô, e um toque normal de dedo (100 ms) para. Com 250 ms
  // (02/12 a 11/12) o toque normal não parava o robô.
  {
    const uint32_t PARA = START_PARA_SEGURA_MS;
    confere(PARA > SEGURA && PARA <= 100, "START_PARA_SEGURA_MS é maior que START_SEGURA_MS e cabe num toque de dedo", PARA);
    FiltroBotao f; uint32_t t = 0; int paradas = 0;
    auto roda = [&](uint32_t ms, bool baixo) { for (uint32_t i = 0; i < ms; i++) { if (f.atualiza(baixo, t, PARA)) paradas++; t++; } };
    roda(500, false);
    srand(11);
    uint32_t fim = t + 600000; int pulsos = 0;
    while (t < fim) { roda(3 + rand() % 200, false); roda(1 + rand() % 60, true); pulsos++; }
    confere(paradas == 0, "pulsos falsos de até 60 ms em 10 minutos: o robô nunca para", pulsos);
    roda(300, false); roda(100, true);
    confere(paradas == 1, "toque de dedo (100 ms): para o robô", paradas);
    roda(300, false); roda(150, true);
    confere(paradas == 2, "toque seguinte (150 ms): conta de novo", paradas);
  }
  // 4. pino preso em "apertado" desde o boot (botão em curto ou fio errado): nada de largada, e o firmware sabe disso
  {
    Loop l; l.roda(5000, true);
    confere(l.starts == 0 && l.f.presoDesdeOBoot(), "pino apertado desde o boot: nenhum start e o defeito é reconhecido", l.starts);
    l.roda(100, false);                                 // fio corrigido ou botão solto: agora vale
    confere(!l.f.presoDesdeOBoot(), "solto pela primeira vez: o filtro passa a aceitar o botão");
    l.roda(100, true);
    confere(l.starts == 1, "e o aperto seguinte dá o start", l.starts);
  }
  // 5. botão trepidando ao apertar (8 ms alternando a cada 1 ms) e depois firme
  {
    Loop l; l.roda(300, false);
    for (int i = 0; i < 8; i++) l.roda(1, i % 2 == 0);
    l.roda(200, true); l.roda(10, false); l.roda(1, true); l.roda(300, false);   // trepida também ao soltar
    confere(l.starts == 1, "aperto com trepidação: um start só", l.starts);
  }
  // 6. toque curto demais (40 ms, mais que o ruído de 20 ms que dava largada falsa) não conta; um aperto normal de pessoa
  // (100 ms) conta
  {
    Loop l; l.roda(300, false); l.roda(40, true); l.roda(200, false);
    confere(l.starts == 0, "toque de 40 ms: não conta", l.starts);
    l.roda(100, true);
    confere(l.starts == 1, "aperto de 100 ms: conta", l.starts);
  }
  // 6b. aperto durante o boot (02/12: reiniciar a ESP e apertar logo em seguida não largava). O setup amostra o mesmo filtro
  // a cada 2 ms (BotaoBoot); o aperto aceito ali é entregue uma vez ao loop, que segue com o mesmo filtro.
  {
    FiltroBotao f; BotaoBoot b; b.f = &f; uint32_t t = 0, tAp = 0;
    auto boot = [&](uint32_t ms, bool ap) { for (uint32_t i = 0; i < ms; i += 2) { b.amostra(ap, t, SEGURA); t += 2; } };
    boot(300, false); boot(120, true);                           // solto e depois um aperto de 120 ms, ainda no setup
    confere(b.guardado, "aperto de 120 ms durante o setup: guardado", t);
    boot(400, true); boot(200, false);                           // continua segurando e solta: nada a mais
    confere(b.entrega(tAp) && tAp >= 300 && tAp <= 300 + SEGURA + 4, "o loop recebe o aperto do boot, com o momento dele", tAp);
    confere(!b.entrega(tAp), "a entrega acontece uma vez só", 0);
    int s = 0;
    for (uint32_t i = 0; i < 300; i++) { if (f.atualiza(false, t, SEGURA)) s++; t++; }
    for (uint32_t i = 0; i < 150; i++) { if (f.atualiza(true, t, SEGURA)) s++; t++; }
    confere(s == 1, "depois do boot o loop segue com o mesmo filtro: o próximo aperto vale", s);
  }
  {
    FiltroBotao f; BotaoBoot b; b.f = &f; uint32_t t = 0, tAp = 0;
    auto boot = [&](uint32_t ms, bool ap) { for (uint32_t i = 0; i < ms; i += 2) { b.amostra(ap, t, SEGURA); t += 2; } };
    boot(800, true);                                             // apertado desde antes de ligar (ou pino preso)
    confere(!b.guardado, "botao apertado desde o primeiro instante do boot: nao larga", 0);
    boot(200, false); boot(100, true);                           // solta e aperta de novo, ainda no setup
    confere(b.entrega(tAp), "solto e apertado de novo durante o setup: vale", tAp);
  }
  {
    FiltroBotao f; BotaoBoot b; b.f = &f; uint32_t t = 0;
    for (uint32_t i = 0; i < 400; i += 2) { b.amostra(false, t, SEGURA); t += 2; }
    for (uint32_t i = 0; i < 40; i += 2) { b.amostra(true, t, SEGURA); t += 2; }    // toque de 40 ms (ruído)
    for (uint32_t i = 0; i < 400; i += 2) { b.amostra(false, t, SEGURA); t += 2; }
    confere(!b.guardado, "toque de 40 ms durante o setup: nao conta", 0);
  }
  // 7. pinagem: um uso por GPIO, cada um num pino que serve
  {
    int uso[40] = {0};
    const char* nome[40] = {0};
    bool ok = true;
    auto marca = [&](int p, const char* n) {
      if (p < 0) return;
      if (p >= 40 || uso[p]) { printf("       GPIO %d: %s e %s\n", p, p < 40 && nome[p] ? nome[p] : "?", n); ok = false; return; }
      uso[p] = 1; nome[p] = n;
    };
    for (unsigned i = 0; i < TOF_MAX; i++) marca(TOF_TABELA[i].xshut, TOF_TABELA[i].nome);
    for (unsigned i = 0; i < N_BORDA; i++) marca(BORDA[i].pino, BORDA[i].nome);
    marca(PINO_DIP1, "DIP 1"); marca(PINO_DIP2, "DIP 2"); marca(PINO_DIP3, "DIP 3"); marca(PINO_DIP4, "DIP 4");
#ifdef PINO_DIP1_ALT
    marca(PINO_DIP1_ALT, "DIP 1 (segunda entrada)");
    confere(PINO_DIP1_ALT < 34 && PINO_DIP1_ALT != 0 && PINO_DIP1_ALT != 2 && PINO_DIP1_ALT != 5 && PINO_DIP1_ALT != 12 && PINO_DIP1_ALT != 15,
            "segunda entrada da via 1 num GPIO com pull-down e que nao pesa no boot", PINO_DIP1_ALT);
#endif
    marca(PINO_IN1, "IN1"); marca(PINO_IN2, "IN2"); marca(PINO_IN3, "IN3"); marca(PINO_IN4, "IN4");
    marca(PINO_SDA, "SDA"); marca(PINO_SCL, "SCL"); marca(PINO_START, "botão de início");
    marca(PINO_LED, "LED"); marca(PINO_LED_TRAVA, "LED de travado");
    confere(ok, "pinagem: nenhum GPIO com dois usos");
    bool adc1 = true;
    for (unsigned i = 0; i < N_BORDA; i++) adc1 = adc1 && BORDA[i].pino >= 32 && BORDA[i].pino <= 39;
    confere(adc1, "sensores de linha no ADC1 (GPIO 32 a 39), que funciona com o Wi-Fi ligado");
    const int dips[4] = {PINO_DIP1, PINO_DIP2, PINO_DIP3, PINO_DIP4};
    bool comPull = PINO_START < 34;
    for (int d : dips) comPull = comPull && d < 34;
    confere(comPull, "botão de início e chave DIP fora dos GPIO 34 a 39 (que não têm resistor interno)", PINO_START);
    bool saidas = PINO_IN1 < 34 && PINO_IN2 < 34 && PINO_IN3 < 34 && PINO_IN4 < 34;
    for (unsigned i = 0; i < TOF_MAX; i++) saidas = saidas && TOF_TABELA[i].xshut < 34;
    confere(saidas, "XSHUT e IN1 a IN4 em pinos de saída (fora dos GPIO 34 a 39)");
    bool proibidos = true;
    const int reservados[] = {0, 1, 3, 6, 7, 8, 9, 10, 11};
    for (int p : reservados) proibidos = proibidos && !uso[p];
    confere(proibidos, "nada no GPIO 0 (BOOT), 1 e 3 (USB) nem 6 a 11 (flash)");
    confere(PINO_START != 12 && PINO_START != 15 && PINO_START != 5,
            "botão de início fora dos pinos de boot que mudam a placa (12, 15 e 5)", PINO_START);
  }
  printf(falhas ? "\nERRO: %d falha(s)\n" : "\nOK: 0 falha(s)\n", falhas);
  return falhas ? 1 : 0;
}
