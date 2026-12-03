# CAD do robô: chassi LAB3-B e peças do STEP de 20/10

Em 02/12/2026 a tampa superior foi dividida em duas partes (`Topo.stl` e `Topo_2.stl`), sem os furos dos botões, e as hastes sobre as rodas foram refeitas; os sensores não mudaram de lugar. Em 16/11/2026 o projeto mecânico entregou o STL final do chassi, `stl/LAB3-B.stl` (1,3 MB). O arquivo traz, numa malha só, as 12 peças de baixo do robô: a base, as duas placas da rampa (Frente1 e Frente2), as duas laterais e os sete suportes de sensor SS_*. Ele substitui os 12 STL dessas peças, que vinham do STEP final de 20/10 (`LAB3-Modelagem_2.step`). O topo, as duas hastes e os dois suportes dos motores continuam os do STEP de 20/10, assim como os componentes comprados (motorredutores com as rodas, módulos TCRT5000, extensora e ESP32), que ficam só de referência. Os 13 arquivos de `stl/` usam o mesmo referencial e, importados juntos, formam o robô montado.

| Arquivo | Origem | Conteúdo |
|---|---|---|
| `LAB3-B.stl` | STL de 16/11/2026 | Base, Frente1, Frente2, Lateral_R, Lateral_L, SS_FM, SS_FL, SS_FR, SS_L, SS_R, SS_TL e SS_TR |
| `Topo.stl`, `Topo_2.stl`, `Haste_L.stl` e `Haste_R.stl` | projeto mecânico, 02/12 | tampa superior em duas partes, sem os furos dos botões, e hastes sobre as rodas refeitas |
| `Suporte_L.stl` e `Suporte_R.stl` | STEP de 20/10 | suportes dos motores |
| `Roda_Motor_D.stl`, `Roda_Motor_L.stl`, `Linha_*.stl`, `expansion_board_esp_32_shield_CAD211.stl` e `esp32_wroom_32D_kitV1.stl` | STEP de 20/10 | componentes comprados, só de referência |

O `indice.json` guarda a caixa, os triângulos, o volume e o tamanho de cada arquivo e, no LAB3-B, a caixa e o volume de cada uma das 12 peças. Os STL das peças antigas continuam no histórico do repositório, nas tags `v2.3.0` e `V2.4.0` e nos branches `estavel/*`.

## Imagens com cotas

As cinco imagens ficam em `doc/img/` e saem de `ferramentas/cad_cotas/`. Cotas em milímetros; as mesmas vistas com as cotas em centímetros, para os relatórios, ficam no [projeto mecânico atualizado](../doc/entregas/04_projeto_mecanico/README.md).

![Robô montado, vista isométrica](../doc/img/cad_montado_iso.png)

![Chassi LAB3-B, vista isométrica](../doc/img/cad_chassi_iso.png)

![Chassi LAB3-B, vista de cima, com a posição dos sensores](../doc/img/cad_topo.png)

![Robô montado, vista lateral esquerda](../doc/img/cad_lateral.png)

![Robô montado, vista de frente](../doc/img/cad_frente.png)

