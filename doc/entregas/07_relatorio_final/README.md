# 07 Relatório final do projeto

Pasta do relatório final, a última entrega escrita da disciplina (20 pontos). O relatório parte das versões `atualizado/` das entregas 01 a 06, que já seguem o projeto final, e do repositório inteiro, que guarda o firmware, o CAD, os testes e o histórico. Esta pasta reúne o que é preciso para escrever o documento:

| Arquivo | O que tem |
|---|---|
| `README.md` | as diretrizes do professor, as regras de redação da equipe, a fonte de cada seção no repositório, as figuras disponíveis e o que ainda falta levantar |
| [`contexto_projeto.md`](contexto_projeto.md) | os fatos do projeto final, seção por seção, com os números e o lugar de cada um no repositório |
| `relatorio_final.tex` | o esqueleto do relatório, com a capa e as seções na ordem pedida pelo professor e, em comentários, as fontes de cada seção |
| `referencias.bib` | a bibliografia única: as 45 referências das entregas e 7 do README (Blackbook, Menezes, Thrun, motor, core do ESP32, biblioteca do VL53L0X e o repositório), para citar só o que o texto usar |
| `Logo_UFMG.pdf` | o logotipo da capa, o mesmo das outras entregas |

## Diretrizes do professor

A apresentação da disciplina (2026/2, slide "Relatório Final do Projeto") pede a capa com autores, universidade, curso, disciplina e data, o índice e as seções abaixo, que o `relatorio_final.tex` já segue:

1. Introdução: 1.1 Motivação, 1.2 Impactos da robotização na sociedade, 1.3 Objetivos gerais e específicos
2. Trabalhos relacionados
3. Descrição do projeto: 3.1 Análise e gestão de requisitos, 3.2 Mapas conceituais, 3.3 Máquinas de estados
4. Projetos de Engenharia: 4.1 Mecânica, 4.2 Elétrica / Eletrônica
5. Implementação do protótipo
6. Validação experimental e resultados
7. Discussão e conclusões: 7.1 Lições aprendidas
8. Bibliografia

O slide das entregas traz "Relatório final do projeto (20 pontos): 02/07 até às 23:59", data que não bate com o semestre; vale confirmar o prazo com o professor. As correções que o professor fez nas entregas anteriores valem também aqui: citação no fim da frase (nunca "Autor [n] verbo"), parágrafo de introdução antes da primeira subseção de cada seção, nenhuma subsubseção sozinha, medidas em centímetros com vírgula decimal, um componente por figura, título da figura em cima e fonte embaixo, tabelas com linhas só no topo, embaixo do cabeçalho e na base, e referências no padrão do `TCCSistemasComentado.pdf` (todas citadas no texto e nenhuma sem citação).

## Regras de redação da equipe

O texto segue as mesmas regras das entregas: português, sem primeira pessoa, sem travessão, sem "através de" no sentido de "por meio de", sem a partícula "-se" e sem ênclise com hífen, nenhuma frase começando com verbo, texto corrido no lugar de listas com rótulos em negrito, cabeçalho das tabelas em negrito e nomes dos componentes como na lista de compras. A máquina de estados aparece como autômato finito determinístico, com a quíntupla M = (Σ, Q, δ, q₀, F).

## Fonte de cada seção

