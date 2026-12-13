// sumo_esp32.ino
// Arquivo principal do firmware do robô sumô 1 kg do Grupo D (Laboratório de Sistemas III, UFMG).
// O setup inicializa cada módulo uma única vez e o loop chama os módulos em sequência.
// Nenhum módulo usa delay dentro do loop: cada um faz uma parte pequena do trabalho e
// devolve o controle, assim a borda e os motores nunca ficam parados esperando outra tarefa.
// O firmware nunca liga Bluetooth; o WiFi só existe com USAR_WIFI 1 no config.h (o valor de fábrica desde a v2.1.0; 0 compila sem rádio).
//
// Configuração usada na Arduino IDE: placa "ESP32 Dev Module", biblioteca "VL53L0X" da
// Pololu (versão 1.3.1) e monitor serial em 115200 com "Nova linha". O Partition Scheme
// padrão comporta o firmware sem o Wi-Fi; com USAR_WIFI 1 no core 3.x, use "Minimal SPIFFS (1.9MB APP with OTA)".
//
// Fluxo de dados: sensores (percepcao) geram a struct P, a máquina de estados (estados)
// lê P e pede avanço e giro para a cinemática (cinematica), que comanda os motores, e o debug
// mostra tudo pela USB no terminal e no painel.

#include <esp_system.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "telemetria.h"
#include "percepcao.h"
#include "motores.h"
#include "cinematica.h"
#include "estados.h"
#include "debug.h"
#include "ajustes.h"

void setup() {
  motores_init();          // os motores são configurados primeiro para o robô nascer parado
  cinematica_init();       // modelo das rodas zerado, com o robô freado (cinematica.cpp)
  // reinício no meio da luta por uma falha (queda de tensão, cão de guarda, erro): a luta continua, sem rádio (estados.cpp).
  // A decisão só lê a memória da RTC, o motivo do reinício e a marca de luta da NVS, e vem antes de tudo para o botão:
  const bool retoma = estados_reinicio_em_luta();
  // fora da retomada, o botão de início é amostrado desde já: um aperto durante o resto do setup (uns 2 s) vale como start
  if (!retoma) percepcao_botao_boot_inicia();
  Serial.setTxBufferSize(4096);   // buffer de 4 KB na serial: um print grande não segura o loop
  Serial.begin(SERIAL_BAUD);
  // depois de um reinício por falha (queda de tensão, travamento), a rede volta o quanto antes, sem a espera da serial:
  // com a rede de volta em menos de 1 s, o celular só se reassocia, sem trocar de rede (desde 13/12)
  if (!estados_reinicio_por_falha()) delay(300);
  ajustes_carrega();       // opções do painel gravadas na NVS (quantidade de ToF, modo autônomo...), antes de qualquer módulo
  Log.println(F("\n# ===== ROBO SUMO | ESP32 ====="));
  // data da compilação: se ela não muda depois de gravar, a gravação não aconteceu (por exemplo, programa grande demais
  // para o Partition Scheme escolhido) e o robô continua com o firmware antigo
  Log.printf("# firmware compilado em %s %s | USAR_WIFI %d | USAR_MOTORES %d | modo autonomo %s\n", __DATE__, __TIME__,
             (int)USAR_WIFI, (int)USAR_MOTORES, ajustes().autonomo ? "LIGADO" : "desligado");
  // motivo do reinício: queda de tensão (brownout) indica bateria da lógica fraca ou regulador no limite
  if (esp_reset_reason() == ESP_RST_BROWNOUT)
    Log.println(F("! o ESP32 reiniciou por QUEDA DE TENSAO (brownout): bateria da logica fraca ou regulador no limite; meca e recarregue"));
  else Log.printf("# motivo do reinicio: %s (%d)\n", estados_motivo_reinicio(), (int)esp_reset_reason());
  if (estados_aviso_boot()) Log.println(estados_aviso_boot());
  // ordem de antes (Wi-Fi e depois a percepção), a que funcionava no robô; o boot mostra se o rastreador ficou pronto
  // com USAR_WIFI 1 a rede (SUMO-ROBO) e o servidor do painel começam aqui; com 0 só avisa. Na luta retomada o rádio
  // fica desligado e volta quando o robô voltar para a ESPERA, como depois de qualquer luta.
  // com o botão já apertado no boot, a luta vai começar: o rádio nem liga e volta 1 s depois da luta, como sempre
  if (retoma || percepcao_start_no_boot()) telemetria_radio_volta_na_espera();
  else                                     telemetria_init();
  percepcao_init();        // inicialização do I2C, dos ToF, da borda e do botão (percepcao.cpp)
  estados_init();          // máquina de estados começa em ESPERA (estados.cpp)
  debug_init();            // a lista de comandos aparece no terminal (debug.cpp)
  percepcao_botao_boot_fim();   // daqui em diante o loop lê o botão (um aperto do boot sai como start na primeira volta)
#ifdef ARDUINO_ARCH_ESP32
  Log.printf("# memoria livre depois do boot: %u bytes (maior bloco %u)\n", (unsigned)ESP.getFreeHeap(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
#endif
}

void loop() {
  percepcao_atualiza();    // passo 1: a percepção lê todos os sensores e monta a struct P
  estados_passo();         // passo 2: a máquina de estados decide e comanda os motores
  // com o robô parado (e fora dos testes mov e pwm), o código tenta religar sensor que caiu
  percepcao_manutencao(estado_atual() == ESPERA && !estados_teste_ativo());
  telemetria_passo();      // passo 3: o WiFi (se ligado) atende o painel sem bloquear
  debug_passo();           // passo 4: o debug trata os comandos e envia os dados para o painel
}
