# 04 Projeto de engenharia: mecânica

Prazo no cronograma: 04/10/2026. Versão final entregue: `projeto_mecanico.tex` de 18/10/2026, com os desenhos de 14 a 18/10/2026.

| Pasta | Arquivos |
|---|---|
| `entregue/` | `projeto_mecanico.tex` (sem alteração), os 29 desenhos em PDF (`peca_*`, `montagem_*`, `vista_explodida` e `conjunto_cotado`), `referencias.bib`, `imgs/0_default/Logo_UFMG.pdf` e o PDF compilado, [`projeto_mecanico.pdf`](entregue/projeto_mecanico.pdf) |
| `atualizado/` | `projeto_mecanico.tex`, as figuras ao lado dele (os desenhos de 18/10, as vistas `cad_*.png` do CAD final com as cotas em centímetros e os desenhos `lab3b_*.png`), `referencias.bib` e o PDF compilado, [`projeto_mecanico.pdf`](atualizado/projeto_mecanico.pdf) |

## O que mudou na versão atualizada

A versão de 18/10 é anterior ao modelo de 20/10 e ao chassi final LAB3-B, de 16/11/2026 ([`cad/README.md`](../../../cad/README.md)). A revisão acrescenta a Seção 5, "Chassi final LAB3-B", com:

- as mudanças em relação a 18/10: base com o berço em meia-cana dos motorredutores e sem os pilares da placa de expansão (1,00 cm de altura em vez de 2,45 cm), placas da rampa 0,35 cm mais altas (quina a 5,65 cm do chão), laterais de 5,22 cm em vez de 10,02 cm, suportes dos sensores da frente de 0,55 a 0,60 cm mais à frente, lentes a 2,07 cm do chão, FE e FD a 19,9° da frente e conjunto de 14,90 cm por 14,90 cm, com 0,30 cm de folga em cada eixo;
- a tabela das 17 peças impressas do modelo final, com as dimensões e o volume (181,5 cm³ ao todo, cerca de 225 g de PLA maciço);
- as cinco vistas cotadas do CAD final, as mesmas `doc/img/cad_*.png` do README, com as cotas em centímetros;
- desenhos novos da base, da placa da rampa e da lateral do LAB3-B, com as vistas no 1º diedro e as cotas gerais em centímetros.

No resto do texto: sensores FE e FD a 20° (antes, 17°), eixo das rodas a 3,10 cm da traseira no modelo final, nota da revisão embaixo da base, da placa frontal, da lateral e do desenho de conjunto, e um parágrafo novo na introdução, no desenho de conjunto e na conclusão.

## Figuras mantidas como entregues

- Desenhos do topo, das hastes, dos suportes dos motores e dos dois suportes do VL53L0X: as peças finais têm as mesmas dimensões (conferidas nas caixas das malhas de `cad/stl/`); os suportes só mudaram de posição.
- Desenhos dos componentes comprados (motorredutor, cubo, pneu, parafuso de trava, placas, módulos, chaves e sensores): os componentes não mudaram.
- Desenho da prateleira: a peça não aparece no STL final do LAB3-B, e continua no modelo de montagem do editor 3D (`doc/montagem/`).
- Montagens, vista explodida e desenho de conjunto: são da versão de 18/10. O gerador desses desenhos não está no repositório, e as vistas do conjunto final entram na Seção 5.
- Tabela de impressão (PrusaSlicer) e balanço de massa: estimativas da versão de 18/10, sem pesagem nova. O texto cita o volume das peças finais.
