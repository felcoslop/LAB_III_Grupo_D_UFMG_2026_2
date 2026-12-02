// chave.h
// Chave DIP de 4 vias da placa (GPIOs 12, 14, 32 e 15): as vias 1 a 3 escolhem a estratégia e a
// via 4 liga o rastreio (DIP4_FUNCAO 1) ou o perfil de oponente escuro (DIP4_FUNCAO 0). Com
// DIP4_FUNCAO 1, a chave toda para baixo (0000) e toda para cima (1111) ligam também o perfil
// escuro, as duas com o Rush (tabela no config.h). A leitura
// passa por um filtro de 30 ms contra trepidação, e os comandos "estrategia", "perfil" e "rastreio"
// do terminal podem passar por cima da chave para testes na bancada. O cartão "Modo de batalha" do painel
// pode escolher as mesmas quatro vias (ajuste dip, só na RAM): a escolha vale até a chave física mexer ou o robô
// desligar, e sem ela vale sempre a chave física.
#pragma once
#include <Arduino.h>

enum Estrategia : uint8_t { RUSH, FLANK, FAN_OUT, N_ESTRATEGIAS };

void        chave_init();
void        chave_atualiza();                // uma chamada por volta do loop
uint8_t     chave_bits();                    // bit 0 = DIP 1 ... bit 3 = DIP 4 (filtrados, ou os da chave virtual do painel)
uint8_t     chave_entradas();                // as 4 entradas como chegam (bit 0 GPIO 12, 1 GPIO 14, 2 GPIO 32, 3 GPIO 15), para a calibração
bool        chave_virtual();                 // true: vale a escolha do painel (até a chave física mexer ou o robô desligar)
bool        chave_descartou_painel();        // true uma vez depois de a chave física mexer e descartar a escolha do painel
Estrategia  chave_estrategia();              // escolha atual (chave ou comando)
bool        chave_escuro();                  // perfil de oponente escuro (chave ou comando)
bool        chave_rastreio();                // ataque sem pulso cego, estado RASTREIO (chave ou comando)
bool        chave_conflito();                // mais de uma via de estratégia ligada
const char* estrategia_nome(Estrategia e);
// comandos do terminal: -1 volta a seguir a chave
void        chave_forca_estrategia(int8_t e);
void        chave_forca_escuro(int8_t escuro);
void        chave_forca_rastreio(int8_t rastreio);