| Seção do relatório | Fonte principal | Complemento |
|---|---|---|
| 1.1 Motivação e 1.3 Objetivos | introduções das entregas atualizadas (requisitos, mapas, mecânico) | README da raiz, primeiros parágrafos |
| 1.2 Impactos da robotização | sem texto pronto no repositório | pesquisa da equipe, com referências novas |
| 2. Trabalhos relacionados | Sumo Robot Blackbook (citado no README e nas máquinas de estados), artigo da disciplina (Nesio, Freitas e Freitas, 2020) | apresentação do projeto conceitual de 01/09 (fora do repositório) e o levantamento de projetos da equipe |
| 3.1 Requisitos | [`02_analise_de_requisitos/atualizado/`](../02_analise_de_requisitos/atualizado/) | [`01_kanban/atualizado/`](../01_kanban/atualizado/) para a gestão |
| 3.2 Mapas conceituais | [`03_mapas_conceituais/atualizado/`](../03_mapas_conceituais/atualizado/) | |
| 3.3 Máquinas de estados | [`06_maquinas_de_estados/atualizado/`](../06_maquinas_de_estados/atualizado/) | README, seção [Máquina de estados](../../../README.md#máquina-de-estados) |
| 4.1 Mecânica | [`04_projeto_mecanico/atualizado/`](../04_projeto_mecanico/atualizado/) | [`cad/README.md`](../../../cad/README.md) |
| 4.2 Elétrica / Eletrônica | [`05_projeto_eletrico/atualizado/`](../05_projeto_eletrico/atualizado/) | README, seções [Hardware](../../../README.md#hardware) e [Ligações e montagem](../../../README.md#ligações-e-montagem) |
| 5. Implementação | README, seções [Como o robô luta](../../../README.md#como-o-robô-luta), [Cinemática das rodas](../../../README.md#cinemática-das-rodas), [Uso](../../../README.md#uso) e [Arquitetura e código](../../../README.md#arquitetura-e-código) | `firmware/sumo_esp32/`, `painel/` |
| 6. Validação | [`teste/README.md`](../../../teste/README.md) (testes no computador e lutas simuladas) e os testes no dojô citados no README | resultados das demonstrações e da competição, a levantar |
| 7. Discussão, conclusões e lições aprendidas | [`contexto_projeto.md`](contexto_projeto.md), seção 7 | histórico do repositório |

## Figuras disponíveis

| Figura | Arquivo |
|---|---|
| Robô montado, chassi e vistas cotadas em centímetros | `../04_projeto_mecanico/atualizado/cad_montado_iso.png`, `cad_chassi_iso.png`, `cad_topo.png`, `cad_lateral.png` e `cad_frente.png` |
| Peças novas do chassi LAB3-B | `../04_projeto_mecanico/atualizado/lab3b_base.png`, `lab3b_frente.png` e `lab3b_lateral.png` |
| Peças e componentes (desenhos de 18/10) | `../04_projeto_mecanico/atualizado/peca_*.pdf` |
| Mapas conceituais | `../03_mapas_conceituais/atualizado/mapa_geral.pdf`, `mapa_mecanico.pdf`, `mapa_eletrico.pdf` e `mapa_software.pdf` |
| Diagramas das estratégias e do rastreio | `../06_maquinas_de_estados/atualizado/diagrama_rush.pdf`, `diagrama_flank.pdf`, `diagrama_fanout.pdf` e `diagrama_rastreio.pdf` |
| Ilustrações das estratégias | `../06_maquinas_de_estados/atualizado/estrategia_rush.pdf`, `estrategia_flank.pdf` e `estrategia_fanout.pdf` |
| Diagramas de requisitos (SysML) | `../02_analise_de_requisitos/atualizado/diagrama_requisitos_*_corrigido.pdf` |
| Esquema e montagem do Fritzing (com as diferenças da nota) | `../05_projeto_eletrico/atualizado/SUMO_Esquematico.pdf` e `SUMO_bb.pdf` |
| Quadro Kanban | `../01_kanban/atualizado/trello-kanban.pdf` |
| Arquitetura do sistema e caminho principal da máquina de estados (Archify) | `../../arquitetura/sistema.svg` e `maquina.svg` |
| Painel de calibração e telemetria | `../../img/painel_demo.jpg`, `radar_7_sensores.jpg`, `radar_procurar.jpg` e `radar_atacar.jpg` |

Pela regra da equipe, as figuras usadas no relatório vão para esta pasta, ao lado do `.tex`.

## O que ainda falta levantar

Algumas seções dependem de dados que não estão no repositório: os resultados das demonstrações (parte elétrica e chassi em 27/10, modo autônomo em 17/11 e protótipos em 01/12) e da competição de 01/12, fotos e vídeos do robô montado e das lutas, a massa medida em balança (o balanço do projeto mecânico é uma estimativa de 832,6 g), a corrente dos motores medida em bancada e o texto de impactos da robotização, com referências. O [`contexto_projeto.md`](contexto_projeto.md) marca esses pontos como pendentes.

## Como compilar

```
latexmk -pdf relatorio_final.tex
```

Os requisitos são os mesmos das outras entregas ([`../README.md`](../README.md#como-compilar)).
