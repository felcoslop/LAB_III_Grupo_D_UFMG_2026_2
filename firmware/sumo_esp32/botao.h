// botao.h
// Filtro do botão de início (PINO_START). O aperto só vale depois de START_SEGURA_MS seguidos no nível de apertado (alto com
// START_ATIVO_ALTO 1, o padrão, com o botão ligado ao 3,3 V; baixo com 0), e só
// depois de o botão ter sido visto solto desde o boot. O primeiro cuidado segura o ruído curto que os fios dos motores
// induzem nos jumpers (e, se o botão for para os GPIO 36 ou 39 com resistor externo, os pulsos de uns 80 ns para 0 V que
// o ESP32 dá nesses pinos com o conversor analógico ligado); uma leitura que caísse num pulso daria a largada sem
// ninguém apertar. O segundo evita a largada no boot com o pino preso no nível de apertado (botão em curto, fio no pino
// errado ou, nos GPIO 34 a 39, o resistor externo faltando).
// Tudo em uma estrutura sem dependências, para o teste no computador (teste/unidade/teste_botao.cpp).
#pragma once
#include <stdint.h>

struct FiltroBotao {
  bool     cru = true;          // última leitura (true = apertado); começa "apertado" para exigir ver o botão solto
  bool     firme = true;        // estado aceito depois do filtro
  bool     jaSolto = false;     // o botão já foi visto solto desde o boot
  uint32_t tCru = 0;            // momento da última mudança da leitura
  // Uma volta do loop: devolve true só na volta em que um aperto de verdade é aceito.
  bool atualiza(bool apertadoAgora, uint32_t t_ms, uint32_t segura_ms) {
    if (apertadoAgora != cru) { cru = apertadoAgora; tCru = t_ms; }
    if (cru == firme || t_ms - tCru < segura_ms) return false;
    firme = cru;
    if (!firme) { jaSolto = true; return false; }
    return jaSolto;
  }
  // true enquanto o botão nunca foi visto solto (pino preso em 0 V desde o boot)
  bool presoDesdeOBoot() const { return !jaSolto; }
};

// Aperto durante o boot (percepcao_botao_boot_inicia): o setup leva uns 2 s sem passar pelo loop, e o mesmo filtro é
// amostrado nesse tempo. O primeiro aperto aceito fica guardado até o loop pegar (entrega), e o loop segue com o mesmo
// filtro, então o aperto ainda segurado na passagem não vira um segundo start.
struct BotaoBoot {
  FiltroBotao* f = nullptr;
  bool     guardado = false;
  uint32_t tAperto = 0;
  void amostra(bool apertadoAgora, uint32_t t_ms, uint32_t segura_ms) {
    if (!guardado && f && f->atualiza(apertadoAgora, t_ms, segura_ms)) { guardado = true; tAperto = t_ms ? t_ms : 1; }
  }
  // true uma vez, com o momento em que o aperto foi aceito
  bool entrega(uint32_t& t_ms) { if (!guardado) return false; guardado = false; t_ms = tAperto; return true; }
};
