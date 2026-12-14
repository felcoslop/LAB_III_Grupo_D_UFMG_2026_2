# Robô Sumô 1 kg com ESP32

![Placa](https://img.shields.io/badge/placa-ESP32%20DevKit-1f6feb)
![IDE](https://img.shields.io/badge/IDE-Arduino-00979D)
![Linguagem](https://img.shields.io/badge/linguagem-C%2B%2B-00599C)
![Disciplina](https://img.shields.io/badge/UFMG-ELE635-8a1538)

Firmware e painel de telemetria do robô sumô autônomo da classe de 1 kg do **Grupo D**, da disciplina ELE635 Laboratório de Sistemas III da UFMG. O ESP32 lê cinco ou sete sensores de distância VL53L0X e quatro sensores de linha TCRT5000, estima onde está o oponente com um filtro bayesiano em grade e onde fica o centro do dojô com um filtro de partículas, e decide o movimento com uma máquina de estados de três estratégias, escolhidas na chave DIP. O painel, um arquivo HTML que abre no navegador sem internet, conversa com o robô pela USB ou pelo Wi-Fi do próprio robô e mostra sensores, mapa de probabilidade, rumo e estado em 2D e 3D.

![Painel do robô em modo demo, com o robô montado, os 7 sensores, o radar 2D, o ambiente 3D, a tabela de precisão e os sensores de borda](doc/img/painel_demo.jpg)

![Robô montado em vista isométrica, com o chassi LAB3-B, as peças do STEP de 20/10, as rodas e as cotas de 149 x 149 x 56,5 mm](doc/img/cad_montado_iso.png)

> **Versão estável do firmware: v2.6.0 (24/11/2026)**, a versão final da equipe, testada no robô no Wi-Fi, na calibração e nas lutas no dojô.

### Versões do firmware

| Versão | Data | O que traz |
|---|---|---|
| [v2.1.0](https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2/releases/tag/v2.1.0) | 06/11/2026 | as três estratégias de ataque escolhidas na chave DIP |
| [v2.2.0](https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2/tree/estavel/v2.2.0) | 10/11/2026 | tarefa dos sensores mais leve (as mesmas contas do mapa, com menos tempo de processador), sensores da frente lidos por último, passo do mapa logo depois da medida do sensor central, tempos dos ToF e do mapa no comando `tempo`, modo rápido do I2C pelo `i2c 400` ([Arquitetura e código](#arquitetura-e-código)) e saída para dentro depois da fuga da borda, um avanço de 150 mm antes da busca ([Fuga da borda](#fuga-da-borda)) |
| [v2.3.0](https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2/tree/estavel/v2.3.0) | 10/11/2026 | Rush, Flank e Fan out com o zigue-zague do livro, Wi-Fi fora da luta (painel, calibração e gravação pelo navegador) e calibração por sensor |
| [v2.4.0](https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2/tree/estavel/v2.4.0) | 15/11/2026 | Fan out novo, o zigue-zague que segue o adversário (`ZIG_MODO 4`, comando `zig`, em [Estratégias e chave DIP](#estratégias-e-chave-dip)); o zigue-zague da v2.3.0 continua no código como `ZIG_MODO 3`, a volta rápida |
| v2.5.0 | 17/11/2026 | rastreio na DIP 4 e robô que nunca para sozinho |
| v2.6.0 | 24/11/2026 | chave toda para baixo (0000) e toda para cima (1111) com o perfil do oponente escuro |
| v2.7.0 | 30/11/2026 | modo de batalha também pelo painel (cartão **Modo de batalha**) e `INVERTE_ESQ 0` no chassi novo |
| v2.8.0 | 02/12/2026 | depois da competição: botão de início mais firme, luta retomada depois de um reinício, controle remoto para celular, rastreio sem vaivém, zigue-zague com pernas de 32 cm e painel estável no celular |
| v2.8.1 | 02/12/2026 | largada do Rush e do Fan out em pulsos, sem sair do lugar, com os ToF de trás ignorados no começo, empurrão de ré até a borda depois de encostar, botão de início valendo durante o boot, aviso de luta interrompida por falta de energia na lógica, radar ao vivo e alcance maior no controle remoto |

Para voltar a uma versão anterior, basta gravar o firmware do branch dela (`estavel/v2.3.0` ou `estavel/v2.2.0`). Depois de gravar, faça a medida do giro (`mov 0 360 1000` e `giro real GRAUS`) e o `tofcal vazio`; as duas ficam gravadas no robô e não se perdem nas gravações seguintes.

### Novidades depois da v2.4.0

- **Rastreio na DIP 4** (desde 17/11, pedido da equipe). Com `DIP4_FUNCAO 1` no `config.h` (o padrão), a DIP 4 deixa de escolher o perfil de oponente escuro e liga o ataque sem pulso cego: enquanto o oponente muda de rumo, o robô só gira parado com a frente nele, e o ataque sai quando o rumo dele trava (parado ou vindo reto); se ele desvia no caminho, o ataque é cortado e o robô mira de novo ([Rastreio na DIP 4](#rastreio-na-dip-4)). Com a DIP 4 desligada, o ataque é o de sempre.
- **Chave com 0000 e 1111** (desde 24/11). Toda para baixo (0000) liga o Rush com o perfil de robô preto e o ataque de sempre, e toda para cima (1111), o Rush com o perfil de robô preto e o rastreio ([tabela completa da chave](#estratégias-e-chave-dip)).
- **Modo de batalha pelo painel** (desde 30/11). Além da chave DIP, que continua sendo o jeito padrão, o cartão **Modo de batalha** escolhe as mesmas quatro vias pelo painel. Desde 02/12 a escolha vale só até alguém mexer na chave ou o robô desligar, e a calibração dos fios pede a confirmação de cada passo ([Modo de batalha pelo painel](#modo-de-batalha-pelo-painel)).
- **Depois da competição de 01/12** (desde 02/12). O botão de início pede 60 ms de aperto para largar e 250 ms para parar; com o controle remoto andando (e até 0,5 s depois), o aperto que larga também pede 250 ms (desde 12/12): o ruído dos motores no fio do botão dava largadas e paradas falsas, que desligavam o rádio e derrubavam a rede do celular. Se o ESP32 reiniciar no meio da luta por queda de tensão ou travamento, a luta continua sozinha, sem contagem ([O robô nunca para sozinho](#o-robô-nunca-para-sozinho)). O rastreio não faz mais o vaivém das rodas ([Rastreio na DIP 4](#rastreio-na-dip-4)), e o zigue-zague do Fan out tem pernas de 32 cm. A via 1 da chave também vale no GPIO 33, que não pesa no boot.
- **Largada do Rush e do Fan out em pulsos** (desde 02/12, v2.8.1). Nas duas, a primeira coisa da luta é achar o adversário sem sair do lugar, girando no eixo em pulsos devagar, e alinhar a frente nele; só então o Rush ataca e o Fan out começa o zigue-zague. Na contagem e nos primeiros 3 s da luta (1,5 s no Flank), os ToF de trás não contam. O Flank não mudou ([Estratégias e chave DIP](#estratégias-e-chave-dip)).
- **Radar e alcance do controle remoto** (desde 02/12, v2.8.1). A página `/controle` ganhou um radar ao vivo, com a medida de cada ToF 10 vezes por segundo, um vigia que reabre a conexão parada e o botão de alcance maior do Wi-Fi, que volta ao normal sozinho quando o controle sai ([Controle remoto pelo celular](#controle-remoto-pelo-celular)).
- **Empurrão de ré, botão no boot e falta de energia** (desde 02/12, v2.8.1). Depois de encostar de ré no oponente, o robô segue empurrando de ré com tudo até a borda, como no ataque de frente, em vez de dar uma batidinha e sair girando. O botão de início apertado logo depois de ligar ou reiniciar o ESP32, ainda no boot, vale como start, e a contagem conta a partir do aperto. Se o ESP32 desligar com a luta em andamento, o boot seguinte avisa no terminal e no painel ([O robô nunca para sozinho](#o-robô-nunca-para-sozinho)).
- **Controle remoto para celular** (desde 02/12). Em `http://192.168.4.1/controle`, com joystick de direção, gatilhos de frente e ré (desde 11/12), manobra de borda, modo de batalha, largada segurada e aviso de sinal fraco, deitado e em tela cheia ([Controle remoto pelo celular](#controle-remoto-pelo-celular)).
- **Largada mais forte e rastreio sem ré** (desde 13/12, pedido da equipe). Na contagem os ToF ficam no longo alcance e voltam ao perfil da luta 1,2 s antes do fim, e o robô guarda onde viu o adversário. O Flank abre para o lado contrário de onde ele estava, mais aberto quanto mais de lado ele estava. Com a DIP 4, a falha de medida do adversário preto não corta mais o ataque, e o corte não dá o tranco de ré ([Posição de largada](#posição-de-largada) e [Rastreio na DIP 4](#rastreio-na-dip-4)).
- **O robô nunca para sozinho** (desde 17/11). Só o botão de início, o `stop` e o `go` o levam à ESPERA ([O robô nunca para sozinho](#o-robô-nunca-para-sozinho)).

A `main` tem o projeto final completo, igual ao `dev`: firmware, painel, CAD, documentação, as entregas da disciplina com os relatórios em LaTeX ([`doc/entregas/`](doc/entregas/README.md)), os testes ([`teste/README.md`](teste/README.md)) e os scripts que geram arquivos (`ferramentas/`). O contexto do relatório final, com as diretrizes do professor e a fonte de cada seção, fica em [`doc/entregas/07_relatorio_final/`](doc/entregas/07_relatorio_final/README.md).

## Sumário

- [Guia rápido](#guia-rápido)
- [Hardware](#hardware)
- [Como o robô luta](#como-o-robô-luta)
- [Cinemática das rodas](#cinemática-das-rodas)
- [Instalação](#instalação)
- [Uso](#uso)
- [Configuração](#configuração)
- [Máquina de estados](#máquina-de-estados)
- [Arquitetura e código](#arquitetura-e-código)
- [Entregas da disciplina](#entregas-da-disciplina)
- [Branches e pastas](#branches-e-pastas)
- [Equipe](#equipe)
- [Referências](#referências)

## Guia rápido

O que se usa no dia a dia com o robô montado. Os detalhes estão nas seções indicadas em cada parte.

### Senhas e endereços

| O quê | Valor | Onde muda (`config.h`) |
|---|---|---|
| Rede Wi-Fi do robô | `SUMO-ROBO` | `WIFI_AP_SSID` |
| Senha do Wi-Fi | `sumo1234` | `WIFI_AP_SENHA` (no mínimo 8 caracteres) |
| Endereço do robô e do painel | `http://192.168.4.1` no navegador (o robô entrega o painel) | fixo na rede própria do robô |
| Gravação pelo navegador | cartão "Gravar firmware pelo Wi-Fi" do painel em `http://192.168.4.1`, com o `sumo_esp32.ino.bin` de "Exportar binário compilado" | `OTA_WIFI` |
| Senha da gravação pela IDE (a IDE pede ao carregar) | `sumo-ota` | `OTA_SENHA` |
| Porta da gravação pelo Wi-Fi | "sumo at 192.168.4.1" na IDE, porta 3232 | `OTA_PORTA` |
| Monitor Serial | 115200 baud, com "Nova linha" | `SERIAL_BAUD` |
| Partition Scheme na IDE | Minimal SPIFFS (1.9MB APP with OTA) | menu Ferramentas da IDE |

A senha do Wi-Fi é a do computador ou do celular para entrar na rede do robô. A senha da gravação é a que a IDE pede para carregar o firmware pelo Wi-Fi. Uma senha nova só vale depois de gravar o firmware com ela.

### Ligações

| Peça | Onde liga na extensora |
|---|---|
| Botão de início | um fio no S e o outro no V (3,3 V) do trio do GPIO 2; não no G |
| Chave DIP | as 4 pernas de um lado unidas e ligadas no V; do outro lado, as vias 1 a 4 no S dos GPIO 12, 14, 32 e 15 |
| Chave liga/desliga dos motores | em série no P+ do BMS, antes do borne VM da ponte H; o P− vai direto ao GND da ponte |
| Módulo 18650 Battery Shield V3 (lógica) | saída USB-A de 5 V, por um cabo USB-A para USB-C, na entrada USB-C da extensora; o regulador da extensora dá os 3,3 V dos pinos V |
| Sensores de linha BFE, BFD, BTE e BTD | trios dos GPIO 34, 35, 39 (VN) e 36 (VP): A0 no S, VCC no V, GND no G; o D0 fica sem fio |
| ToF LE, FE, FC, FD e LD (TE e TD com 7 ou com o 5t) | trios dos GPIO 17, 23, 19, 18 e 5 (16 e 4): XSHUT no S, VIN no V, GND no G; SDA e SCL pelas barras de pinos até os GPIO 21 e 22 |
| Ponte H | IN1 a IN4 no S dos GPIO 25, 26, 27 e 13; GND no G |
| Livre | GPIO 33 |

A pinagem completa e a ligação fio a fio estão em [Hardware](#hardware).

### Antes de gravar

- O download precisa levar a pasta `firmware/sumo_esp32` inteira, não só o `config.h`.
- O `config.h` já vem com os valores do robô da equipe: `USAR_MOTORES 1` (as rodas andam), `USAR_WIFI 1` (painel e gravação sem cabo) e `INVERTE_ESQ 0` (no chassi novo o motor esquerdo foi montado sem inverter). Em outro robô, confira `INVERTE_ESQ` e `INVERTE_DIR` com as rodas no ar (no W do painel as duas rodas giram para a frente); na bancada, sem rodas, `USAR_MOTORES 0`. Os pinos, `QTD_TOF 5` e `AUTO_START 0` já vêm certos.
- `DIP4_FUNCAO 1` (o padrão desde 17/11): DIP 1, 2 e 3 escolhem Rush, Flank e Fan out, a DIP 4 liga o rastreio (o ataque sem pulso cego), a chave toda para baixo (0000) é Rush com o perfil de robô preto e o ataque de sempre, e toda para cima (1111) é Rush com o perfil de robô preto e o rastreio ([tabela completa da chave](#estratégias-e-chave-dip)). Com `DIP4_FUNCAO 0`, a DIP 4 volta a ser o perfil escuro, como até 17/11.
- DIP 1 desligada na hora de ligar o ESP32, e o botão de início solto durante a gravação pela USB.
- A regravação do firmware (pela USB ou pelo Wi-Fi) não apaga as calibrações nem as opções do painel, que ficam na memória do robô (NVS); só o "Erase All Flash Before Sketch Upload" ligado na IDE apaga tudo.
- Pelo Wi-Fi: robô em ESPERA, computador ou celular na rede `SUMO-ROBO` e o `.bin` exportado pela IDE no cartão "Gravar firmware pelo Wi-Fi" do painel; a porta de rede "sumo at 192.168.4.1" da IDE, com a senha `sumo-ota`, também grava ([Gravação pelo Wi-Fi](#gravação-pelo-wi-fi-ota)).

### Ligar e desligar

1. Nos testes, rodas no ar e, para o robô ficar parado, o modo autônomo desligado no painel. DIP 1 desligada.
2. Ligue a lógica na chave ON/OFF do módulo 18650 Battery Shield V3 e espere o boot: o robô fica em ESPERA.
3. Ligue os motores na chave liga/desliga dos motores (bateria 3S).

Para desligar: botão de início, `stop` ou o botão PARAR do painel, depois desligue a chave dos motores e a chave do módulo da lógica. A luta e a contagem ficam só na memória do ESP32: desligar o módulo no meio da luta zera tudo, e na ligada seguinte o robô fica em ESPERA até o próximo aperto (com o modo autônomo ligado, ele larga sozinho). Desligar só a chave dos motores, ou desconectar a bateria deles, não para a luta, porque o firmware não mede a tensão dela: o ESP32 continua lutando e o robô sai andando quando a bateria volta. O robô deve ser parado antes, com o botão ou o `stop`. O cabo USB do computador no ESP32 deve ser evitado com o módulo da lógica ligado, porque as duas fontes de 5 V ficam na mesma placa: para usar a USB, desligue a chave do módulo, ou use o Wi-Fi. A célula da lógica carrega pela micro-USB do próprio módulo.

A ordem de ligar (motores antes ou depois da lógica) não muda nada no firmware, e o botão de início vale logo depois de ligar ou reiniciar o ESP32, até durante os 2 s do boot. Com os motores ligados antes, deixe o robô sem ninguém na frente: nos primeiros décimos de segundo do boot, antes de o firmware rodar, o ESP32 deixa os pinos dos motores soltos, e o que o driver faz nesse tempo depende dele.

### Primeira vez com o robô montado

1. No painel, cartão **Opções do robô**: **Sensores de linha da frente** em **"Como no CAD"**, **Sensores de oponente** conforme os ToF montados (5 com as laterais, 5 com o par de trás ou os 7; o robô reinicia) ([Opções do robô](#opções-do-robô)).
2. **Calibração da pista** no dojô, pela USB ou pelo Wi-Fi, um sensor de linha por vez sobre a faixa branca ([Calibração da pista](#sensores-de-borda-e-calibração-da-pista)). Refaça quando mover um sensor de linha.
3. **Calibração do giro** no dojô, com o robô parado em ESPERA e no chão, pelo terminal do painel (USB ou Wi-Fi): mande `mov 0 360 1000`, que gira o robô no lugar por 1 s e mostra o giro estimado pelo modelo (uma volta, 360°), veja quanto ele girou de verdade e mande `giro real GRAUS` com esse valor (por exemplo, `giro real 300`). O firmware calcula e grava a escala do giro (de 0,2 a 2), que vale desde o boot e não se perde nas gravações seguintes. A conta é escala nova = escala atual × giro real ÷ giro estimado pelo modelo no `mov`. Exemplo: o modelo estimou 360° com a escala em 1,00 e o robô girou 360° + 90° + 45° = 495° de verdade, então o comando é `giro real 495` e a escala gravada é 1,00 × 495 ÷ 360 = 1,375. Como a escala atual entra na conta, repetir o `mov` e o `giro real` com a escala já gravada só corrige o resto do erro, sem desfazer o acerto anterior. Para conferir, `giro` mostra a escala e um novo `mov 0 360 1000` deve dar uma volta de 360° no chão. `giro` mostra a escala atual e `giro 0.7` grava um valor direto ([Acerto do modelo com o robô montado](#acerto-do-modelo-com-o-robô-montado)). Sempre rode o `mov 0 360 1000` antes do `giro real`, porque a conta compara com o giro acabado de comandar. Refaça quando trocar rodas, motores ou bateria. Depois do giro, vale acertar a escala das pernas do zigue-zague do Fan out (`ZIG_MODO 4`): com o robô no centro e sem adversário, a DIP 3 e o botão de início, o robô faz o zigue-zague para a frente; com uma régua, a medida é o comprimento de uma perna inteira (da segunda em diante, que deveria ter 32 cm desde 02/12), e o comando é `zig real CM` (por exemplo, `zig real 28`). A conta é escala nova = escala atual × CM ÷ 32, gravada no robô (de 0,3 a 5); `zig` mostra a escala atual e `zig 2.5` troca direto.
4. **Calibração dos ToF no dojô** (cartão Calibração, comando `tofcal`): robô parado com o centro do corpo no centro do dojô, 3 s sem ninguém no dojô e depois, sensor por sensor, o adversário a 5 cm e no limite do preto ([Calibração dos ToF no dojô](#calibração-dos-tof-no-dojô)). Também é possível refazer um sensor só, e o passo a passo continua de onde parou depois de um refresh, de uma queda do Wi-Fi ou de reiniciar o robô. Se algum sensor "vê" oponente sem nada na frente, ou deixa de ver um oponente que está lá (sol forte, lâmpada halógena), o **Diagnóstico dos ToF** (`tofdiag`) mostra o motivo.
5. Conferência: o botão de início acende o LED azul do ESP32 e começa a contagem de 5 s (com `USAR_MOTORES 1` o robô luta depois dela; faça com as rodas no ar e mande `stop`), a DIP 3 ligada mostra a estratégia Fan out no painel e os 4 sensores de linha leem perto de 1000 mV ou mais no preto e uns 260 mV no branco.
6. Na competição: contagem "Parado". O Wi-Fi desliga sozinho no aperto do botão de início, com os 5 s da contagem de folga até a largada e com o painel conectado ou não (o regulamento proíbe rádio durante a luta), e volta 1 s depois de o robô voltar para a ESPERA.

O painel abre no PC e no celular pelo Wi-Fi: na rede `SUMO-ROBO`, abra `http://192.168.4.1` no navegador, e ele conecta sozinho ([Painel pelo celular](#painel-pelo-celular)). Pelo Wi-Fi o painel faz tudo o que faz pela USB: terminal com os mesmos comandos, sensores ao vivo, calibrações, opções do robô, controle remoto e gravação do firmware. Se a rede não aparecer, o rádio está desligado: firmware gravado sem `USAR_WIFI 1` (só a USB grava de novo), robô ainda na luta (o rádio volta 1 s depois da ESPERA) ou o rádio desligado de propósito: `wifi off` no terminal, ou o painel aberto pela USB sem nenhum aparelho na rede `SUMO-ROBO`, que passa o robô ao modo USB. Nos dois casos, `wifi on` pelo terminal da USB liga o rádio de novo, com o robô em ESPERA (ou desligue e ligue a chave do módulo da lógica).

## Hardware

O robô segue a classe de 1000 g (Lego/Vex Sumô) das regras de sumô da RoboCore [ROBOCORE, s.d.a]: massa de até 1000 g, base de 15,2 x 15,2 cm, dojô (no código, dohyo) preto de 77 cm de diâmetro com borda branca de 2,5 cm, controle autônomo e início obrigatório 5 s depois do comando. Ele fica montado no chassi de dois andares, sem protoboard: a extensora do ESP32 recebe os sete VL53L0X, os quatro TCRT5000, a ponte H, o botão de início e a chave DIP, a bateria 3S alimenta os motores e uma célula 18650 sozinha alimenta a lógica, com uma chave liga e desliga. O CAD do robô fica na pasta [`cad/`](cad/README.md): o chassi LAB3-B, entregue pelo projeto mecânico em 16/11/2026 (base, rampa, laterais e os sete suportes de sensor num STL só), e o topo, as hastes e os suportes dos motores do STEP de 20/10. As cinco vistas com cotas estão no [`cad/README.md`](cad/README.md#imagens-com-cotas).

![Robô montado em vista isométrica, com o chassi LAB3-B, as peças do STEP de 20/10, as rodas e as cotas de 149 x 149 x 56,5 mm](doc/img/cad_montado_iso.png)

| Componente | Qtd. | Uso no projeto |
|---|---|---|
| ESP32 DevKit V1 (ESP32-WROOM-32D, 30 pinos) | 1 | microcontrolador de dois núcleos, com ADC (o rádio só liga com `USAR_WIFI 1`) |
| Extensora (expansion board) do ESP32 de 30 pinos | 1 | recebe o ESP32 e dá um trio S, V e G por GPIO, no lugar da protoboard |
| VL53L0X (placas CJVL53L0XV2 / GY-530) | 7 | distância até o oponente: LE, FE, FC, FD, LD, TE e TD (com 5 em uso, o painel escolhe as laterais ou o par de trás) |
| TCRT5000 com comparador LM393 | 4 | linha branca da borda, lida pela saída analógica A0 |
| Motor JGB37-520, 12 V, 319 rpm (redução de 18,8:1) | 2 | tração, com pneu StickyMAX S20 de 32 mm [ROBOCORE, s.d.b] |
| Células 18650 (LG 3200) | 3 | bateria 3S, que alimenta os motores pela ponte H |
| BMS 3S de 20 A | 1 | proteção e carga da bateria 3S |
| Célula 18650 sozinha, da lógica | 1 | alimenta o ESP32 e os sensores, pelo módulo 18650 Battery Shield V3 |
| Módulo 18650 Battery Shield V3 | 1 | suporte da célula da lógica, carga pela micro-USB, chave ON/OFF e saída USB-A de 5 V |
| Cabo USB-A para USB-C | 1 | leva os 5 V do módulo à entrada USB-C da extensora, cujo regulador dá os 3,3 V dos pinos V |
| Módulo HW-956 de ponte H dupla de 10 A (3 a 18 V, entradas IN1 a IN4) | 1 | ponte H de MOSFET dos dois motores, com PWM de até 2 kHz |
| Botão de início de 12 x 12 mm | 1 | start, entre o S e o V (3,3 V) do trio do GPIO 2, sem resistor (furo B da tampa de trás) |
| Chave DIP de 4 vias | 1 | estratégia (DIP 1 a 3) e rastreio (DIP 4; com `DIP4_FUNCAO 0`, o perfil do oponente escuro) (furo A da tampa de trás) |
| Jumper fêmea-fêmea | 54 | sensores, ponte H e barras de pinos do I2C |
| Barra de pinos macho com a base soldada | 2 | oito pinos no mesmo sinal: uma barra para o SDA e outra para o SCL dos VL53L0X |
| Fio soldado com ponta fêmea | 7 | chave DIP e botão |
| Chave liga/desliga dos motores | 1 | no positivo da bateria 3S, entre o P+ do BMS e a ponte H |
| Fio 22 AWG | 13 | motores, bateria 3S, BMS, chave dos motores e alimentação da ponte H, soldados nos bornes e terminais |
| Peças impressas em PLA | 17 | Base, Frente1 e Frente2, Laterais e sete suportes de sensor SS_* (chassi LAB3-B), Topo, Hastes e suportes dos motores ([`cad/`](cad/README.md)) |

Os interruptores são quatro: a chave DIP, a chave ON/OFF do módulo 18650 Battery Shield V3 (só a lógica), a chave liga/desliga dos motores (só a potência) e o botão de início.

| Função | GPIO | Observação |
|---|---|---|
| I2C SDA / SCL | 21 / 22 | barramento comum dos ToF, a 100 kHz (`I2C_CLOCK_HZ`); o `i2c 400` grava o modo rápido de 400 kHz, conferido no boot e desfeito sozinho com erros de I2C (`i2c 100` volta ao normal) |
| XSHUT LE / FE / FC / FD / LD | 17 / 23 / 19 / 18 / 5 | um fio por sensor, define o nome de cada um; o 5 é pino de boot e precisa de nível alto, o mesmo do XSHUT ligado |
| XSHUT TE / TD (com 7 sensores ou com o 5t) | 16 / 4 | sem restrição de boot |
| Borda BFE / BFD (frente) | 34 / 35 | ADC1, pinos só de entrada |
| Borda BTE / BTD (trás) | 39 (VN) / 36 (VP) | ADC1, pinos só de entrada |
| Ponte H IN1 / IN2 | 25 / 26 | motor esquerdo, com o PWM de 1 kHz no próprio IN |
| Ponte H IN3 / IN4 | 27 / 13 | motor direito |
| Botão de start | 2 | pull-down interno, botão ligado ao 3,3 V (o LED azul do DevKit acende com ele apertado); vale depois de 60 ms seguidos na ESPERA (250 ms para parar na contagem e na luta), depois de visto solto desde o boot, e também durante o boot |
| Chave DIP 1 a 4 | 12 / 14 / 32 / 15 | cada via liga o pino no 3V3 |

A pinagem segue o documento de ligação da placa (Lab3-Liga). Todos os sensores ficam no 3V3 do ESP32. As placas clone do VL53L0X puxam SDA e SCL para 2,8 V, nível que o ESP32 entende como 1, e o firmware nunca põe nível alto no XSHUT: para desligar um sensor o pino vira saída em LOW e, para ligar, entrada com o pull-up interno. Os sensores de borda precisam do fio na saída A0 dos módulos; o D0 só entrega 0 ou 3,3 V e não separa arranhão de linha.

A DIP 1, no GPIO 12, precisa estar desligada na hora de ligar o ESP32: nível alto nesse pino no boot muda a tensão da memória flash e a placa não liga. Como o firmware só trava a escolha da chave no start, a DIP 1 pode ser ligada depois do boot, com o robô já no dojô. Outra saída é gravar os eFuses da tensão da flash em 3,3 V (`espefuse.py set_flash_voltage 3.3V` no esptool 4, `espefuse set-flash-voltage 3.3V` no esptool 5), gravação permanente que só serve para módulos com flash de 3,3 V, como o ESP32-WROOM-32 do DevKit [ESPRESSIF SYSTEMS, s.d.b]. O GPIO 2 fica com o botão de início, ligado ao 3,3 V: não aperte o botão enquanto grava pela USB. O firmware não usa LED de status (`PINO_LED -1`), porque com o botão apertado e o pino em LOW o 3V3 ficaria em curto com o pino.

### Posição dos sensores

A origem do referencial fica no meio do eixo das rodas, no chão, com x para a frente e y para a esquerda, em milímetros. As posições do `config.h` saem do chassi final LAB3-B, impresso numa peça só (base, rampa, laterais e os sete suportes; contas em [`cad/README.md`](cad/README.md)): x e y são o centro da janela de 6 x 3 mm do suporte de PLA (SS_*), atrás da qual fica a lente. Todos os suportes são verticais, então os feixes são horizontais.

| Sensor | XSHUT | Endereço | x | y | Ângulo | Lente (altura) | Módulo |
|---|---|---|---|---|---|---|---|
| LE | 17 | 0x30 | 54 | 72 | 90° | 20,7 mm | deitado |
| FE | 23 | 0x31 | 83 | 33 | 20° | 20,7 mm | deitado |
| FC | 19 | 0x32 | 90 | 0 | 0° | 20,7 mm | deitado |
| FD | 18 | 0x33 | 83 | -33 | -20° | 20,7 mm | deitado |
| LD | 5 | 0x34 | 54 | -72 | -90° | 20,7 mm | deitado |
| TE (7 sensores ou 5t) | 16 | 0x35 | -27 | 12 | 160° | 25 mm | de pé |
| TD (7 sensores ou 5t) | 4 | 0x36 | -27 | -12 | -160° | 25 mm | de pé |

Até 02/12/2026 o `config.h` seguia o STEP de 20/10, com o FC em x = 85 mm, o FE e o FD em x = 77 mm e as lentes deitadas a 18,7 mm do chão; no chassi LAB3-B impresso, os suportes do FC, do FE e do FD ficam de 5 a 6 mm mais à frente e as lentes 2 mm mais altas, e a tabela passou a ser a do LAB3-B. Nenhum limite da lógica depende dessa diferença: com o oponente encostado na ponta da rampa, o FC lê uns 28 mm, dentro do contato (`CONTATO_MM`, 60 mm), e a altura das lentes só entra no desenho do painel, porque as placas são verticais e o firmware trata os feixes como horizontais. A comparação sensor por sensor está no [`cad/README.md`](cad/README.md#posição-dos-sensores-no-chassi-lab3-b-e-no-configh).

![Chassi LAB3-B visto de cima, com as cotas a partir do eixo das rodas e a posição da janela de cada sensor](doc/img/cad_topo.png)

Os quatro TCRT5000 ficam com a face do par infravermelho a 3 mm do chão: BFE e BFD em (71, ±62) e BTE e BTD em (-24, ±71). O corpo vai de 31 mm atrás do eixo até a ponta da rampa, 118 mm à frente, com 149 mm de largura e 56,5 mm de altura, na quina de cima da rampa. O painel recebe tudo isso no cabeçalho e desenha cada sensor no lugar, na altura e com o módulo como no robô. A tabela da bancada do `config.h` (`GEOMETRIA_BANCADA 1`) só alimenta os PDFs de `doc/pdf/`, que são da bancada com protoboard.

### 5, 5t ou 7 sensores

A quantidade de ToF em uso é uma opção do painel, gravada no robô: 5 (LE, FE, FC, FD e LD), 5t (FE, FC, FD, TE e TD, sem as laterais) ou 7. Os sensores fora de uso ficam com o XSHUT em LOW, e cada sensor leva o próprio XSHUT, endereço, posição e calibração gravada (procurada pelo nome), então trocar de escolha não mistura os sensores. O `QTD_TOF` e o `TOF5_FRENTE_TRAS` do `config.h` são só o valor de fábrica.

O capítulo 2 do Sumo Robot Blackbook pede número ímpar de sensores, com um no centro para centralizar o oponente, e sensores vigiando todas as áreas por onde o oponente pode atacar [DEDE, s.d.]. Com 5 sensores, a traseira (de 115° a 180°) fica sem cobertura; o par de trás a ±160° vigia essa área. O LE e o LD leem até 200 mm e o par de trás até 220 mm (`TOF_ALCANCE_LATERAL_MM` e `TOF_ALCANCE_TRAS_MM`), valores escolhidos no robô em 30/10 para não pegar a plateia nem leituras falsas; os lados e a traseira veem o oponente só quando ele já está perto, e a busca gira a frente, que enxerga mais longe. Com a plateia a 60 cm ou mais da borda, 400 e 450 mm detectam melhor.

![Radar 2D do painel com o robô montado, os 7 sensores e o oponente atrás, visto pelo TE](doc/img/radar_7_sensores.jpg)

O único GPIO livre é o 33, que poderia acionar o XSHUT de um 8º sensor, mas deixaria o número de sensores par, o que o livro desaconselha [DEDE, s.d.].

### Ligações e montagem

Não há protoboard. Embaixo ficam a ponte H, os motorredutores, os TCRT5000 e os sensores; na prateleira, a extensora do ESP32 e o ESP32; por cima da tampa de trás, o módulo 18650 Battery Shield V3 com a célula da lógica, a chave DIP (furo A) e o botão de início (furo B); por cima da tampa da frente, as três células da bateria 3S e o BMS. O SDA e o SCL dos sete VL53L0X se juntam em duas barras de pinos, no vão atrás da fileira de trás da extensora: cada barra é um pedaço da barrinha de pinos macho que vem com os módulos, com a base dos pinos soldada entre si, de modo que os oito pinos ficam no mesmo sinal. Os jumpers dos sensores encaixam na barra, e um jumper curto leva cada barra ao pino S do GPIO 21 ou 22. Todo o resto vai nos trios S, V e G da extensora, um trio por GPIO.

| Ligação | Jumper | Pontas |
|---|---|---|
| XSHUT, VIN e GND de cada VL53L0X | fêmea-fêmea | pino do sensor e trio S, V e G do GPIO 17, 23, 19, 18, 5, 16 ou 4 |
| A0, VCC e GND de cada TCRT5000 | fêmea-fêmea | pino do módulo e trio S, V e G do GPIO 34, 35, 39 ou 36 (o D0 fica sem fio) |
| SDA e SCL de cada VL53L0X | fêmea-fêmea | pino do sensor e um pino da barra do SDA ou do SCL |
| Barra do SDA e do SCL até o ESP32 | fêmea-fêmea, curto | um pino da barra e o pino S do GPIO 21 ou 22 |
| GND, IN1, IN2, IN3 e IN4 da ponte H | fêmea-fêmea | pino da ponte, pino G do GND e pino S do GPIO 25, 26, 27 e 13 |
| Chave DIP | fio soldado com ponta fêmea | quatro pernas do lado A unidas por fio nu e um fio para o pino V; cada perna do lado B no pino S do GPIO 12, 14, 32 e 15 |
| Botão de início | fio com ponta fêmea | uma perna no pino S do trio do GPIO 2 e a outra no pino V (3,3 V) do mesmo trio, não no G; sem resistor |
| Motores, bateria 3S, BMS, chave dos motores e alimentação da ponte H | fio 22 AWG soldado | bornes da ponte H e terminais soldados; o P+ do BMS passa pela chave dos motores |
| Módulo 18650 Battery Shield V3 da lógica | cabo USB-A para USB-C | saída USB-A do módulo e entrada USB-C da extensora |

O botão vai no V, e não no G, porque o LED azul do DevKit, ligado ao GND no GPIO 2, puxa o pino para baixo: com o pull-up interno a leitura ficaria no limite entre 0 e 1. Os GPIO 34 a 39 não têm resistor interno, então o botão neles precisaria de um resistor de 10 kΩ. O firmware só aceita o aperto depois de 60 ms seguidos (`START_SEGURA_MS`), o que segura o ruído dos fios dos motores, e só depois de ver o botão solto desde o boot; com o pino preso em nível de apertado, o terminal avisa uns 2 s depois do boot. O boot leva uns 2 s (rádio, sete ToF e os textos do terminal) sem passar pelo loop, e desde 02/12 o botão é amostrado desde o começo do setup, a cada 2 ms, com o mesmo filtro: um aperto nesse tempo vale como start na primeira volta do loop, e a contagem conta a partir dele (com pelo menos 2,5 s pela frente, `START_BOOT_RECUA_MAX_MS`). Com o aperto antes do Wi-Fi subir, o rádio nem liga e volta 1 s depois da luta.

O esquema do Fritzing da entrega de 11/10 (`SUMO_Esquemático` e `SUMO_bb`, em `doc/entregas/05_projeto_eletrico/entregue/`) difere do firmware em cinco pontos, e vale o firmware: os sensores de borda saem do D0 nos GPIO 36, 39, 34 e 35, mas o firmware lê o A0 nos 34, 35, 39 e 36; a chave DIP vai nos GPIO 15, 14, 33 e 32 com o comum no GND, mas o firmware lê os 12, 14, 32 e 15 com o pull-down interno e o comum no 3V3; o botão S1 vai entre o GPIO 2 e o GND, e no firmware ele fica ligado ao 3,3 V; a ponte H aparece como L298N; e o ESP32 vai na extensora, não numa protoboard.

Os PDFs de `doc/pdf/` (gabaritos em escala 1:1, mapa de ligação na protoboard e lista de conferência antes de energizar; o `guia_montagem_sensores_7.pdf` com a versão de 7 sensores e a pinagem completa do ESP32) são da bancada com protoboard.

## Como o robô luta

### Estratégias e chave DIP

As três estratégias da proposta do Grupo D [GRUPO D, 2026] ficam nas vias 1 a 3 da chave DIP, e a via 4 liga o rastreio (com `DIP4_FUNCAO 1`, o padrão desde 17/11) ou o perfil do oponente escuro (com `DIP4_FUNCAO 0`, como até 17/11). O firmware lê a chave com um filtro de 30 ms e trava a escolha no start: mexer na chave durante a luta não muda nada. Sem nenhuma via de estratégia ligada vale o Rush, e com mais de uma vale a de menor número (o `lista` avisa o conflito). Os comandos `estrategia`, `perfil` e `rastreio` passam por cima da chave nos testes. Para a competição, a escolha é o Rush, com o robô sempre colocado de frente para a metade do oponente, que foi a combinação de melhor resultado com os motores de 319 rpm.

**Tabela completa da chave (com `DIP4_FUNCAO 1`, o padrão; combinações 0000 e 1111 desde 24/11, pedido da equipe).** A chave é lida como DIP 1, 2, 3 e 4, da esquerda para a direita, com 1 para cima (ligada) e 0 para baixo:

| DIP 1234 | Estratégia | Perfil do oponente | Ataque |
|---|---|---|---|
| 0000 | Rush | escuro (robô preto) | o de sempre, com o pulso reto |
| 1000 | Rush | claro | o de sempre |
| 0100 | Flank | claro | o de sempre |
| 0010 | Fan out | claro | o de sempre |
| 0001 | Rush | claro | rastreio ([Rastreio na DIP 4](#rastreio-na-dip-4)) |
| 1001 | Rush | claro | rastreio |
| 0101 | Flank | claro | rastreio |
| 0011 | Fan out | claro | rastreio |
| 1111 | Rush | escuro (robô preto) | rastreio |

Fora de 0000 e 1111, mais de uma via de estratégia ligada vale a de menor número, com o perfil claro e o aviso de conflito no `lista` (1110 é Rush claro com o ataque de sempre; 0111 é Flank claro com rastreio). O 1111 é uma combinação válida e não gera aviso. Para usar o perfil escuro com o Flank ou o Fan out, o comando `perfil escuro` no terminal do painel passa por cima da chave até desligar o robô, e `perfil claro` faz o contrário (inclusive no 0000 e no 1111).

#### Modo de batalha pelo painel

A chave física é o jeito padrão de escolher o modo de batalha, e o cartão **Modo de batalha** do painel oferece a mesma escolha sem tocar no robô. Os botões Rush, Flank e Fan out, os botões Rastreio e Oponente escuro e uma chave de 4 vias desenhada montam o mesmo código da tabela acima, e cada clique manda um único `ajuste dip N` (N de 0 a 15, com a via 1 no bit 0 e a via 4 no bit 3). A escolha vale no lugar da chave física até alguém mexer na chave, o robô desligar, o clique em "Voltar a seguir a chave física" (`ajuste dip chave`) ou o `ajuste padrao`: vale sempre o último que mudou, e ao ligar vale sempre a chave. Até 01/12 a escolha ficava gravada na NVS, e uma escolha esquecida no painel passou por cima da chave nas lutas seguintes (na competição, todas as posições da chave davam Flank); o firmware novo apaga essa escolha velha no boot. Mexer na chave também tira a escolha dos comandos `estrategia`, `perfil` e `rastreio`, e o terminal avisa com `# chave DIP mexida`. O topo do painel mostra "(escolha do painel)" enquanto ela vale. Como a chave, a escolha só muda em ESPERA e fica travada no aperto do botão de início, quando o rádio desliga como sempre. Não há tráfego contínuo novo: o robô responde ao clique com o cabeçalho de sempre, e a linha `F` ganhou dois campos no fim (`dip` e `dip4Funcao`), que um painel antigo ignora; com um firmware antigo, o cartão fica travado com um aviso.

No mesmo cartão, **Calibrar os fios da chave física** descobre em que entrada ficou cada via quando a chave é soldada fora de ordem. Cada passo pede uma posição da chave (primeiro todas desligadas, depois só a via 1, a via 1 desligada, só a via 2, e assim até a via 4) e só avança no botão "Pronto", que fica travado até a leitura das entradas, parada por meio segundo, bater com o pedido; a entrada ligada acende na tela, e "Voltar um passo" refaz o anterior. As entradas cruas chegam no fim da linha `A`. No fim vêm o resumo e um único `ajuste dipmap` (por exemplo `3142`: via 1 no GPIO 32, via 2 no GPIO 12, via 3 no GPIO 15, via 4 no GPIO 14); com o robô confirmando, o passo final mostra ao vivo o modo que a chave dá, para o teste de cada via. O firmware traduz as entradas para as vias de sempre e volta a seguir a chave física. O `ajuste padrao` não apaga os fios.

A entrada 1 é lida no GPIO 12 e também no GPIO 33 (`PINO_DIP1_ALT`, livre). O GPIO 12 em nível alto na hora de ligar muda a tensão da flash, e o ESP32 não inicia direito (nem o Wi-Fi): com a via dessa entrada ligada, o robô só liga com ela desligada. Com o fio dela passado para o GPIO 33, a chave pode ficar em qualquer posição ao ligar, e a calibração vale igual.

A DIP 1 fica no GPIO 12, que o ESP32 lê no boot: com ela para cima na hora de ligar, o ESP32 não liga direito. Para usar 1000, 1001 ou 1111, a DIP 1 sobe depois de o robô ligar e antes do botão de início; a chave vale no start. A conferência fica no topo do painel (por exemplo, `RUSH · escuro · RASTREIO · DIP 1111`) e no `lista`. Com `DIP4_FUNCAO 0`, a chave volta ao esquema de até 17/11: DIP 4 é o perfil escuro, 0000 é o Rush claro e o rastreio sai só pelo comando `rastreio 1`.

| DIP 1 | DIP 2 | DIP 3 | Estratégia | Busca sem pista | Chegada no oponente |
|---|---|---|---|---|---|
| ligada | desligada | desligada | Rush | varredura de 100° para cada lado, começando pelo lado do rumo, com avanços curtos e uma volta inteira depois de 3 pontas para cada lado | na largada, acha o oponente sem sair do lugar, só girando no eixo em pulsos devagar (o que o rastreador já viu na contagem de 5 s vale na hora; sem ele, pulsos de uns 20° até 70° para cada lado), acerta a frente nele com pulsos de acerto e vai reto com o PWM em 100%; depois, mira em curva e ataque com o torque todo |
| desligada | ligada | desligada | Flank | igual ao Rush | na largada, curva de 70° para a esquerda com a roda de dentro parada e reta com tudo até a linha, sem reagir ao oponente (só ao contato na frente e à borda de trás), freio com ré só até a frente sair do branco, giro parado para dentro até ficar de frente para o centro, varredura de 60° para cada lado e ataque reto no oponente achado; no meio da luta, o oponente visto leva à mira e ao ataque reto, e o arco mirando 25° ao lado dele só volta depois do primeiro contato |
| desligada | desligada | ligada | Fan out | varredura de 100° para cada lado, como no Rush, mas a 260 graus/s e avançando a 140 mm/s (parado com menos de 20 cm livres na frente) | na largada, a mesma procura em pulsos do Rush, sem sair do lugar, até o adversário ficar reto na frente; então o zigue-zague aberto que segue o adversário (estado LEQUE): sem adversário, 4 pernas (60° para a esquerda e meia perna de uns 16 cm, depois 120° para o outro lado e uma perna inteira de uns 32 cm, e assim por diante), uns 56 cm para a frente; com o adversário visto na largada, giro parado até ficar de frente para ele e o mesmo zigue-zague em volta da linha até ele, que volta a apontar para ele no fim de cada perna; a menos de 15 cm, freio, giro parado até ficar de frente para ele e ataque reto, com tudo; só o contato, um ToF colado ou uma medida de sensor a até 8 cm na frente levam ao ataque antes, e leitura de trás nunca vira giro para trás |

| Perfil do oponente | Como liga | Sensores | Rastreador |
|---|---|---|---|
| claro | padrão | 20 ms por medida, limite de sinal 0,25 MCPS | o modelo de sempre |
| escuro | chave em 0000 ou 1111, `perfil escuro` (vale até desligar o robô), ou a DIP 4 com `DIP4_FUNCAO 0` | 33 ms por medida, limite de sinal 0,10 MCPS e pulsos longos (VCSEL 18 e 14), alcance de 700 mm no preto | 15% de chance de não ver o oponente dentro do cone, 2,5 vezes mais leituras falsas, 1,5 vez mais ruído e 180 ms até perder o alvo |

Um robô preto e fosco devolve pouca luz ao VL53L0X e, no perfil claro, some antes do fim do dojô. O perfil escuro troca velocidade e limpeza da medida por sensibilidade, e o rastreador absorve as leituras falsas a mais com o modelo de ruído do perfil.

#### Posição de largada

Pela regra da CoRA 2026 [PETEE UFMG, 2026], o dojô tem 77 cm de diâmetro, as linhas Shikiri ficam a 4 cm do centro pela borda de dentro, e cada robô vai inteiro na sua metade, atrás da borda de dentro da sua linha, em qualquer lugar e com qualquer orientação; uma tábua entre os dois impede que um veja onde o outro foi posto. A posição tem que servir para qualquer posição do adversário.

Na conta (`ferramentas/posicao_largada.py`), o adversário foi sorteado em 6000 posições e orientações válidas na metade dele, e cada ToF soltou 9 raios no cone de 25°, com mais peso no centro do feixe; o adversário conta como visto quando cobre 35% do feixe dentro do alcance. Os três ToF da frente juntos cobrem ±32° sem buraco (o cone do FE, a 20°, encosta no do FC), e do centro da metade do Grupo D a metade do adversário cabe nesse leque:

| Posição do robô (eixo das rodas, medido do centro do dojô) | Adversário visto pelos 3 da frente |
|---|---|
| Encostado na linha, no meio, de frente (eixo a 16 cm) | 99% |
| No meio, de frente, com o eixo a 20, 25 ou 30 cm | 100% |
| Eixo a 25 cm e 10 cm de lado, mirando o centro | 97% |
| Canto: eixo a 23 cm e 20 cm de lado, mirando o centro | 91% |
| Canto: eixo a 23 cm e 20 cm de lado, de frente reto | 73% |

A face do adversário nunca fica a mais de uns 40 cm, dentro dos 55 cm em que o perfil claro vê um robô preto; o longo alcance na contagem dá folga para o adversário preto, de quina ou de face inclinada, que devolve pouca luz. A posição recomendada é **no meio, de frente para a metade do adversário, com o eixo das rodas a uns 25 cm do centro**: a ponta da rampa fica a uns 13 cm do centro (9 cm atrás da borda de dentro da linha) e a traseira a uns 28 cm, com 8 cm de preto até a faixa branca. No Flank e no Fan out, o eixo pode ir até uns 28 cm, para sobrar espaço para a curva e as pernas; mais atrás que isso, a traseira chega perto da faixa (com o eixo a 34 cm ela fica em cima dela e os sensores de linha de trás leem o branco na largada). No Rush com a DIP 4 desligada (o pulso reto), encostado na linha chega mais rápido. O canto só vale mirando o centro do dojô, e mesmo assim perde 9% das posições.

Os pontos cegos ficam entre o FE e o LE e entre o FD e o LD (de uns 32° a uns 78° de cada lado). Sem ver o adversário na largada, o Rush com a DIP 4 e o Fan out giram parados em pulsos até 70° para cada lado (a procura em pulsos), começando pelo lado em que ele foi visto na contagem, e passam por esses pontos; o Flank não procura, sai em curva. Os ToF de trás não contam na contagem nem nos primeiros 3 s (1,5 s no Flank).

**Contagem em longo alcance** (desde 13/12, `CONTAGEM_LONGO`). Com o robô parado, a contagem usa nos ToF o perfil de longo alcance (o do perfil escuro), que vê um robô preto até uns 70 cm; 1,2 s antes do fim (`CONTAGEM_LONGO_FIM_MS`) volta o perfil da luta, com tempo para o rastreador achar de novo o adversário parado, porque a troca zera o rastreador. Onde o adversário foi visto na contagem fica guardado: a procura começa por esse lado, e o Flank usa essa medida se a da largada falhar.

**Lado do Flank pelo adversário** (desde 13/12, `FLANCO_LARGADA_PELO_OPONENTE`). Com o adversário visto à esquerda (na largada ou na contagem), a curva de saída vai para a direita, e vice-versa, para sair do caminho dele; a curva soma aos 70° de sempre o ângulo em que ele estava, até 90°. No teste: adversário a +20°, curva de 90° para a direita; a -15°, 85° para a esquerda; quase na frente (menos de 4°) ou não visto, a esquerda de sempre, com 70°.

#### Rastreio na DIP 4

Pedido da equipe em 17/11, a partir do robô de outro grupo. No ataque de sempre, o robô vê o oponente e sai com tudo na direção dele; se o oponente sai da frente no meio do caminho, o robô ainda segue reto por uma janela (`ATAQUE_SEGURA_MS`, 250 ms, e `ATAQUE_ABERTO_MS`, 80 ms) e às vezes chega na faixa antes de procurar de novo. No rastreio, como no robô do outro grupo, o oponente que se mexe de lado só é acompanhado com giro parado, e o ataque sai quando o rumo dele trava.

**Ataque firme, sem o tranco de ré** (desde 13/12, pedido da equipe: com a DIP 4 o robô "fazia loucuras, dando ré"). Contra um adversário preto a medida falha por instantes e o ângulo pula entre o FE, o FC e o FD; cada falha ou cada pulo além de 20° por 150 ms cortava o ataque com um contrapulso de ré em tensão cheia, e o robô mirava e atacava de novo. No teste com o adversário parado a 45 cm, foram 4 ou 5 cortes em 5 s, cada um com o tranco de ré. Agora, depois de mirar e sair, o ataque segue como na DIP 4 desligada: a falha de medida não corta (a perda de vista é a do ataque normal, 250 ms), o corte só vem com o ângulo filtrado fora dos três ToF da frente (além de 35°, `RASTREIO_CORTA_DEG`) por 250 ms (`RASTREIO_CORTA_MS`), e o corte só para, sem contrapulso (`RASTREIO_FREIO_MAX_MS` 0). Na largada, a procura em pulsos já mira parada, então o robô alinhado sai direto, sem esperar a trava do rumo. O mesmo teste ficou sem nenhum corte e sem ré.

O rastreio vale com a DIP 4 ligada e `DIP4_FUNCAO 1` (o padrão), em qualquer estratégia, e fica travado no start, como a estratégia. Toda entrada na MIRA, e toda entrada no ATAQUE com o oponente a mais de 25 cm e sem contato, vira o estado RASTREIO:

1. **Rastreio:** giro parado com o oponente na frente (6 graus/s para cada grau de erro, até 370 graus/s), sem avançar. Desde 02/12 o ângulo passa por um filtro de 120 ms (`RASTREIO_FILTRO_MS`), e o giro só começa com o oponente a mais de 10° da frente e para dentro de 6° (`RASTREIO_HISTERESE_DEG`): na competição, o ângulo de um oponente quase na frente pulava entre os sensores (-20, 0 e +20 graus), e o giro seguia cada pulo, com as rodas trocando de sentido várias vezes por segundo, como se estivessem travadas. No teste de bancada (`teste_estados`), foram 89 trocas de sentido em 2 s no firmware antigo e nenhuma no novo.
2. **Ataque:** sai quando o oponente fica a até 6° da frente com o rumo dele no dojô (giro do robô mais o ângulo medido) parado dentro de 6° por 250 ms (`RASTREIO_TRAVA_MS`), ou seja, parado ou andando em linha reta na direção do robô; na hora com o oponente a até 12° da frente e vindo na direção do robô a 150 mm/s ou mais (`RASTREIO_VINDO_MMS`), a até 25 cm (`RASTREIO_PERTO_MM`) ou nos primeiros 0,4 s da luta (`RASTREIO_LARGADA_MS`), em que ele estava parado na contagem. Depois de 4 s no rastreio sem travar (`RASTREIO_PACIENCIA_MS`), o ataque sai no primeiro instante alinhado.
3. **Corte:** no ataque, com o oponente a mais de 25 cm, sem contato, sem empurrão e sem ele vir na direção do robô, o oponente a mais de 20° da frente por 150 ms (`RASTREIO_CORTA_DEG` e `RASTREIO_CORTA_MS`, 12° e 50 ms até 01/12), ou sumido, corta o ataque, depois de pelo menos 300 ms de ataque (`RASTREIO_ATAQUE_MIN_MS`): contrapulso nas rodas até elas pararem (até 80 ms) e volta ao rastreio, que mira de novo parado e espera pelo menos 300 ms (`RASTREIO_PAUSA_MS`) antes do próximo ataque. O terminal mostra `# rastreio: ataque cortado (...)`, e o topo do painel mostra `RASTREIO` e a quantidade de cortes.
4. **Perto, encostado ou empurrando:** o ataque é o de sempre, com o empurrão até a borda. Com o oponente vindo ou a até 25 cm, mas fora da frente, a mira é a de sempre (curva andando), para receber de frente e com embalo.

A borda continua com prioridade sobre tudo, e o giro preso (DESTRAVA) vale no rastreio como na MIRA. Com a arrancada do Rush ligada (`RUSH_ARRANCADA 1`, desligada de fábrica), o rastreio usa a largada pela frente no lugar dela.

Com a DIP 4 desligada nada disso existe: o ataque é o de sempre, com a saída idêntica à do firmware anterior. O ganho do rastreio está no adversário que desvia ou gira em volta, como no teste de bancada da equipe, e precisa de confirmação no dojô.

Antes de gravar, o `config.h` precisa ter `#define DIP4_FUNCAO 1` (já vem assim). As combinações da chave com o rastreio estão na [tabela completa da chave](#estratégias-e-chave-dip). Com a DIP 4 ligada e o robô em ESPERA, o `lista` mostra `rastreio LIGADO (a DIP 4 liga o rastreio)` e o topo do painel mostra `RASTREIO`; no start, o terminal mostra `# luta: ... RASTREIO (ataque sem pulso cego)`. O comando `rastreio 1` liga o rastreio sem mexer na chave, e `rastreio chave` volta a seguir a DIP 4.

Cada estratégia tem a sua abertura quando os 5 s acabam. Desde 02/12, no Rush e no Fan out, a primeira coisa da luta é achar o adversário sem sair do lugar (`PROCURA_*`): o robô só gira no eixo, em pulsos devagar separados por pausas em que os ToF medem parados, como na demonstração de alinhamento. Sem ver o oponente, os pulsos (110 graus/s por 180 ms, uns 20°) varrem até 70° para cada lado da linha de largada, começando pelo lado em que ele foi visto por último, o que leva os ToF da frente ao ponto cego entre o sensor da frente, a 20°, e o lateral, a 90°. Vendo o oponente a até 110° da frente, os pulsos de acerto, proporcionais ao erro, o deixam a até 5° do centro, medido parado; então vem a estratégia de sempre: o Rush ataca reto, e o Fan out começa o zigue-zague com a linha até ele. O oponente já reto na frente na largada leva ao ataque sem pulso nenhum, e o oponente encostado ou a até 8 cm na frente encerra a procura na hora, com o ataque. Sem achar ninguém em 8 s, a estratégia segue (Rush: busca normal; Fan out: zigue-zague para a frente). Na contagem e nos primeiros 3 s da luta (1,5 s no Flank), as medidas do TE e do TD não contam (`TRAS_IGNORA_*_MS`): o adversário larga sempre na frente, e uma leitura falsa de trás puxava o rastreador; os sensores seguem ligados, e a medida deles vira "sem informação". O Flank não mudou. O texto a seguir descreve o que vinha antes. Desde 10/11 (`RUSH_FRENTE`, pedido da equipe, com os 7 sensores), o Rush primeiro acha o adversário, acerta a frente nele pela mira (estado MIRA, um ajuste de alinhamento; com o oponente já centrado, direto para o ataque) e vai reto com tudo (estado ATAQUE, PWM em 100%). O adversário larga sempre na frente: só conta o oponente visto a até 90° da linha de largada (`RUSH_FRENTE_ANG_DEG`), e leitura de trás não vira giro para trás. A leitura feita durante os 5 s de contagem, com o rastreador já com o oponente, vale na hora da largada. Sem ele à vista, a procura é uma varredura parada, sem sair do lugar, de 60° para cada lado da linha de largada (`RUSH_VARRE_DEG`), a 200 graus/s; com os ToF da frente a 20° e o cone de 25°, ela cobre uns 185° de visão na frente. Depois de 8 s sem ninguém na frente (`RUSH_FRENTE_MAX_MS`), a busca normal assume. Até 10/11 o Rush fazia a arrancada (`RUSH_ARRANCADA`, de 04/11, hoje desligada de fábrica): ia reto com tudo, sem girar e sem parar para procurar, até encostar no oponente, até a borda (a fuga normal) ou até um oponente ficar confirmado sem interrupção por 250 ms em qualquer sensor; a correção de giro só vale com o sensor central vendo o oponente centrado, e uma leitura solta de lado ou de trás não vira giro. Antes, um oponente não visto na contagem levava a um giro de busca, uma leitura falsa de lado levava à mira, e o ataque que perdia o oponente parava para procurar. O Fan out abre sempre em zigue-zague, com o oponente visto ou não (visto a até 30° da frente, a linha de referência do zigue-zague aponta para ele). Com `FLANCO_LARGADA_LINHA 0`, o Flank sai num arco em velocidade alta (de fábrica ele abre até a linha, como no parágrafo abaixo), mirando 25° ao lado do oponente por até 0,7 s, para o lado com mais espaço até a borda, e vira para a lateral dele a 18 cm ou quando o oponente fica a 75° da frente; depois da largada, com o oponente a mais de 24 cm, faz o mesmo arco, que vira uma espiral até a lateral, e ataca direto a 18 cm, com o oponente aberto mais de 75°, depois de 1,5 s ou se ele investir. Os ToF da frente enxergam até uns 32° para cada lado, então os 25° deixam o oponente à vista durante a curva. Até 03/11 o arco da largada mirava 75° ao lado: com o rumo tão aberto, a velocidade caía para 35% e o giro ia no máximo, o robô praticamente girava no lugar, o oponente saía dos ToF da frente em uns 0,2 s e o robô voltava a procurar. O leque da busca do Fan out só avança com pelo menos 20 cm livres à frente. No Flank, o oponente que some dos ToF por até 0,5 s (`MANOBRA_PERDE_MS`), com a caixa do rastreador ainda no mapa, não leva o robô de volta para a busca: ele segue para a caixa.

**Fan out mirado no adversário, desde 13/12 (pedido da equipe).** Na largada, o Fan out primeiro procura e mira no adversário (giro parado em pulsos, desde 02/12); depois de mirar, ele sempre vai em zigue-zague até o adversário, rápido. As pernas saem do tamanho que a distância medida pede para caberem 4 pernas, 2 para cada lado (`ZIG4_MIRA_PERNAS`), até uns 8 cm dele (`ZIG_PERTO_MM`), entre 6 e 32 cm (`ZIG4_PERNA_MIN_MM` e `ZIG4_PERNA_MM`); só depois delas o adversário a 15 cm (`ZIG4_ATACA_MM`) leva ao giro parado até ele e ao ataque. No dojô o adversário fica a uns 15 a 25 cm na largada: com as pernas fixas de 32 cm e o ataque a 15 cm, o robô mirava, saía na primeira perna e já voltava de frente para atacar, sem zigue-zague. O contato e o adversário a até 8 cm na frente continuam levando ao ataque na hora. No teste, com o adversário a 18, 25 e 35 cm, de frente ou a 12°, o robô faz as 4 pernas e ataca a uns 6 a 8 cm dele, sem nunca andar de ré. **Desde 14/12, com balanço mínimo:** achado pela procura em pulsos, no ponto cego, o adversário fica perto (15 a 20 cm), e as 4 pernas a 60° saíam só 3 cm para cada lado da linha, o que no robô parecia um ataque reto. Agora cada perna sai pelo menos 4 cm para cada lado (`ZIG4_MIRA_BALANCO_MM`): perto, a diagonal abre até 72° (`ZIG4_MIRA_DIAG_MAX_DEG`) para caberem as 4 pernas, e sem espaço ficam menos, pelo menos 2. No teste, com o adversário no ponto cego (+50° e -55°) a 15, 20 e 26 cm, a procura acha, alinha e o zigue-zague sai com 3 pernas a 15 cm e 4 a 20 e 26 cm, de 4 a 5 cm para cada lado, e só depois o ataque.

**Fan out novo desde 15/11 (`ZIG_MODO 4`, pedido da equipe, testado no robô no dojô).** Sem adversário visto, o robô (largando no centro do dojô, o mais atrás possível) gira 60° para a esquerda (`ZIG4_DIAG_DEG`) e anda meia perna, uns 16 cm (`ZIG4_PERNA_MM` ÷ 2); gira 120° para a direita e anda uma perna inteira, uns 32 cm (14 cm de volta à linha e mais 14 cm para o outro lado); gira 120° para a esquerda e anda outra perna inteira, e assim por diante, 4 pernas (`ZIG4_PERNAS`, 2 para cada lado), sempre para a frente, uns 56 cm no total, e depois vem a busca. Desde 02/12 (pedido da equipe depois da competição, com o zigue-zague aprovado no dojô), cada perna tem o dobro do comprimento, para dar tempo de ir para a frente e desviar: eram pernas de 16 cm e 8 pernas. Desde 15/11 à tarde (pedido da equipe depois do teste no dojô: curto demais, quase só virando), o zigue-zague é mais aberto, com o dobro de pernas e o dobro de distância para cada lado: eram 45°, pernas de 10 cm e 4 pernas. Com o adversário, cada perna avança uns 16 cm na direção dele, e o número de pernas até ele depende da distância na largada (com o adversário a uns 70 cm, umas 4 pernas). Com o adversário visto na largada (o rastreador já o acompanha durante os 5 s da contagem), o robô primeiro gira parado até ficar com ele reto na frente e faz o mesmo zigue-zague em volta da linha até ele. No fim de cada perna, com o oponente firme na frente (60 ms seguidos, `ZIG4_FIRME_MS`), a linha volta a apontar para ele, e o zigue-zague continua até o oponente ficar a menos de 15 cm (`ZIG4_ATACA_MM`); aí o robô gira parado até ficar de frente para ele e ataca reto, com tudo. Um oponente que aparece no meio do zigue-zague sem adversário também passa a ser seguido. O contato, um sensor colado na frente ou uma medida a até 8 cm na frente do robô levam ao ataque na hora, e leitura de trás não conta. As pernas acabam pela distância do modelo das rodas corrigida pela escala do zigue-zague (comando `zig`, gravada no robô; 2,5 de fábrica, porque em 10/11 a primeira perna andou uns 15 cm contra uns 6 cm do modelo). O modo 3, descrito a seguir, continua no código como volta rápida (`#define ZIG_MODO 3` no `config.h`); as tabelas formais desta página e o relatório descrevem o modo 4.

O zigue-zague é a abertura preferida do autor do Sumo Robot Blackbook [DEDE, s.d.], montada com primitivas medidas (quanto o robô anda e gira em tanto tempo) e com os sensores lidos o tempo todo. Desde 09/11 (`ZIG_MODO 3`, pedido da equipe), ele segue a descrição do livro: o robô larga mais ou menos no centro, de frente para o adversário, e a linha da largada é a referência. Na largada, um pivô leva a frente para a diagonal de 45° da esquerda (`ZIG_DIAG_DEG` e `ZIG_LADO`), e uma reta com as duas rodas em 100% leva o robô até 1,5 cm à esquerda da linha (`ZIG_LATERAL1_MM`, só na primeira perna: com 4 cm, no dojô ela andava uns 15 cm para a frente); depois de um contrapulso, um pivô vira a frente para a diagonal da direita, e a reta seguinte volta à linha e passa 4 cm para o outro lado (`ZIG_LATERAL_MM`), e assim por diante, até completar 4 pernas, 2 para cada lado (`ZIG_PERNAS`). O rumo de cada perna é fixo, a linha de referência mais ou menos a diagonal, e a posição do robô sai da cinemática, projetada na linha a cada volta. A linha de referência é o rumo da largada; com o oponente visto na largada a até 30° da frente (`ZIG_REF_MAX_DEG`), ela aponta para ele, numa medida só, tirada na largada, e os zigues se fecham em volta do caminho até o adversário. Por isso o zigue-zague funciona melhor com o oponente detectado. Sem oponente visto (ou visto além de 30°), a linha é o rumo da largada e o zigue-zague sai igual, para a frente. Até 09/11 (`ZIG_MODO 2`) o rumo de cada perna era o ângulo medido do oponente mais 30°, corrigido a cada volta; no robô, a oscilação dessa medida deixava a frente virando sem parar, e o zigue-zague ficava parecido com o arco do Flank. Desde 10/11 (pedido da equipe), o zigue-zague é independente: as 4 pernas saem inteiras, sem olhar o oponente visto nem a caixa do mapa, para o movimento aparecer completo e a frente não girar atrás de uma medida falsa no meio dele. Até então, o oponente a até 25 cm, ou vindo rápido a até 40 cm, acabava com o zigue-zague, e uma leitura falsa do mapa bastava para cortar o movimento. Só o contato, um ToF colado na frente ou uma medida de sensor a até 8 cm (`ZIG_PERTO_MM`), a até 30° da frente do robô, acabam com ele antes, direto para o ataque com o torque todo: o contato vale até 6 cm, e a 480 mm/s o robô anda 1 cm por medida, o que dá 2 medidas de folga. Com as 4 pernas feitas, o oponente visto na frente da linha leva à mira ou ao ataque e, sem ele, a busca do Fan out continua dali. Com 45°, 1,5 cm na primeira perna e 4 cm nas outras, as 4 pernas andam 23 cm para a frente (1,5 + 5,5 + 8 + 8 cm) em cerca de 2 s, e cabem antes da faixa do outro lado, que fica a uns 40 cm de quem larga atrás da linha Shikiri; com os 10 cm de antes, só 2 pernas cabiam. As seguranças que ficam são 35 cm à frente da largada (`ZIG_FRENTE_MAX_MM`), a borda a menos de 18 cm na frente pela localização e 4 s. O custo é na luta: o robô não reage ao adversário que vem de longe durante os 2 s do zigue-zague, só ao que encosta. A trava da largada vale igual: o contrapulso só freia as rodas, e o robô nunca anda de ré no zigue-zague. Desde 10/11, a trava da frente (`ZIG_FRENTE_ANG_DEG`) vale no zigue-zague inteiro: no fim das pernas, o oponente só conta na metade da frente da linha de largada, medido na linha e não na frente do robô, que está na diagonal, e leitura de trás (o chão ou a faixa nos ToF de trás, a mão de quem apertou o botão) não acaba com o zigue-zague, não vira mira e não vira ataque de ré. No robô, o Fan out às vezes girava para trás logo depois dos 5 s e começava a procurar. No teste de unidade, uma leitura de trás a 12 cm durante a contagem levava a largada direto para a MIRA, sem zigue-zague. Com a trava, nenhum acaba por leitura de trás; os que ainda acabam por leitura falsa têm a leitura na frente da linha, de 40° a 88° dela, e a calibração no dojô (`tofcal vazio`) é o que tira essas. A espera pelo oponente da frente visto sem interrupção por 60 ms (`ZIG_CONFIRMA_MS`) tirou mais leituras falsas, mas piorou o resultado, porque o adversário de verdade chega antes, e por isso fica desligada. O resumo do fim do zigue-zague no terminal diz onde estava o oponente (`fim: oponente perto (oponente a +12 graus da linha de largada, 70 mm)`). O terminal mostra cada virada (`# zigue-zague: virada 1 para a diagonal da direita, robo +39 mm do lado da linha e 40 mm a frente da largada`) e um resumo no fim, para conferir as primitivas com a régua no dojô.

O zigue-zague de pernas fechadas que segue o oponente fica no firmware como `ZIG_MODO 2`, com o zigue-zague no meio da luta (`ZIG_NA_LUTA`), e a sequência do código do autor (JSumo Genesis 2: pivô, contrapulso, reta, pivô para o outro lado, contrapulso e reta, com as rodas em 100%) como `ZIG_MODO 1`. No dojô de 77 cm, com o JGB37-520 de 319 rpm, o adversário chega em uns 0,45 s, no meio do pivô, e pega a lateral; por isso o modo 1 usa pivôs de 25°, retas de 4 e 10 cm e vira de frente para a investida.

Na prática, as três diferem só na chegada: o Rush acha o oponente na frente, mira e vai reto, com a frente sempre no oponente; o Fan out sai em zigue-zague aberto em volta da linha de largada, com pernas de 16 e 32 cm a 60° dela, que segue o adversário, o que tira o robô da linha em que o adversário mirou, mas mostra a lateral em cada pivô; e o Flank sai numa curva até a faixa do dojô, sem reagir ao adversário, e só então gira para dentro e vai atrás dele (com `FLANCO_LARGADA_LINHA 0`, sai num arco para pegar a lateral do adversário, mas mostra a própria lateral durante o arco). Na largada de frente para o adversário, contra quem vem reto, o arco do Flank é pego de lado. O Flank fica para o adversário que espera parado ou demora a achar o robô.

O Flank abre até a linha (`FLANCO_LARGADA_LINHA`, pedido da equipe em 04 e 05/11): quando os 5 s acabam, esteja o oponente onde estiver, o robô faz uma curva de 70° para a esquerda (`FLANCO_LARGADA_LADO`), com a roda de dentro parada, e uma reta com tudo até um sensor de linha da frente ver a faixa, sem reagir ao oponente visto ou perdido no caminho (só ao contato na frente e à borda de trás), então só depois de chegar na borda o robô vai atrás dele; o rastreador continua estimando a posição do oponente com o giro e o avanço das rodas. Na linha, um freio com ré só até a frente sair do branco, sem recuo a mais (`FLANCO_LINHA_RE_MM 0`; até 05/11, 5 cm, que atrapalhavam o giro), e o robô gira parado sempre para dentro, o lado contrário ao da curva, até ficar perpendicular à borda, de frente para o centro do dojô: o tamanho do giro vem da localização quando ela concorda com o lado e, sem isso, é de 135° (largando a 30 cm do centro, a curva de 70° e a reta chegam na faixa com o centro a uns 120° para dentro). Da borda de um círculo, o dojô inteiro fica a até 90° da frente, e uma varredura de 60° para cada lado (`FLANCO_VARRE_LADO_DEG`) cobre os vãos entre os ToF. Com o oponente visto por algum sensor, no giro ou na varredura, o robô gira parado até ele ficar a até 8° da frente e ataca reto, com tudo. A varredura gira a 200 graus/s (`FLANCO_VARRE_DPS`; a 370 graus/s, no dojô, o oponente não era confirmado). Sem achar, a frente volta para o centro do dojô (GIRO_BORDA, quando está a mais de 15° dele), o robô sai 15 cm para dentro (a saída para dentro do AVANCO_BORDA) e a busca começa sem ir até a caixa do mapa, nos 1,5 s (`FLANCO_SEM_CAIXA_MS`) contados desde que o Flank desistiu, o que inclui o giro e a saída. Depois da abertura (`FLANCO_DIRETO 1`), o oponente visto leva à mira e ao ataque reto, e o arco do meio da luta só volta depois do primeiro contato. O mapa sem o oponente à vista não decide o giro, só o lado em que a varredura começa: até 05/11 o giro seguia o mapa, e no robô, com o oponente parado no centro, o mapa apontou para trás e o robô foi procurar lá. A entrega do oponente visto à mira normal, em vez do giro parado, não serve, porque a mira do Flank abre um arco em vez de ir reto. Na primeira versão (04/11), sem a ré curta, o giro em cima da linha levava a quina de trás ao branco e o robô caía sozinho; com a ré curta, isso deixou de acontecer. O freio com ré na faixa acontece em menos de 1 s de luta, mas é fuga da borda, que a trava da largada sempre deixou passar.

Um ToF que cai do I2C durante a luta (ruído dos motores travados ou queda de tensão) volta sozinho: a cada 250 ms (`TOF_RETRY_LUTA_MS`), o firmware tenta religar um sensor caído, os da frente primeiro, com o barramento parado só durante o religamento, no núcleo dos sensores, enquanto a borda e os motores seguem no outro núcleo. Quem não volta espera o dobro na tentativa seguinte, até 2 s (`TOF_RETRY_MAX_MS`), e com dois sensores ou menos funcionando a tentativa pega todos os caídos de uma vez. Com o robô parado (ESPERA), a tentativa pega todos os caídos a cada 0,5 s (`TOF_RETRY_MS`; até 10/11, a cada 2 s). Um chip que continua respondendo no I2C, mas fica 0,6 s sem medida nova (`TOF_TRAVADO_MS`), também volta sozinho, em dois passos (`TOF_TRAVADO_RELIGA`, de volta desde 10/11): primeiro só a medida contínua recomeça, sem desligar o sensor (uns 2 ms de barramento; endereço, perfil e calibração ficam), e, se ele seguir sem medir por mais 0,6 s, o XSHUT desliga o chip e a nova tentativa religa, como um sensor caído. A detecção só conta com a tarefa consultando o sensor de verdade (pelo menos 8 consultas sem medida nova, `TOF_TRAVADO_CONSULTAS`), então uma pausa longa da tarefa não derruba um sensor bom. Entre 05/11 e 10/11 esse religamento ficou desligado, e um chip travado ficava cego até o robô reiniciar. Em 05/11, com o travado e o congelado ligados (o travado religava direto pelo XSHUT), no robô os ToF da frente pararam de ver o oponente colado. A causa mais provável é o congelado (`TOF_CONGELADO_N`, o mesmo resultado, byte a byte, por N medidas seguidas): colado, o chip continua entregando medida, mas o resultado pode sair idêntico várias vezes, e o sensor era religado sem parar. Por isso o congelado continua desligado (`TOF_CONGELADO_N 0`), e o travado voltou com o passo leve na frente. Com todos fora por três rodadas sem nenhum voltar, o barramento I2C recomeça do zero (nove pulsos no SCL e o periférico reiniciado). No terminal, cada caso aparece como `! FC parou de responder`, `! FC responde no I2C, mas esta sem medida nova ha 601 ms: medida reiniciada`, `# FC voltou a medir (...)`, `! FC travou (...): religando pelo XSHUT` e `# FC recuperado (0x32) em N ms`. Até 04/11, o sensor caído só voltava com o robô parado em ESPERA.

| Estratégia (largando de frente) | Vitórias | Derrotas | Empates |
|---|---|---|---|
| Rush | 156 | 0 | 144 |
| Fan out (zigue-zague de pernas fechadas, até 09/11) | 148 | 0 | 152 |
| Flank | 89 | 52 | 159 |

Algumas regras valem nas três. No primeiro segundo da luta (`LARGADA_SEM_RE_MS`), o robô só anda para a frente ou gira parado para alinhar com o oponente, nunca de ré: o robô sempre larga de frente para o adversário, e o oponente "atrás" nesse começo é leitura falsa do chão ou da faixa nos ToF de trás. Nesse tempo não há ataque de ré, a DESTRAVA avança em vez de recuar e a manobra do empurrão travado espera (a janela continua contando, e a recua sai quando a trava acaba). Só a fuga da borda continua com ré, porque cair do dojô é pior. Até 04/11 a trava durava 2 s; com 1 s sobra menos tempo para um adversário que contorna chegar atrás com o robô impedido de empurrar de ré. As 288 lutas com 5t ficaram iguais (169 vitórias, 108 derrotas e 11 empates). Um oponente que vem de frente a mais de 300 mm/s (investida) é recebido de frente, com o torque todo, porque oferecer a lateral numa curva a um robô rápido é o pior caso. Com o oponente colado na frente, o ToF pode perder a leitura por estar perto demais, e o ataque continua por 400 ms sem confirmação. Com o oponente colado atrás (7 sensores ou 5t), o robô empurra de ré em vez de girar 180° na frente dele. Depois de encostar de ré, como no ataque de frente, o empurrão continua com tudo por 1,5 s (`EMPURRA_SEGURA_MS`) depois do último encosto, mesmo sem ver o oponente: a lente dos ToF de trás fica 4 mm para dentro da traseira e fica cega com ele encostado, e até 02/12 o robô dava uma batidinha de ré, perdia o oponente e saía girando. O empurrão de ré só larga com o oponente claramente em outro lado (a mais de 60° da traseira e a mais de 12 cm) ou com a borda de trás. Com o oponente colado (centro a até 20 cm) e visto pelos dois ToF de trás, ou com um ToF de trás colado (leitura abaixo de 15 mm, que o chão não dá: o cone de trás só pega o chão a uns 11 cm), a tolerância do ângulo do ataque de ré sobe de 35° para 50° (`ANG_RE_PERTO_DEG`): com o TE e o TD virados 20° para fora, o mapa põe o oponente colado em uns 140°, e até 03/11 o robô girava antes de bater de ré. Entre 03 e 04/11 a ré também saía pela leitura direta de um ToF de trás até 10 cm, sem o rastreador. Com a tolerância maior só nos dois ToF de trás e a trava de 1 s, as mesmas largadas deram 230 rés falsas. Uma leitura abaixo de 15 mm, o mínimo do VL53L0X, conta como oponente encostado naquele lado. E a busca sem pista começa voltando para o meio do dojô quando a localização mostra o robô a mais de 15 cm do centro.

**Dojô vazio.** O robô nunca para sozinho: depois de tirar o oponente do dojô, ele continua procurando até o botão de início ou o `stop`. A vigia (parar no lugar e varrer só com o cone da frente depois de 4 s sem ver ninguém) vem desligada desde 30/10; `VIGIA_DOJO_VAZIO 1` no `config.h` liga de novo.

### Fuga da borda

A borda vem antes de qualquer estratégia. Cada sensor de borda confirmado no branco diz de que lado está a faixa, e a manobra depende da combinação:

| Sensores no branco | Estado | Manobra |
|---|---|---|
| só os da frente | RECUO | ré com a tensão toda até o branco sumir e mais 60 mm (`RECUO_MIN_MM`, no máximo 400 ms), para o giro caber sem os sensores da frente voltarem à faixa; um recuo que não tira a frente do branco em 300 ms vira uma curva de ré que desencaixa a traseira |
| só os de trás | AVANCO_BORDA | avanço com a tensão toda, sem nenhum giro para trás, seguido da saída para dentro |
| frente e trás do mesmo lado | SAIDA_LATERAL | curva para dentro com a roda de dentro parada |
| frente e trás em lados opostos | GIRO_BORDA | giro direto para o centro do dojô |

Depois do recuo, o GIRO_BORDA vira o robô de frente para o centro do dojô, pela localização. Sem localização confiável, numa batida de frente com os dois sensores da frente no branco, o giro é de 180° menos o ângulo da batida (a distância que o robô andou entre o toque do primeiro e o do segundo sensor, sobre os 12,4 cm entre eles, dá o ângulo da faixa); com um sensor só, o giro é de 135° para longe dele. O giro para quando algum ToF vê o oponente e continua vigiando a borda. Por 2,5 s depois de cada batida de frente, ou até o robô se afastar 30 cm, toda leitura de ToF além da reta da faixa vale como "nada no alcance" (`BORDA_MEM_*`), para o oponente que acabou de cair não puxar o robô de volta. Com a borda de trás no branco, por 400 ms os ToF de trás ignoram o que passa de 120 mm.

Com a fuga feita e o oponente fora de vista, o robô sai para dentro antes de procurar (`BORDA_SAIDA_MM`, pedido da equipe em 10/11): um avanço reto de 150 mm, de frente e com tudo, que é uma fase do AVANCO_BORDA. Depois do giro a frente aponta para dentro do dojô, o lado com mais pista livre, porque a reta perpendicular à faixa passa pelo centro. Sem esse avanço, a busca começava a poucos centímetros da faixa, e a varredura girando no eixo levava os sensores de linha de volta ao branco: no dojô, o robô ficava agarrado na borda. O avanço acaba antes com o oponente visto (decisão normal), com o contato (ATAQUE), com a borda (fuga normal) ou em 0,7 s. Ele vale nas três estratégias, também na fuga pela traseira, depois que ela sai do branco, e no fim da abertura do Flank sem achar o oponente, em que a frente volta antes para o centro do dojô (GIRO_BORDA). Com `BORDA_SAIDA_MM 0`, a busca começa onde o giro acabou, como até a v2.2.0. No dojô, a equipe testou o robô em 10/11 e aprovou o comportamento.

#### O robô nunca para sozinho

Só três caminhos levam o robô de volta à ESPERA: o botão de início (aperto contínuo de `START_PARA_SEGURA_MS`, 250 ms desde 02/12, na contagem e na luta), o `stop` e, no modo autônomo, o `go`, que recomeça a contagem. Na competição de 01/12 o robô parou sozinho ao levantar na borda, com o filtro de 80 ms: um aperto falso de ruído no fio do botão. Para largar, o aperto passou de 20 para 60 ms (`START_SEGURA_MS`), e, por algumas horas de 02/12, o botão não largava com o controle remoto andando ou até 0,4 s depois (`START_APOS_MOV_MS`, hoje 0): agora ele larga na hora, até com o controle andando, e a luta liga tudo (linha, os ToF todos e a estratégia), como em cima do dojô. Desde 02/12 o robô também avisa quando o ESP32 desligou com a luta em andamento: o aperto que começa a contagem grava uma marca na memória que não apaga (NVS), e a volta à ESPERA a apaga, as duas com o robô parado. Se o boot acha a marca, o terminal e o painel mostram `! o ESP32 DESLIGOU com a contagem ou a luta em andamento`, sinal de falta de energia na lógica (cabo USB da bateria do ESP32, chave ou bateria fraca), porque o firmware não para sozinho. Ao conectar, o painel também mostra há quanto tempo o robô está ligado e o motivo do último reinício: um robô que "parou sozinho" e aparece ligado há poucos segundos reiniciou.

Se o ESP32 reiniciar no meio da luta por uma falha (queda de tensão, cão de guarda ou erro do firmware), a luta continua na hora, sem a contagem e sem o rádio, com a mesma estratégia (`RETOMA_LUTA_APOS_REINICIO`, até `RETOMA_MAX` vezes seguidas). A memória da RTC, que sobrevive a esse reinício, guarda se o robô estava lutando e com qual escolha; desligar na chave da lógica não retoma. O terminal mostra `! o ESP32 reiniciou NO MEIO DA LUTA` quando o rádio volta. Desde 17/11 (pedido da equipe) o fim de luta pela borda não existe mais: ele parava o robô em ESPERA depois da fuga com o oponente na frente, e agora a fuga termina sempre na BUSCA, com o oponente à vista ou não.

Quando o robô para sem ninguém mexer nele, o terminal diz qual foi o caminho. `# botao de inicio: luta interrompida` é um aperto no botão, verdadeiro ou por ruído nos fios (o filtro de 250 ms segura os pulsos curtos). `# parado` é o comando `stop`. No boot seguinte, `# motivo do reinicio: N` ou `! o ESP32 reiniciou por QUEDA DE TENSAO (brownout)` mostram que a ESP32 reiniciou e voltou em ESPERA. Sem nenhuma dessas linhas e com o painel ainda mostrando um estado de luta, as rodas pararam por fora do firmware, por exemplo por proteção térmica ou de corrente do driver da ponte H (o dissipador precisa estar colado) ou da BMS da bateria 3S.

### Travamento

O giro preso acontece com o oponente encostado na lateral: a mira pede giro, a cinemática estima mais de 90° em 0,6 s e o ângulo do oponente melhora menos de 15°, porque a quina dele segura a do robô. O robô entra no estado DESTRAVA: ré reta por 250 ms quando há espaço atrás, ou avanço reto por 250 ms sem espaço, e volta a mirar com a quina livre.

O empurrão travado é o ataque em contato que passa de 1,6 s sem a luta acabar, e aparece no log e no painel. No dojô, a equipe preferiu a recua (abaixo) a soltar o empurrão, para o motor não ficar travado esquentando. O módulo `antitrava.cpp` (experimental, `ANTI_TRAVA`) reconhece o empurrão travado pela caixa do rastreador parada no referencial do robô por 1 s (0,6 s com o motor quente no modelo térmico) e tem seis manobras de saída, escolhidas em `ANTI_TRAVA_MANOBRA` ou com `trava N`, sem gravar: 1 lateral (ré em arco e volta pela lateral do oponente), 2 torque (empurrão com giro para o lado com mais espaço), 3 zigue (o mesmo, trocando de lado a cada 125 ms), 4 giro no eixo, 5 pulso (rodas soltas por 20 ms, três vezes) e 6 recua. Desde 31/10 o firmware sai com `ANTI_TRAVA_MANOBRA 6` (recua), a pedido do Felipe; `trava 0` no terminal volta a só avisar até o robô ser desligado.

A manobra 6 (recua) tira o motor do empurrão travado, para ele não ficar parado com a corrente de rotor travado esquentando: ré reta com 100% da tensão até um dos sensores de linha de trás (BTE ou BTD) ver a faixa branca, curva de 45° para a diagonal, com a roda de dentro parada e a de fora com tudo, e saída reta de 12 cm fora da linha do oponente; depois o robô volta ao normal (ataque, mira ou busca). A borda de trás vista nessa ré fica com a manobra, que já sai para a frente; a borda da frente cancela a manobra e vira a fuga normal. A diagonal vai para o lado contrário ao sensor de trás que viu o branco sozinho (a traseira torta em relação à borda) ou, com os dois no branco, para o lado com mais espaço pela localização. A janela de 1 s aguenta saltos curtos da caixa (até 0,15 s fora da tolerância) e falhas curtas do ToF com o oponente colado (até 0,3 s sem leitura). Até a v2.0.0, um erro nas marcas de tempo zerava a janela a cada salto da caixa em metade dos milissegundos, e no robô a recua só saía com o perfil escuro (DIP 4), que perde menos leituras do oponente preto colado, e desde a v2.0.1 sai em todos os empurrões travados, nos dois perfis. A recua inteira cabe na regra dos 5 s sem progresso (RoboCore 9.4.1): o travamento é reconhecido em 1 s, a ré acaba na linha ou em 1,6 s, a curva em até 0,35 s e a saída em até 0,4 s, então o robô volta a buscar e atacar em no máximo 3,35 s, e os robôs já se separam quando a ré começa. Ela é a manobra de fábrica desde 31/10 (`ANTI_TRAVA_MANOBRA 6` no `config.h`, seção "O QUE FAZER QUANDO O EMPURRÃO TRAVAR"); `trava 0` no terminal (pela USB ou no campo de comando do painel) volta a só avisar, até o robô ser desligado. Os tempos e distâncias ficam em `ANTI_TRAVA_RECUA_*`, `ANTI_TRAVA_DIAG_*` e `ANTI_TRAVA_SAIDA_*`. Com `ANTI_TRAVA_RECUA_CONFERE 1`, a ré para em uns 5 cm quando o oponente vem junto (e o robô continua empurrando com pouco espaço atrás ou com o oponente já na beirada); no robô, em 30/10, essa conferência cortava a ré logo no começo, e por isso ela fica desligada. A recua serve contra o adversário que para de empurrar quando perde o contato.

Um modelo térmico de cada motor, no `cinematica.cpp`, estima a corrente e o aquecimento e limita o PWM das manobras normais a 70% se o motor passar de 60 K acima do ambiente, o que só acontece depois de uns 7 minutos travado; a fuga da borda nunca é limitada. A capacidade e a resistência térmicas do modelo precisam de medida com o robô montado.

### Localização no dojô

O JGB37-520 não tem encoder e o robô não tem IMU, então a posição no dojô sai do modelo das rodas e dos quatro sensores de borda. Como o dojô é um círculo, basta saber onde fica o centro dele visto do robô: o `arena.cpp` guarda 600 hipóteses desse ponto num filtro de partículas [THRUN; BURGARD; FOX, 2005], que andam ao contrário do movimento estimado do robô, cada uma com o próprio erro de escala do avanço e do giro. Um sensor no branco diz que ele está na faixa, um no preto diz que não está, e as rodas precisam estar dentro do dojô. Em contato com o oponente o movimento das rodas vira incerto, e cada partícula sorteia quanto do movimento pedido aconteceu.

A localização tem três usos: o GIRO_BORDA termina de frente para o centro e a busca volta para o meio; o Flank, o Fan out e as manobras do travamento medem o espaço livre até a borda; e uma leitura de ToF que cai a mais de 30 mm além da borda em todas as hipóteses da amostra é descartada, para pessoas e objetos fora do dojô não virarem oponente. Cada toque na borda corrige a estimativa: no `teste_arena`, depois de uns 5 toques, o erro mediano do centro fica entre 2 e 2,5 cm, e o empurrão aumenta a incerteza até o toque seguinte, porque as rodas patinam. Enquanto a incerteza passa de 7 cm (`ARENA_SIGMA_OK`), nada disso é usado e o robô age como sem localização. Cada borda também confere a localização: com a frente no branco, o centro do dojô precisa estar atrás; com a traseira no branco, na frente; com um lado no branco, do outro lado. Se a localização diz o contrário (rodas que patinaram, por exemplo), o robô deixa de usá-la por 4 s (`ARENA_DUVIDA_MS`), gira para longe da borda e procura como sem localização, e o terminal mostra `# localizacao errada`; sem essa conferência, o giro terminava virado para a faixa e a busca andava pela borda atrás de um centro que não existia. O comando `arena` mostra o centro estimado, a incerteza e o espaço livre em 8 direções.

## Cinemática das rodas

O robô anda como um robô diferencial: rodas na mesma velocidade seguem reto, velocidades diferentes fazem curva e velocidades opostas giram no eixo. A máquina de estados não trabalha com PWM: cada estado pede um avanço `v`, em mm/s, e um giro `w`, em graus/s (positivo para a esquerda, o mesmo sentido dos ângulos dos sensores), e o `cinematica.cpp` transforma o pedido no PWM de cada lado da ponte H.

```mermaid
flowchart TB
    EST["estados.cpp<br/>v em mm/s, w em graus/s"] --> DES["desaturação<br/>prioridade para o giro"]
    DES --> LIM["limitador de aceleração<br/>(fora no perfil da borda)"]
    LIM --> CI["cinemática inversa<br/>vE = v - w.B/2<br/>vD = v + w.B/2"]
    CI --> FF["feed-forward<br/>kS + kV.v + kA.a"]
    FF --> MOT["motores.cpp<br/>PWM na ponte H"]
    FF --> EST2["modelo ao contrário<br/>velocidade estimada das rodas"]
    EST2 --> RAS["rastreador<br/>gira o mapa junto"]
    EST2 --> GIR["GIRO_BORDA<br/>mede o giro"]
```

### Modelo do motor

O modelo sai da tabela do fabricante para a linha de 12 V e 319 rpm do JGB37-520 [RCDRONE, s.d.] e da medida do pneu [ROBOCORE, s.d.b]. A ponte é um módulo de 10 A com MOSFET, que perde só alguns décimos de volt; um L298N, como o do esquema, perderia de 1,8 a 3,2 V com 1 A [STMICROELECTRONICS, s.d.].

| Dado | Valor | Origem |
|---|---|---|
| Rotação livre a 12 V | 319 rpm | tabela do motor |
| Redução | 18,8:1 | tabela do motor |
| Corrente livre e com o eixo travado | 0,1 A e 1,2 A | tabela do motor |
| Torque com o eixo travado | 1,9 kgf.cm (0,19 N.m) | tabela do motor |
| Tensão de partida | 1,5 V | tabela do motor |
| Queda na ponte H | cerca de 0,2 V | estimada, precisa de medida |
| Diâmetro da roda | 32 mm | pneu StickyMAX S20 |
| Bitola (centro a centro das rodas) | 126,8 mm | STEP do projeto mecânico; medir no chassi |

O modelo é uma reta de tensão por velocidade que passa por 1,5 V para sair do lugar e 319 rpm livre com 12 V. Com a bateria 3S em 11,1 V e 0,2 V perdidos na ponte H, o motor recebe 10,9 V com PWM de 100%:

| Resultado do modelo | Valor |
|---|---|
| Velocidade máxima em linha reta | 478 mm/s (cerca de 555 mm/s com a bateria cheia) |
| Giro máximo no eixo | 432 graus/s, meia volta em 0,42 s |
| kS, kV e kA de cada roda | 1,5 V; 19,6 mV por mm/s; 1,25 mV por mm/s² |
| Distância de parada na borda, no pior caso | 38 mm |

### Do pedido ao PWM

1. Desaturação com prioridade para o giro: quando avanço e giro juntos passam da velocidade máxima de uma roda, o avanço diminui e o giro fica. O linorobot2_hardware reduz os dois na mesma proporção [JIMENO, 2021]; no sumô a mira vale mais que a velocidade, porque um robô que chega rápido e torto entrega a lateral.
2. Limitador de aceleração de 6 m/s², no estilo do SpeedLimiter do diff_drive_controller [ROS-CONTROLS, s.d.], perto do limite de tração. O perfil da fuga da borda não passa por ele.
3. Cinemática inversa do diff_drive_controller [ROS-CONTROLS, s.d.]: a roda esquerda anda `v - w.B/2` e a direita `v + w.B/2`, com B a bitola.
4. Feed-forward do SimpleMotorFeedforward do WPILib [WPILIB, s.d.]: a tensão de cada roda é `kS.sinal(v) + kV.v + kA.a`, dividida pela tensão que chega no motor. O kS vence o atrito de partida.

Sem encoder, o mesmo modelo, rodado ao contrário, estima a velocidade real de cada roda a partir do PWM aplicado, com o atraso de 60 ms do motor. A estimativa gira o mapa do rastreador junto com o robô e mede o giro de recuperação na borda.

### Cada estado em avanço e giro

| Estado | Avanço `v` | Giro `w` | Perfil |
|---|---|---|---|
| BUSCA sem pista (Rush e Flank) | 0 | 200 graus/s, invertendo nas pontas da varredura de 100° para cada lado | normal |
| BUSCA sem pista (Fan out) | 140 mm/s (0 com menos de 20 cm livres) | 260 graus/s, invertendo nas pontas | normal |
| BUSCA na largada do Rush | 0 | 200 graus/s, invertendo nas pontas da varredura de 60° para cada lado da linha de largada | normal |
| BUSCA atrás da caixa do mapa | 240 mm/s × cos(ângulo) até 30°, 0 acima | 6 × ângulo, até 370 graus/s | normal |
| BUSCA no avanço curto | 240 mm/s | 0 | normal |
| MIRA até 40 graus | `VEL_MAX.cos(ângulo)` | `6.ângulo`, até 370 graus/s | normal |
| MIRA acima de 40 graus | 0 | 6 × ângulo, até 370 graus/s, para o lado do oponente | normal |
| ATAQUE | `VEL_MAX` | `2.ângulo` (correção, `K_ATAQUE`) | normal |
| FLANCO, curva da largada | `VEL_MAX`/2 | 216 graus/s para o lado da curva (roda de dentro parada) | normal |
| FLANCO, reta até a faixa e ré na faixa | `VEL_MAX` e depois `-VEL_MAX` | 0 | normal na reta, borda na ré |
| FLANCO, giro para dentro e varredura | 0 | `6.erro` até 370 graus/s no giro e na mira do oponente achado; 200 graus/s na varredura de 60° para cada lado | normal |
| LEQUE, pivô | 0 | 432 graus/s (`GIRO_MAX_DPS`) | borda |
| LEQUE, reta | `VEL_MAX` | `6.erro` até 60 graus/s, para manter o rumo da perna | borda |
| RECUO | `-VEL_MAX` | 0 | borda |
| AVANCO_BORDA | `VEL_MAX` | 0 | borda |
| AVANCO_BORDA, na saída para dentro | `VEL_MAX` | 0 | normal |
| GIRO_BORDA | 0 | 370 graus/s até ficar de frente para o centro do dojô | normal |

A mira é proporcional: 6 graus/s de giro para cada grau de erro, e o erro cai a 37% em cerca de 0,17 s. No ataque, uma correção menor (`K_ATAQUE`, 2 graus/s por grau) mantém o oponente no centro sem tirar avanço das rodas.

### A borda vem antes de tudo

O RECUO e o AVANCO_BORDA usam o perfil da borda: sem limitador e com a tensão toda no sentido da fuga já na primeira volta do loop. No pior caso, com a bateria cheia, o robô percorre uns 3 mm durante a confirmação da borda e mais 35 mm freando com a roda patinando, uns 38 mm no total. A margem é a faixa branca de 25 mm mais os 23,8 mm entre os sensores de borda de trás e o eixo (`BORDA_ATE_RODA_MM`), 48,8 mm. O `cinematica.cpp` faz essa conta na compilação (`static_assert`): um motor mais rápido, uma roda maior ou uma bateria com mais tensão que quebrem a margem param a compilação. O GIRO_BORDA termina quando a cinemática estima o giro pedido, com 900 ms como limite, e uma quina que volta ao branco no meio do giro leva o robô de novo à fuga.

### Acerto do modelo com o robô montado

Os valores marcados com "medir" no `config.h` ficam certos só com o robô montado. O capítulo 11 do Blackbook manda medir as primitivas de movimento antes de montar qualquer tática [DEDE, s.d.]. O comando `cin` mostra os números do modelo, e o `mov V W MS` faz o robô parado em ESPERA andar com avanço V e giro W por MS milissegundos e mostra a distância e o giro estimados. Com `mov 300 0 1000`, a distância medida com a régua acerta o `MOTOR_RPM_LIVRE` ou a `PONTE_QUEDA_V`; com `mov 0 300 1000`, o giro medido no chão acerta a `BITOLA_MM`. Qualquer borda vista interrompe o teste. Antes disso, o `pwm E D MS` confere os fios: cada roda recebe a porcentagem de PWM pedida (de -100 a 100, positivo para a frente). Com `pwm 30 0 1000` só a roda esquerda precisa girar, para a frente; roda ao contrário se corrige com `INVERTE_ESQ` ou `INVERTE_DIR`, e rodas trocadas com `TROCA_MOTORES`. Para o giro, `mov 0 360 1000` gira o robô por 1 s e, com o giro medido no chão, `giro real GRAUS` grava a escala (giro real dividido pelo giro do modelo, de 0,2 a 2) na memória do robô; `giro` mostra a escala e `giro 0.7` grava um valor direto. A escala nova é a atual × giro real ÷ giro estimado (360° estimados e 495° medidos dão 1,375 a partir de 1,00). Ela acerta a varredura da busca, o giro da borda, a diagonal da recua e o giro da caixa bayesiana. O controle remoto do painel (WASD) faz os mesmos testes pelo teclado.

## Instalação

| Item | Versão | Observação |
|---|---|---|
| Arduino IDE | 1.8.x ou 2.x | |
| Core ESP32 da Espressif | 2.x ou 3.x | Gerenciador de Placas, pacote "esp32 by Espressif Systems" |
| Biblioteca VL53L0X da Pololu | 1.3.1 | Gerenciador de Bibliotecas |

O firmware usa o core do ESP32 [ESPRESSIF SYSTEMS, s.d.a] e a biblioteca VL53L0X da Pololu [POLOLU, s.d.]. As bibliotecas Preferences e Wire já vêm com o core.

1. Download do repositório (botão Code e depois Download ZIP, ou `git clone https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2`). O firmware fica em `firmware/sumo_esp32/`, uma pasta com o mesmo nome do arquivo `.ino`, como a Arduino IDE exige.
2. Abertura do `firmware/sumo_esp32/sumo_esp32.ino` na IDE. Os outros arquivos da pasta aparecem como abas.
3. Ajustes no menu Ferramentas, conforme a tabela abaixo.
4. Compilação e gravação pela USB, com o botão Carregar.
5. Monitor Serial em 115200 baud, com a opção "Nova linha".

| Opção em Ferramentas | Valor |
|---|---|
| Placa | ESP32 Dev Module |
| Partition Scheme | Minimal SPIFFS (1.9MB APP with OTA), obrigatório com `USAR_WIFI 1` no core 3.x: o programa com o Wi-Fi tem uns 1,36 MB no core 3.3.0 e não cabe no padrão (1,25 MB); a IDE para com "Sketch too big" ou "text section exceeds available space", nada é gravado e o robô continua com o firmware antigo. No core 2.0.17 ele tem 1,15 MB e cabe no padrão. Com "Huge APP (No OTA)" só a USB grava |
| Porta | porta COM do ESP32 |

### Gravação pelo Wi-Fi (OTA)

Com `USAR_WIFI 1`, o firmware também aceita gravação pelo Wi-Fi (`OTA_WIFI 1`). A primeira gravação com o OTA é sempre pela USB, com o Partition Scheme da tabela acima. Depois, o jeito mais simples é pelo painel, que não depende da porta de rede da IDE (no Windows, ela nem sempre aparece):

1. Na Arduino IDE, com o mesmo Partition Scheme, Sketch > Exportar binário compilado (Ctrl+Alt+S). O arquivo `sumo_esp32.ino.bin` fica na pasta `build` do sketch; o `.bootloader.bin`, o `.partitions.bin` e o `.merged.bin` não servem.
2. Robô ligado e parado (ESPERA), e o computador ou o celular na rede `SUMO-ROBO` (senha `sumo1234`), com o painel aberto em `http://192.168.4.1`.
3. No cartão "Gravar firmware pelo Wi-Fi", o arquivo e o botão "Gravar no robô". A barra mostra o envio; o robô para os motores, confere o arquivo (o primeiro byte de todo firmware do ESP32 é 0xE9), grava, confere de novo e reinicia com o firmware novo, uns 20 s ao todo. O painel volta a conectar sozinho quando a rede volta.

O pedido vai num POST `/ota` com o arquivo no corpo; o robô só aceita em ESPERA, sem teste `mov` ou `pwm` e sem o alinhamento, e responde com o motivo quando recusa (fora da ESPERA, partição sem OTA, arquivo que não é firmware do ESP32, conexão caída no meio ou 10 s sem dados). A gravação segura o loop até acabar, com os motores parados; um erro no meio descarta o que chegou, e o firmware antigo continua.

Pela IDE, com o ArduinoOTA:

1. Robô ligado e parado (ESPERA), e o computador conectado na rede `SUMO-ROBO` (senha `sumo1234`).
2. Na IDE, em Ferramentas > Porta, a porta de rede "sumo at 192.168.4.1". Se ela não aparecer (o Windows às vezes bloqueia o mDNS), feche e abra a IDE ou grave pela linha de comando com o `espota.py` do core apontando para 192.168.4.1, porta 3232.
3. Carregar. A IDE pede a senha `OTA_SENHA` (de fábrica, `sumo-ota`), que é a da gravação, não a do Wi-Fi.
4. A gravação termina com "Uploading 100% Done". O terminal do painel mostra "OTA: gravando", o progresso e "firmware novo gravado e conferido", e o robô reinicia; o Wi-Fi cai por alguns segundos e o painel reconecta.

O pedido de gravação só é lido com o robô em ESPERA, sem teste `mov` ou `pwm` e sem o alinhamento; os motores param no começo da gravação; e o firmware novo vai para a outra metade da memória, então o robô só troca de firmware se ele chegar inteiro e conferido. Se o Wi-Fi cair no meio, aparece "OTA: erro" e o robô continua com o firmware antigo. A gravação pelo Wi-Fi de um firmware com `USAR_WIFI 0` tira o Wi-Fi, e aí só a USB grava de novo.

## Uso

### Primeiro teste pela USB

No boot, o terminal mostra a lista de comandos e a tabela de sensores. O comando `lista` deve mostrar todos os ToF como OK; com menos de três, o robô inicia a luta mesmo assim e o terminal avisa "ATENCAO". O `scan` deve encontrar os endereços de 0x30 a 0x34 (até 0x36 com 7 sensores; com o 5t, de 0x31 a 0x33, 0x35 e 0x36), e um endereço 0x29 indica um sensor sem o fio XSHUT. No modo `id`, a mão cobrindo um sensor por vez faz o terminal escrever o nome dele, o que ajuda a conferir as etiquetas e a cor de cada fio.

### Comandos

Os comandos funcionam no Monitor Serial e no terminal do painel.

| Comando | Descrição |
|---|---|
| `help` ou `?` | lista de comandos |
| `lista` | sensores configurados, calibração e status |
| `id` | modo de identificação: o nome do sensor coberto aparece no terminal |
| `ver` | leitura contínua de sensores, oponente, borda, rumo, estado e motores |
| `scan` | endereços I2C presentes no barramento |
| `cal NOME [P1 P2]` | calibração de 2 pontos do ToF (padrão 50 e 300 mm), gravada no ESP32 |
| `calver` | ganho e offset de cada ToF |
| `calzera NOME` ou `calzera todos` | remoção da calibração gravada |
| `tofcal`, `tofcal vazio`, `tofcal perto NOME`, `tofcal longe NOME` | calibração dos ToF no dojô, com o robô parado e o centro do corpo no centro do dojô: `tofcal` mostra os passos, a distância de cada sensor e o progresso da rodada, `vazio` aprende em 3 s com ninguém no dojô, e `perto` e `longe` medem em 2 s o adversário a 5 cm do sensor e com a face de fora onde começa a faixa branca ([Calibração dos ToF no dojô](#calibração-dos-tof-no-dojô)) |
| `tofcal vazio NOME`, `tofcal recomeca [NOME]`, `tofcal pula NOME [vazio\|perto\|longe]` | um sensor só: o vazio grava só no NOME; `recomeca` abre uma rodada nova de todos os sensores (ou só do NOME); `pula` passa o sensor na rodada (ou só um passo dele). O progresso fica gravado no robô |
| `fundo` ou `fundo zera` | aprende em 3 s, com o robô parado e nada a menos de 1 m, o que cada ToF vê sem oponente (fios, chão) e grava; `fundo zera` apaga o aprendizado |
| `tofdiag` | 3 s de diagnóstico dos ToF: medidas jogadas fora pelo status do chip, pelo sinal fraco, pelo fundo e pela falta de confirmação, sinal e luz ambiente de cada sensor |
| `tofiltro`, `tofiltro 0` ou `tofiltro 1` | filtro de leitura falsa dos ToF: mostra, desliga ou liga (gravado no ESP32) |
| `medir NOME MM` | conferência da calibração: média, ruído e erro com o alvo a MM milímetros |
| `borda` | leitura contínua dos sensores de borda (mV e limiar) |
| `calborda` | diagnóstico e calibração da borda em três medidas |
| `bordazera` | remoção da calibração da borda |
| `calpista on` ou `off` | janelas de mínimo, máximo e média de cada sensor de borda para a calibração da pista do painel |
| `bordalim NOME LIM [PRETO BRANCO]` | grava o limiar da borda (50 a 3300 mV) de um sensor, calculado pelo painel |
| `init` | nova tentativa nos ToF que falharam, com o robô parado |
| `tempo` | duração do ciclo do loop, tempo do rastreador, linhas descartadas na USB e no Wi-Fi e os tempos da tarefa dos sensores, com o robô parado e na última luta: parte do tempo na leitura dos ToF, tempo de I2C por medida, medidas por segundo de cada sensor, intervalo e custo do passo do mapa e quanto tempo antes do passo a medida do sensor central foi lida |
| `i2c`, `i2c 400` e `i2c 100` | velocidade do I2C dos ToF: sem valor, a velocidade em uso e a gravada; `i2c 400` testa 200 leituras em cada sensor e, sem erro, liga e grava o modo rápido de 400 kHz; `i2c 100` volta ao normal. Com erro de I2C com o robô em uso, o barramento volta sozinho para 100 kHz |
| `cin` | números do modelo das rodas e aquecimento estimado dos motores |
| `manobra borda [e\|d]` | controle remoto com o robô parado: a fuga da linha sem a linha, ré curta e giro de 135° para a esquerda (`e`, o padrão) ou para a direita (`d`) |
| `mov V W MS [F]` | teste com o robô parado: avanço V mm/s e giro W graus/s por MS ms (até 3000). F: 1 ignora a linha, 2 não escreve as linhas `# mov`, 3 os dois |
| `zig`, `zig real CM`, `zig E` | escala das pernas do zigue-zague do Fan out (`ZIG_MODO 4`), gravada no robô: com o zigue-zague sem adversário, `zig real CM` com CM = comprimento medido de uma perna inteira (a segunda em diante, 32 cm pedidos); `zig 2.5` troca direto (de 0,3 a 5). No dojô, em retas curtas com as rodas em 100%, o robô anda bem mais que o modelo das rodas calcula, e a escala corrige isso só no zigue-zague |
| `giro`, `giro real G`, `giro E` | escala do giro do modelo das rodas, gravada no robô: depois de `mov 0 360 1000` no dojô, `giro real G` com G = graus que o robô girou de verdade; `giro 0.7` troca direto (de 0,2 a 2). Ela acerta a varredura da busca, o giro da borda, a diagonal da recua e o giro da caixa bayesiana |
| `pwm E D MS [F]` | teste dos fios: PWM de E% na roda esquerda e D% na direita (-100 a 100) por MS ms; F como no `mov` |
| `alinha`, `alinha on [S]`, `alinha off` | demonstração: com o robô em ESPERA, gira no lugar, em pulsos, até o oponente da frente ficar alinhado; S segundos (padrão 60, máximo 600). `alinha` sozinho mostra fase, erro, giro, tempo restante e pulsos; `alinha 1` e `alinha 0` valem como `on` e `off` |
| `ajuste`, `ajuste NOME VALOR`, `ajuste padrao` | opções do robô gravadas na NVS, só em ESPERA ([Opções do robô](#opções-do-robô)) |
| `ajuste dipmap 1234` | fios da chave física: o dígito de cada via é a entrada em que ela foi soldada (1 GPIO 12, 2 GPIO 14, 3 GPIO 32, 4 GPIO 15); o painel calibra sozinho ([Modo de batalha pelo painel](#modo-de-batalha-pelo-painel)) |
| `ajuste dip N`, `ajuste dip chave` | modo de batalha pelo painel: N de 0 a 15 vale no lugar da chave física; `chave` volta à física ([Modo de batalha pelo painel](#modo-de-batalha-pelo-painel)) |
| `estrategia rush`, `flank`, `fan` ou `chave` | estratégia pelo terminal; `chave` volta a seguir a DIP |
| `perfil claro`, `escuro` ou `chave` | perfil do oponente pelo terminal, até desligar o robô; `chave` volta a seguir a chave (escuro em 0000 e 1111 com `DIP4_FUNCAO 1`, ou a DIP 4 com `DIP4_FUNCAO 0`) |
| `rastreio 0`, `1` ou `chave` | rastreio pelo terminal, até desligar o robô ([Rastreio na DIP 4](#rastreio-na-dip-4)); `chave` volta a seguir a DIP 4 |
| `arena` | localização no dojô: centro estimado, incerteza, espaço livre em 8 direções e tempo do filtro |
| `trava` ou `trava N` | manobra do empurrão travado (0 a 6; 6 é a recua), sem gravar |
| `go` e `stop` | início (contagem de 5 s) e parada da máquina de estados |
| `s1` e `s0` | stream de dados para o painel, ligado e desligado |
| `geo` e `cfg` | reenviam ao painel o cabeçalho (geometria, sensores, calibrações e opções), sem ligar o stream; o `diagborda` é outro nome do `calborda` |
| `wifi`, `wifi off` e `wifi on` | rede, endereço, painéis conectados e linhas descartadas; `wifi off` desliga o rádio na hora (modo USB, com o rastreador completo); `wifi on` liga de novo, com o robô em ESPERA |
| `wifi alcance 1` e `wifi alcance 0` | alcance maior do Wi-Fi para o controle remoto (15 dBm) e a potência de fábrica (8,5 dBm); só na RAM, volta sozinho sem o controle conectado por 8 s |

### Painel

O `painel/painel_sumo.html` abre direto no Chrome ou no Edge do computador, sem internet, porque o three.js está embutido nele [THREE.JS, 2022]. Na barra do alto, a caixa de seleção escolhe a conexão. Com "USB", o botão "Conectar" usa a Web Serial do navegador a 115200 baud, envia `s1` e passa a receber os dados a 50 Hz; o Monitor Serial da IDE precisa estar fechado. O botão "Modo demo" simula um oponente preto de 15,2 cm, que pode ser arrastado no radar, e roda em JavaScript o mesmo rastreador do firmware.

#### Pelo Wi-Fi

O jeito mais simples, no computador ou no celular: entre na rede `SUMO-ROBO` (senha `sumo1234`) e abra `http://192.168.4.1`. O próprio robô entrega o painel (`WIFI_SERVE_PAINEL 1`, o padrão com `USAR_WIFI 1`), comprimido no firmware (`firmware/sumo_esp32/src/painel_gz.h`), só com o robô em ESPERA; a página escolhe "Wi-Fi" e conecta sozinha, e o navegador não pede a permissão de acesso à rede local. Desde 09/11 a página vem sem o three.js, com uns 51 KB em vez de 204 KB, para a rede do robô não engasgar na abertura (no robô, a rede caiu ao abrir o painel de 204 KB); a vista 3D, com uns 154 KB, só vem quando o botão "Carregar a vista 3D" pede, e o navegador guarda o arquivo por um dia. O painel aberto do disco continua com a vista 3D embutida. Aberto do disco, o painel também conecta: escolha "Wi-Fi" na barra, com o endereço `192.168.4.1`, e "Conectar". Aberto por `https`, o navegador bloqueia a conexão com o robô, que só fala `http`.

- Os comandos saem por `/cmd`, um por vez e na ordem, e os dados chegam por `/stream` (o mesmo protocolo de linhas da USB). Se o ESP32 reiniciar ou o sinal cair, o navegador reconecta sozinho. O firmware atende até dois painéis e nunca espera a rede: quando ela engasga, a linha de dados é descartada (o `tempo` conta quantas). Linha de texto (o cabeçalho do `s1`, a resposta de um comando, um aviso) não some: a que a rede não aceita na hora espera numa fila do painel (`WIFI_FILA_TEXTO`, 6 KB, criada quando o painel conecta e devolvida quando o rádio desliga) e sai inteira e na ordem. Até 10/11 só cabia o resto de uma linha, e as seguintes eram descartadas: com o stream completo rodando, o cabeçalho pedido numa reconexão ou depois de uma calibração perdia o fim, o `G` do TD (o último ToF) não chegava, e o painel ficava com "ToF 6/6" até o robô reiniciar, com o sensor funcionando. Desde 10/11 as linhas `G` e `R` levam a quantidade de sensores, o painel nunca encolhe a lista por um cabeçalho incompleto e, se faltar alguma linha, pede o `s1` de novo sozinho (até 3 vezes seguidas, com o aviso no terminal).
- **Wi-Fi leve** (opção do painel, de fábrica ligada): pelo rádio, a linha `D` sai a 10 Hz, a `Q` e a `A` a 4 Hz e o mapa a 2 Hz, uns 3,6 KB/s contra 13 KB/s da telemetria completa, para o controle remoto e os ajustes responderem rápido. A USB continua completa.
- Um comando fora de ordem (um `go` que chega depois do `stop`) é ignorado, e um de movimento ou largada (`go`, `mov`, `pwm`, `alinha on`) que chega mais de 1 s atrasado também; o `stop` atrasado vale. Toda largada aparece no terminal com a origem (botão de início, `go` ou modo autônomo).
- O ponto de acesso usa canal de 20 MHz. Se o rádio engasgar, troque `WIFI_AP_CANAL` (1, 6 ou 11) e afaste a antena do ESP32 de metal e de baterias.
- Se a rede própria não subir (memória curta, rádio sem resposta), o terminal mostra `! WiFi: a rede propria "SUMO-ROBO" nao subiu (memoria livre N bytes)` e o robô tenta de novo a cada 3 s, parado. Com a rede no ar, o boot mostra a memória livre com o rádio ligado, e o terminal avisa cada aparelho que entra ou sai da rede (`# WiFi: 1 aparelho(s) na rede SUMO-ROBO (entrou um)`); aparelho que não aparece nessa linha não passou da senha ou do sinal.
- Mapa do rastreador sob demanda (`WIFI_LIBERA_MAPA`, 09/11): com o rádio ligado e o robô parado, os uns 78 KB do mapa do rastreador ficam para a rede. No robô, com o mapa e a localização na memória, sobravam 51 KB em pedaços de no máximo 6,6 KB, e a rede não entregava endereço ao PC (169.254.x.x) nem atendia o painel. O rádio desliga no aperto do botão de início, e o mapa é montado nesse momento (uns 40 ms), então a luta é igual e o rastreador acompanha o oponente a contagem inteira. Enquanto o mapa está guardado, os 7 ToF continuam juntos na linha D, e o giro, os sensores, o dojô vazio, a borda, as opções e o terminal funcionam como pela USB; a estimativa do oponente usa a fusão simples, e o radar fica sem a mancha do mapa. O painel aberto pela USB, sem aparelho na rede Wi-Fi, desliga o rádio e monta o mapa (modo USB, com tudo completo); `wifi off` faz o mesmo, e `wifi on` volta ao Wi-Fi com o robô parado. O comando `wifi` mostra se o mapa está montado ou guardado.
- Com o modo autônomo ligado e um celular ou computador na rede do robô, a partida automática espera o aparelho sair (o botão e o `go` continuam valendo): a luta desliga o rádio, e a calibração ou a gravação pelo Wi-Fi seriam cortadas no meio. Sem nenhum aparelho na rede, o modo autônomo larga como antes.
- Com `USAR_WIFI 0` o código do rádio nem é compilado. Com `USAR_WIFI 1`, o rádio fica ligado na ESPERA e na contagem, para o painel (calibração, ajustes, controle) e a gravação pelo Wi-Fi, e desliga sempre no aperto do botão de início (`WIFI_DESLIGA_ANTES_MS`, desde 09/11; até então, 1 s antes do fim da contagem), com o robô parado, com o painel conectado ou não e com qualquer opção gravada (`WIFI_NA_LUTA 0`, pedido da equipe em 05/11): na luta, o núcleo 0 fica só com os ToF e o rastreador, e o loop dos motores e da borda não passa pelo rádio. O desligamento segura o loop por alguns milissegundos (o terminal mostra quanto, em `radio parado em N ms`), e por isso ele acontece com o robô parado, e não na largada; a contagem é medida a partir do aperto, então esse tempo não atrasa a largada, e sobram 5 s de folga. No boot, o Wi-Fi começa antes da percepção, a ordem que funcionava no robô (em 05/11 a percepção passou a vir antes e voltou na mesma noite); o boot mostra a memória livre e se o rastreador bayesiano ficou pronto. Ele volta sozinho 1 s depois de o robô voltar para a ESPERA (`WIFI_VOLTA_NA_ESPERA`), sem reiniciar; o `wifi off` do terminal desliga até um `wifi on` (com o robô em ESPERA) ou até o robô reiniciar, e o rádio não volta sozinho na ESPERA. Até 05/11 o rádio desligava já no começo da contagem (no modo autônomo, em que a contagem começa sozinha logo depois de ligar, a rede sumia antes de dar tempo de conectar), ficava ligado na luta com o painel conectado e só voltava reiniciando o robô. `WIFI_NA_LUTA 1` volta a manter o rádio na luta com o painel conectado ou com `ajuste wifi 1`, só para demonstração.

#### Painel pelo celular

O painel funciona no celular só pelo Wi-Fi (o celular não tem a Web Serial da USB). A página se ajusta à tela, e o controle remoto tem as setas na tela. Desde 02/12 nenhuma caixa muda de tamanho com as medidas mudando (no celular, uma pílula do topo que crescia com o texto quebrava a linha e a página inteira subia e descia), e no celular o topo vira uma grade alinhada; o teste `teste/painel/smoke_estavel.mjs` confere isso com medidas sorteadas a cada quadro.

1. Conecte o celular na rede `SUMO-ROBO` (senha `sumo1234`).
2. Toque no aviso "Fazer login na rede" que o celular mostra (no iPhone, a janela abre sozinha): o painel abre e conecta sozinho.
3. Sem o aviso, abra `http://192.168.4.1` ou `http://sumo.robo` no navegador.

Desde 09/11 o robô tem um portal de rede (`WIFI_DNS_PORTAL`): um DNS responde todo nome com o IP do robô, e o teste de internet que o celular faz ao entrar numa rede recebe um redirecionamento para o painel. No robô, o celular entrava na rede (o terminal mostrava o aparelho), mas o `http://192.168.4.1` não abria: como a rede do robô não tem internet, o Android manda o navegador pela operadora, e o pedido nunca chega ao robô. A janela do aviso fica presa ao Wi-Fi, então o painel abre mesmo com os dados móveis ligados; no navegador comum, os dados móveis desligados resolvem. O terminal da USB mostra cada passo: `# WiFi: 1 aparelho(s) na rede`, `# WiFi: teste de internet de 192.168.4.2 (/generate_204): redirecionado para o painel`, `# WiFi: pedido GET / de 192.168.4.2`, `# WiFi: painel entregue (51 KB em 900 ms)` e `# WiFi: painel conectado de 192.168.4.2`. Sem a linha do pedido, o pedido não chegou ao robô; com o pedido e sem a entrega, a linha seguinte diz onde a entrega parou.

| Oponente à vista (rumo ATACAR) | Arena vazia (rumo PROCURAR) |
|---|---|
| ![Radar 2D com o oponente à frente e a seta vermelha de ataque](doc/img/radar_atacar.jpg) | ![Radar 2D sem oponente e a seta azul de busca apontando para o ponto cego](doc/img/radar_procurar.jpg) |

No radar, cada cone colorido é um sensor, com o comprimento do alcance dele, a mancha laranja é o mapa de probabilidade do rastreador, o quadrado vermelho é o oponente na posição estimada e a seta é o rumo entregue à máquina de estados: vermelha (ATACAR, oponente centrado), laranja (MIRAR, fora do centro), amarela (PROVÁVEL, perdido há pouco) ou azul (PROCURAR, giro que leva os cones aos pontos cegos).

#### Controle remoto pelo celular

Desde 02/12 o robô entrega uma página só de controle remoto em `http://192.168.4.1/controle` (16 KB, `painel/controle.html`; no painel, o link "Controle para celular" no cartão do controle remoto). Ela foi feita para o celular deitado, com os dois polegares, e funciona também em pé e no computador:

- **Joystick de direção** (polegar esquerdo, desde 11/12): só gira. Mexido sozinho, o robô fica parado no lugar e vira para o lado em que ele aponta, devagar no começo do curso (suavidade ajustável) e até 220 °/s no fim. A manopla é o robô visto de cima, corre num sulco de lado a lado e gira junto, mostrando para onde ele vai virar; soltando, ela volta ao centro com o tranco de uma mola, e o robô para. Para cima ou para baixo não faz nada.
- **Gatilhos de frente e ré** (polegar direito, desde 11/12), como o R2 e o L2 de um controle de videogame: segurando, o robô anda bem devagar (70 mm/s) e acelera aos poucos até o máximo (480 mm/s) em 1,5 s, com o nível subindo por dentro do gatilho; soltar para. Um toque rápido (menos de 180 ms) dá um pulso de 200 ms a 70 mm/s, para chegar perto aos poucos. Um gatilho e o joystick juntos fazem a curva, com 70% do giro; os dois gatilhos juntos freiam e o joystick continua girando. Os celulares não medem a força do dedo na tela, por isso a velocidade sobe com o tempo segurando. A velocidade máxima, o tempo até ela, a velocidade do toque e a duração do pulso ficam nos ajustes (⚙). No computador, W e S (ou as setas para cima e para baixo) são os gatilhos e A e D (ou as setas para os lados) giram.
- Até 11/12, um joystick só fazia tudo, com um acelerador de barra ao lado: para cima andava, para o lado girava e na diagonal fazia a curva. Na diagonal o giro e o avanço se misturavam, e um dedo um pouco fora do lugar trocava a curva por um giro forte; na ré, a diagonal ainda virava o nariz para o lado contrário do que o dedo apontava, e o robô parecia dar meia-volta.
- **Ações** (no meio, embaixo do radar): PARAR (sempre livre, até na luta), largada (o botão segurado por 1 s, que avisa que o rádio desliga), manobra de borda para a esquerda ou para a direita (`manobra borda e|d`, a ré curta e o giro de 135° da fuga da linha) e o modo de batalha (a mesma escolha do cartão do painel).
- **Por que a rede caiu** (desde 12/12): quando o celular volta a conectar, o controle mostra por 15 s o motivo da última queda, que o robô guardou: o rádio desligou por uma largada (dizendo se veio do botão de início, do `go` ou do modo autônomo; largada pelo botão sem ninguém apertar é ruído dos motores no fio dele), o celular saiu da rede com o robô ligado (sinal fraco, ou o celular trocou para outra rede por falta de internet) ou o ESP32 reiniciou por queda de tensão (bateria da lógica fraca ou pico de corrente dos motores numa troca seca de frente e ré). O aviso também aparece no terminal do painel.
- **No topo:** o estado do robô, a escolha em uso (da chave ou do controle) e o sinal do Wi-Fi em dBm com o atraso dos comandos. Com o sinal abaixo de -78 dBm ou atraso acima de 350 ms, o aviso "Sinal fraco: chegue mais perto do robô" aparece por cima da tela; sem resposta por 1,5 s, o aviso diz que o robô parou sozinho. O botão da antena liga o alcance maior do Wi-Fi, só para o controle (abaixo).
- **Modo controle remoto:** com a página do controle conectada, os dados do painel (sensores, calibração, mapa) param, e uma calibração dos ToF em curso é cancelada: o robô fica só com o controle, sem o fluxo pesado do painel no rádio, e o texto continua chegando. Os ToF seguem todos ligados, para o radar funcionar como sensor de obstáculos ("mais perto": a medida mais curta de qualquer ToF e a direção; ecos a menos de 12 cm em vermelho, e o celular vibra quando um obstáculo aparece a menos de 12 cm na frente com o robô andando para a frente). A linha branca não para o robô no controle. O botão de início larga na hora, como em cima do dojô: a luta liga a linha, os ToF e a estratégia.
- **Radar** (no meio): o dojô com anéis de 20 em 20 cm, um raio por ToF na direção dele, um eco amarelo na medida de cada sensor que vê algo (raio tracejado em vermelho para o sensor sem resposta), o disco branco do oponente do rastreador e os sensores de linha no branco, 10 vezes por segundo. A varredura gira por conta da placa de vídeo do celular, sem redesenhar nada. Embaixo, "ao vivo" com as leituras por segundo; com mais de 0,6 s sem leitura, o radar escurece e diz há quanto tempo, para uma tela parada nunca parecer ao vivo.
- **Tela cheia:** o botão ⛶ deita e enche a tela no Android; no iPhone, a tela cheia vem pelo Safari, em Compartilhar e "Adicionar à Tela de Início".

**Troca de frente e ré sem tranco de corrente** (desde 13/12). No controle remoto (os pacotes `mov` com a flag quieta, do controle do celular e das teclas do painel), o avanço e o giro sobem até 2000 mm/s² (`CTRL_ACEL_MMS2`) e descem até 2500 mm/s² na roda (`CTRL_FREIO_MMS2`, uns 5 cm para parar de 480 mm/s). Na troca de sentido, o comando vai primeiro a zero, espera 120 ms (`CTRL_PAUSA_MS`) e só depois inverte, e nenhuma roda recebe tensão contra o sentido em que gira, pelo comando ou pelo modelo do motor (`PERFIL_CONTROLE` na cinemática). Antes, a troca seca de frente e ré em 480 mm/s punha tensão de ré com a roda ainda girando para a frente: a corrente era a da bateria somada à do motor girando, perto do dobro da de partida, e a queda de tensão reiniciava o ESP32, com a bateria cheia. Entre os pacotes, sem tensão, a conta supõe o robô parando devagar (1200 mm/s², `CTRL_SOLTO_MMS2`), então soltar a frente e apertar a ré logo depois também espera o robô parar. A luta autônoma, as manobras e o `mov` do terminal não mudam. Depois de um reinício por falha, a rede volta sem a espera de 300 ms da serial, e a página do controle se reconecta sozinha, sem recarregar.

Para a conexão aguentar horas de controle, o movimento vai em pacotes `mov V W 300` a cada 100 ms, um pedido de cada vez, sempre o mais novo, pela mesma conexão (desde 02/12 o `/cmd` e o `/ping` mantêm a conexão aberta, keep-alive, por até 4 s, em vez de abrir uma por pacote), e o PARAR passa na frente. O robô para sozinho 0,3 s depois do último pacote, então sinal perdido, celular bloqueado ou página fechada param o robô. A página recebe do robô só o texto e a linha `U` (estado, escolha, oponente, linha, rodas, alcance e a medida de cada ToF, 10 vezes por segundo desde 02/12, `/stream?c=1`), sem as linhas de dados do painel. Um pedido sem resposta em 0,8 s cai, e o próximo sai numa conexão nova; o fluxo tem um vigia, e sem nenhuma linha por 2,5 s (conexão presa, robô reiniciado, rádio de volta depois da luta) a página abre o fluxo de novo sozinha, como também ao voltar de outro app. O `/cmd` e o `/ping` com `r=1` devolvem a força do sinal, e sem ele a resposta de sempre, que o painel antigo espera. Com o robô fora da ESPERA o joystick e os gatilhos travam; a página escondida (outro app, tela bloqueada) solta a direção sem mandar `stop`, que interromperia uma luta com o rádio ligado.

**Alcance maior** (desde 02/12): o botão da antena manda `wifi alcance 1`, e o rádio do robô sobe de 8,5 para 15 dBm (`WIFI_TX_ALCANCE`), perto do dobro da distância, sem chegar nos 19,5 dBm que derrubavam a rede. O botão aceso vem do robô (linha `U`), não do toque. A potência maior vale só na RAM e só com a rede ligada: volta sozinha para 8,5 dBm com nenhuma página do controle conectada por 8 s (`WIFI_ALCANCE_SOLTA_MS`; se a potência maior atrapalhar a rede, a página cai e o robô volta ao normal sem ninguém mexer), quando o rádio religa e quando o robô reinicia. Na luta o rádio desliga, então a detecção do oponente não muda.

O controle usa o Wi-Fi do robô, e não o Bluetooth: os navegadores do iPhone não dão Bluetooth às páginas, e os do Android só em página HTTPS; o Bluetooth de baixo consumo do ESP32 tem o alcance do Wi-Fi a 8,5 dBm (`WIFI_TX_POTENCIA`); o rádio é um só, dividido no tempo entre os dois; e o painel (calibração, gravação, vista ao vivo) precisa da velocidade do Wi-Fi. A rede do robô não tem internet, e o celular pode trocá-la sozinho pelos dados móveis: no iPhone, a Assistência Wi-Fi desligada e "usar sem internet" na tela de login da rede; no Android, "manter conexão" quando ele avisa que a rede não tem internet.

### Calibração

#### Distância dos ToF

A distância do VL53L0X tem um erro fixo de fábrica que a biblioteca não corrige, e nas placas clone ele fica entre +10 e +30 mm. O comando `cal FC` pede um alvo plano e fosco a 50 mm e depois a 300 mm da face do chip; o ganho e o offset ficam gravados no ESP32. O `medir FC 100` confere o erro que sobrou.

#### Calibração dos ToF no dojô

Com nada na frente, um VL53L0X ainda solta leituras: um fio ou uma quina do chassi no cone, o chão que entra pela borda de baixo do cone (a lente fica a 20,7 mm do chão no chassi LAB3-B, e o cone tem 25°) ou uma leitura firme sem causa visível, como os 126 mm do FE no robô em 29/10. O rastreador toma essas leituras por oponente. No centro do dojô vazio, tudo o que cada sensor vê antes da borda só pode ser o próprio robô, o chão ou ruído, e a calibração aproveita isso. O comando `tofcal` (cartão Calibração do painel, **Calibração dos ToF no dojô**) faz três medidas, com o robô parado em ESPERA e o centro do corpo (43,5 mm à frente do eixo das rodas, no meio da largura) no centro do dojô, a frente para qualquer lado:

1. **Sem nada no dojô** (`tofcal vazio`, 3 s): ninguém dentro do dojô e nada perto dele. A faixa de distância das peças fixas no cone (fio, quina, leitura firme a até 250 mm, `FUNDO_FIXO_MAX_MM`) vira fundo, que vale como "sem informação"; o sinal mais forte das leituras falsas que sobram define o sinal mínimo que o sensor passa a exigir. O que cada sensor lê além da borda do dojô (gente em volta) não conta. Dentro da faixa do fundo, uma leitura 5 vezes mais forte que a do fundo (e com pelo menos 1,5 MCPS, `FUNDO_SINAL_*`) é um objeto de verdade e vale: o chão aprendido a 8 a 11 cm do FE escondia o oponente justamente a essa distância. O sinal do fundo é gravado neste passo, então ele precisa ser refeito depois de gravar o firmware de 30/10 à noite; a faixa gravada antes continua escondendo tudo, e o terminal avisa. As amostras dessa medida ficam no rascunho do rastreador, que para durante os 3 s e volta com o mapa zerado: desde os alcances de 650 mm o mapa ocupa uns 78 KB, e com o Wi-Fi não sobrava memória para elas ("sem memoria livre para as amostras", corrigido em 31/10).
2. **Adversário perto** (`tofcal perto NOME`, 2 s), um sensor por vez: o adversário de frente para o quadradinho preto do sensor, a 5 cm dele e centralizado no eixo. A medida confere que o sensor vê o adversário encostado e avisa se os 5 cm caem dentro do fundo dele. No FE e no FD o adversário encosta na quina da rampa antes dos 5 cm (lê uns 57 a 60 mm), o que é normal; o erro de distância só é mostrado, e a calibração de distância continua sendo a do `cal`.
3. **Adversário longe** (`tofcal longe NOME`, 2 s): na mesma direção, com a face de fora do adversário na linha onde começa a faixa branca (o centro dele a 385 − 25 − 76 = 284 mm do centro do dojô). A face que olha para o robô fica, da lente, a:

| Sensor | Perto | Longe |
|---|---|---|
| LE e LD | 5 cm | 13,6 cm |
| FE e FD | 5 cm | 16,5 cm |
| FC | 5 cm | 16,6 cm |
| TE e TD | 5 cm | 13,7 cm |

O retorno do adversário (sinal vezes a distância ao quadrado, que quase não muda com a distância) sai da medida longe e fica gravado. Se o sinal mínimo do passo 1 esconderia esse adversário antes do alcance do sensor, ele baixa para 80% do sinal do adversário no alcance, sem ficar abaixo de 1,1 vez o ruído medido no passo 1. O adversário usado deve ser o mais escuro que se espera enfrentar (ou uma caixa de 15,2 cm preta e fosca), porque é o retorno dele que define o limiar. O painel diz onde pôr o adversário, desenha no radar o dojô e o lugar dele, passa ao passo seguinte quando o firmware responde "ok" e fica no passo, com o motivo, quando algo dá errado; **Pular sensor** passa um sensor e **Recomeçar** volta ao passo 1. No fim, a tabela de sensores mostra em cada um o fundo ignorado, o sinal mínimo e "adversário até N cm". A calibração se refaz depois de mexer num sensor ou num fio perto dele, ou de trocar de dojô.

Desde 10/11 dá para recalibrar um sensor só, e o passo a passo continua de onde parou. Cada passo grava no robô na hora, e o robô também grava o progresso da rodada (chaves `<NOME>_p` e `tc_alvo` da NVS): em cada sensor, quais passos já foram feitos ou pulados, e se a rodada é de todos os sensores ou de um só. O painel recebe esse progresso na linha `T` do cabeçalho e depois de cada passo, então uma queda do Wi-Fi, um refresh da página, outro aparelho ou o robô reiniciado não perdem a rodada: ao conectar, o cartão abre no passo em que o robô está. Uma queda no meio de uma medida também não perde nada, porque o robô termina a medida e grava sozinho. No cartão, os botões dos sensores (**Todos**, **LE**, **FE** e os outros) mostram o que está gravado em cada um (fundo, sinal mínimo, até onde vê o adversário, calibração de distância) e o que falta na rodada; com um sensor escolhido, **Recomeçar só o FC** (comando `tofcal recomeca FC`) abre uma rodada só dele, com os três passos: o vazio (`tofcal vazio FC`, os 3 s com o dojô vazio, mas só o FC grava; os outros sensores ficam como estavam), o perto e o longe. Na rodada de um sensor, **Pular este passo** (`tofcal pula FC vazio`, por exemplo) passa um passo só, para refazer apenas o perto e o longe. O botão **Recomeçar todos** (`tofcal recomeca`) volta à rodada de todos os sensores. A calibração gravada vale até cada passo ser medido de novo. No terminal, `tofcal` mostra o progresso e o próximo passo.

#### Fundo e filtro de leitura falsa

Sem dojô, o `fundo` (botão **Aprender com nada na frente**) faz só a primeira parte, com o robô parado no chão onde vai lutar e nada a menos de 1 m: a faixa das leituras a até 90 mm que se repetem numa faixa estreita vira fundo, e o sinal das leituras falsas vira o sinal mínimo. Uma leitura firme mais longe pode ser parede ou pessoa, então nada é aprendido para ela, com aviso no terminal. `fundo zera` (**Apagar aprendizado**) apaga o fundo e o sinal mínimo.

A leitura dos ToF passa por três camadas, cada uma ajustável no `config.h`:

1. **Status do chip** (`TOF_FILTRO_STATUS`): só vale a medida que o VL53L0X marca como completa; as de alvo perto demais valem até 60 mm, para o oponente encostado continuar aparecendo.
2. **Sinal mínimo** (`TOF_SINAL_*`): o aprendido no `tofcal` ou no `fundo`, no máximo 1,2 MCPS.
3. **Confirmação** (`TOF_CONFIRMA`): a medida só vale depois de 2 medidas seguidas na mesma distância, uns 20 ms a mais para um alvo novo (com 3, testado em 31/10, o robô demorava para ver o adversário de lado no giro da busca).

O `tofdiag` (botão **Diagnóstico dos ToF**) mede 3 s e mostra, para cada sensor, quantas medidas cada camada jogou fora, quantas valeram, o sinal e a luz ambiente: com nada na frente, "valem" deve ficar perto de zero, e luz ambiente acima de 1 MCPS é sol ou lâmpada halógena. `tofiltro 0` (botão **Desligar**) desliga as três camadas sem regravar o firmware, e `tofiltro 1` liga de novo. Antes do start, um ToF que lê menos de 15 mm aparece como OBSTRUIDO no `lista` (fio, lâmina ou poeira na frente da lente).

#### Sensores de borda e calibração da pista

O `calborda` mede no ar, no preto e no branco: a medida no ar revela reflexo indesejado, e as outras duas definem a polaridade e o limiar, a 35% do caminho entre o branco e o preto, mais perto do branco, para arranhão e poeira não dispararem a borda [DEDE, s.d.]. Sem calibração vale o limiar fixo de 600 mV, e o `lista` avisa.

A calibração da pista, no painel (cartão "Calibração da pista", pela USB ou pelo Wi-Fi), mede o preto do dojô inteiro e a faixa branca de 2,5 cm de verdade e grava um limiar com margem dos dois lados para cada sensor:

1. Com o robô em ESPERA, **Iniciar calibração** (o painel manda `calpista on`).
2. **Preto**: robô sobre o preto, **Gravar o preto** e deslocar o robô por todo o interior do dojô, arranhões incluídos, por uns 5 s.
3. **Faixa branca**: escolha um sensor (ou um par), ponha só ele sobre a faixa, **Gravar um passe** e dê uma ou mais voltas pelo dojô com ele na faixa; depois **Fechar o passe**. Um sensor por vez é o padrão desde 10/11 (pedido da equipe): fica mais fácil ver onde o sensor está na linha e manter só ele sobre a faixa, e depois de cada passe a escolha passa sozinha para o próximo sensor ainda sem passe. Quatro passes de um sensor, ou dois de um par (traseiros e frontais, ou esquerdos e direitos), cobrem os quatro sensores.
4. Confira a tabela e grave com **Gravar no robô** (o painel manda `bordalim` para cada sensor; um ● marca na tabela de borda o limiar vindo da pista).

O limiar fica no meio do vão entre o pior preto (a leitura mais branca que o preto já deu) e o pior branco (a mais escura da faixa), ajustável de 25% a 75%. A tabela mostra as margens, os trechos do preto que ainda leem como branco, as janelas da faixa que nunca leram branco e o nível (boa, aceitável ou ruim), com a causa provável quando é ruim: arranhão claro, sujeira, sensor alto demais ou reflexo da protoboard. Com o fio no D0 do TCRT5000, o ESP32 só lê 0 V ou 3,3 V, o painel avisa e quem decide a borda é o trimpot azul do módulo; para a calibração valer, ligue o fio no A0.

### Teste da máquina de estados e modo autônomo

O `go` (ou o botão de início) começa a contagem de 5 s e depois a luta, com a estratégia e o perfil da chave naquele momento; o `stop` volta para ESPERA. O botão de início liga e desliga, em qualquer estado: com o robô lutando (ou na contagem), um aperto para na hora e ele fica em ESPERA (o terminal mostra `# botao de inicio: contagem cancelada` ou `luta interrompida`), e o aperto seguinte começa outra contagem de 5 s. Na luta, um aperto de dedo segurado por um quarto de segundo para o robô, e um pulso de ruído de menos de 250 ms não conta. Com `USAR_MOTORES 0`, nenhum pino de motor muda, mas o `ver` e o painel mostram o estado, a estratégia, o PWM e a velocidade estimada de cada roda, e um objeto movido em volta dos sensores mostra as trocas entre BUSCA, MIRA, FLANCO e ATAQUE.

Com o modo autônomo ligado (opção do painel, que vale na próxima ligada, ou `AUTO_START 1` de fábrica), o robô parte sozinho: 1 s depois de os sensores ficarem prontos (pelo menos 3 ToF) ele entra na contagem de 5 s, como se o botão tivesse sido apertado. Só vale uma vez por ligada: depois de um `stop` o robô fica na ESPERA. Sem a chave DIP, valem a estratégia Rush e o oponente claro. O `go` reinicia a contagem de 5 s, também no meio da luta com o modo autônomo ligado; o botão de início para o robô, como sem o modo autônomo, e o aperto seguinte começa a contagem.

### Demonstração com o painel

Para mostrar o robô sem botão, sem chave e sem modo autônomo, tudo sai do painel, pela USB ou pelo Wi-Fi, com o robô em ESPERA:

- **Alinhar com o oponente** (`alinha on`): o robô só gira no eixo, em pulsos curtos separados por pausas em que os ToF medem, até o oponente que o FE, o FC e o FD veem ficar a menos de 3° da frente, e fica parado, ALINHADO. Ele não anda, não procura às cegas, não olha a linha e não gira mais de 90° para cada lado desde o rumo em que foi ligado; com o oponente fora da vista da frente, fica parado em "SEM OPONENTE NA FRENTE". O alinhamento termina no tempo escolhido, com **Parar** (`alinha off`), `stop` ou `go`.
- **Controle remoto (WASD)**: **Ligar o teclado** libera W, A, S, D (ou as setas) e espaço para parar, além dos botões da tela. O painel manda `mov` a cada 120 ms enquanto a tecla está apertada; espaço, PARAR, a janela perder o foco e o painel desconectar mandam `stop`. O controle tem o modo cinemática e o modo PWM direto, e "ignorar a linha" vem ligado: o robô pode sair do dojô se for deixado correr.
- **Opções do robô** e **Chaves do config.h**: o segundo lê a linha `F` do firmware e diz o que mudar no `config.h` para a demonstração ou para a competição.

| Chave | Demonstração | Competição autônoma | Observação |
|---|---|---|---|
| `USAR_MOTORES` | 1 | 1 | com 0 o robô não move as rodas |
| `USAR_WIFI` | 1 para usar sem cabo (0 se for pela USB) | 1 ou 0 | o rádio desliga sempre no aperto do botão de início e volta na ESPERA (`WIFI_NA_LUTA 0`), então 1 também serve na competição |
| `AUTO_START` | **0** | **1** | valor de fábrica do modo autônomo, que o painel muda sem regravar |
| `USAR_BORDA` | 1 | 1 | sensores de linha ligados |

### Opções do robô

O cartão **Opções do robô** muda sete comportamentos sem regravar o firmware. Cada botão manda `ajuste NOME VALOR` (só com o robô em ESPERA), e o robô grava o valor na NVS, então ele continua valendo depois de desligar. "Voltar ao padrão de fábrica" manda `ajuste padrao`, que também devolve o modo de batalha à chave física. O modo de batalha fica num cartão próprio ([Modo de batalha pelo painel](#modo-de-batalha-pelo-painel)).

| Opção do painel | Comando | Efeito | Quando vale |
|---|---|---|---|
| Modo autônomo | `ajuste auto 0\|1` | o robô faz a contagem de 5 s e luta sozinho ao ligar | na próxima vez que o robô for ligado |
| Sensores de linha da frente | `ajuste linha 0\|1` | 0 = BFE e BFD como no CAD; 1 = colados de lado (`BORDA_LATERAL_X_MM` e `BORDA_LATERAL_Y_MM`, medidos no chassi provisório; só o painel e a localização usam) | na hora |
| Sensores de oponente (ToF) | `ajuste tof 5\|5t\|7` | 5, 5t ou 7 sensores em uso | o robô reinicia sozinho em 1 s e o painel reconecta |
| Contagem de 5 s | `ajuste alinha 0\|1` | 0 = parado; 1 = "Gira até alinhar": na contagem o robô só gira em pulsos até ficar de frente para o oponente (sem vê-lo, procura em pulsos de 30°) | na hora |
| Telemetria pelo Wi-Fi | `ajuste leve 0\|1` | completa ou leve | na hora; de fábrica leve |
| Wi-Fi durante a luta | `ajuste wifi 0\|1` | só num firmware gravado com `WIFI_NA_LUTA 1` (demonstração): 0 = o rádio desliga ao começar a luta sem painel; 1 = continua ligado. Com `WIFI_NA_LUTA 0`, o de fábrica, o rádio sai sempre no aperto do botão de início e a opção não muda nada | na hora; precisa de `USAR_WIFI 1` |

**Regulamento da CoRA.** O robô precisa ficar parado nos 5 s depois do start, e o rádio é proibido durante as lutas. Por isso a contagem girando começa desligada e o painel mostra um aviso em amarelo ao ligá-la; na competição ela fica em "Parado". O rádio sai sempre antes da luta (`WIFI_NA_LUTA 0`), e o Wi-Fi na luta só existe num firmware gravado com `WIFI_NA_LUTA 1`, para demonstração.

## Configuração

Os ajustes ficam no `config.h`, comentados um por um. Os principais:

| Constante | Valor | Efeito |
|---|---|---|
| `USAR_MOTORES`, `USAR_BORDA` e `USAR_WIFI` | 1, 1 e 1 | ligam cada parte do hardware (desde a v2.1.0, os valores do robô da equipe); com `USAR_WIFI 0` nada do rádio é compilado, e na bancada sem rodas `USAR_MOTORES 0` |
| `QTD_TOF`, `TOF5_FRENTE_TRAS` e `AUTO_START` | 5, 0 e 0 | valores de fábrica das opções do painel |
| `GEOMETRIA_BANCADA` | 0 | sempre 0 (posições do robô montado) |
| `TOF_ALCANCE_MM` | 650 | alcance da frente, a partir do eixo das rodas: com o robô de costas na borda e o oponente na borda oposta, a face dele fica a 587 mm do eixo; mais longe é parede ou pessoa |
| `TOF_ALCANCE_LATERAL_MM` e `TOF_ALCANCE_TRAS_MM` | 200 e 220 | alcance do LE e do LD e do par de trás; com a plateia a 60 cm ou mais, 400 e 450 detectam melhor |
| `TOF_MINIMO_PARA_LUTAR` | 3 | ToF mínimos para o robô ficar pronto (LED fixo na ESPERA e partida do modo autônomo); o start pelo botão ou pelo `go` com menos sensores só avisa no terminal, e a luta começa mesmo assim |
| `CENTRO_DEG` | 7 | ângulo máximo para o oponente contar como centrado (o ataque exige isso) |
| `FUNDO_*`, `TOF_SINAL_*`, `TOF_CONFIRMA` e `ALVO_*` | | aprendizado do fundo, filtro de leitura falsa e calibração no dojô |
| `ESCURO_*` | | perfil do oponente escuro nos ToF e no rastreador |
| `DIP4_FUNCAO` | 1 | o que a DIP 4 liga: 1, o rastreio (desde 17/11), com o perfil escuro em 0000 e 1111 (desde 24/11); 0, o perfil de oponente escuro, como até 17/11 |
| `RASTREIO_*` | | rastreio da DIP 4: alinhado a até 6°, rumo parado dentro de 6° por 250 ms, oponente vindo a 150 mm/s, perto a 250 mm, corte com 12° por 50 ms, contrapulso de até 150 ms, largada de 0,4 s e paciência de 4 s |
| `BORDA_LIMIAR_MV`, `BORDA_FRACAO` e `BORDA_CONFIRMA_MS` | 600, 0,35 e 3 | limiar fixo da borda, posição do limiar calibrado e branco contínuo mínimo para confirmar |
| `MOTOR_RPM_LIVRE`, `MOTOR_V_PARTIDA`, `MOTOR_KA`, `BATERIA_V`, `PONTE_QUEDA_V`, `RODA_DIAMETRO_MM` e `BITOLA_MM` | 319, 1,5, 1,25, 11,1, 0,2, 32 e 126,8 | modelo do motor e das rodas (o kA, a queda na ponte e a bitola precisam de medida) |
| `GIRO_ESCALA` | 1,0 | giro real dividido pelo giro do modelo das rodas; o valor medido no dojô entra pelo comando `giro real GRAUS` e fica gravado no robô |
| `INVERTE_ESQ`, `INVERTE_DIR` e `TROCA_MOTORES` | 0, 0 e 0 | sentido e lado dos motores, sem mexer nos fios (`INVERTE_ESQ 0` no chassi novo da equipe; era 1 no chassi provisório) |
| `ACEL_MAX_MMS2` e `FREIO_MIN_MMS2` | 6000 e 4400 | limite de aceleração das manobras e pior frenagem na borda |
| `K_MIRA`, `K_ATAQUE` e `GIRO_MIRA_MAX_DPS` | 6, 2 e 370 | ganho da mira, ganho de correção no ataque e giro máximo da mira |
| `APROX_RAPIDA_MMS`, `DIST_RE_MM` e `RETORNO_DIST_MM` | 300, 260 e 150 | investida recebida de frente, ataque de ré com o oponente colado atrás e volta ao centro na busca |
| `BUSCA_VARRE_DEG`, `T_BUSCA_AVANCO_MS` e `BUSCA_CAIXA_DEG` | 100, 500 e 30 | varredura da busca para cada lado da frente de quando ela começou, avanço depois de cada ida e volta e ângulo até onde o robô anda em curva atrás da caixa do rastreador |
| `BUSCA_PONTAS_VOLTA` | 6 | pontas da varredura sem achar nada (3 para cada lado) antes de uma volta inteira no eixo |
| `ARENA_DUVIDA_MS` | 4000 | tempo sem usar a localização depois de uma borda que a contradiz |
| `FLANCO_*`, `FAN_*` e `ZIG_*` | | desvio, distância e tempos do Flank, do leque do Fan out e do zigue-zague (`ZIG_MODO` 3 em volta da linha de largada, 2 pernas fechadas que seguem o oponente, 1 primitivas do Genesis 2) |
| `ZIG_MODO` | 4 | zigue-zague do Fan out: 4 (desde 15/11) segue o adversário com pernas de 16 cm e 32 cm na diagonal de 60° (8 e 16 cm até 01/12); 3 é o zigue-zague testado em 10/11, como volta rápida |
| `ZIG4_DIAG_DEG`, `ZIG4_PERNAS`, `ZIG4_FRENTE_MAX_MM`, `ZIG4_PIVO_MAX_MS` e `ZIG4_T_SEM_OP_MS` | 60, 8, 750, 700 e 9000 | modo 4: ângulo de cada perna com a linha, pernas sem oponente (4 para cada lado) e as seguranças sem oponente (para a frente, de cada pivô e do zigue-zague inteiro) |
| `ZIG4_PERNA_MM`, `ZIG4_ESCALA`, `ZIG4_ATACA_MM` e `ZIG4_FIRME_MS` | 320, 2,5, 150 e 60 | modo 4: perna inteira na diagonal (a primeira tem a metade), escala das pernas (real ÷ modelo, trocada pelo comando `zig` e gravada no robô), distância do oponente em que o zigue-zague acaba com o giro parado até ele e o ataque, e o tempo com o oponente visto sem interrupção para a linha ir até ele |
| `ZIG4_MIRA_PERNAS`, `ZIG4_PERNA_MIN_MM`, `ZIG4_MIRA_BALANCO_MM` e `ZIG4_MIRA_DIAG_MAX_DEG` | 4, 60, 40 e 72 | modo 4 mirado no adversário (13/12): pernas até ele antes do ataque por `ZIG4_ATACA_MM`, e a perna mais curta, com as pernas pelo tamanho da distância medida |
| `ZIG4_ALINHA_TOL_DEG`, `ZIG4_ALINHA_MAX_DEG`, `ZIG4_SEGUE_MAX_DEG`, `ZIG4_PERDE_MS`, `ZIG4_PERNAS_MAX` e `ZIG4_T_MAX_MS` | 5, 90, 45, 1500, 24 e 15000 | modo 4: oponente da largada mais aberto que 5° leva ao giro parado até ele (só na metade da frente), giro máximo da linha no fim de cada perna, oponente seguido e sumido por 1,5 s acaba o zigue-zague (depois das 8 pernas), e as seguranças com o oponente seguido |
| `ZIG_DIAG_DEG`, `ZIG_LATERAL1_MM`, `ZIG_LATERAL_MM`, `ZIG_LADO` e `ZIG_PERNAS` | 45, 15, 40, 1 e 4 | zigue-zague do Fan out: diagonal de cada perna, distância da primeira perna e das outras para cada lado da linha de largada, primeira perna para a esquerda (0 sorteia) e pernas feitas sem olhar o oponente (2 para cada lado) |
| `ZIG_PERTO_MM` e `ZIG_FRENTE_MAX_MM` | 80 e 350 | medida de sensor na frente que acaba com o zigue-zague (ataque na hora) e o máximo que o zigue-zague anda para a frente da largada |
| `ZIG_REF_MAX_DEG` | 30 | linha de referência do zigue-zague: com o oponente visto na largada a até 30° da frente, a linha de largada aponta para ele (os zigues se fecham em volta do caminho até o adversário); sem oponente visto, ou visto mais aberto que isso, a linha é o rumo da largada |
| `ZIG_FRENTE_ANG_DEG` e `ZIG_CONFIRMA_MS` | 90 e 0 | trava da frente do zigue-zague: só conta o oponente a até 90° da linha de largada (leitura de trás não acaba com o zigue-zague nem vira giro para trás) e, com `ZIG_CONFIRMA_MS` maior que 0, visto sem interrupção por esse tempo |
| `RECUO_MIN_MM`, `GIRO_BORDA_DPS` e `T_GIRO_BORDA_MAX_MS` | 60, 370 e 900 | ré depois da borda, giro de recuperação e limite dele |
| `BORDA_SAIDA_MM`, `BORDA_SAIDA_VEL_MMS`, `T_BORDA_SAIDA_MAX_MS` e `BORDA_SAIDA_ALINHA_DEG` | 150, `VEL_MAX_MMS`, 700 e 15 | saída para dentro depois da fuga, com o oponente fora de vista: avanço reto antes da busca, velocidade dele, limite de tempo e diferença para o centro acima da qual a frente volta antes para ele no fim da abertura do Flank (0 no primeiro desliga a saída) |
| `BORDA_MEM_*` | | memória da borda da frente |
| `START_SEGURA_MS` e `START_PARA_SEGURA_MS` | 60 e 250 | aperto contínuo do botão de início para largar (na ESPERA) e para parar o robô (na contagem e na luta), em ms |
| `START_BOOT_RECUA_MAX_MS` | 2500 | aperto feito durante o boot: a contagem conta a partir dele, até esse tempo para trás |
| `RUSH_FRENTE`, `RUSH_VARRE_DEG`, `RUSH_FRENTE_ANG_DEG` e `RUSH_FRENTE_MAX_MS` | 1, 60, 90 e 8000 | largada do Rush pela frente (`RUSH_FRENTE 0` desliga): varredura parada, a 200 graus/s (`GIRO_BUSCA_DPS`), de 60° para cada lado da linha de largada, até quanto da linha o oponente conta (90°: leitura de trás nunca vira giro para trás) e o tempo até a busca normal assumir (8 s) |
| `PROCURA_LARGADA_FAN`, `PROCURA_VARRE_DEG`, `PROCURA_ANG_MAX_DEG`, `PROCURA_TOL_DEG`, `PROCURA_W_DPS`, `PROCURA_PULSO_MS`, `PROCURA_PERTO_MM` e `PROCURA_MAX_MS` | 1, 70, 110, 5, 110, 180, 80 e 8000 | procura da largada em pulsos, sem sair do lugar, no Rush (com `RUSH_FRENTE`) e no Fan out (`PROCURA_LARGADA_FAN 0` tira dele): varredura até 70° para cada lado, oponente contado até 110° da frente, alinhado a 5°, pulso de varredura de 110 graus/s por 180 ms, ataque na hora com o oponente a até 8 cm na frente e 8 s até a estratégia seguir sem ele; os pulsos de acerto e as pausas são os da demonstração de alinhamento (`ALINHA_*`) |
| `TRAS_IGNORA_LARGADA_MS` e `TRAS_IGNORA_FLANK_MS` | 3000 e 1500 | na contagem e no começo da luta, as medidas do TE e do TD viram "sem informação": 3 s no Rush e no Fan out, 1,5 s no Flank |
| `RUSH_ARRANCADA`, `RUSH_CONFIRMA_MS` e `RUSH_ARRANCADA_MAX_MS` | 0, 250 e 2000 | arrancada reta do Rush na largada (desligada desde 10/11; com `RUSH_ARRANCADA 1`, ela vale no lugar da largada pela frente), até o contato, a borda, o oponente confirmado por 250 ms ou 2 s |
| `RUSH_LIVRE_MM` e `RUSH_VEL_FIM` | 200 e 0,5 | arrancada sem ver o oponente: depois de 20 cm pelo modelo (eram 30 cm até 10/11, e no dojô o robô chegava na faixa com tudo), metade da velocidade até a faixa do outro lado, para o robô conseguir parar nela (05/11: largando na ponta, com o oponente fora do caminho, ele chegava na faixa com tudo e saía) |
| `LARGADA_SEM_RE_MS` | 1000 | trava da largada: no primeiro segundo da luta, sem ré fora da fuga da borda (0 desliga) |
| `TOF_RETRY_LUTA_MS` | 250 | na luta, nova tentativa de religar um ToF que caiu, um sensor por vez (0 desliga) |
| `TOF_RETRY_MAX_MS`, `TOF_RETRY_TODOS_ATE` e `TOF_BARRAMENTO_TENTATIVAS` | 2000, 2 e 3 | espera dobrada de quem não volta, tentativa em todos com até 2 sensores funcionando e I2C do zero depois de 3 rodadas com todos fora |
| `TOF_RETRY_MS` | 500 | com o robô parado (ESPERA), nova tentativa de religar todos os ToF caídos (até 10/11, 2000) |
| `TOF_LE_FRENTE_NO_FIM` | 1 | ordem da leitura dos ToF em cada passada: os de trás e os laterais primeiro e os da frente por último, com o central no fim, para a medida deles chegar ao passo do mapa sem esperar a leitura dos outros (0 lê na ordem da tabela, como até a v2.2.0) |
| `TOF_PASSO_ESPERA_MS` e `TOF_PASSO_ADIANTA_MS` | 8 e 6 | passo do mapa preso à medida do sensor central: o passo espera a medida nova dele por até 8 ms além do período e sai logo depois dela, a partir de 6 ms antes do período (0 no primeiro deixa o passo só pelo relógio, como até a v2.2.0) |
| `I2C_RAPIDO_HZ`, `I2C_TESTE_N`, `I2C_TESTE_BOOT_N` e `I2C_ERROS_VOLTA` | 400000, 200, 20 e 4 | modo rápido do I2C dos ToF, ligado no robô pelo comando `i2c 400` e gravado na memória: leituras de teste por sensor no comando e no boot, e erros de I2C com menos de 10 s entre eles (ou um sensor que para de responder) que devolvem o barramento a `I2C_CLOCK_HZ` |
| `TOF_TRAVADO_RELIGA`, `TOF_TRAVADO_MS` e `TOF_TRAVADO_CONSULTAS` | 1, 600 e 8 | chip que responde no I2C sem medida nova por 0,6 s, com pelo menos 8 consultas nesse tempo: primeiro a medida contínua recomeça e, com mais 0,6 s sem medir, o XSHUT religa o sensor (0 desliga) |
| `TOF_CONGELADO_N` | 0 | medidas seguidas iguais, byte a byte, que marcam o chip como congelado e religam o sensor (desligado desde 05/11: com o oponente colado, o resultado pode sair idêntico várias vezes) |
| `ATAQUE_SEGURA_MS`, `ATAQUE_ABERTO_MS` e `ATAQUE_ABERTO_DEG` | 250, 80 e 35 | ataque antes do contato: reto sem ver o oponente que estava na frente; mira só com ele fora do centro por 80 ms ou a mais de 35° |
| `FRENTE_LIVRE_MS` | 90 | fim do empurrão às cegas com os ToF da frente sem nada no alcance (oponente caído): recuo da borda (0 desliga) |
| `FLANCO_ALINHA_TOL_DEG`, `FLANCO_VARRE_LADO_DEG`, `FLANCO_MIRA_MAX_MS` e `FLANCO_SEM_CAIXA_MS` | 10, 60, 3000 e 1500 | giro na linha do Flank: de frente para o centro (até 10°), varredura de 60° para cada lado, segurança de 3 s (giro e varredura juntos) e busca no lugar, sem a caixa, por 1,5 s |
| `FLANCO_LARGADA_LINHA` e `FLANCO_LARGADA_LADO` | 1 e 1 | abertura do Flank até a linha (curva, reta até a faixa, freio, giro para o centro, varredura e ataque reto), para a esquerda (-1 direita, 0 o lado com mais espaço); `FLANCO_LARGADA_LINHA 0` volta ao arco de 25° |
| `FLANCO_LARGADA_ABRE_DEG`, `FLANCO_VARRE_DPS`, `FLANCO_MIRA_TOL_DEG` e `FLANCO_DIRETO` | 70, 200, 8 e 1 | curva de saída da abertura (70°; eram 50° até 10/11), giro da varredura (200 graus/s; era `GIRO_MIRA_MAX_DPS` até 10/11), tolerância do ataque reto no giro e na varredura (oponente a até 8° da frente) e trava do arco do meio da luta (depois da abertura, o oponente visto leva à mira e ao ataque reto, e o arco só volta depois do primeiro contato; 0 em `FLANCO_DIRETO` deixa o arco valer logo) |
| `FLANCO_LARGADA_ABRE_MS`, `FLANCO_LARGADA_RETA_MS` e `FLANCO_LINHA_RE_MM` | 600, 1200 e 0 | segurança da curva (0,6 s) e da reta até a faixa (1,2 s) e ré a mais depois de a frente sair da faixa (0 desde 05/11) |
| `ANTI_TRAVA` e `ANTI_TRAVA_MANOBRA` | 1 e 6 | reconhecimento do empurrão travado e manobra de saída (0 só avisa; 6 recua: ré com 100% até a linha de trás e saída na diagonal; `ANTI_TRAVA_RECUA_CONFERE 1` liga as conferências extras da ré) |
| `ANTI_TRAVA_PERTO_MM` | 100 | leitura do oponente até isso conta como encostado para a recua: o FC fica 31 mm atrás da ponta da rampa e o VL53L0X soma o erro do alvo escuro; com 60, o empurrão de frente do Rush e do Flank às vezes nem contava como encostado, e a recua só saía no Fan out, que encosta pela quina. Encostado, a caixa do rastreador não zera mais a janela da recua, e o terminal mostra uma linha com o motivo quando o ataque passa de 2 s com o oponente perto e sem recua |
| `MOTOR_QUENTE_K` e `MOTOR_PWM_QUENTE` | 60 e 0,7 | limite térmico dos motores |
| `T_CONTAGEM_MS` e `AUTO_START_ESPERA_MS` | 5000 e 1000 | contagem obrigatória e espera do modo autônomo |
| `ALINHA_*` | | tolerância, pulsos, pausas e giro máximo do alinhamento |
| `VIGIA_*` | | vigia com o dojô vazio (desligada de fábrica desde 30/10; `VIGIA_DOJO_VAZIO 1` liga) |
| `WIFI_AP_SSID`, `WIFI_AP_SENHA`, `WIFI_AP_CANAL`, `WIFI_STA_SSID` e `WIFI_NOME_MDNS` | "SUMO-ROBO", "sumo1234", 6, vazio e "sumo" | rede própria do robô ou roteador a procurar primeiro (vazio usa só a rede própria) |
| `WIFI_DESLIGA_SEM_PAINEL`, `WIFI_SERVE_PAINEL` e `WIFI_LEVE` | 1, 1 e 1 | rádio desligado na luta, painel entregue pelo robô e Wi-Fi leve de fábrica |
| `WIFI_TX_POTENCIA` | `WIFI_POWER_8_5dBm` | potência do rádio: baixa, porque o robô fica perto do computador e os picos de corrente da potência máxima, com o USB e os ToF ligados, derrubam a tensão e fazem a rede aparecer sem aceitar conexão |
| `WIFI_LIBERA_MAPA` | 1 | mapa do rastreador guardado com o rádio ligado e montado no aperto do botão, 5 s antes da largada (0 mantém o mapa sempre, como antes de 09/11) |
| `WIFI_FILA_TEXTO` | 6144 | fila de cada painel do `/stream` para as linhas de texto que a rede não aceitou na hora (o cabeçalho com 7 ToF tem uns 2 KB) |
| `WIFI_PAINEL_PEDACOS` e `WIFI_HEAP_MIN` | 2 e 20000 | página do painel (55 KB) e vista 3D (154 KB) entregues aos poucos, só com mais de 20 KB de memória livre: o mapa do rastreador e a localização ocupam uns 97 KB, e a rede caía ao abrir o painel; o comando `wifi` mostra a memória livre e a menor desde o boot |
| `WIFI_NA_LUTA` e `WIFI_VOLTA_NA_ESPERA` | 0 e 1 | rádio fora da luta mesmo com o painel conectado (1 só para demonstração) e de volta 1 s depois de o robô voltar para a ESPERA |
| `OTA_WIFI`, `OTA_SENHA` e `OTA_PORTA` | 1, "sumo-ota" e 3232 | gravação pelo Wi-Fi |
| `MODO_DEFENSIVO` | 0 | 1 faz o robô só mirar, sem avançar |

### Distância da plateia ao dojô

Para nenhum ToF ler uma pessoa, a plateia precisa ficar longe o bastante da borda do dojô, e a distância muda com `TOF_ALCANCE_MM`, `TOF_ALCANCE_LATERAL_MM` e `TOF_ALCANCE_TRAS_MM`. A conta trata a plateia como um plano paralelo à borda e mede a partir da ponta do robô encostada na borda de fora da faixa branca. Com os valores padrão:

| Robô na linha | Sensor que chega mais longe | Plateia fora do alcance a mais de |
|---|---|---|
| Ponta da rampa na linha, olhando para fora | FC (FE e FD: 52 cm) | 53 cm |
| Traseira na linha, de costas para a plateia | TE e TD | 21 cm |
| De lado, com o lado esquerdo ou direito na linha | FE ou FD, que apontam 20° para fora (LE e LD: 20 cm) | 26 cm |

Os números são do desenho do cone, sem medida no dojô; uma pessoa, mais estreita que um plano, é lida de menos longe. Com a localização válida, o firmware ainda ignora a leitura que cai mais de 30 mm além do raio do dojô, então esses números valem de verdade na largada, antes de a localização convergir.

## Máquina de estados

A estratégia do robô é um autômato finito determinístico (AFD), definido pela quíntupla [MENEZES, 2011]

$$M = (\Sigma, Q, \delta, q_0, F)$$

em que Σ é o alfabeto de símbolos de entrada, Q é o conjunto finito de estados possíveis, δ: Q × Σ → Q é a função de transição (ou função programa), q₀ ∈ Q é o estado inicial e F ⊆ Q é o conjunto de estados finais. A cada volta do loop (cerca de 1 ms), `estados_passo()` (`estados.cpp`) lê um símbolo, montado com a foto `P` da percepção e com os tempos da máquina, e aplica δ uma vez. Cada estado tem um comportamento fixo nos motores, e o quanto o robô gira ou avança sai da foto `P`, como numa máquina de Moore, em que o estado atual escolhe a saída.

### Q: estados

Q = {ESPERA, CONTAGEM, BUSCA, MIRA, ATAQUE, FLANCO, ATAQUE_RE, DESTRAVA, RECUO, GIRO_BORDA, AVANCO_BORDA, SAIDA_LATERAL, LEQUE, RASTREIO, DESLIGADO}, com 15 estados. Os 14 primeiros são o `enum Estado` do `estados.h`; DESLIGADO é o robô com o módulo da lógica desligado, sem nenhum programa rodando, e por isso não aparece no código. Os estados depois da CONTAGEM, menos o DESLIGADO, são os estados de luta.

| Estado | Ação nos motores |
|---|---|
| ESPERA | parado (só os testes `mov` e `pwm` e o alinhamento da demonstração andam) |
| CONTAGEM | parado por 5 s, como manda a regra (com `ajuste alinha 1`, giro no lugar até alinhar) |
| BUSCA | na largada do Rush pela frente (`procura`): varredura parada no lugar, a 200 graus/s, de 60° para cada lado da linha de largada (primeiro para a esquerda), sem andar e sem ir até a caixa do mapa, até o oponente aparecer na metade da frente da linha, o contato ou 8 s; fora dela, ida até a caixa do mapa (menos nos 1,5 s depois do giro da linha do Flank sem achar o oponente); sem caixa, volta para o meio do dojô ou varredura de 100° para cada lado da frente, com volta inteira depois de 3 pontas para cada lado (no Fan out, a varredura gira a 260 graus/s e avança a 140 mm/s) |
| MIRA | curva até 40° de erro e giro no eixo acima disso (na largada do Rush, o ajuste leve de alinhamento antes do ataque reto) |
| ATAQUE | empurrão com o PWM em 100% (velocidade máxima), com uma correção pequena de giro que tira um pouco de avanço da roda de dentro (na arrancada do Rush, reto, com a correção só com o oponente centrado no sensor central); a manobra recua roda dentro deste estado quando a caixa do oponente fica parada por 1 s |
| FLANCO | na largada (Flank até a linha), curva de 70° para a esquerda com a roda de dentro parada, reta com tudo até a faixa (sem reagir ao oponente no caminho, só ao contato e à borda de trás), freio com ré até a frente sair do branco, giro parado para dentro (lado contrário ao da curva) até ficar de frente para o centro e varredura de 60° para cada lado, a 200 graus/s; com o oponente visto no giro ou na varredura, giro parado até ele ficar a 8° da frente; no meio da luta, arco mirando 25° ao lado do oponente |
| ATAQUE_RE | empurrão de ré na velocidade máxima |
| DESTRAVA | ré ou avanço reto de 250 ms para soltar a quina presa (só avanço com `largada`) |
| RECUO | ré com 100% enquanto a frente vê branco (curva de ré depois de 0,3 s no branco) |
| GIRO_BORDA | giro no eixo para o centro do dojô |
| AVANCO_BORDA | avanço com 100% enquanto a traseira vê branco; com a fuga feita e o oponente fora de vista, saída para dentro: avanço reto de 150 mm antes da busca |
| SAIDA_LATERAL | curva para dentro com a roda de dentro parada |
| LEQUE | zigue-zague da largada do Fan out (`ZIG_MODO 4`): pivô de 60° para a esquerda e meia perna (uns 16 cm), contrapulso, pivô de 120° para o outro lado e perna inteira (uns 32 cm) com 100%, e assim por diante, trocando de lado a cada perna, 4 pernas sem adversário; com o adversário seguido, a linha de referência volta a apontar para ele no fim de cada perna, e a menos de 15 cm o robô freia e gira parado até ficar de frente para ele; a linha de largada é o rumo da largada ou, com o adversário visto na largada, a linha até ele (com giro parado antes, se ele estiver a mais de 5° da frente) |
| RASTREIO | só com `rastreio` (DIP 4): giro parado com o oponente na frente (6 graus/s por grau de erro, até 370 graus/s), sem avançar; com `vindo` ou `perto` e o oponente a até 40°, a curva da MIRA; sem ver o oponente, giro parado para a caixa do mapa; depois do corte de um ataque, primeiro o contrapulso nas rodas até elas pararem (até 150 ms) |
| DESLIGADO | sem alimentação: o ESP32 desligado e os motores parados |

### Σ: alfabeto de símbolos de entrada

Cada símbolo σ ∈ Σ é o vetor das condições abaixo, avaliadas uma vez por volta: 34 condições verdadeiras ou falsas e a classe da borda, com 5 valores. O alfabeto é finito, com |Σ| = 5 · 2³⁴ símbolos (parte deles nunca acontece, como `centro` sem `visto`). Os ângulos são medidos a partir da frente do robô e as distâncias, da lente do sensor até a face do oponente, a não ser quando a linha diz outra coisa.

| Condição | Verdadeira quando |
|---|---|
| `desliga` | a chave ON/OFF do módulo da lógica cortou a alimentação da lógica do robô |
| `bot` | o botão de início foi apertado nesta volta (aperto filtrado em 60 ms na ESPERA, valendo também durante o boot, e em 250 ms na contagem e na luta) |
| `stop` | chegou o comando `stop` |
| `go` | chegou o comando `go` ou a partida automática; na luta, só com o modo autônomo ligado |
| `tempo` | o tempo do estado acabou: 5 s na CONTAGEM, 8 s na `procura` da largada do Rush pela frente (BUSCA), 250 ms na DESTRAVA, 3 s no giro e na varredura da linha da abertura do Flank (contados juntos) e 1,5 s no arco do meio da luta, 9 s no LEQUE sem oponente seguido e 15 s com ele, 0,9 s no GIRO_BORDA e 0,7 s na saída para dentro do AVANCO_BORDA |
| `borda` | classe da borda confirmada: β₀ nenhuma, β_F só sensores da frente no branco, β_T só os de trás, β_L só um sensor da frente e o de trás do mesmo lado, β_X frente e trás em qualquer outra combinação (lados opostos, ou mais de dois sensores). "Frente no branco" vale para β_F, β_L e β_X; "trás no branco", para β_T, β_L e β_X |
| `fim` | a fuga acabou: no RECUO, frente fora do branco há 10 ms e ré mínima feita (60 mm ou 0,4 s); no AVANCO_BORDA e na SAIDA_LATERAL, traseira ou lado fora do branco há 10 ms; no GIRO_BORDA, giro até o ângulo alvo; na saída para dentro, avanço de 150 mm pela cinemática (`BORDA_SAIDA_MM`); no LEQUE, depois de `chegou`, o giro parado até o oponente acabou |
| `visto` | o rastreador confirma o oponente |
| `centro` | o sensor central vê o oponente a até 7° da frente |
| `atras` | fora da trava da largada, o oponente está colado atrás: no mapa a até 35° da traseira, com o centro dele a até 26 cm do eixo; com o centro a até 20 cm e os dois ToF de trás vendo o oponente, ou um ToF de trás colado, a até 50° da traseira |
| `caixa` | o oponente sumiu dos sensores há até 0,5 s e a caixa dele continua no mapa |
| `contato` | o oponente está encostado na frente (leitura até 6 cm, a até 30° da frente), agora ou há até 0,4 s |
| `empurra` | houve contato há até 1,5 s (empurrão até a borda): no ATAQUE, contato na frente; no ATAQUE_RE, o oponente encostado atrás (ToF de trás colado, ou o centro dele a até 15,6 cm do eixo, com `atras`) |
| `aberto` | no ataque, o oponente aparece a mais de 13° do centro por 80 ms seguidos (`ATAQUE_ABERTO_MS`), ou a mais de 35° (`ATAQUE_ABERTO_DEG`), sem contato, e sem `empurra`, ou a mais de 60° e a mais de 12 cm |
| `segura` | no ataque, o oponente foi visto a até 13° da frente, ou em contato, há até 250 ms (`ATAQUE_SEGURA_MS`) |
| `flanco` | Flank e oponente pronto para o arco do meio da luta: visto a mais de 24 cm, a até 60°, sem investida, 4 s depois do último contato, 2 s depois do último arco, depois do primeiro contato da luta (`FLANCO_DIRETO`: da abertura até a linha até esse contato, o oponente visto leva à mira e ao ataque reto, sem arco) e, com a localização confiável, 22 cm livres até a borda de um dos lados (`FLANCO_LIVRE_MIN_MM`); na largada não conta, porque a abertura até a linha entra sempre |
| `leque` | Fan out, a estratégia travada no start pela DIP 3: o fim da CONTAGEM leva ao zigue-zague, com o oponente visto ou não (no meio da luta não há zigue-zague) |
| `fecha` | hora de fechar a chegada: no arco do FLANCO no meio da luta, oponente a até 18 cm, a 75° ou mais, ou investida; no LEQUE, fora do giro até o oponente, as 8 pernas feitas (`ZIG4_PERNAS`) ou 75 cm andados para a frente da largada (`ZIG4_FRENTE_MAX_MM`) sem oponente seguido, 24 pernas com ele ou o oponente seguido sumido há 1,5 s depois das 8 pernas e, numa reta, a borda a menos de 18 cm na frente pela localização |
| `adiante` | trava da frente da largada: o oponente visto na metade da frente da linha de largada (a até 90° dela, medido na linha e não na frente do robô, que no zigue-zague está na diagonal e na varredura do Rush está girada). No LEQUE, a linha é a de referência, que aponta para o oponente seguido, e ele precisa estar visto sem interrupção há 60 ms (`ZIG4_FIRME_MS`). Vale no LEQUE (`ZIG_FRENTE_ANG_DEG`) e na `procura` do Rush (`RUSH_FRENTE_ANG_DEG`). Leitura de trás não conta no LEQUE nem na `procura` |
| `chegou` | no LEQUE, com `adiante`, o oponente está a até 15 cm (`ZIG4_ATACA_MM`) há 40 ms |
| `preso` | na MIRA ou no RASTREIO, com o oponente visto a mais de 40° (`ANG_MIRA_CURVA`), o giro estimado passou de 90° em 0,6 s e o ângulo do oponente melhorou menos de 15° (quina presa) |
| `manobra` | a manobra do empurrão travado acabou nesta volta |
| `largada` | trava da largada: a luta começou há menos de 1 s (`LARGADA_SEM_RE_MS`). Nesse tempo `atras` fica falso, a DESTRAVA avança em vez de dar ré e a manobra do empurrão travado espera |
| `saiu` | no ATAQUE_RE, o oponente aparece a mais de 15° além da tolerância de `atras` (50° ou 65° da traseira) ou com o centro a mais de 34 cm do eixo, sem `empurra`; com `empurra`, só a mais de 60° da traseira e a mais de 12 cm, sem ToF de trás colado |
| `arrancada` | a arrancada do Rush (`RUSH_ARRANCADA`, desligada de fábrica desde 10/11) está em curso: começa no fim da CONTAGEM, na Rush, e acaba com `contato`, `confirmado`, 2 s de arrancada ou a borda. Com a arrancada ligada, ela vale no lugar da `procura` |
| `procura` | a procura da largada em pulsos (desde 02/12; `RUSH_FRENTE` no Rush e `PROCURA_LARGADA_FAN` no Fan out, ligadas de fábrica) está em curso, dentro da BUSCA: o robô só gira no eixo, em pulsos com pausas, até o oponente ficar a até 5° do centro (`alinhado`), varrendo até 70° para cada lado da linha sem ele; começa no fim da CONTAGEM, no Rush sem arrancada e no Fan out, e acaba com o primeiro `contato` ou `adiante` (a decisão da BUSCA), com `tempo` (8 s, `RUSH_FRENTE_MAX_MS`) ou com qualquer saída da BUSCA, a borda inclusive; depois disso fica falsa até a luta seguinte |
| `confirmado` | o rastreador confirma o oponente sem interrupção há pelo menos 250 ms (`RUSH_CONFIRMA_MS`), em qualquer sensor |
| `alinhado` | na abertura do Flank até a linha, depois do freio na faixa (no giro para o centro ou na varredura), o oponente visto está a até 8° da frente (`FLANCO_MIRA_TOL_DEG`), ou o sensor central o vê centrado |
| `varrido` | na abertura do Flank até a linha, com o robô de frente para o centro do dojô, a varredura de 60° para cada lado (`FLANCO_VARRE_LADO_DEG`) acabou sem o oponente visto |
| `livre` | os ToF da frente (até 30° da frente) medem "nada no alcance" há pelo menos 90 ms (`FRENTE_LIVRE_MS`) |
| `rastreio` | o rastreio está ligado: DIP 4 com `DIP4_FUNCAO 1`, ou o comando `rastreio 1`, travado no start |
| `perto` | o oponente visto a até 25 cm (`RASTREIO_PERTO_MM`) |
| `vindo` | o oponente vem na direção do robô a 150 mm/s ou mais (`RASTREIO_VINDO_MMS`) |
| `travou` | no RASTREIO, depois do contrapulso: o oponente a até 12° da frente com `perto`, com `vindo` ou nos primeiros 0,4 s da luta (`RASTREIO_LARGADA_MS`); a até 6° com o rumo dele no dojô (giro do robô mais o ângulo medido) parado dentro de 6° por 250 ms (`RASTREIO_TRAVA_MS`); ou a até 6° depois de 4 s no RASTREIO (`RASTREIO_PACIENCIA_MS`) |
| `desviou` | no ATAQUE, com `rastreio`, sem `contato`, sem `empurra`, sem ToF colado na frente, sem `vindo` e com a última medida do oponente a mais de 25 cm: o oponente a mais de 12° da frente por 50 ms (`RASTREIO_CORTA_DEG` e `RASTREIO_CORTA_MS`), ou sumido |

Investida é o oponente vindo de frente a mais de 300 mm/s, a até 45° da frente.

### δ: função de transição

δ(q, σ) sai de uma lista de regras em ordem: a primeira regra verdadeira decide o próximo estado, e sem nenhuma regra verdadeira o estado continua o mesmo, δ(q, σ) = q. Como toda lista tem ordem fixa e termina nessa regra, cada par (q, σ) tem exatamente um próximo estado, e δ é uma função total. Cinco funções auxiliares aparecem nas regras:

- D(σ), decisão com o oponente: ATAQUE_RE com `atras`; FLANCO com `flanco`; ATAQUE com `centro`; MIRA nos outros casos.
- B(σ), fuga da borda: SAIDA_LATERAL com β_L; GIRO_BORDA com β_X; RECUO com β_F; AVANCO_BORDA com β_T.
- E(σ), fim da fuga: BUSCA.
- S(σ), saída para dentro: AVANCO_BORDA na fase da saída para dentro. Com `BORDA_SAIDA_MM 0`, S(σ) = E(σ).
- R(q), rastreio: com `rastreio`, a regra que leva à MIRA leva ao RASTREIO, e a regra que leva ao ATAQUE sem `contato`, sem ToF colado na frente e sem `perto` também leva ao RASTREIO (o `travou` do RASTREIO é a exceção: ele leva ao ATAQUE); sem `rastreio`, R(q) = q. O próximo estado de cada regra abaixo é R do estado escrito.

Em qualquer estado, `desliga` → DESLIGADO vem antes de tudo, e nenhuma regra sai do DESLIGADO: a ligada seguinte é uma execução nova, que começa em q₀. Nos estados de luta, cinco regras vêm antes das regras de cada estado, nesta ordem:

1. `bot` ∨ `stop` → ESPERA
2. `go` → CONTAGEM (só com o modo autônomo ligado)
3. `borda` ≠ β₀ → B(σ), fora da fuga: a regra não vale no RECUO, no AVANCO_BORDA com a traseira no branco (na saída para dentro ela vale) e na SAIDA_LATERAL, no GIRO_BORDA com frente e trás no branco (β_L ou β_X) e na borda de trás durante a manobra recua, nem na borda só da frente durante a curva, a reta e o freio da abertura do Flank até a linha (ali a faixa da frente é o fim da reta e começa o freio), porque esses estados (e essa manobra) já tratam a borda
4. `preso`, só na MIRA e no RASTREIO → DESTRAVA
5. `manobra`, só no ATAQUE → D(σ) com `visto`; BUSCA sem. Enquanto a manobra roda, as regras do ATAQUE ficam suspensas, e com `largada` ela não começa

| Estado q | Regras de q, em ordem |
|---|---|
| ESPERA | `bot` ∨ `go` → CONTAGEM |
| CONTAGEM | `bot` ∨ `stop` → ESPERA; `go` → CONTAGEM, com os 5 s recomeçando; `tempo` na Rush ou no Fan out → BUSCA com `procura`, a procura em pulsos (no Rush com `RUSH_ARRANCADA 1` e sem `rastreio`, no lugar dela, ATAQUE com `arrancada`); `tempo` no Flank → FLANCO, a abertura até a linha; `tempo` ∧ `leque` → LEQUE, o zigue-zague do Fan out; `tempo` → BUSCA |
| BUSCA | com `procura` (largada em pulsos do Rush e do Fan out, até o oponente alinhado, o contato ou 8 s): `contato` ∨ oponente a até 8 cm na frente → ATAQUE; oponente alinhado (a até 5° do centro, medido parado) → ATAQUE no Rush (MIRA sem `centro`) e LEQUE no Fan out; `tempo` → fim da `procura`: no Fan out LEQUE, no Rush a BUSCA segue na mesma volta pelas regras abaixo, sem `procura`; nos outros casos, BUSCA, com a varredura parada (oponente visto fora de `adiante` não conta, `atras` não vale e a regra 3 da borda continua valendo). Sem `procura`: `visto` ∨ `atras` → D(σ) |
| MIRA | ¬`visto` ∧ `contato` → ATAQUE; ¬`visto` → BUSCA; `atras` → ATAQUE_RE; `flanco` → FLANCO; `centro` → ATAQUE |
| ATAQUE | com `arrancada`, nenhuma regra de saída: o robô segue reto até `contato`, `confirmado`, 2 s ou a borda (regra 3), e só então valem as regras abaixo; `desviou` → RASTREIO, com contrapulso; `empurra` ∧ ¬`visto` ∧ `livre` → RECUO (com `largada`, BUSCA, parado); ¬`visto` ∧ ¬`contato` ∧ ¬`empurra` ∧ ¬`segura` → BUSCA; `aberto` → MIRA |
| FLANCO | na abertura até a linha (curva, reta, freio, giro para o centro e varredura, fases internas): `contato`, fora do freio, → ATAQUE; `alinhado` → ATAQUE, reto e com tudo; `tempo` do giro e da varredura (3 s) → MIRA com `visto`; `varrido`, ou `tempo` sem `visto` → GIRO_BORDA, de volta com a frente para o centro do dojô, ou S(σ) direto com a frente a até 15° dele; a BUSCA seguinte fica 1,5 s sem ir até a caixa do mapa (`FLANCO_SEM_CAIXA_MS`); no arco do meio da luta: ¬`visto` ∧ ¬`caixa` → BUSCA; (`fecha` ∨ `tempo`) ∧ `centro` → ATAQUE; `fecha` ∨ `tempo` → MIRA |
| LEQUE | `contato` ∨ ToF colado na frente ∨ medida de sensor a até 8 cm, a até 30° da frente → ATAQUE; `chegou` ∧ `centro` → ATAQUE; `chegou` → LEQUE, com freio e giro parado até o oponente; `fim` depois de `chegou` → ATAQUE; (`fecha` ∨ `tempo`) ∧ `adiante` ∧ `centro` → ATAQUE; (`fecha` ∨ `tempo`) ∧ `adiante` → MIRA; `fecha` ∨ `tempo` → BUSCA (sem saída para o ATAQUE_RE desde 10/11: o oponente sempre larga na frente) |
| ATAQUE_RE | ¬`visto` ∧ `atras` falso há mais de 0,4 s ∧ ¬`empurra` → BUSCA; `visto` ∧ `saiu` → MIRA |
| DESTRAVA | `tempo` ∧ `visto` → D(σ); `tempo` → BUSCA |
| RECUO | trás no branco → GIRO_BORDA; `atras` ∧ frente fora do branco há 10 ms → ATAQUE_RE; `fim` → GIRO_BORDA |
| AVANCO_BORDA | com a traseira no branco: frente no branco → GIRO_BORDA; `fim` → S(σ). Na saída para dentro (fase interna): `visto` → D(σ); `contato` → ATAQUE; `fim` ∨ `tempo` → BUSCA |
| SAIDA_LATERAL | `fim` → GIRO_BORDA; frente no branco com o lado limpo → RECUO |
| GIRO_BORDA | `visto` → D(σ); `fim` ∨ `tempo` → S(σ) |
| RASTREIO | `contato` ∨ ToF colado na frente → ATAQUE; `atras` → ATAQUE_RE; ¬`visto` ∧ ¬`caixa` → BUSCA; ¬`visto` → RASTREIO, girando parado para a caixa; `flanco` → FLANCO; `travou` → ATAQUE |
| DESLIGADO | nenhuma: δ(DESLIGADO, σ) = DESLIGADO |

Na CONTAGEM, na DESTRAVA e no fim da manobra, o firmware passa pela BUSCA na mesma volta, sem comando nos motores, e o terminal mostra as duas linhas (`CONTAGEM -> BUSCA` e `BUSCA -> MIRA`, por exemplo). Na largada do Rush, o oponente visto durante a contagem, que o rastreador já tem, vale logo na primeira volta da BUSCA, uns 1 ms depois da largada: com ele em `adiante`, a linha `CONTAGEM -> BUSCA` é seguida de `BUSCA -> MIRA` ou `BUSCA -> ATAQUE`.

### q₀ e F

q₀ = ESPERA: o robô liga parado, com os motores desligados antes de qualquer outro módulo. F = {DESLIGADO}: na definição formal F é um conjunto, porque um AFD pode ter mais de um estado final, e aqui ele tem um só, o robô desligado. Cada execução começa em ESPERA, logo depois de ligar o módulo da lógica, e termina em DESLIGADO, quando o módulo é desligado. A volta à ESPERA, pelo botão de início ou pelo `stop`, encerra só a luta, e o robô fica pronto para outra contagem; por isso o estado final é diferente do inicial. Uma sequência de símbolos (uma execução, um símbolo por volta) é aceita quando leva M ao DESLIGADO.

### O que fica dentro dos estados

As fases internas (os pulsos da varredura na BUSCA, a varredura parada da largada do Rush, as pernas do zigue-zague no LEQUE, a curva, a reta, o freio, o giro e a varredura da abertura do Flank no FLANCO, a ré, a curva e a saída da manobra recua no ATAQUE e a curva de ré do RECUO) fazem parte da ação do estado e não mudam q. Os tempos entram em Σ pelas condições `tempo`, `fim`, `contato`, `empurra`, `caixa`, `livre`, `segura` e `aberto`, e a estratégia, travada no start pela chave DIP, entra pelas condições `flanco` e `leque` e pelas que só existem numa estratégia (`procura`, `arrancada` e `confirmado` na Rush; `alinhado` e `varrido` na Flank). Com isso a escolha do próximo estado depende só de q e de σ, como pede um AFD.

### Diagrama

```mermaid
stateDiagram-v2
    [*] --> ESPERA
    ESPERA --> DESLIGADO: desliga (em qualquer estado)
    DESLIGADO --> [*]
    ESPERA --> CONTAGEM: bot ou go
    CONTAGEM --> ESPERA: bot ou stop
    CONTAGEM --> BUSCA: tempo (5 s), na Rush com procura (largada pela frente)
    CONTAGEM --> FLANCO: tempo no Flank (até a linha)
    CONTAGEM --> LEQUE: tempo no Fan out (zigue-zague)
    state "D(σ): ATAQUE_RE, FLANCO, ATAQUE ou MIRA" as D
    BUSCA --> D: visto ou atras, sem procura
    BUSCA --> ATAQUE: procura com contato, ou com adiante e centro
    BUSCA --> MIRA: procura com adiante
    MIRA --> ATAQUE: centro, ou contato sem visto
    MIRA --> ATAQUE_RE: atras
    MIRA --> FLANCO: flanco
    MIRA --> BUSCA: sem visto
    MIRA --> DESTRAVA: preso
    ATAQUE --> MIRA: aberto
    ATAQUE --> BUSCA: sem visto, contato, empurra e segura
    ATAQUE --> D: manobra
    ATAQUE --> RECUO: empurra, sem visto e livre
    FLANCO --> ATAQUE: contato, alinhado, ou fecha ou tempo com centro
    FLANCO --> MIRA: fecha ou tempo
    FLANCO --> BUSCA: sem visto e sem caixa
    FLANCO --> GIRO_BORDA: varrido, ou tempo sem visto (frente de volta para o centro)
    FLANCO --> AVANCO_BORDA: varrido ou tempo sem visto, frente a até 15° do centro (saída para dentro)
    LEQUE --> ATAQUE: contato, medida a até 8 cm na frente, chegou e centro, fim depois de chegou, ou fecha ou tempo com adiante e centro
    LEQUE --> LEQUE: chegou (freio e giro parado até o oponente)
    LEQUE --> MIRA: fecha ou tempo, com adiante
    LEQUE --> BUSCA: fecha ou tempo, sem adiante
    ATAQUE_RE --> MIRA: saiu
    ATAQUE_RE --> BUSCA: sem visto, sem atras por 0,4 s e sem empurra
    DESTRAVA --> D: tempo e visto
    DESTRAVA --> BUSCA: tempo
    BUSCA --> RECUO: β_F
    BUSCA --> AVANCO_BORDA: β_T
    BUSCA --> SAIDA_LATERAL: β_L
    BUSCA --> GIRO_BORDA: β_X
    RECUO --> GIRO_BORDA: trás no branco ou fim
    RECUO --> ATAQUE_RE: atras com a frente limpa
    AVANCO_BORDA --> GIRO_BORDA: frente no branco
    AVANCO_BORDA --> AVANCO_BORDA: fim com a traseira limpa (saída para dentro)
    AVANCO_BORDA --> BUSCA: fim da saída para dentro
    AVANCO_BORDA --> D: visto na saída para dentro
    AVANCO_BORDA --> ATAQUE: contato na saída para dentro
    AVANCO_BORDA --> RECUO: β_F na saída para dentro
    SAIDA_LATERAL --> GIRO_BORDA: fim
    SAIDA_LATERAL --> RECUO: frente no branco
    GIRO_BORDA --> D: visto
    GIRO_BORDA --> AVANCO_BORDA: fim ou tempo (saída para dentro)
```

A caixa D(σ) não é um estado de Q: ela representa a função de decisão e leva a um dos quatro estados da lista. O diagrama mostra a borda saindo só da BUSCA, para não poluir: a regra 3 vale igual na MIRA, no ATAQUE, no FLANCO, no ATAQUE_RE, na DESTRAVA, no LEQUE e no GIRO_BORDA (este, só com β_F ou β_T), e as regras 1 e 2 (`bot`, `stop` e `go`) valem em todos os estados de luta. A seta `desliga` sai só da ESPERA, também para não poluir, mas vale em qualquer estado.

Os testes de unidade (`teste/unidade/teste_estados.cpp`, no `dev`) conferem as regras estado por estado, com `P` montada à mão.

Com `rastreio` (DIP 4), em qualquer estratégia, R(q) troca o destino MIRA, e o destino ATAQUE longe e sem contato, pelo RASTREIO. O diagrama abaixo mostra só as transições que mudam:

```mermaid
stateDiagram-v2
    BUSCA --> RASTREIO: visto (no lugar da MIRA e do ATAQUE de longe)
    GIRO_BORDA --> RASTREIO: visto (idem)
    AVANCO_BORDA --> RASTREIO: visto na saída para dentro (idem)
    BUSCA --> ATAQUE: centro e perto, ou contato
    RASTREIO --> ATAQUE: travou, ou contato
    ATAQUE --> RASTREIO: desviou (contrapulso), ou aberto
    FLANCO --> RASTREIO: fecha ou tempo (no lugar da MIRA)
    ATAQUE_RE --> RASTREIO: saiu
    RASTREIO --> ATAQUE_RE: atras
    RASTREIO --> FLANCO: flanco
    RASTREIO --> BUSCA: sem visto e sem caixa
    RASTREIO --> DESTRAVA: preso
```


### As três estratégias como autômatos

A chave DIP escolhe a estratégia antes da contagem, e ela fica travada até o fim da luta. Cada estratégia é, então, um autômato finito determinístico próprio, tirado de M: o mesmo alfabeto Σ, a mesma função de transição δ restrita aos estados que a estratégia alcança, o mesmo estado inicial e os mesmos estados finais. Na Rush, as condições `flanco` e `leque` são sempre falsas; na Flank, só `leque`; na Fan out, só `flanco`. Fora da Rush, `procura`, `arrancada` e `confirmado` são sempre falsas; fora da Flank, `alinhado` e `varrido`; `chegou` só na Fan out (no LEQUE); e `adiante` só vale na Rush (na `procura`) e na Fan out (no LEQUE). Os estados da borda (RECUO, GIRO_BORDA, AVANCO_BORDA e SAIDA_LATERAL), a DESTRAVA e a trava da largada são iguais nas três.

| Estratégia | Chave DIP | Quíntupla | Q da estratégia | Diferença na chegada ao oponente |
|---|---|---|---|---|
| Rush | nenhuma ou DIP 1 | M_R = (Σ, Q_R, δ_R, ESPERA, {DESLIGADO}) | Q_R = Q − {FLANCO, LEQUE, RASTREIO}, 12 estados | na largada (`procura`, `RUSH_FRENTE 1`), BUSCA com a varredura parada de 60° para cada lado da linha de largada até achar o oponente na metade da frente dela (`adiante`: leitura de trás nunca vira giro para trás) ou o contato; depois, mira (ajuste leve de alinhamento) e ataque reto com tudo, com a frente sempre no oponente; sem achar em 8 s, a BUSCA normal assume |
| Flank | DIP 2 | M_F = (Σ, Q_F, δ_F, ESPERA, {DESLIGADO}) | Q_F = Q − {LEQUE, RASTREIO}, 13 estados | na largada, curva de 70° para a esquerda e reta até a linha, freio, giro para dentro até ficar de frente para o centro, varredura de 60° para cada lado (`alinhado` leva ao ataque reto no oponente achado; sem achar, `varrido`); só depois de chegar na borda o robô vai atrás do oponente, e depois da abertura (`FLANCO_DIRETO`) o oponente visto leva à mira e ao ataque reto; o arco mirando 25° ao lado do oponente só volta no meio da luta, depois do primeiro contato |
| Fan out | DIP 3 | M_Z = (Σ, Q_Z, δ_Z, ESPERA, {DESLIGADO}) | Q_Z = Q − {FLANCO, RASTREIO}, 13 estados | na largada, zigue-zague aberto (LEQUE) em volta da linha de largada, que aponta para o oponente seguido e volta a apontar para ele no fim de cada perna: 4 pernas sem oponente (meia perna de uns 16 cm a 60° da linha e, depois, pernas inteiras de uns 32 cm), sem limite de pernas com ele até ficar a 15 cm (`chegou`), quando o robô freia, gira parado até ficar de frente para ele e ataca reto; só o contato, um ToF colado ou uma medida a até 8 cm na frente encerram antes, e no fim de um zigue-zague sem `chegou` só o oponente na frente da linha (`adiante`) leva à mira, como na Rush |

Em cada uma, δ é a tabela da seção anterior com as condições falsas da estratégia: na Rush e na Fan out, D(σ) só leva a ATAQUE_RE, ATAQUE ou MIRA; na Flank, também a FLANCO. Na Fan out, o LEQUE só entra pela CONTAGEM. Com a DIP 4 do rastreio, cada uma ganha o RASTREIO (Q_R com 13 estados, Q_F e Q_Z com 14) e R(q) em toda regra. A manobra 6 (recua), que tira o robô do empurrão travado, roda dentro do ATAQUE nas três, e o fim dela passa por D(σ), como mostram as setas `manobra` (nos diagramas, D(σ) aparece pela MIRA, o caso mais comum). Os diagramas abaixo mostram o núcleo de luta de cada estratégia com os valores de fábrica (a arrancada do Rush, desligada, fica de fora: com `RUSH_ARRANCADA 1`, a CONTAGEM da Rush leva ao ATAQUE com `arrancada`). A caixa "Fuga da borda" junta os quatro estados da borda, que entram por B(σ) de qualquer estado de luta fora da fuga e terminam em BUSCA, em D(σ) com o oponente visto, no ATAQUE com o contato da saída para dentro, no ATAQUE_RE com `atras`; `bot` e `stop` levam qualquer estado à ESPERA.

**Rush (M_R)**

```mermaid
stateDiagram-v2
    [*] --> ESPERA
    ESPERA --> DESLIGADO: desliga (em qualquer estado)
    DESLIGADO --> [*]
    ESPERA --> CONTAGEM: bot ou go
    CONTAGEM --> ESPERA: bot ou stop
    CONTAGEM --> BUSCA: tempo, com procura (largada pela frente)
    BUSCA --> BUSCA: procura, varredura parada de 60° para cada lado, até adiante, contato ou 8 s
    BUSCA --> ATAQUE: procura com contato, ou com adiante e centro
    BUSCA --> MIRA: procura com adiante
    BUSCA --> ATAQUE: centro, sem procura
    BUSCA --> MIRA: visto, sem procura
    BUSCA --> ATAQUE_RE: atras, sem procura
    MIRA --> ATAQUE: centro, ou contato sem visto
    MIRA --> ATAQUE_RE: atras
    MIRA --> DESTRAVA: preso
    MIRA --> BUSCA: sem visto
    ATAQUE --> MIRA: aberto
    ATAQUE --> BUSCA: sem visto, contato, empurra e segura
    ATAQUE --> MIRA: manobra (recua), com visto
    ATAQUE --> BUSCA: manobra (recua), sem visto
    ATAQUE_RE --> MIRA: saiu
    ATAQUE_RE --> BUSCA: sem visto, sem atras por 0,4 s e sem empurra
    DESTRAVA --> MIRA: tempo e visto
    DESTRAVA --> BUSCA: tempo
    state "Fuga da borda" as BORDA
    BUSCA --> BORDA: borda (encerra a procura)
    ATAQUE --> BORDA: borda, ou empurra sem visto e livre
    BORDA --> BUSCA: fim
    BORDA --> MIRA: visto (D(σ))
    BORDA --> ATAQUE_RE: atras
    BORDA --> ATAQUE: centro ou contato
```

**Flank (M_F)**

```mermaid
stateDiagram-v2
    [*] --> ESPERA
    ESPERA --> DESLIGADO: desliga (em qualquer estado)
    DESLIGADO --> [*]
    ESPERA --> CONTAGEM: bot ou go
    CONTAGEM --> ESPERA: bot ou stop
    CONTAGEM --> FLANCO: tempo (curva de 70° para a esquerda e reta até a linha)
    FLANCO --> FLANCO: linha da frente, freio, giro para dentro até o centro e varredura de 60° para cada lado
    FLANCO --> ATAQUE: contato, ou alinhado (ataque reto com tudo)
    FLANCO --> BORDA: giro da linha sem achar (tempo ou varrido), frente de volta para o centro e saída para dentro
    BUSCA --> FLANCO: flanco (só depois do primeiro contato)
    BUSCA --> ATAQUE: centro
    BUSCA --> MIRA: visto
    BUSCA --> ATAQUE_RE: atras
    MIRA --> FLANCO: flanco (só depois do primeiro contato)
    MIRA --> ATAQUE: centro, ou contato sem visto
    MIRA --> ATAQUE_RE: atras
    MIRA --> DESTRAVA: preso
    MIRA --> BUSCA: sem visto
    FLANCO --> ATAQUE: fecha ou tempo, com centro
    FLANCO --> MIRA: fecha ou tempo (na linha, tempo de 3 s com visto)
    FLANCO --> BUSCA: sem visto e sem caixa (arco do meio da luta)
    ATAQUE --> MIRA: aberto
    ATAQUE --> BUSCA: sem visto, contato, empurra e segura
    ATAQUE --> MIRA: manobra (recua), com visto
    ATAQUE --> BUSCA: manobra (recua), sem visto
    ATAQUE_RE --> MIRA: saiu
    ATAQUE_RE --> BUSCA: sem visto, sem atras por 0,4 s e sem empurra
    DESTRAVA --> MIRA: tempo e visto
    DESTRAVA --> BUSCA: tempo
    state "Fuga da borda" as BORDA
    BUSCA --> BORDA: borda
    FLANCO --> BORDA: borda
    ATAQUE --> BORDA: borda, ou empurra sem visto e livre
    BORDA --> BUSCA: fim
    BORDA --> MIRA: visto (D(σ))
    BORDA --> ATAQUE_RE: atras
    BORDA --> ATAQUE: centro ou contato
```

**Fan out (M_Z)**

```mermaid
stateDiagram-v2
    [*] --> ESPERA
    ESPERA --> DESLIGADO: desliga (em qualquer estado)
    DESLIGADO --> [*]
    ESPERA --> CONTAGEM: bot ou go
    CONTAGEM --> ESPERA: bot ou stop
    CONTAGEM --> LEQUE: tempo e leque (zigue-zague de largada)
    BUSCA --> MIRA: visto
    BUSCA --> ATAQUE: visto e centro
    BUSCA --> ATAQUE_RE: atras
    MIRA --> ATAQUE: centro, ou contato sem visto
    MIRA --> ATAQUE_RE: atras
    MIRA --> DESTRAVA: preso
    MIRA --> BUSCA: sem visto
    LEQUE --> ATAQUE: contato, medida a até 8 cm na frente, chegou e centro, fim depois de chegou, ou fecha ou tempo com adiante e centro
    LEQUE --> LEQUE: chegou (freio e giro parado até o oponente)
    LEQUE --> MIRA: fecha ou tempo, com adiante
    LEQUE --> BUSCA: fecha ou tempo, sem adiante
    ATAQUE --> MIRA: aberto
    ATAQUE --> BUSCA: sem visto, contato, empurra e segura
    ATAQUE --> MIRA: manobra (recua), com visto
    ATAQUE --> BUSCA: manobra (recua), sem visto
    ATAQUE_RE --> MIRA: saiu
    ATAQUE_RE --> BUSCA: sem visto, sem atras por 0,4 s e sem empurra
    DESTRAVA --> MIRA: tempo e visto
    DESTRAVA --> BUSCA: tempo
    state "Fuga da borda" as BORDA
    BUSCA --> BORDA: borda
    LEQUE --> BORDA: borda
    ATAQUE --> BORDA: borda, ou empurra sem visto e livre
    BORDA --> BUSCA: fim
    BORDA --> MIRA: visto (D(σ))
    BORDA --> ATAQUE_RE: atras
    BORDA --> ATAQUE: centro ou contato
```

Na Fan out sem o oponente à vista, a BUSCA também é diferente: a varredura de 100° para cada lado é mais rápida (260 graus/s) e o robô avança a 140 mm/s enquanto gira, mas isso é ação do estado BUSCA e não muda as transições. Na Rush, a BUSCA da largada pela frente (`procura`) também é só ação do estado, mas a condição `procura` entra em δ: a varredura parada de 60° para cada lado, sem andar, dura até o oponente aparecer em `adiante` (a até 90° da linha de largada), o contato ou 8 s; sem achar, a BUSCA normal assume, com a varredura de 100°.

### Busca, ataque e caixa do rastreador

Na BUSCA, com a caixa do rastreador ainda no mapa (oponente que sumiu dos sensores há pouco), o robô vai até ela em curva, com o giro proporcional ao ângulo, como na mira; antes o giro era cheio, e o atraso do rastreador fazia o robô passar da caixa para um lado e para o outro. Sem caixa e longe do centro do dojô (com a localização confiável), o robô volta para o meio procurando no caminho. Sem pista nenhuma, ele varre com os sensores da frente, que enxergam mais longe, 100° para cada lado da frente de quando a busca começou, primeiro para o lado em que o mapa acha o oponente mais provável, e avança uns 12 cm depois de cada ida e volta; depois de 3 pontas para cada lado sem achar nada, dá uma volta inteira no eixo, para os sensores da frente passarem pelas costas, onde o par de trás só vê até 22 cm (`BUSCA_PONTAS_VOLTA`). Os ângulos da varredura saem do modelo das rodas: se o robô gira menos que o modelo (o pneu arrasta de lado no giro), a varredura fica curta, e o comando `giro` corrige (abaixo). Durante um dia (30/10, PR #114) essa varredura ficou centrada no centro do dojô pela localização, e o robô virava para longe do oponente que tinha acabado de sumir dos sensores. Depois de encostar no oponente, o ataque continua empurrando reto até a borda, mesmo sem ver o oponente por até 1,5 s; o Flank só volta a flanquear depois de 4 s sem contato. Antes do contato, desde 05/11, uma falha curta dos ToF também não vira giro: com o oponente visto na frente há até 250 ms (`ATAQUE_SEGURA_MS`), o ataque segue reto, e o oponente fora do centro só leva à mira depois de 80 ms seguidos (`ATAQUE_ABERTO_MS`), ou na hora acima de 35°. Nesses 250 ms o robô anda uns 12 cm, e um adversário de 1 kg com 15 cm de lado, saindo do repouso, desvia menos que a largura da frente. Entre 30 e 31/10 o empurrão às cegas seguia a caixa do rastreador e acabava com ela a mais de 30°, e no robô isso virou toquinho, porque a caixa pula com o oponente colado. O empurrão às cegas acaba quando os ToF da frente medem "nada no alcance" por 90 ms (`FRENTE_LIVRE_MS`, 05/11), mesmo com o contato ainda segurado: o oponente saiu da frente, quase sempre porque caiu do dojô, e o robô faz o recuo da borda (na trava da largada, só para). No robô, em 05/11, com o oponente na borda oposta, o robô empurrou, o oponente caiu e o robô saiu junto. O código nunca ignora a borda, nem no empurrão; com a frente levantada pela rampa do oponente, os sensores de linha, a 35 mm da ponta da rampa, podem passar pela faixa sem ler o branco, e depois dela só existe o vazio. Com os sensores de linha da frente lendo preto durante o contato e por 0,3 s depois dele, o robô caía em empurrões até a borda oposta; com a frente livre, isso não acontece quando o oponente caído some dos ToF. Quando ele continua à vista, a regra não age. Fora do contato (ou do ToF colado na frente), da arrancada do Rush (desligada de fábrica), do giro da linha do Flank (até 8°) e do zigue-zague do Fan out com o oponente a até 8 cm, o ataque só acontece com o sensor central vendo o oponente centrado (até 7°), como recomenda o Blackbook [DEDE, s.d.]. Na largada do Rush pela frente, a mira acerta a frente no oponente até o sensor central ver o oponente centrado, e só então vem o ataque reto.

## Arquitetura e código

A máquina de estados só conhece a struct `P` (percepção). Os módulos de sensores escrevem em `P`, a estratégia lê `P` e manda nos motores, e o debug e a telemetria mostram tudo. Com essa separação, um sensor novo entra sem mexer na estratégia, e a estratégia pode ser testada com `P` preenchida à mão.

```mermaid
flowchart LR
    subgraph N0["núcleo 0"]
        OPO["oponente.cpp<br/>leitura dos ToF"] <--> RAS["rastreador.cpp<br/>filtro bayesiano"]
    end
    TOF["5 ou 7 x VL53L0X<br/>I2C e XSHUT"] --> OPO
    TCRT["4 x TCRT5000<br/>ADC1"] --> BOR["borda.cpp<br/>limiar e confirmação"]
    DIP["chave DIP"] --> CHA["chave.cpp<br/>estratégia, rastreio e perfil"]
    BOT["botão de start"] --> PER
    OPO --> PER["percepcao.cpp<br/>struct P e rumo"]
    BOR --> PER
    PER <--> ARE["arena.cpp<br/>centro do dojô"]
    ARE -. "hipóteses do centro" .-> OPO
    CHA --> EST
    PER --> EST["estados.cpp<br/>máquina de estados"]
    RAS -. "caixa do oponente" .-> ANT["antitrava.cpp<br/>empurrão travado"]
    ANT --> EST
    EST --> CIN["cinematica.cpp<br/>v e w para cada roda"]
    CIN --> MOT["motores.cpp<br/>ponte H"]
    CIN -. "giro e avanço estimados" .-> RAS
    CIN -. "giro e avanço estimados" .-> ARE
    PER --> DEB["debug.cpp<br/>comandos e stream"]
    DEB --> TEL["telemetria.cpp<br/>Log pela USB e pelo WiFi"]
    TEL --> USB["Monitor Serial"]
    TEL --> PAI["painel_sumo.html"]
    PAI -- "comandos pela USB ou pelo WiFi" --> TEL
```

Nenhum módulo usa `delay()` dentro do loop. Cada volta chama `percepcao_atualiza()` (chave, oponente, rumo, borda, localização e montagem de `P`), `estados_passo()` (decisão, cinemática e motores), `percepcao_manutencao()` (nova tentativa completa nos ToF que caíram, em ESPERA; na luta, a tarefa dos sensores religa um por vez, `TOF_RETRY_LUTA_MS`), `telemetria_passo()` (Wi-Fi) e `debug_passo()` (comandos e dados para o painel). No núcleo 0, uma tarefa do FreeRTOS lê os ToF, descarta as leituras de fora do dojô e roda o rastreador; no núcleo 1, o loop lê a borda a cada volta, roda a localização, decide o estado e comanda os motores, então a reação à borda nunca espera um sensor I2C nem o rastreador. Os dois núcleos trocam dados com travas (o barramento I2C, o mapa do rastreador e a cópia da estimativa do oponente), para um nunca ler um dado pela metade enquanto o outro escreve, e o boot mostra a divisão no terminal (`# ToF e rastreador no nucleo 0, loop no nucleo 1`). O rádio, com `USAR_WIFI 1`, também roda no núcleo 0; ele desliga sempre no aperto do botão de início (`WIFI_NA_LUTA 0`), e na luta o núcleo 0 fica só com os sensores. O referencial é o mesmo em todo o código: origem no centro de giro do robô, x para a frente, y para a esquerda e ângulo positivo para a esquerda, então o ângulo do oponente já é o quanto o robô precisa girar.

Depois da v2.2.0 (10/11), a tarefa dos sensores passou a gastar menos tempo por ciclo, com as mesmas contas do mapa. O limite do dojô nas 120 direções do mapa sai de uma função só (`arena_limites`), que calcula a raiz apenas para a hipótese que pode mudar o limite: 1,2 raiz por direção em média, contra 64 antes, e o ESP32 calcula a raiz em software. O giro da busca só é calculado nos passos em que o rumo está em procurar, e o mapa comprimido do painel só é montado enquanto alguém pede. Com a ordem de leitura e o passo da v2.2.0 (`TOF_LE_FRENTE_NO_FIM 0` e `TOF_PASSO_ESPERA_MS 0`), o comportamento volta ao da v2.2.0. De fábrica, a ordem nova lê os sensores da frente por último em cada passada, e o passo do mapa sai logo depois da medida do sensor central: essa medida chegava ao passo lida 10 ms antes, em média (16 ms no perfil escuro), e passou a chegar no mesmo milissegundo. A 100 kHz, a leitura de uma medida ocupa o barramento por uns 2,4 ms (conta pelos bytes da transação), e o comando `i2c 400` liga o modo rápido do barramento depois de um teste de leitura em todos os sensores. O comando `tempo` mostra os tempos medidos no próprio robô, parado e na última luta. O robô com essa versão foi testado pela equipe em 10/11 e funcionou bem; os números do `tempo` no robô não estão registrados aqui, e a conta do ganho no ESP32 (uns 4 ms a menos por passo do mapa com a localização em uso) vem do código gerado pelo compilador, e a medida no robô é quem confirma.

### Arquivos do firmware

Todos ficam em `firmware/sumo_esp32/`, sem subpastas, porque a Arduino IDE só mostra como abas os arquivos da pasta do sketch e só compila, além dela, a subpasta `src/`.

| Arquivo | Papel |
|---|---|
| `sumo_esp32.ino` | `setup()` (motores primeiro, para o robô nascer parado; opções da NVS antes de qualquer módulo) e `loop()` |
| `config.h` | pinos, posição dos sensores (`TOF_TABELA[]` e `BORDA[]`), limiares, velocidades, tempos e a struct `Ajustes`; `TOF[i]` é a tabela na ordem da escolha em uso (`tof_em_uso()`) |
| `percepcao.h` / `.cpp` | struct `P` (oponente, rumo, borda, localização, saúde e start), rumo e botão de início |
| `botao.h` | filtro do botão de início (60 ms seguidos para largar e 250 ms para parar, só depois de visto solto desde o boot) e o aperto guardado durante o boot |
| `oponente.h` / `.cpp` | VL53L0X: endereços pelo XSHUT, leitura contínua no núcleo 0, calibração, mediana de 3, alcance, filtro de leitura falsa, descarte de fora do dojô, `fundo` e `tofcal` |
| `rastreador.h` / `.cpp` | filtro bayesiano em grade polar (120 direções de 3° por anéis de 20 mm) para um oponente quadrado de 15,2 cm [THRUN; BURGARD; FOX, 2005], com informação negativa dos sensores que não veem nada, probabilidade de existir oponente e o giro de busca que leva os cones aos pontos cegos |
| `arena.h` / `.cpp` | localização no dojô por filtro de partículas |
| `chave.h` / `.cpp` | chave DIP com filtro de 30 ms: estratégia (DIP 1 a 3) e rastreio ou perfil escuro (DIP 4, conforme `DIP4_FUNCAO`) |
| `borda.h` / `.cpp` | TCRT5000 pela saída analógica, limiar e confirmação por tempo [DEDE, s.d.] |
| `estados.h` / `.cpp` | máquina de estados (o autômato da seção [Máquina de estados](#máquina-de-estados)), testes `mov` e `pwm`, alinhamento e contagem de 5 s |
| `antitrava.h` / `.cpp` | empurrão travado pela caixa do rastreador e manobras (experimental) |
| `motores.h` / `.cpp` | ponte H HW-956, PWM do LEDC a 1 kHz no próprio pino IN, configurado uma vez só (o `analogWrite` do core 2.x zera o contador a cada chamada) |
| `cinematica.h` / `.cpp` | cinemática das rodas, modelo do motor, velocidade estimada e modelo térmico |
| `ajustes.h` / `.cpp` | opções do painel gravadas na NVS (namespace `ajustes`) |
| `telemetria.h` / `.cpp` | objeto `Log` (linhas inteiras, dados descartados quando o buffer enche) e, com `USAR_WIFI 1`, a rede, o servidor HTTP (`/stream`, `/cmd`, `/ping`, `/` com o painel e `/controle` com o controle remoto) e a gravação pelo Wi-Fi |
| `debug.h` / `.cpp` | comandos, calibrações e stream para o painel |
| `src/painel_gz.h` | painel comprimido que o robô entrega em `http://192.168.4.1` (a página, sem o three.js) e em `/3d.js` (a vista 3D) |

### Protocolo do painel

Cada linha que o firmware manda para o painel começa com uma letra:

| Linha | Conteúdo | Quando |
|---|---|---|
| `G`, `I`, `C` | geometria, status e calibração de cada ToF (a `G` traz no fim a quantidade de ToF em uso; a `C` traz também o fundo, o sinal mínimo e até onde o sensor vê o adversário medido no `tofcal`) | comando `s1`, enviado pelo painel ao conectar |
| `R` | posição, limiar, preto, branco e calibração de cada sensor de borda, e no fim a quantidade de sensores de borda | `s1` e depois de cada calibração |
| `B`, `E`, `K`, `X` | corpo do robô, nomes dos estados, alcance e parâmetros do rastreador | `s1` |
| `F` | chaves e opções em uso: `F,motores,wifi,auto,borda,tof,bancada,radio,linhaLateral,alinhaContagem,wifiLuta,wifiLeve,reservado,tofTras,dip,dip4Funcao` (`dip` −1 segue a chave física) | `s1` e depois de cada `ajuste` |
| `T` | progresso da calibração dos ToF no dojô, gravado no robô: `T,alvo,medida,sensor,p0,p1,...` (alvo −1 = rodada de todos os sensores; medida em curso 0, 1 vazio, 2 perto ou 3 longe, com o sensor dela; em cada sensor, 1, 2 e 4 para o vazio, o perto e o longe feitos, e 8, 16 e 32 para os pulados) | no cabeçalho (`s1`) e no começo e no fim de cada passo do `tofcal` |
| `D` | leituras, oponente, estado, saúde, incerteza, existência e rumo | a cada 20 ms |
| `Q` | borda confirmada, borda crua e mV de cada sensor | a cada 20 ms |
| `A` | estratégia, perfil e chave DIP, localização do dojô (centro e incerteza), aproximação e contato do oponente, leituras descartadas, travamento, manobras DESTRAVA, aquecimento dos motores e, desde 17/11, rastreio da DIP 4 e ataques cortados por ele | a cada 20 ms |
| `M` | mapa de probabilidade comprimido | a cada 250 ms |
| `J` | janela da calibração de pista | a cada 20 ms, só com `calpista on` |
| `Z` | demonstração de alinhamento: fase, erro, tempo restante, pulsos e giro | a cada 100 ms, só com `alinha on` |

O código fonte do painel fica em `painel/painel_src.html`; o `painel/painel_sumo.html` e o `src/painel_gz.h` são gerados a partir dele pelo `python3 ferramentas/gera_painel.py` e conferidos pelo CI.

## Entregas da disciplina

Os relatórios entregues à disciplina, em LaTeX, ficam em [`doc/entregas/`](doc/entregas/README.md), um por pasta, na ordem do cronograma, com a pasta do relatório final no fim. Cada pasta tem a versão final enviada ao professor (`entregue/`, com o `.tex` do Overleaf sem alteração, as figuras e o PDF) e a revisão de 24/11/2026 (`atualizado/`), com o texto, as tabelas e as figuras acertados ao projeto final: o rastreio na DIP 4, a chave com 0000 e 1111, o fim de luta removido, o chassi LAB3-B e a pinagem da montagem final. As figuras sem arquivo de origem (Trello, diagramas SysML e esquemas do Fritzing) ficaram como entregues, com uma nota da revisão sobre o que mudou; os mapas conceituais, os diagramas das máquinas de estados e os desenhos das peças novas do chassi foram refeitos.

| Entrega | Prazo | PDF entregue | PDF atualizado |
|---|---|---|---|
| [Kanban](doc/entregas/01_kanban/) | 13/09 | [Kanban.pdf](doc/entregas/01_kanban/entregue/Kanban.pdf) | [Kanban.pdf](doc/entregas/01_kanban/atualizado/Kanban.pdf) |
| [Análise de requisitos](doc/entregas/02_analise_de_requisitos/) | 20/09 | [AnaliseRequisitos.pdf](doc/entregas/02_analise_de_requisitos/entregue/AnaliseRequisitos.pdf) | [AnaliseRequisitos.pdf](doc/entregas/02_analise_de_requisitos/atualizado/AnaliseRequisitos.pdf) |
| [Mapas conceituais](doc/entregas/03_mapas_conceituais/) | 27/09 | [MapasConceituais_corrigido_1.pdf](doc/entregas/03_mapas_conceituais/entregue/MapasConceituais_corrigido_1.pdf) | [MapasConceituais.pdf](doc/entregas/03_mapas_conceituais/atualizado/MapasConceituais.pdf) |
| [Projeto mecânico](doc/entregas/04_projeto_mecanico/) | 04/10 | [projeto_mecanico.pdf](doc/entregas/04_projeto_mecanico/entregue/projeto_mecanico.pdf) | [projeto_mecanico.pdf](doc/entregas/04_projeto_mecanico/atualizado/projeto_mecanico.pdf) |
| [Projeto elétrico](doc/entregas/05_projeto_eletrico/) | 11/10 | [projeto_eletrico.pdf](doc/entregas/05_projeto_eletrico/entregue/projeto_eletrico.pdf) | [projeto_eletrico.pdf](doc/entregas/05_projeto_eletrico/atualizado/projeto_eletrico.pdf) |
| [Máquinas de estados](doc/entregas/06_maquinas_de_estados/) | 08/11 | [maquinas_de_estado_CORRIGIDO.pdf](doc/entregas/06_maquinas_de_estados/entregue/maquinas_de_estado_CORRIGIDO.pdf) | [maquinas_de_estado.pdf](doc/entregas/06_maquinas_de_estados/atualizado/maquinas_de_estado.pdf) |
| [Relatório final](doc/entregas/07_relatorio_final/) | 01/12 | [relatorio_final.pdf](doc/entregas/07_relatorio_final/relatorio_final.pdf) | |

## Branches e pastas

| Branch | O que tem |
|---|---|
| `main` (padrão) | o projeto final completo: `firmware/`, `painel/`, `cad/`, `doc/` (com as entregas da disciplina), `teste/` (testes no computador e testes do painel no navegador), `ferramentas/` (geradores do painel, dos PDFs e das figuras das entregas), este README e o workflow de compilação |
| `dev` | o mesmo conteúdo da `main`, para o trabalho novo |
| `site` | as páginas do GitHub Pages (cinemática, combate e montagem em 3D), tiradas da `main` em 30/11/2026 e guardadas aqui |
| `estavel/v2.x.0` | uma versão estável do firmware, para voltar a ela (v2.2.0, v2.3.0 e v2.4.0) |

Até 23/11/2026 a `main` tinha só firmware, painel, CAD e documentação, e as pastas `teste/`, `ferramentas/`, `doc/combate/` e `doc/montagem/` ficavam só no `dev`. Desde 24/11 os dois branches têm a mesma árvore, e o `bash ferramentas/publica_main.sh` leva o `dev` inteiro para a `main` (um commit na `main` com a árvore do `dev`). Os pull requests entram sempre com merge commit, então o botão Revert de cada um desfaz só aquela mudança.

```
LAB_III_Grupo_D_UFMG_2026_2/
  README.md              este documento
  firmware/sumo_esp32/   firmware: abrir o sumo_esp32.ino na Arduino IDE (arquivos na seção Arquitetura e código)
  painel/
    painel_sumo.html     painel completo para abrir no computador (gerado)
    painel_src.html      código fonte do painel
    vendor/              three.js r147, OrbitControls e licença MIT
  cad/                   CAD do robô: chassi LAB3-B, peças do STEP de 20/10 e o README com o referencial, as cotas e as contas
  doc/
    img/                 imagens deste README e vistas do CAD com cotas (cad_*.png)
    pdf/                 gabaritos e guias de montagem da bancada
    entregas/            relatórios da disciplina na ordem do cronograma, cada um com a versão entregue e a atualizada (.tex, figuras e PDF)
    combate/, montagem/  dados dos modelos 3D do combate e da montagem
  teste/                 testes no computador e testes do painel (teste/README.md)
  ferramentas/           geradores do painel, dos guias em PDF, das imagens do CAD e das figuras das entregas
  .github/workflows/     compilação do firmware e testes
```

## Equipe

**Grupo D**

| Integrante | Matrícula |
|---|---|
| Ana Amantea Leal Marques Afonso | 2022055599 |
| Felipe Costa Lopes | 2018019648 |
| Luan Borges Teodoro Reis Sena | 2023060510 |
| Nathan Caldeira Silva Ramos | 2020098940 |

O projeto faz parte da disciplina ELE635 Laboratório de Sistemas III, do curso de Engenharia de Sistemas da UFMG, no semestre 2026/2, com o Prof. Gustavo Medeiros Freitas.

## Referências

### Regras da competição e do projeto

PETEE UFMG. **Regulamento da 13. Competição de Robôs Autônomos**: categoria Robô Sumô. Belo Horizonte: Programa de Educação Tutorial da Engenharia Elétrica, Universidade Federal de Minas Gerais, 2026. Disponível em: https://cora.cpdee.ufmg.br. Acesso em: 20 set. 2026.

ROBOCORE. **Regras de Sumô**. São Paulo: RoboCore, [s.d.a]. Documento revisado em 30 jun. 2008. Disponível em: https://robotlabel.wordpress.com/wp-content/uploads/2010/03/robocore__regras_sumo_165.pdf. Acesso em: 20 set. 2026.

FREITAS, Gustavo Medeiros. **ELE635 Laboratório de Sistemas III**: apresentação do curso. Belo Horizonte: Departamento de Engenharia Elétrica, Universidade Federal de Minas Gerais, 2026. Notas de aula.

GRUPO D. **Slides sobre máquinas de estados**: estratégias Rush, Flank e Fan out. Belo Horizonte: UFMG, ELE635 Laboratório de Sistemas III, 2026. Apresentação.

GRUPO D. **LAB_III_Grupo_D_UFMG_2026_2**: firmware, painel, CAD e documentação do robô de sumô autônomo. Belo Horizonte: UFMG, 2026. Disponível em: https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2. Acesso em: 24 nov. 2026.

### Estratégia e robótica

DEDE, Fırat Faris. **Sumo Robot Blackbook**: robot sumo strategies, tactics to win! Istambul: JSumo, [s.d.]. E-book.

THRUN, Sebastian; BURGARD, Wolfram; FOX, Dieter. **Probabilistic Robotics**. Cambridge: MIT Press, 2005.

ROS-CONTROLS. **ros2_controllers**: diff_drive_controller. [S.l.]: ros-controls, [s.d.]. Disponível em: https://github.com/ros-controls/ros2_controllers. Acesso em: 13 out. 2026.

JIMENO, Juan Miguel. **linorobot2_hardware**: firmware for linorobot2 compatible robots. [S.l.]: Linorobot, 2021. Disponível em: https://github.com/linorobot/linorobot2_hardware. Acesso em: 13 out. 2026.

WPILIB. **WPILib**: SimpleMotorFeedforward. [S.l.]: FIRST e WPILib, [s.d.]. Disponível em: https://github.com/wpilibsuite/allwpilib. Acesso em: 13 out. 2026.

### Máquinas de estados e autômatos

MENEZES, Paulo Blauth. **Linguagens formais e autômatos**. 6. ed. Porto Alegre: Bookman, 2011.

ALVIM, Mário S. **Autômatos finitos e não-determinismo**. Belo Horizonte: UFMG, 2021. Slides. Disponível em: https://homepages.dcc.ufmg.br/~msalvim/courses/ftc/Aula1.1_AFDs-AFNs[still].pdf. Acesso em: 17 nov. 2021.

VIEIRA, Newton José. Máquinas de estados finitos. In: **Introdução aos fundamentos da computação**. Belo Horizonte: Thomson, 2002. p. 29.

IBM. **Máquinas de estado**. 2020. Disponível em: https://www.ibm.com/docs/pt-br/rsas/7.5.0?topic=diagrams-state-machines. Acesso em: 16 nov. 2021.

### Componentes, datasheets e bibliotecas

ESPRESSIF SYSTEMS. **ESP32-WROOM-32 datasheet**: versão 3.8. [S.l.]: Espressif Systems, 2026. Disponível em: https://documentation.espressif.com/esp32-wroom-32_datasheet_en.html. Acesso em: 12 out. 2026.

ESPRESSIF SYSTEMS. **Arduino core for the ESP32**. [S.l.]: Espressif Systems, [s.d.a]. Disponível em: https://github.com/espressif/arduino-esp32. Acesso em: 13 out. 2026.

ESPRESSIF SYSTEMS. **Set Flash Voltage**: espefuse, esptool documentation (ESP32). [S.l.]: Espressif Systems, [s.d.b]. Disponível em: https://docs.espressif.com/projects/esptool/en/latest/esp32/espefuse/set-flash-voltage-cmd.html. Acesso em: 14 out. 2026.

STMICROELECTRONICS. **VL53L0X**: time-of-flight ranging sensor. DS11555, revisão 6. Genebra: STMicroelectronics, 2024. Disponível em: https://www.st.com/resource/en/datasheet/vl53l0x.pdf. Acesso em: 12 out. 2026.

STMICROELECTRONICS. **AN4846**: using multiple VL53L0X in a single design. DocID029133, revisão 1. Genebra: STMicroelectronics, 2016. Disponível em: https://www.st.com/resource/en/application_note/an4846-using-multiple-vl53l0x-in-a-single-design-stmicroelectronics.pdf. Acesso em: 12 out. 2026.

STMICROELECTRONICS. **L298**: dual full-bridge driver. Genebra: STMicroelectronics, [s.d.]. Folha de dados.

POLOLU. **VL53L0X library for Arduino**. [S.l.]: Pololu, [s.d.]. Disponível em: https://github.com/pololu/vl53l0x-arduino. Acesso em: 13 out. 2026.

VISHAY SEMICONDUCTORS. **TCRT5000, TCRT5000L**: reflective optical sensor with transistor output. Documento 83760, revisão 1.7. [S.l.]: Vishay, 2009. Disponível em: https://www.vishay.com/docs/83760/tcrt5000.pdf. Acesso em: 12 out. 2026.

TEXAS INSTRUMENTS. **TPS63070**: 2-V to 16-V buck-boost converter with 3.6-A switch current. SLVSC58B, revisão B. Dallas: Texas Instruments, 2019. Disponível em: https://www.ti.com/lit/ds/symlink/tps63070.pdf. Acesso em: 12 out. 2026.

RCDRONE. **JGB37-520 DC gear motor**: tabela de especificações. [S.l.]: RCDrone, [s.d.]. Disponível em: https://rcdrone.top/products/jgb37-520-dc-gear-motor. Acesso em: 13 out. 2026.

ROBOCORE. **Pneus S20 32 mm para roda StickyMAX (par)**. São Paulo: RoboCore, [s.d.b]. Disponível em: https://www.robocore.net/pneus-s20-32mm-para-roda-stickymax-par. Acesso em: 13 out. 2026.

PRUSA RESEARCH. **PrusaSlicer**: versão 2.7.2. Praga: Prusa Research, 2024. Disponível em: https://github.com/prusa3d/PrusaSlicer. Acesso em: 4 out. 2026.

THREE.JS. **three.js r147**. [S.l.]: three.js authors, 2022. Disponível em: https://github.com/mrdoob/three.js. Acesso em: 13 out. 2026.

### Desenho técnico, modelagem e gestão do projeto

ASSOCIAÇÃO BRASILEIRA DE NORMAS TÉCNICAS. **NBR 10067**: princípios gerais de representação em desenho técnico. Rio de Janeiro: ABNT, 1995.

ASSOCIAÇÃO BRASILEIRA DE NORMAS TÉCNICAS. **NBR 10126**: cotagem em desenho técnico. Rio de Janeiro: ABNT, 1987.

OBJECT MANAGEMENT GROUP. **OMG Systems Modeling Language (OMG SysML)**, versão 1.6. Milford: OMG, 2019. Disponível em: https://www.omg.org/spec/SysML/1.6. Acesso em: 20 set. 2026.

SCHWABER, Ken; SUTHERLAND, Jeff. **O Guia do Scrum**. 2020. Disponível em: https://scrumguides.org. Acesso em: 20 set. 2026.

ANDERSON, David J. **Kanban**: successful evolutionary change for your technology business. Sequim: Blue Hole Press, 2010.

NOVAK, Joseph D.; CAÑAS, Alberto J. **The theory underlying concept maps and how to construct and use them**. Pensacola: Florida Institute for Human and Machine Cognition, 2008. Disponível em: https://cmap.ihmc.us/docs/pdf/TheoryUnderlyingConceptMaps.pdf. Acesso em: 27 set. 2026.
