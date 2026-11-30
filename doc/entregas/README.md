# Entregas da disciplina

Os relatórios do Grupo D para a ELE635 Laboratório de Sistemas III, em LaTeX, com as figuras e os PDFs, na ordem do cronograma da disciplina (apresentação de 2026/2). Cada pasta tem duas versões:

- `entregue/`: a versão final enviada ao professor, já com as correções pedidas por ele quando houve. O `.tex` está exatamente como saiu do Overleaf, com as figuras e a bibliografia nos mesmos caminhos, e o PDF foi compilado a partir dele.
- `atualizado/`: a revisão de 24/11/2026, com o texto e as tabelas acertados ao projeto final (firmware com o rastreio na DIP 4, chave DIP com 0000 e 1111, chassi LAB3-B e pinagem da montagem final). As figuras possíveis de refazer foram refeitas; as demais (Trello, SysML, Fritzing e parte dos desenhos do mecânico) ficaram como entregues, com uma nota da revisão embaixo dizendo o que mudou.

O relatório final do projeto fica na pasta [`07_relatorio_final/`](07_relatorio_final/README.md), sem as subpastas `entregue/` e `atualizado/`: o `.tex`, a bibliografia, as figuras e o [PDF de 71 páginas](07_relatorio_final/relatorio_final.pdf) ficam lado a lado, prontos para o Overleaf, junto com as diretrizes do professor e o contexto do projeto final seção por seção.

| Pasta | Entrega | Prazo no cronograma | Versão final entregue | PDF entregue | PDF atualizado |
|---|---|---|---|---|---|
| [`01_kanban`](01_kanban/) | Kanban | 13/09/2026 | quadro de 13/09, figura do Trello de 15/09 | [Kanban.pdf](01_kanban/entregue/Kanban.pdf) | [Kanban.pdf](01_kanban/atualizado/Kanban.pdf) |
| [`02_analise_de_requisitos`](02_analise_de_requisitos/) | Análise de requisitos | 20/09/2026 | corrigida, com os diagramas de 27/09 | [AnaliseRequisitos.pdf](02_analise_de_requisitos/entregue/AnaliseRequisitos.pdf) | [AnaliseRequisitos.pdf](02_analise_de_requisitos/atualizado/AnaliseRequisitos.pdf) |
| [`03_mapas_conceituais`](03_mapas_conceituais/) | Mapas conceituais | 27/09/2026 | corrigida, com os mapas de 02/10 | [MapasConceituais_corrigido_1.pdf](03_mapas_conceituais/entregue/MapasConceituais_corrigido_1.pdf) | [MapasConceituais.pdf](03_mapas_conceituais/atualizado/MapasConceituais.pdf) |
| [`04_projeto_mecanico`](04_projeto_mecanico/) | Projeto de engenharia: mecânica | 04/10/2026 | versão de 18/10 | [projeto_mecanico.pdf](04_projeto_mecanico/entregue/projeto_mecanico.pdf) | [projeto_mecanico.pdf](04_projeto_mecanico/atualizado/projeto_mecanico.pdf) |
| [`05_projeto_eletrico`](05_projeto_eletrico/) | Projeto de engenharia: elétrica e eletrônica | 11/10/2026 | versão de 11/10 | [projeto_eletrico.pdf](05_projeto_eletrico/entregue/projeto_eletrico.pdf) | [projeto_eletrico.pdf](05_projeto_eletrico/atualizado/projeto_eletrico.pdf) |
| [`06_maquinas_de_estados`](06_maquinas_de_estados/) | Máquinas de estado | 08/11/2026 | corrigida, de 15/11 | [maquinas_de_estado_CORRIGIDO.pdf](06_maquinas_de_estados/entregue/maquinas_de_estado_CORRIGIDO.pdf) | [maquinas_de_estado.pdf](06_maquinas_de_estados/atualizado/maquinas_de_estado.pdf) |
| [`07_relatorio_final`](07_relatorio_final/) | Relatório final do projeto | 01/12/2026 | relatório completo, com 71 páginas | [relatorio_final.pdf](07_relatorio_final/relatorio_final.pdf) | |