Nas imagens, a metade direita da rampa (Frente1) aparece como o espelho da Frente2, pelo motivo descrito em [Conferência das malhas](#conferência-das-malhas).

## Referencial

Cada STL fica na posição e no referencial do próprio CAD: frente do robô em -x, eixo das rodas em x = 51 mm, plano de simetria em y = 0 e fundo da base em z = 0. Importados juntos no FreeCAD, no Blender ou no fatiador, os arquivos voltam a formar o robô montado, sem matriz. Para o referencial do robô do `config.h` (origem no meio do eixo das rodas, no chão, x para a frente, y para a esquerda), vale `x_robô = 51 - x`, `y_robô = -y` e `z_robô = z + 3`. Nos nomes, R é o lado direito (y positivo no CAD) e L o esquerdo; em `Roda_Motor_D` e `Roda_Motor_L` a letra D é direita.

## Dimensões do conjunto

No referencial do robô, o conjunto vai de x = -31,0 a 118,0 mm (149 mm de comprimento, com a ponta da rampa em 118 mm), de y = -74,5 a 74,5 mm (149 mm de largura) e de z = 0 a 56,5 mm. O ponto mais alto é a quina de cima das placas da rampa, a 56,5 mm do chão; o topo fica a 55 mm. O conjunto cabe no quadrado de 152 mm da classe com 3 mm de folga em cada eixo.

| Medida | Valor |
|---|---|
| Ponta da rampa até o eixo das rodas | 118 mm |
| Eixo das rodas até a traseira | 31 mm |
| Vão livre da base | 3 mm |
| Altura do eixo das rodas (pneu de 32 mm) | 16 mm |
| Lâmina da frente | da ponta, a 3 mm do chão, até 6 mm acima dela em 17,6 mm, a 19° do chão |
| Placas da rampa | 62° do chão (no corte de lado), abertas em V de 17° para cada lado em planta, com a ponta do V no meio |
| Laterais | 52,2 mm de comprimento, de 22,3 a 74,5 mm à frente do eixo, de 12 a 46,9 mm do chão |
| Berço dos motorredutores na base | meia-cana de 33 mm de diâmetro, centrada no eixo das rodas e a 23 mm do chão, com 76 mm de largura |

## O que mudou do STEP de 20/10 para o LAB3-B

- **Suportes da frente:** o SS_FM (FC) andou 5,5 mm para a frente, e o SS_FL (FE) e o SS_FR (FD), 6 mm.
- **Altura das lentes:** os suportes dos cinco sensores deitados (FC, FE, FD, LE e LD) subiram 2 mm, e a lente passou de 18,7 para 20,7 mm do chão. O SS_TL e o SS_TR (TE e TD) ficaram iguais. Os sete suportes são cópias exatas dos anteriores, só deslocadas.
- **Rampa:** as placas ficaram 3,5 mm mais altas (topo a 56,5 mm do chão, contra 53 mm), no mesmo plano.
- **Laterais:** as laterais acabam antes da roda, com 52,2 mm de comprimento; no STEP de 20/10 elas tinham 100,2 mm e iam até a traseira.
- **Base:** a base ganhou o berço curvo dos motorredutores no lugar do apoio plano a 9 mm do fundo, e os rebaixos dos suportes da frente acompanharam os suportes. Os dois pilares de 5 mm de diâmetro (z de 6 a 24,5 mm do desenho) em que a extensora do ESP32 se apoiava saíram, e só ficaram dois discos sem espessura no lugar deles. A extensora e o ESP32 continuam em `stl/` na posição antiga, só de referência.
- **Medidas gerais:** o comprimento, a largura e a posição do eixo das rodas não mudaram.

## Peças para impressão 3D (17)

O STL não diz o material. As peças seguem o PLA do chassi do grupo. O volume somado é de 181,5 cm³ (113,2 cm³ do LAB3-B e 68,2 cm³ das cinco peças do STEP de 20/10), cerca de 225 g de PLA maciço, com 1,24 g/cm³; a massa real depende do preenchimento. Caixas no referencial do CAD, em mm.

| Peça | Arquivo | O que é | Caixa no referencial do CAD (mm) | Volume (cm³) |
|---|---|---|---|---|
| Base | `LAB3-B.stl` | base do chassi, com a lâmina, o berço dos motores e a barra de trás | x -67,0 a 82,0; y -74,5 a 74,5; z 0 a 10,0 | 89,81 |
| Frente1 | `LAB3-B.stl` | placa da rampa da frente, lado direito | x -49,4 a 1,1; y 0 a 74,5; z 6,0 a 53,5 | 7,04 |
| Frente2 | `LAB3-B.stl` | placa da rampa da frente, lado esquerdo | x -49,4 a 1,1; y -74,5 a 0; z 6,0 a 53,5 | 7,04 |
| Lateral_R | `LAB3-B.stl` | lateral direita | x -23,5 a 28,7; y 72,5 a 74,5; z 9,0 a 43,9 | 2,38 |
| Lateral_L | `LAB3-B.stl` | lateral esquerda | x -23,3 a 28,7; y -74,5 a -72,5; z 8,9 a 43,9 | 2,36 |
| SS_FM | `LAB3-B.stl` | suporte do VL53L0X FC (frente, meio) | x -40,0 a -36,5; y -13,0 a 13,0; z 10,0 a 26,5 | 0,56 |
| SS_FL | `LAB3-B.stl` | suporte do VL53L0X FE (frente, esquerda) | x -36,9 a -25,9; y -45,2 a -20,0; z 10,0 a 26,5 | 0,56 |
| SS_FR | `LAB3-B.stl` | suporte do VL53L0X FD (frente, direita) | x -37,0 a -26,0; y 20,1 a 45,3; z 10,0 a 26,5 | 0,56 |
| SS_L | `LAB3-B.stl` | suporte do VL53L0X LE (lateral esquerda) | x -16,4 a 9,6; y -72,5 a -69,0; z 10,0 a 26,5 | 0,56 |
| SS_R | `LAB3-B.stl` | suporte do VL53L0X LD (lateral direita) | x -16,4 a 9,6; y 69,0 a 72,5; z 10,0 a 26,5 | 0,56 |
| SS_TL | `LAB3-B.stl` | suporte do VL53L0X TE (trás, esquerda) | x 73,9 a 81,6; y -16,7 a -3,3; z 6,0 a 38,0 | 0,90 |
| SS_TR | `LAB3-B.stl` | suporte do VL53L0X TD (trás, direita) | x 73,9 a 81,6; y 2,3 a 15,7; z 6,0 a 38,0 | 0,90 |
| Topo | `Topo.stl` | tampa superior, parte da frente, elevada até 68 mm do chão (02/12) | x -23,9 a 44,6; y -74,5 a 74,5; z 43,9 a 65,0 | 21,08 |
| Topo_2 | `Topo_2.stl` | tampa superior, parte de trás, sobre as hastes (02/12) | x 26,1 a 76,7; y -72,5 a 72,5; z 42,7 a 43,9 | 8,78 |
| Haste_R | `Haste_R.stl` | haste lateral direita (02/12) | x 28,1 a 76,7; y 38,5 a 74,5; z 8,8 a 43,9 | 6,88 |
| Haste_L | `Haste_L.stl` | haste lateral esquerda (02/12) | x 28,1 a 76,7; y -74,5 a -38,5; z 8,8 a 43,9 | 6,88 |
| Suporte_R | `Suporte_R.stl` | suporte do motor direito | x 24,5 a 77,5; y 9,0 a 30,0; z 9,0 a 40,7 | 13,76 |
| Suporte_L | `Suporte_L.stl` | suporte do motor esquerdo | x 24,5 a 77,5; y -31,0 a -10,0; z 9,0 a 40,7 | 13,76 |

## Componentes comprados, só de referência (8)

| Arquivo | O que é | Caixa no referencial do CAD (mm) | Triângulos | Volume (cm³) |
|---|---|---|---|---|
| `Roda_Motor_D.stl` | motorredutor JGB37-520 com a roda StickyMAX de 32 mm, lado direito (montagem) | x 32,5 a 69,5; y 2,1 a 73,5; z -3,0 a 38,5 | 21846 | 28,29 |
| `Roda_Motor_L.stl` | motorredutor JGB37-520 com a roda StickyMAX de 32 mm, lado esquerdo (montagem) | x 32,5 a 69,5; y -74,5 a -3,1; z -3,0 a 38,5 | 21838 | 28,29 |
| `Linha_LF.stl` | módulo TCRT5000 BFE, frente esquerda (11 sólidos) | x -23,9 a 14,2; y -68,8 a -54,4; z -0,0 a 15,4 | 6986 | 0,98 |
| `Linha_RF.stl` | módulo TCRT5000 BFD, frente direita (11 sólidos) | x -23,9 a 14,2; y 54,5 a 69,0; z -0,0 a 15,4 | 6986 | 0,98 |
| `Linha_L.stl` | módulo TCRT5000 BTE, trás esquerda (11 sólidos) | x 67,5 a 82,0; y -74,5 a -36,4; z -0,0 a 15,4 | 6986 | 0,98 |
| `Linha_R.stl` | módulo TCRT5000 BTD, trás direita (11 sólidos) | x 67,5 a 82,0; y 36,4 a 74,5; z -0,0 a 15,4 | 6986 | 0,98 |
| `expansion_board_esp_32_shield_CAD211.stl` | extensora do ESP32 de 30 pinos (montagem), na posição do STEP de 20/10 | x -25,6 a 27,8; y -38,8 a 32,9; z 22,2 a 37,1 | 60074 | 9,18 |
| `esp32_wroom_32D_kitV1.stl` | ESP32 DevKit V1 com o ESP32-WROOM-32D (montagem), na posição do STEP de 20/10 | x -13,3 a 15,3; y -38,1 a 15,2; z 28,4 a 42,0 | 51918 | 2,89 |

O CAD não traz a ponte H HW-956, o BMS e as três células da bateria 3S, a célula 18650 da lógica e o módulo 18650 Battery Shield V3 dela, o botão de início, a chave DIP, os módulos VL53L0X nem os fios. Esses itens, menos o módulo da lógica, estão no modelo do editor 3D v11, em `doc/montagem/`.

Para refazer os STL das peças que vêm do STEP de 20/10:

```
pip install cadquery-ocp trimesh numpy
python ferramentas/step_por_objeto.py LAB3-Modelagem_2.step cad/stl
```

O script grava também as 12 peças antigas que o LAB3-B substitui; essas cópias não entram no repositório.

## Posição dos sensores no chassi LAB3-B e no config.h

Cada suporte SS_* tem uma placa vertical de 3,5 mm com um rebaixo de 2 mm por dentro para o módulo, dois furos para os parafusos do módulo e uma janela de 6 x 3 mm, numa parede de 1,5 mm, por onde a lente olha. A posição é o centro dessa janela e o ângulo é o da normal da placa, no referencial do robô. Nos módulos Linha_*, a posição é o centro do par infravermelho (na ponta da placa), com a face a 3 mm do chão.

Desde 02/12/2026 as tabelas `TOF_TABELA` e `BORDA` do `config.h` (`GEOMETRIA_BANCADA 0`) seguem o LAB3-B, arredondadas ao milímetro; até então a `TOF_TABELA` era a do STEP de 20/10 (coluna da direita), com o FC em 85, o FE e o FD em 77 e a lente a 18,7 mm.

| Sensor | Suporte | Janela no LAB3-B (x, y, ângulo) | `config.h` | STEP de 20/10 (até 02/12) | Lente | Módulo |
|---|---|---|---|---|---|---|
| FC | SS_FM | 90,3; 0,0; 0° | 90, 0, 0° | 85, 0, 0° | 20,7 mm (antes 18,7) | deitado (janela de 6 mm na horizontal) |
| FE | SS_FL | 82,8; 32,8; 19,9° | 83, 33, 20° | 77, 33, 20° | 20,7 mm (antes 18,7) | deitado |
| FD | SS_FR | 82,8; -32,8; -19,9° | 83, -33, -20° | 77, -33, -20° | 20,7 mm (antes 18,7) | deitado |
| LE | SS_L | 54,4; 71,8; 90° | 54, 72, 90° | igual | 20,7 mm (antes 18,7) | deitado |
| LD | SS_R | 54,4; -71,8; -90° | 54, -72, -90° | igual | 20,7 mm (antes 18,7) | deitado |
| TE | SS_TL | -26,9; 12,5; 160,1° | -27, 12, 160° | igual | 25,0 mm | de pé (janela de 6 mm na vertical) |
| TD | SS_TR | -27,0; -11,5; -160,1° | -27, -12, -160° | igual | 25,0 mm | de pé |
| BFE | Linha_LF | 71,4; 61,6 | 71, 62 | igual | face a 3 mm | |
| BFD | Linha_RF | 71,4; -61,7 | 71, -62 | igual | face a 3 mm | |
| BTE | Linha_L | -23,8; 71,0 | -24, 71 | igual | face a 3 mm | |
| BTD | Linha_R | -23,8; -71,0 | -24, -71 | igual | face a 3 mm | |

Em 02/12 o `config.h` passou para o LAB3-B: o x do FC de 85 para 90, o x do FE e do FD de 77 para 83, o `LENTE_ALTURA_MM` de 18,7 para 20,7 e o `CORPO_ALTURA_MM` de 55 para 56,5. A pinagem e o resto da tabela ficaram iguais. Com o oponente encostado na ponta da rampa (x = 118 mm), o FC lê uns 28 mm, dentro do contato (`CONTATO_MM`, 60 mm). O `LENTE_ALTURA_MM` e o `LENTE_TRAS_ALTURA_MM` só servem para o desenho do painel: as placas são verticais, então o firmware trata os feixes como horizontais.

O LE e o LD ficam alinhados um com o outro, 54 mm à frente do eixo. O TE e o TD ficam juntos no meio da traseira, nos dois suportes altos (SS_TL e SS_TR, de 9 a 41 mm do chão) colados na base, com o módulo de pé; o direito fica 1 mm mais perto do centro que o esquerdo, e a tabela usa ±12 mm. Com a lente a 20,7 mm, a borda de baixo do cone de 25° chega ao chão a uns 93 mm do sensor (85 mm com a lente a 18,7 mm), o que ajuda a explicar as leituras falsas do chão no cone (a calibração dos ToF no dojô, no README da raiz, trata disso).

Os sensores de borda de trás ficam a 23,8 mm do eixo (`BORDA_ATE_RODA_MM`); o `static_assert` da cinemática confere que a distância de parada (38,3 mm) ainda cabe na margem da faixa branca (25 mm) mais essa distância. O contorno do corpo no `config.h` vai de -31 a 118 mm em x e de -74,5 a 74,5 mm em y, igual ao do LAB3-B.

O `doc/montagem/` e as páginas 3D da montagem e do combate usam a base, a rampa e as laterais do LAB3-B desde 24/11/2026 (`ferramentas/entregas/pecas/lab3b_paginas.py`); o topo, as hastes, os suportes e a prateleira da montagem continuam os do editor 3D v11.

## Conferência das malhas

- **LAB3-B, geometria:** a Frente2, as duas laterais e os sete suportes são sólidos fechados. Os sete suportes coincidem com os do STEP de 20/10 deslocados, com erro de 0,00 mm, e a metade direita da rampa coincide com o espelho da Frente2 com até 0,2 mm de diferença em 95% da superfície e até 1 mm perto da janela do FD.
- **LAB3-B, malha da Frente1:** a metade direita da rampa veio como 1218 pedaços soltos e duas cópias iguais de um pedaço de 241 triângulos (546 triângulos duplicados no arquivo). A forma está certa, mas a malha não é fechada. Os fatiadores costumam reparar sozinhos esse tipo de malha; se o fatiador reclamar, vale exportar de novo a Frente1 do CAD.
- **LAB3-B, base:** a base não tem buracos e o volume é válido (89,81 cm³), mas a malha tem duas arestas compartilhadas por 4 faces em x = 27 mm do desenho (y de -20,5 a 19,5 mm, z de 6,15 a 9 mm), parecidas com a aresta da base do STEP de 20/10. A malha traz ainda tampas e discos sem espessura sob os suportes e no lugar dos pilares da extensora, que não mudam a peça impressa.
- **Peças do STEP de 20/10:** as caixas das malhas coincidem com as do CAD com até 0,03 mm de diferença, e as cinco peças de impressão e os quatro `Linha_*` têm malha fechada. As montagens (`Roda_Motor_D`, `Roda_Motor_L`, extensora e ESP32) têm sólidos que se tocam, então a verificação de malha fechada falha; o volume delas é a soma dos sólidos. Desvio da malha: 0,02 mm nas peças de impressão e 0,05 mm nas montagens compradas.
