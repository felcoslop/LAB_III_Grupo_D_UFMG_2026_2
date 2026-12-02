// ajustes.h
// Opções que o painel muda sem recompilar o firmware (a struct Ajustes e o valor de fábrica ficam no config.h).
// Elas ficam gravadas na memória não volátil do ESP32 (NVS, namespace "ajustes") e são lidas no começo do setup,
// antes de qualquer módulo usar N_TOF ou a posição dos sensores de linha.
//   nome     valores   efeito
//   auto     0 ou 1    modo autônomo: contagem de 5 s e luta sozinho depois de ligar (AUTO_START); vale no próximo boot
//   linha    0 ou 1    0 sensores de linha da frente como no CAD, 1 colados de lado (BORDA_LATERAL_*); vale na hora
//   tof      5, 5t, 7  sensores de oponente em uso: 5 = frente e laterais (LE, FE, FC, FD, LD), 5t = frente e par de
//                      trás (FE, FC, FD, TE, TD), 7 = todos; o robô reinicia, porque os sensores são configurados no boot
//   alinha   0 ou 1    na contagem de 5 s só gira até ficar de frente para o oponente; o botão de início reinicia a contagem
//   wifi     0 ou 1    o rádio continua ligado na luta, mesmo sem painel conectado (só com WIFI_NA_LUTA 1 no config.h)
//   leve     0 ou 1    Wi-Fi leve: pelo rádio só o essencial (D e Q em taxa baixa, sem mapa); vale na hora, a USB não muda
//   dip      0 a 15    escolha do modo de batalha pelo painel: vale no lugar da chave física (bit 0 = via 1 ... bit 3 =
//                      via 4); -1 ou "chave" volta a seguir a chave física. Só na RAM: vale até a chave física mexer
//                      ou o robô desligar (até 01/12 ficava gravada). Só é lida em ESPERA, como a física
//   dipmap   1234      fios da chave física (calibração do painel): o dígito de cada via é a entrada em que ela foi soldada
//                      (1 GPIO 12, 2 GPIO 14, 3 GPIO 32, 4 GPIO 15); gravar volta a valer a chave física, e o
//                      "ajuste padrao" não apaga os fios
// O comando do terminal e do painel é "ajuste NOME VALOR" (debug.cpp); "ajuste padrao" apaga tudo e volta ao valor de fábrica.
#pragma once
#include "config.h"

enum AjusteResultado : int8_t { AJUSTE_INVALIDO = -1, AJUSTE_OK = 0, AJUSTE_REINICIA = 1 };

void ajustes_carrega();                                // lê a NVS (chamar uma vez, no começo do setup)
int8_t ajustes_define(const char* nome, int valor);    // valida, aplica e grava; AJUSTE_REINICIA quando o robô precisa reiniciar
                                                       // ("tof" 5 ou 7 aqui é com as laterais; o 5t vem por ajustes_define_tof)
int8_t ajustes_define_tof(uint8_t n, bool tras);       // sensores em uso: 5 ou 7 e, com 5, o par de trás no lugar das laterais
int8_t ajustes_padrao();                               // apaga os ajustes gravados e volta ao valor de fábrica (AJUSTE_REINICIA se a quantidade de ToF muda)
int8_t ajustes_define_dipmap(uint8_t m);               // fios da chave física (calibração do painel); volta a valer a chave física
bool ajustes_dipmap_valido(uint8_t m);                 // as 4 vias em 4 entradas diferentes
void ajustes_dipmap_texto(uint8_t m, char* txt);       // "1234" (txt com 5 posições): entrada de cada via, 1 GPIO 12 ... 4 GPIO 15
bool ajustes_gravado();                                // true quando existe algum ajuste na NVS (o robô não está no valor de fábrica)
const char* ajustes_tof_nome(const Ajustes& a);        // "5", "5t" ou "7", como no comando
