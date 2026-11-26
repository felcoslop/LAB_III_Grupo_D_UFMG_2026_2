# Montagem 3D: modelos, fios e espaço no chassi de dois andares

Esta pasta guarda o modelo 3D do robô montado no chassi de dois andares: desde 24/11/2026 a base, a rampa e as
laterais são as do chassi final LAB3-B (`ferramentas/entregas/pecas/lab3b_paginas.py`), e o resto vem do editor 3D v11
(STL do grupo, outubro de 2026), com cada componente e cada fio, e a conferência de espaço nesse chassi. O
CAD do robô fica em `cad/stl/` (veja `cad/README.md`): o chassi LAB3-B de 16/11, com a base, a rampa,
as laterais e os suportes de sensor, e as demais peças do STEP final de 20/10. Desde 29/10 o
`config.h` usa as posições do STEP de 20/10: suportes próprios (`SS_*`), o LE
e o LD 8 mm mais para a frente, o TE e o TD juntos no meio da traseira, de pé, e os TCRT5000 da
frente a 71 mm do eixo. A conferência de espaço e as pendências abaixo valem para o editor v11.

Os dados: `montagem.json` (modelos, peças, pinos de cada modelo, as duas barras de pinos do barramento de
I2C, passa-fios propostos, contorno do chassi e diferenças do esquema), `pecas.js` e `editor.json`
(malhas com a cor de cada peça e matriz de cada peça repetida, gerados a partir do HTML do editor),
`rotas_fios.json` (caminho de cada fio no volume das peças, com folga de 1,5 mm, gerado),
`interferencias.json` (sobreposições entre as peças) e `modelos/` (os STL do chassi do grupo, uma
peça por arquivo, o suporte do VL53L0X e o módulo CJVL53L0XV2).

Referencial do robô: origem no meio do eixo das rodas, no chão, x para a frente, y para a esquerda
e z para cima, em mm. O editor tem a frente em -x, o eixo das rodas em x = 51 mm e o chão 3 mm
abaixo do z = 0 do desenho (`x = 51 - x`, `y = -y`, `z = z + 3`, giro de 180 graus em z, sem
espelhar).

## Os dois andares

| Andar | O que fica nele |
|---|---|
| Base (z de 3 a 45 mm) | ponte H HW-956 (x de 30 a 71 mm), os dois motorredutores com as rodas, os quatro TCRT5000, os sete VL53L0X em seus suportes; entre os dois motores sobra só uma passagem de 5 mm (y de -2 a 3 mm), o único caminho dos fios entre a metade de trás e a da frente |
| Prateleira (placa em z de 31,2 a 32,8 mm, x de 17 a 71 mm, y de -37 a 38 mm, abas até y = ±51 mm) | extensora do ESP32 (z até 47,4 mm) e o ESP32 DevKit (z até 51,1 mm); dos lados da placa a prateleira é vazada, então os fios sobem da base pelas laterais |
| Tampa de trás (z de 46 a 47 mm, x de -26 a 15 mm) | furos A (chave DIP, x de 2 a 10 mm), B (botão de início, x de -8 a -2 mm) e C (x de -22 a -12 mm, previsto para uma chave liga e desliga que saiu da montagem); por cima, a célula 18650 da lógica (y de 6 a 75 mm) no módulo 18650 Battery Shield V3, sem modelo 3D, ligado à entrada USB-C da extensora por um cabo USB-A para USB-C |
| Tampa da frente (z de 53 a 55 mm, x de 16 a 77 mm) | as três células 18650 da bateria 3S (z de 55 a 74 mm), o BMS por cima (z até 78 mm) |

As duas barras de pinos do SDA e do SCL (6 x 4 x 4 mm no modelo, em x = 17,5 mm, z de 39,5 a 43,5 mm) ficam
no vão atrás da fileira de trás da extensora. Cada barra é um pedaço da barrinha plástica de pinos macho
que vem com os módulos, com a base dos pinos soldada entre si, e recebe oito jumpers fêmea-fêmea: sete
dos sensores e um curto até o pino S do GPIO 21 ou 22.

## Suporte dos sete VL53L0X no editor v11

FE, FC e FD na face inclinada da frente (o FC em calço em V), LE e LD retos na lateral à frente do
eixo, TE e TD em suportes angulares de 160° atrás da roda. Os do robô final, que o `config.h` usa,
estão em `cad/README.md`.

| Sensor | x (mm) | y (mm) | Ângulo | Altura da lente |
|---|---|---|---|---|
| LE, LD | 46 | ±70 | ±90° | 24,0 mm |
| FE, FD | 77 | ±32 a ±34 | ±17° | 23,9 mm |
| FC | 83 | 0 | 0° | 23,0 mm |
| TE, TD | -30 | ±66 | ±160° | 29,1 e 30,1 mm |

## Espaço no chassi e pendências

Medidas tiradas das malhas do editor (voxels de 1 mm) e da conferência dos conectores dos jumpers.
No STEP final os sete suportes são verticais e a largura é de 149 mm, o que resolve os itens 1 e 4;
os outros continuam para conferir no robô.

| # | Item | Medida | O que fazer |
|---|---|---|---|
| 1 | Inclinação dos VL53L0X da frente (FE, FC e FD) | os módulos ficam na rampa e apontam 27 a 28° para cima, e o firmware supõe feixe horizontal | resolvido no CAD final (suportes verticais) |
| 2 | Conectores dos pinos de trás da extensora (GPIO 23, 22, 1, 3, 21, 19, 18, 5, 17, 16, 4, 2, 15, 3V3 e GND) | o conector fêmea reto sai 8 mm acima da agulha (z = 44,6 mm); a cunha de apoio da tampa da frente (x de 17 a 25 mm, z de 48 a 53 mm) deixa 3,4 mm: os conectores S, V e G batem nela | rebaixo na cunha, tampa mais alta, ou conectores em ângulo reto |
| 3 | Passagem dos fios | as duas tampas não têm furo além dos três das chaves; os fios do andar de cima (células, BMS e o cabo USB do módulo da lógica) para o de baixo passam pelo furo PF1 proposto (x de 17 a 25 mm, y de -5 a 3 mm, tampa da frente) ou dão a volta pela traseira aberta do chassi | abrir o PF1 e um passa-fios na traseira |
| 4 | Largura | 151 mm com os suportes de 160°, contra 152 mm do gabarito da largada | resolvido no CAD final (149 mm) |
| 5 | TCRT5000 de trás (BTE e BTD) | no CAD final o `static_assert` da cinemática confere a margem de 48,8 mm (25 mm da faixa mais os 23,8 mm de `BORDA_ATE_RODA_MM`) para a distância de parada de 38,3 mm | nenhuma, mas a folga é de uns 10 mm: mexer na velocidade ou no freio exige conferir de novo |
| 6 | TCRT5000 da frente (BFE e BFD) | o módulo encosta na base e na rampa (encaixe nos furos) | rasgo na rampa para o PCB, se a placa não passar |
| 7 | Células da bateria 3S | os polos + das três células ficam do mesmo lado: as fitas de níquel entre elas atravessam 69 mm de célula, a menos que a célula 2 seja girada | girar a célula 2 |

A ordem dos pinos do VL53L0X (VIN, GND, SCL, SDA, GPIO1, XSHUT) vem da foto da placa; os pinos da
chave DIP e do botão foram achados pela forma das malhas e valem a posição, não a
numeração das pernas. Os caminhos dos fios são calculados no volume das peças e não substituem a
conferência da montagem física.
