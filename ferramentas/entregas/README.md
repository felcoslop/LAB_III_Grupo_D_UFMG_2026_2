# Geradores das figuras das entregas

Scripts que refazem as figuras novas das versões atualizadas em [`doc/entregas/`](../../doc/entregas/README.md). Todos rodam da raiz do repositório e gravam direto na pasta `atualizado/` da entrega.

| Script | Figuras | Precisa de |
|---|---|---|
| `sh ferramentas/entregas/mapas/gera.sh` | os quatro mapas conceituais em PDF e em `.excalidraw` (`03_mapas_conceituais/atualizado/` e `fontes/`) | Node.js com o playwright e python3; instala o Excalidraw 0.18 e o esbuild na primeira vez |
| `sh ferramentas/entregas/pecas/gera.sh` | desenhos da base, da placa da rampa e da lateral do LAB3-B (`04_projeto_mecanico/atualizado/lab3b_*.png`) e vistas do CAD final em centímetros (`sh ferramentas/entregas/pecas/cad_cm.sh`, `cad_*.png`) | Node.js com o playwright e python3 com trimesh, numpy, networkx e Pillow; instala o three.js na primeira vez |
| `python ferramentas/entregas/pecas/lab3b_paginas.py` | base, rampa e laterais do LAB3-B nas páginas 3D da montagem e do combate (`doc/montagem/pecas.js` e `doc/combate/malhas.js`); depois, `python ferramentas/gera_montagem.py` e `python ferramentas/gera_combate.py --wasm ...` | python3 com trimesh e numpy |
| `sh ferramentas/entregas/maquinas/gera.sh` | diagramas das estratégias e do rastreio (`06_maquinas_de_estados/atualizado/diagrama_*.pdf`) | Mermaid CLI (`mmdc`) 11 |
| `sh ferramentas/arquitetura/gera.sh` | diagramas de arquitetura e da máquina de estados com o Archify (`doc/arquitetura/sistema.*` e `maquina.*`) | git e Node.js 18; baixa o Archify na primeira vez |
| `bash ferramentas/entregas/compila_tex.sh PASTA ARQUIVO.tex ["data"]` | o PDF do `.tex`, na mesma pasta, com a data da capa opcional | `latexmk`, `pdflatex` e `bibtex` |

O `mapas/mapas.py` descreve cada mapa (texto, posição e tamanho das caixas, pontos e rótulos das setas); para mudar um mapa, a edição vai nele, ou direto no `.excalidraw`, no excalidraw.com. Os diagramas das máquinas de estados saem dos blocos Mermaid da seção Máquina de estados do README, então basta mudar o README e rodar o script de novo. Os desenhos das peças usam a página de `ferramentas/cad_cotas/` e as malhas de `cad/stl/`. As vistas do robô montado em milímetros, do README (`doc/img/cad_*.png`), continuam saindo do `ferramentas/cad_cotas/roda.sh`; o `pecas/cad_cm.sh` usa o mesmo gerador com as cotas em centímetros, como pede o professor nos relatórios.
