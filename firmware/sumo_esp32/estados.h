// estados.h
// Máquina de estados do robô. A estratégia lê somente a percepção P (percepcao.h) e
// manda comandos para a cinemática (cinematica.h); não existe acesso direto a sensor aqui.
#pragma once
#include <Arduino.h>
#include "chave.h"

enum Estado : uint8_t {
  ESPERA,        // parado, aguardando o start
  CONTAGEM,      // 5 s parado, como manda a regra
  BUSCA,         // ninguém à vista: volta ao centro do dojô e procura (giro ou leque, conforme a estratégia); a largada do Rush
                 // pela frente (RUSH_FRENTE) também roda aqui, como varredura parada no lugar até achar o oponente na frente
  MIRA,          // oponente visto fora do centro: correção do ângulo
  ATAQUE,        // oponente centrado: o robô empurra com o torque todo
  FLANCO,        // estratégia Flank: curva para chegar pela lateral do oponente
  ATAQUE_RE,     // oponente colado atrás: o robô empurra de ré, sem gastar tempo girando na frente dele
  DESTRAVA,      // giro preso pelo oponente encostado: o robô solta a quina e volta a mirar
  RECUO,         // borda na frente: o robô recua enquanto vê branco e mais uma folga
  GIRO_BORDA,    // giro para o centro do dojô sem deixar de vigiar o oponente
  AVANCO_BORDA,  // borda atrás (robô sendo empurrado): o robô avança enquanto vê branco e mais uma folga
  SAIDA_LATERAL, // borda em um lado inteiro: curva para dentro apoiada na roda de dentro
  LEQUE,         // estratégia Fan out: chegada no oponente em zigue-zague (config.h ZIG_*): no modo 3 (padrão), em volta da
                 // linha de largada, que aponta para o oponente se ele é visto na largada; nos modos 1 e 2, de um lado para o outro dele
  RASTREIO,      // DIP 4 (rastreio): gira parado com o oponente na frente e só ataca quando o rumo dele trava (config.h RASTREIO_*)
  N_ESTADOS      // quantidade de estados, usada no tamanho do vetor de nomes
};

bool        estados_reinicio_em_luta();   // no boot, antes do rádio: true quando a luta interrompida por uma falha vai continuar
const char* estados_motivo_reinicio();    // motivo do último reinício, em texto
const char* estados_aviso_boot();         // aviso de luta interrompida por falta de energia (nullptr sem aviso)
bool        estados_reinicio_por_falha();  // o último reinício foi queda de tensão, travamento ou erro
const char* estados_origem_largada();      // de onde veio a última largada ("" se nenhuma desde o boot)
bool        estados_rodas_no_controle(uint32_t t_ms);  // controle remoto mexendo as rodas na ESPERA (ou há pouco)
void        estados_simula_reinicio(int motivo);   // testes no computador: motivo != 0 conta como falha
void        estados_init();
void        estados_passo();          // uma chamada por volta do loop, depois de percepcao_atualiza()
void        estados_iniciar();        // mesmo efeito do botão de start (comando "go")
void        estados_parar();          // retorno para ESPERA (comando "stop")
bool        estados_largada_sem_re(); // trava da largada: primeiros LARGADA_SEM_RE_MS da luta, só para a frente ou girando
bool        estados_ignora_tras();    // contagem e começo da luta: os ToF de trás não contam (TRAS_IGNORA_*_MS)
void        estados_procura_largada(bool liga);   // liga ou desliga a procura em pulsos da largada do Fan out (testes)
void        estados_rush_frente(bool liga); // liga ou desliga a largada do Rush pela frente (RUSH_FRENTE), sem gravar (testes)
void        estados_arrancada(bool liga);  // liga ou desliga a arrancada do Rush (RUSH_ARRANCADA), sem gravar (testes)
bool        estados_em_arrancada();   // true durante a arrancada do Rush
void        estados_zig_escala(float e);  // Fan out (ZIG_MODO 4): distância real / do modelo nas pernas, de 0,3 a 5 (comando zig)
float       estados_zig_escala_atual();
void        estados_flanco_linha(bool liga);  // liga ou desliga a abertura do Flank até a linha (FLANCO_LARGADA_LINHA), sem gravar
// flags dos testes mov e pwm (4º número do comando): TESTE_IGNORA_BORDA 1 não encerra o teste ao ver a linha branca
// (controle remoto do painel, que vale com a linha marcando ou não); TESTE_QUIETO 2 não escreve as linhas "# mov" e
// "# pwm" (o controle por teclado manda um teste a cada 120 ms)
enum : uint8_t { TESTE_IGNORA_BORDA = 1, TESTE_QUIETO = 2 };
float       estados_mov_giro();       // giro estimado (graus) no fim do último "mov", para o comando "giro real"
void        estados_teste_mov(float v_mms, float w_dps, uint16_t ms, uint8_t flags = 0);   // movimento de teste em ESPERA (comando "mov")
void        estados_teste_pwm(int8_t esq_pct, int8_t dir_pct, uint16_t ms, uint8_t flags = 0); // PWM direto em cada roda (comando "pwm")
bool        estados_teste_ativo();    // true durante um teste mov ou pwm ou a manobra de borda
void        estados_manobra_borda(int8_t lado);   // controle remoto em ESPERA: ré e giro de ANG_GIRO_BORDA (+1 esquerda, -1 direita)
// aparelho (celular, computador) na rede Wi-Fi do robô: a partida automática (modo autônomo) espera ele sair
void        estados_aparelho_na_rede(bool sim);
// Demonstração de alinhamento (comando "alinha", config.h ALINHA_*): em ESPERA, só gira no lugar em pulsos até o oponente
// ficar centrado; não anda, ignora a linha, não busca às cegas e gira no máximo ALINHA_GIRO_MAX_DEG para cada lado.
// Fase: 0 desligado, 1 sem oponente ao alcance (a contagem de 5 s busca em pulsos; a demonstração fica parada), 2 virando,
// 3 alinhado.
void        estados_alinha(bool liga, uint16_t segundos);
bool        estados_alinha_ativo();
uint8_t     estados_alinha_fase();
float       estados_alinha_erro();    // graus até o oponente na última decisão (positivo é esquerda)
uint16_t    estados_alinha_restante_s();
uint16_t    estados_alinha_pulsos();  // pulsos de giro dados desde que ligou
float       estados_alinha_giro();    // giro estimado desde que ligou, graus (positivo é esquerda)
uint16_t    estados_alinha_limite();  // limite do giro de cada lado na demonstração (ALINHA_GIRO_MAX_DEG); 0 na contagem (que busca)
bool        estados_vigia();          // true com a BUSCA em vigia (dojô vazio: parado, varrendo o setor da frente)
// Localização do dojô em uso: confiável e sem contradição recente com a borda (ARENA_DUVIDA_MS no config.h)
bool        estados_arena_ok();
Estado      estado_atual();
const char* estado_nome(Estado e);
Estrategia  estados_estrategia();     // estratégia em uso (travada no start)
bool        estados_escuro();         // perfil de oponente em uso (travado no start)
bool        estados_rastreio();       // rastreio da DIP 4 em uso (travado no start)
uint16_t    estados_rastreio_cortes(); // ataques cortados pelo rastreio nesta luta
// Travamento: 0 livre, 1 empurrão em contato há mais de T_TRAVA_MS, 2 giro preso (DESTRAVA),
// 3 manobra do empurrão travado em andamento (antitrava.h)
uint8_t     estados_travado();
uint16_t    estados_destravas();      // manobras DESTRAVA nesta luta