As demonstrações (parte elétrica e chassi em 27/10, modo autônomo em 17/11 e protótipos em 01/12) não têm relatório e ficam fora desta pasta. O README de cada entrega lista os arquivos, o que mudou na versão atualizada e as figuras que ficaram como entregues.

## Datas das capas

Os `.tex` usam `\today` na capa. Os PDFs de `entregue/` saem com a data dos arquivos mais novos daquela versão no Overleaf (as figuras), que é a data mais provável do envio: 15/09, 27/09, 02/10, 18/10, 11/10 e 15/11/2026. Os de `atualizado/` saem com 24/11/2026. Para compilar com outra data na capa, sem mexer no `.tex`:

```
latexmk -pdf -pdflatex='pdflatex %O "\AddToHook{begindocument/end}{\def\today{15 de novembro de 2026}}\input{%S}"' maquinas_de_estado_CORRIGIDO.tex
```

## Como compilar

Dentro de `entregue/` ou de `atualizado/`:

```
latexmk -pdf ARQUIVO.tex
```

Os documentos usam `pdflatex`, `bibtex` com o estilo `unsrtnat` e as fontes `newtxtext` e `newtxmath`, que pedem o pacote TeX Gyre (no Ubuntu, `apt install texlive-latex-extra texlive-fonts-extra tex-gyre`). No Overleaf, cada pasta sobe como um projeto, com o `.tex` principal na raiz.

## Arquivos do Overleaf que ficaram de fora

O zip do Overleaf (24/11/2026) trazia versões anteriores e arquivos sem uso, substituídos pelas versões corrigidas:

| Arquivo | Motivo |
|---|---|
| `Analise Requisitos/Analise_Requisitos_1.tex` e `Analise_Requisitos_2.tex` | rascunhos anteriores ao `AnaliseRequisitos.tex` |
| `Analise Requisitos/diagrama_requisitos_funcionais novo.pdf` | diagrama de 21/09, substituído pelo `_corrigido` de 27/09 |
| `MapasConceituais/MapasConceituais.tex`, `mapa_completo*.pdf`, `mecanico*.pdf`, `software*.pdf` | versão anterior à correção, substituída pelo `MapasConceituais_corrigido_1.tex` e pelos mapas `_corrigido` |
| `ProjetoEletrico/eletrico.pdf` e `imgs/3_Mapa_Conceitual/MapaConceitualCompletoV2.pdf` | mapas da versão anterior, sem uso nos `.tex` finais |
| `ProjetoMecanico/peca_calco.pdf` | desenho sem uso no `projeto_mecanico.tex` |
| `Kanban/trello-kanban.svg` e `imgs/Gestão de Projetos _ Trello.pdf` | origem e cópia da figura do Trello; o `.tex` usa o `trello-kanbam.pdf` |
| `state_machines/tikz.tex`, `imgs/temp.tex`, `bibliografia.bib` e `state_machines/CORRIGIDO/references.bib` | sem uso nos `.tex` finais, ou cópia idêntica de outro arquivo |

## Figuras refeitas na versão atualizada

- Mapas conceituais: redesenhados no Excalidraw, com a mesma estrutura, as mesmas cores e a mesma fonte dos mapas entregues. Os arquivos `.excalidraw` ficam em `03_mapas_conceituais/atualizado/fontes/` e abrem no [excalidraw.com](https://excalidraw.com) pelo menu Abrir.
- Diagramas das máquinas de estados: saem dos diagramas Mermaid da seção [Máquina de estados](../../README.md#máquina-de-estados) do README, com o tema `neutral` e o layout `elk`, os mesmos dos diagramas entregues.
- Projeto mecânico: vistas cotadas do robô montado e do chassi (as mesmas `doc/img/cad_*.png` do README, com as cotas em centímetros) e desenhos novos da base, da placa da rampa e da lateral do LAB3-B, gerados das malhas de `cad/stl/`.

Os scripts que geram essas figuras ficam em [`ferramentas/entregas/`](../../ferramentas/entregas/README.md).
