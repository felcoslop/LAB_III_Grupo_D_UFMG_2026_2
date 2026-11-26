# 03 Mapas conceituais

Prazo no cronograma: 27/09/2026. Versão final entregue: `MapasConceituais_corrigido_1.tex`, com os mapas corrigidos de 02/10/2026, desenhados no Excalidraw.

| Pasta | Arquivos |
|---|---|
| `entregue/` | `MapasConceituais_corrigido_1.tex` (sem alteração), `mapas_conceituais_gerais_corrigidos (1).pdf`, `mapa_mecanico_corrigido.pdf`, `mapa_eletrico_corrigido.pdf`, `mapa_software_corrigido.pdf`, `referencias.bib`, `imgs/0_default/Logo_UFMG.pdf` e o PDF compilado, [`MapasConceituais_corrigido_1.pdf`](entregue/MapasConceituais_corrigido_1.pdf) |
| `atualizado/` | `MapasConceituais.tex`, as figuras ao lado dele (logo e os quatro mapas novos), `fontes/` (os quatro mapas em `.excalidraw`), `referencias.bib` e o PDF compilado, [`MapasConceituais.pdf`](atualizado/MapasConceituais.pdf) |

## O que mudou na versão atualizada

Os quatro mapas (geral, mecânico, elétrico/eletrônico e software) foram redesenhados no Excalidraw, com a mesma estrutura, as mesmas cores por domínio e a mesma fonte dos entregues, e com o projeto final:

- **Mecânico:** chassi LAB3-B em PLA, de dois andares, com os sete suportes dos VL53L0X, as tampas sobre as baterias (3S e célula da lógica), a prateleira do ESP32 com a placa extensora e a base com o HW-956 e os TCRT5000; rampa com a ponta da lâmina a 3 mm do chão e placas em V no lugar dos painéis laterais.
- **Elétrico/eletrônico:** sete VL53L0X (3 na frente, 2 nos lados, 2 atrás), TCRT5000 pela saída A0, bateria 3S ligada direto ao HW-956, célula da lógica no módulo 18650 Battery Shield V3, com chave liga/desliga e carga por micro-USB, ligado por cabo USB à entrada USB-C da placa extensora (o fusível saiu), chave DIP de 4 vias e PWM de 1 kHz.
- **Software:** chave DIP com o rastreio na via 4, Wi-Fi só fora da luta, rastreador bayesiano, localização no dojô, sequência espera, contagem, busca, mira ou rastreio e ataque, fuga da borda com prioridade, as estratégias como estão no firmware (Rush, Flank até a linha e Fan out em zigue-zague), PWM nas entradas IN1 a IN4 e os dois núcleos do ESP32.

O texto acompanha os mapas: chassi LAB3-B, rampa e placas em V, alimentação sem fusível e com o módulo 18650 Battery Shield V3 na lógica, sete VL53L0X, rastreador, localização, Wi-Fi, rastreio e as estratégias atuais. A tabela de conceitos compartilhados e a conclusão foram acertadas do mesmo jeito.

## Figuras refeitas

Os quatro mapas. Os arquivos `.excalidraw` de `atualizado/fontes/` abrem no [excalidraw.com](https://excalidraw.com) pelo menu Abrir, para editar e exportar de novo. O quadro compartilhado citado no texto continua com os mapas de 02/10/2026.
