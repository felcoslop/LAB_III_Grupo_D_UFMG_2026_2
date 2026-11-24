# 06 Máquinas de estados

Prazo no cronograma: 08/11/2026. Versão final entregue: `maquinas_de_estado_CORRIGIDO.tex`, com as correções pedidas pelo professor e os diagramas de 11 e 15/11/2026.

| Pasta | Arquivos |
|---|---|
| `entregue/` | `maquinas_de_estado_CORRIGIDO.tex` (sem alteração), `diagrama_rush.pdf`, `diagrama_flank.pdf`, `diagrama_fanout.pdf`, `state_machines/estrategia_*.pdf`, `state_machines/references.bib`, `imgs/0_default/Logo_UFMG.pdf` e o PDF compilado, [`maquinas_de_estado_CORRIGIDO.pdf`](entregue/maquinas_de_estado_CORRIGIDO.pdf) |
| `atualizado/` | `maquinas_de_estado.tex`, as figuras ao lado dele (logo, os quatro diagramas novos e as três ilustrações), `referencias.bib` e o PDF compilado, [`maquinas_de_estado.pdf`](atualizado/maquinas_de_estado.pdf) |

## O que mudou na versão atualizada

O firmware mudou depois do envio de 15/11 (README, seção [Máquina de estados](../../../README.md#máquina-de-estados)):

- **Fim de luta pela borda removido (desde 17/11):** a condição `fimluta` saiu do alfabeto e das três tabelas de transição. O robô nunca para sozinho: só o botão de início, apertado por pelo menos 80 ms na contagem e na luta (20 ms na ESPERA), e o comando `stop` levam à ESPERA.
- **Rastreio na via 4 da chave DIP (desde 17/11):** estado RASTREIO (Q com 15 estados), condições `rastreio`, `perto`, `vindo`, `travou` e `desviou`, `preso` também no RASTREIO, função auxiliar R(q), subseção nova com a tabela das regras do rastreio e o diagrama das transições que mudam. Cada estratégia ganha o RASTREIO quando o rastreio está ligado (Q_R com 13 estados, Q_F e Q_Z com 14).
- **Chave DIP (desde 24/11):** tabela das combinações, com 0000 (Rush, perfil do oponente escuro, ataque direto) e 1111 (Rush, perfil escuro, rastreio), a regra da via de menor número no conflito e o cuidado com a via 1 no GPIO 12 na hora de ligar.
- Introdução, estado final, recuperação da borda e conclusão acertados com essas mudanças.

## Figuras refeitas

- Diagramas das estratégias Rush, Flank e Fan out e diagrama novo do rastreio: saem dos blocos Mermaid da seção Máquina de estados do README, renderizados com o tema `neutral` e o layout `elk`, os mesmos dos diagramas entregues. Os diagramas entregues ainda mostravam a seta do fim de luta.

## Figuras mantidas como entregues

- Ilustrações das três estratégias (`estrategia_*.pdf`, Inkscape, 07/11/2026): continuam valendo para o movimento de cada estratégia.
