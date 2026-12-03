# 07 Relatório final do projeto

Pasta do relatório final, a última entrega escrita da disciplina (20 pontos). O [`relatorio_final.tex`](relatorio_final.tex) já traz o texto completo, na estrutura pedida pelo professor, e o [`relatorio_final.pdf`](relatorio_final.pdf) é a versão compilada, com 69 páginas, já com o resultado da competição (primeiro lugar), a pesagem final de 927,2 g e os vídeos da competição, guardados em [`doc/videos`](../../videos/). O texto parte das versões `atualizado/` das entregas 01 a 06 e do repositório inteiro; as tabelas de requisitos, de rastreabilidade, de peças, de massa, de componentes, do alfabeto e das funções de transição vêm dessas entregas, com as medidas em centímetros. O que o relatório ainda não traz está na seção [O que ainda falta levantar](#o-que-ainda-falta-levantar).

| Arquivo | O que tem |
|---|---|
| `README.md` | as diretrizes do professor, as regras de redação da equipe, a fonte de cada seção no repositório, as figuras e o que ainda falta levantar |
| [`relatorio_final.tex`](relatorio_final.tex) e [`relatorio_final.pdf`](relatorio_final.pdf) | o relatório final, com capa, sumário, as oito seções do professor e dois apêndices (alfabeto de entrada e funções de transição) |
| [`contexto_projeto.md`](contexto_projeto.md) | os fatos do projeto final, seção por seção, com os números e o lugar de cada um no repositório |
| `referencias.bib` | a bibliografia única: as referências das entregas, as do README e cinco novas (IFR, Fórum Econômico Mundial, Acemoglu e Restrepo, Benitti e o artigo Sumo Trap), das quais o relatório cita só as que o texto usa |
| `Logo_UFMG.pdf` e as figuras (`*.pdf`, `*.png`, `painel_demo.jpg`) | o logotipo da capa e as figuras do relatório, ao lado do `.tex` |
| `eletrico_sinais.svg/.pdf` | diagrama de ligações de sinal conferidos com o `config.h` do firmware, no lugar do Fritzing de 11/10; saem do `python3 ferramentas/entregas/relatorio/figuras.py doc/entregas/ doc/entregas/07_relatorio_final`, com `rsvg-convert` |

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
| 6. Validação | [`teste/README.md`](../../../teste/README.md) (testes no computador) e os testes no dojô citados no README | resultados das demonstrações e da competição, a levantar |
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
| Diagramas de requisitos (SysML) | `../02_analise_de_requisitos/atualizado/diagrama_requisitos_*_corrigido.pdf`, com o bloco e a legenda do Kanban trocados por "decisões de projeto" nesta pasta |
| Diagramas de ligações de sinal e de ligações completas, refeitos a partir do firmware | `eletrico_sinais.pdf` e `eletrico_ligacoes.pdf`, gerados por [`ferramentas/entregas/relatorio/figuras.py`](../../../ferramentas/entregas/relatorio/figuras.py) (as mesmas figuras estão em `../05_projeto_eletrico/atualizado/`) |
| Diagramas de blocos no estilo dos mapas conceituais (Excalidraw): alimentação, leitura dos sensores, ciclo do rastreador e cinemática | `eletrico_alimentacao.pdf`, `fw_sensores.pdf`, `fw_rastreador_ciclo.pdf` e `fw_cinematica.pdf`, com a cena editável em `fontes/*.excalidraw`; saem do `sh ferramentas/entregas/relatorio/diagramas.sh` |
| Figuras do firmware em escala e gráficos: mapa do rastreador, verossimilhança, localização, modelo do motor e antitravamento | `fw_rastreador.pdf`, `fw_verossimilhanca.pdf`, `fw_localizacao.pdf`, `fw_motor.pdf` e `fw_antitrava.pdf`, gerados por [`ferramentas/entregas/relatorio/figuras_firmware.py`](../../../ferramentas/entregas/relatorio/figuras_firmware.py) |
| Fotos do robô final e da pesagem de 927,2 g | `robo_final_*.jpg` |
| Robôs dos trabalhos relacionados | `blackbook_capa.png` (capa do Sumo Robot Black Book), `sumotrap_robo.jpg` (robô Pangolim, do artigo Sumo Trap) e `desafio_2025_2_*.jpg` (apresentação da disciplina) |
| Capas dos vídeos da competição, com o botão de play, e códigos QR | `video_lutas_capa.jpg` e `video_tres_robos_capa.jpg`; os vídeos ficam em [`doc/videos`](../../videos/) e os códigos QR saem do pacote `qrcode` do LaTeX |
| Painel de calibração e telemetria | `painel_completo.pdf`, a página inteira do `painel/painel_sumo.html` em modo demo, vetorial, gerada por [`ferramentas/entregas/relatorio/painel_pdf.mjs`](../../../ferramentas/entregas/relatorio/painel_pdf.mjs); o relatório usa a parte de cima e a parte de baixo em duas figuras; `radar_7_sensores.jpg`, `radar_procurar.jpg` e `radar_atacar.jpg` |

Pela regra da equipe, as figuras usadas no relatório vão para esta pasta, ao lado do `.tex`.

## O que ainda falta levantar

O relatório não traz medidas da corrente dos motores nem da duração da bateria.

## Como compilar

```
latexmk -pdf relatorio_final.tex
```

Os requisitos são os mesmos das outras entregas ([`../README.md`](../README.md#como-compilar)).
