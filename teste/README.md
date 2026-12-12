# Testes e simuladores

Esta pasta guarda os testes do firmware no computador, os simuladores de luta e de combate e os testes do painel no navegador. O firmware entra de verdade em todos eles, sem nenhuma linha mudada: o que muda é o Arduino de mentira em volta. Os números das baterias são de simulação e valem como comparação entre versões do firmware; o dojô de verdade é quem confirma. O [README da raiz](../README.md) explica o robô e o uso.

## Como rodar

Num clone do repositório (`git clone https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2.git`; a `main` e o `dev` têm a mesma árvore desde 24/11/2026):

```
# testes no computador: um g++ por teste, com o Arduino.h de mentira (os comandos de todos estão no job
# "Testes no computador" do .github/workflows/compilacao.yml)
g++ -std=c++11 -Wall -Wextra -Werror -I teste/unidade/stub -I firmware/sumo_esp32 \
  teste/unidade/teste_cinematica.cpp firmware/sumo_esp32/cinematica.cpp -o teste_cinematica && ./teste_cinematica

# lutas simuladas
bash teste/sim/compila.sh
python teste/sim/roda_lutas.py teste/sim/luta --dips 1,2,4 --fora --perfil-pela-cor --sementes 15
teste/sim/luta -s 3 -o errante -c escuro -d 1 -f -v      # uma luta, com o Log do firmware

# combate com o firmware nos dois robôs
bash teste/combate/compila.sh
python teste/combate/bateria.py teste/combate/combate --sementes 30 --csv combate.csv   # --motores 1000,600,319 por padrão
teste/combate/combate -s 7 -a rush -c preto -m 1000 -v   # uma luta, com o Log dos dois firmwares

# painel no navegador (Chromium sem tela)
npm install --no-save --no-package-lock --prefix teste/painel playwright-core@1.56.1
export CHROME_PATH=/caminho/do/chrome                    # o playwright-core não traz navegador
python ferramentas/gera_painel.py                        # gera o painel_sumo.html do painel_src.html
node teste/painel/smoke_wifi.mjs
```

## Testes no computador (`unidade/`)

Cada teste compila os módulos do firmware de que precisa com o g++ e um `Arduino.h` de mentira (`stub/`; o `WiFi.h` de mentira fica em `stub_wifi/`).

| Teste | O que confere |
|---|---|
| `teste_cinematica.cpp` | números do modelo, prioridade para o giro, limitador, PWM de -255 na primeira volta da fuga da borda e giro de recuperação |
| `teste_estados.cpp` | máquina de estados com a cinemática, a localização e a chave: trocas de estado com a borda aparecendo no meio do ataque e do giro, estratégia pela chave, a largada do Rush pela frente (varredura parada de `RUSH_VARRE_DEG` para cada lado da linha de largada sem sair do lugar, leitura de trás que não vira giro, mira e ataque com o oponente visto), a abertura do Flank até a linha (curva para a esquerda com a roda de dentro parada, reta com tudo, ré curta, giro para dentro, varredura e ataque reto no oponente achado), fuga em cada combinação de sensores de borda e o zigue-zague do Fan out (pernas, viradas, saídas e a trava da frente: leitura de trás, desde a contagem, não acaba com o zigue-zague, não vira mira nem ataque de ré, e o robô nunca anda de ré nele), o rastreio sem vaivém (ângulo filtrado, histerese no giro e pausa depois de um ataque desfeito: as rodas não trocam de sentido sem parar), a manobra da borda do controle remoto (ré e giro, `stop` no meio), o botão ignorado logo depois do controle remoto andar, o empurrão de ré que segue com tudo depois de encostar (lente de trás cega, oponente escorregando até 55° da traseira, saída só com ele claramente na frente ou com a borda de trás), a tolerância maior com um ToF de trás colado, a contagem contada desde o aperto feito no boot e a volta à luta depois de um reinício por queda de tensão, pânico ou watchdog (até `RETOMA_MAX` vezes, nunca depois de um reinício pelo botão de reset); os testes gerais começam com a largada do Rush pela frente e a abertura do Flank até a linha desligadas (`estados_rush_frente(false)` e `estados_flanco_linha(false)`), e cada bloco liga a sua |
| `teste_autostart.cpp` | modo autônomo: o robô só parte com os sensores prontos, depois do tempo de espera, uma vez por ligada e nunca depois do `stop` |
| `teste_arena.cpp` | localização no dojô nas duas geometrias: erro, coerência da incerteza e descarte (tabela abaixo) |
| `teste_motores.cpp` | duty certo em cada pino IN, com o PWM configurado uma vez só, na API do LEDC dos cores 2.x e 3.x |
| `teste_wifi.cpp` | o `telemetria.cpp` de verdade sobre sockets reais: `/ping`, `/cmd`, `/stream`, rede cheia, envio parcial, rajada de texto com a rede devagar ou cheia (o cabeçalho do `s1` chega inteiro e na ordem, com o `G` do último ToF; até 10/11 ele não chegava), desligamento sem painel, Wi-Fi leve, conexão mantida aberta no `/cmd` e no `/ping` (vários pedidos seguidos no mesmo socket, `r=1` com o sinal, conexão parada mais antiga fechada quando chega um aparelho novo com tudo ocupado), `/stream?c=1` do controle remoto, o alcance maior do controle (15 dBm com ele conectado, de volta a 8,5 dBm sozinho depois de 8 s sem ele), `/controle` entregue em gzip, painel entregue em `/` (gzip inteiro, sem segurar o loop, 503 fora da ESPERA), comandos fora de ordem ou atrasados e a gravação pelo Wi-Fi (só com a partição certa, só em ESPERA, motores parados no começo e no erro) |
| `teste_alinha.cpp` | alinhamento com a máquina de estados de verdade e um mundo mínimo: oponente de lado e atrás (robô parado), oponente dando a volta com o giro limitado, rodas girando demais ou de menos, linha marcando, tempo esgotado, `go` e `stop` |
| `teste_ajustes.cpp` | opções do robô: validação, NVS de mentira, reinício da quantidade de ToF e valor de fábrica, a chave DIP virtual só na RAM (some no reinício, a chave `dip` antiga da NVS é apagada no boot) e o mapa dos fios (`ajuste dipmap`) gravado, validado e mantido no padrão de fábrica |
| `teste_chave.cpp` | chave DIP virtual do painel (`ajuste dip`) no lugar da física: estratégia, rastreio, perfil escuro e conflito, com as duas funções da DIP 4, o mapa dos fios, a escolha do painel descartada quando a chave física muda e o GPIO 33 valendo como a entrada 1 |
| `teste_contagem.cpp` | contagem de 5 s: botão de início na contagem e na luta, giro sem andar, modo autônomo ligado e desligado |
| `teste_vigia.cpp` | dojô vazio, compilado com `-DVIGIA_DOJO_VAZIO=1` (de fábrica a vigia fica desligada): busca normal no começo, vigia parada, saída ao ver o oponente e borda com prioridade |
| `teste_borda.cpp` | limiar da calibração de pista gravado e lido de volta, janelas de mínimo e máximo |
| `teste_botao.cpp` | filtro do botão de início (aperto de verdade, pulsos falsos de até 200 ms que não param a luta, aperto segurado que para, pino preso desde o boot, trepidação, aperto durante o boot guardado e entregue uma vez ao loop) e pinagem do `config.h`: nenhum GPIO com dois usos, sensores de linha no ADC1, botão e chave DIP fora dos GPIO 34 a 39, XSHUT e IN em pinos de saída e nada nos GPIO 0, 1, 3 e 6 a 11 |

O `teste_arena.cpp` roda 150 lutas de um robô de mentira que larga como manda a CoRA, anda até a borda, recua, gira para o centro estimado e repete cinco vezes, com o modelo das rodas certo ou errado em 15%. Com 12 sementes e as duas geometrias (9000 medidas):

| Medida | Resultado |
|---|---|
| Erro do centro depois de 5 toques na borda, mediana | 19 a 23 mm |
| Erro do centro depois de 5 toques, 90% das lutas | 46 a 60 mm |
| Incerteza coerente com o erro (erro abaixo de 2,5 sigma + 2 cm) | 99% a 100% |
| Localização marcada como confiável com erro acima de 10 cm | 1,2% a 4,5% |
| Leitura do oponente a 6 cm da borda descartada como fora | 3 em 9000 (0,03%) |
| Pessoa a 12 cm além da borda descartada | 45% a 51% |

Os três descartes errados aconteceram com o filtro confiante e errado por mais de 30 cm, caso que o motor sem encoder não permite eliminar. O descarte das pessoas não precisa ser completo: o que escapa bate no alcance dos ToF (650 mm na frente, 200 e 220 mm nos lados e atrás), na regra da borda de trás e no rastreador.

## Painel no navegador (`painel/`)

| Arquivo | O que faz |
|---|---|
| `robo_falso.mjs` | robô de mentira que imita `/ping`, `/stream` e `/cmd` do firmware, com o progresso da calibração dos ToF guardado nele (linha `T`), e que pode perder o fim do cabeçalho de propósito |
| `robo_real.cpp` | o `telemetria.cpp` de verdade compilado no computador, que entrega o painel em `http://127.0.0.1:8080/` |
| `smoke_wifi.mjs` | conexão, quadros, comandos em ordem, reconexão, cabeçalho incompleto (a lista de ToF não encolhe e o painel pede o `s1` de novo, no máximo 3 vezes seguidas) e o passo a passo da calibração dos ToF no dojô: vazio, perto e longe, aviso, sensor que não vê o adversário, pular e recomeçar, rodada de um sensor só, continuação depois do refresh da página e da queda do fluxo no meio da medida, e firmware sem a linha `T` |
| `teste_calibracao.mjs` | conta da calibração de pista (pior preto, pior branco, limiar, polaridade, D0, dados de menos), sem navegador |
| `smoke_calibracao.mjs` | assistente da calibração da pista: preto, passes de pares e de um sensor só (a escolha passa sozinha para o próximo sensor sem passe), tabela, histogramas, `bordalim`, D0, cancelar e desconectar |
| `smoke_demo.mjs` | cartões Alinhar com o oponente, Controle remoto (WASD) e Chaves do config.h |
| `smoke_opcoes.mjs` | cartão Opções do robô: cada botão, o reinício do ToF, os avisos do regulamento, o padrão de fábrica e o Wi-Fi leve cortando o stream para uns 10 quadros por segundo |
| `smoke_controle.mjs` | controle remoto do celular (`controle.html` sobre o `robo_falso`): joystick de direção que só gira no lugar, com um pacote a cada 100 ms, gatilhos de frente e ré com a rampa de 70 a 480 mm/s, toque rápido que vira um pulso sem parada atrás, curva com o gatilho e o joystick juntos e freio com os dois gatilhos, PARAR, manobra da borda para os dois lados, modo de batalha e volta para a chave física, Largar segurado por 1 s, joystick travado fora da ESPERA, aviso de sinal fraco e de robô sem resposta (e o aviso sumindo quando ele volta), radar ao vivo (perto de 10 leituras por segundo, um eco por ToF na direção certa, raio tracejado do sensor sem resposta), fluxo preso (radar escurecido com o tempo sem leitura e o fluxo reaberto sozinho), botão de alcance (pedido e estado vindo do robô), nada pulando na tela com as medidas mudando e as telas de iPhone, Android e computador, deitadas e em pé, sem nada fora da tela e com botões de pelo menos 44 px |
| `smoke_estavel.mjs` | painel no celular e no computador: os valores mudando a cada quadro não mexem a altura nem a largura de nenhuma linha, o cabeçalho cabe na tela e a página não rola sozinha |
| `smoke_robo_real.mjs` | o painel entregue pelo `robo_real`: conecta sozinho, recebe o cabeçalho e os quadros, manda comandos e reconecta |

## Lutas simuladas (`sim/`)

O `luta` compila o firmware de verdade (percepção, ToF, rastreador, localização, borda, estados, cinemática e motores) junto com um mundo simulado: física das rodas com atrito e tração, VL53L0X com cone, sinal, ruído e leituras falsas, TCRT5000 com o analógico do preto, do branco e do chão de fora, e um oponente com inteligência própria. Os robôs largam como manda a CoRA, cada um na sua metade, atrás da linha Shikiri e virado para qualquer lado, e a luta dura até alguém sair do dojô ou 90 s. O robô do Grupo D tem as medidas do STEP do projeto mecânico (rampa 118 mm à frente do eixo, traseira 31 mm atrás, 149 mm de largura, 980 g e o centro de massa 26,9 mm à frente do eixo). O `roda_lutas.py` roda as lutas em paralelo, monta a tabela e, com `--exige`, falha com queda própria ou, com `--fantasma-max S`, com mais de S segundos mirando algo fora do dojô numa luta; `--extra` passa opções a cada luta.

| Oponente | Comportamento |
|---|---|
| parado | caixa parada, com os motores desligados e a redução travada |
| pesado | parado, com pneu mais grudento e lâmina melhor |
| rápido | ataca a 1,3 m/s, com motor de alta rotação e pouco torque |
| lento | ataca a 0,2 m/s, com redução alta, muito torque, pneu grudento e lâmina melhor |
| errante | anda sem rumo pelo dojô e ataca só de perto |
| espelho | o mesmo motor, a mesma roda e a mesma lâmina do robô do Grupo D, atacando do mesmo jeito |

| Opção | Efeito |
|---|---|
| `-s N`, `-o TIPO`, `-c COR`, `-d BITS`, `-t S`, `-b V` | semente, oponente (parado, pesado, rapido, lento, errante, toureiro ou espelho), cor (claro, escuro ou furtivo), chave DIP (1, 2 e 4 as estratégias, 8 a DIP 4 do rastreio e 16 o perfil escuro pelo comando), duração do round e tensão da bateria |
| `-f` | pessoas paradas a 60 a 120 cm da borda (a regra da equipe desde 30/10), visíveis para os ToF; até 29/10 ficavam a 12 a 80 cm |
| `-v`, `-a`, `-r ARQ` | Log do firmware, diagnóstico a cada 100 ms (arena e oponente estimados contra os de verdade) e rastro em JSON |
| `-x` | dojô vazio: o oponente some e o round vai até o fim; a linha `vazio:` diz quando a vigia começou, quanto o robô andou e girou nela e se ele caiu (a vigia só existe no simulador compilado com `bash teste/sim/compila.sh teste/sim/luta_vigia -DVIGIA_DOJO_VAZIO=1`, porque de fábrica ela fica desligada; sem isso a linha traz `vigia aos -1.0 s`) |
| `-k S`, `-K` | depois que o oponente cai, a luta segue S segundos com ele parado logo além da borda e visível para os ToF (`-K` esconde); a linha `pos:` traz as fugas da borda, as voltas ao branco no giro, o rumo ao fim de cada giro, o tempo atacando o caído e se o robô caiu ou parou |
| `-w MM[:F]`, `-e NOME`, `-y MM` | leitura firme a MM mm (±8 mm, ou ±`-y`) num sensor (o LE, ou o `-e`) em F das medidas: um fio na frente; `-w 126 -e FE -y 3` imita o FE do robô em 29/10 |
| `-p`, `-W`, `-V` | 3,4 s parado antes do start, aprendizado do `fundo` nesse tempo e o oponente escondido enquanto o robô aprende |
| `-A`, `-C` | calibração no dojô inteira antes da luta (o robô no centro, o `tofcal vazio` com o oponente escondido, e o oponente perto e longe de cada sensor; uma linha `tofcal:` por sensor), ou só o `tofcal vazio` no centro |
| `-1 NOME` | com `-A`: depois da rodada inteira, confere o progresso gravado (linha `tofcal progresso:`), abre uma rodada só do NOME e refaz o vazio só dele, com um chão firme a 126 mm aparecendo no NOME e em outro sensor da frente; a linha `tofcal so:` diz quantas chaves da NVS mudaram no NOME e nos outros sensores (o certo é nenhuma nos outros) |
| `TOF_MUDO=MASC,T0`, `TOF_CAI=MASC,T0,T1` | variáveis de ambiente: os ToF da máscara (bit 0 = LE, bit 6 = TD) param de medir a partir de T0 s respondendo no I2C (chip travado, só volta com o XSHUT), ou saem do I2C de T0 a T1 s; com `-v`, o terminal mostra o religamento |
| `-g F` | chão no cone dos ToF: em F das medidas sem alvo, leitura falsa fraca do chão, com status de fase inválida em 30% delas |
| `-F` | filtro de leitura falsa dos ToF desligado |
| `-R` | modelo medido no robô (29/10): o sinal do ToF sai em MCPS físicos (0,42 MCPS.m² vezes a refletância, dividido pela distância ao quadrado) e o limite do chip decide se há leitura; o adversário escuro tem 0,07 de refletância (o retorno de 0,03 MCPS.m² do `tofcal` no robô), o furtivo 0,035 e o chão do `-g` vem com o sinal do `tofcal vazio` de cada sensor |
| `-B` | com `-g`: o chão na faixa branca, visto pela borda de baixo do cone, devolve 4 vezes mais sinal, e além da borda nada |
| `-N F` | com `-R -g`: fator no sinal do chão (0,3 imita uma aba abaixo da lente) |
| `-P A:B` | com `-f`: pessoas de A a B metros da borda; `-P 0.12:0.8` repete a plateia perto de antes, que pede os alcances de 140 e 200 mm nos laterais e atrás |
| `-j MM:VAR:S:NOMES` | com `-R`: chão firme nos sensores da lista (`FE,FC,FD`), leitura a MM ± VAR mm com S MCPS quando o alvo devolve menos sinal; com `-W -V -C` o `tofcal vazio` aprende essa faixa, como o FE do robô em 30/10 |
| `-O GAP:ANG` | depois da largada sorteada, o oponente vai para GAP mm à frente da ponta da rampa, a ANG graus do rumo do robô, virado para ele (busca com o oponente perto) |
| `-D P` | em P das medidas o ToF não devolve o alvo de verdade (face inclinada ou escura do adversário) |
| `-Z` | teste parado de detecção, sem start: depois da calibração (`-A`), robô e oponente vão para lugares sorteados e, 1,5 s depois, a linha `Z,...` diz se o oponente estava lá, se foi visto, o erro de ângulo e de distância e se houve fantasma |

### Bateria com pessoas em volta do dojô

Com 3 estratégias, 6 oponentes, claro e escuro e 15 largadas cada (540 lutas), o firmware de 11/11 (Rush pela frente, Flank até a linha e Fan out de 4 pernas) venceu 302 lutas, perdeu 211 e empatou 27, e nunca saiu do dojô sozinho: 90 de 90 contra o parado e contra o pesado, 66 contra o rápido e 56 contra o errante. O lento, com mais torque e uma lâmina melhor, ganhou as 90 lutas, e o espelho, de força igual, terminou com 65 derrotas e 25 empates; nos dois casos o robô fica travado empurrando um oponente que não cede. Em outubro, antes de 30/10 e da recua do empurrão travado, a mesma bateria deu 351 vitórias, 121 derrotas e 68 empates (87 contra o rápido, 84 contra o errante e o espelho empatado em 66 de 90), com o Rush de então. Sem as pessoas e com o oponente furtivo, a bateria de 810 lutas de 11/11 (claro, escuro e furtivo, 15 largadas cada) deu 434 vitórias, 331 derrotas e 45 empates, também sem queda própria.

### 5, 5t ou 7 sensores

288 lutas (3 estratégias, 6 oponentes, claro e escuro, 8 largadas), com pessoas em volta e a geometria do CAD final (29/10):

| ToF em uso | Vitórias | Derrotas | Empates | Tempo médio até vencer | Lutas mirando gente fora do dojô por mais de 3 s | Fugas da borda |
|---|---|---|---|---|---|---|
| 5 com as laterais | 187 | 60 | 41 | 6,4 s | 0 (máximo 0,9 s) | 418 |
| 5 com o par de trás (5t) | 186 | 63 | 39 | 8,1 s | 0 (máximo 0,8 s) | 771 |
| 7 | 188 | 61 | 39 | 5,7 s | 0 (máximo 1,1 s) | 324 |

Na versão final do firmware (31/10, à noite: alcances de 650, 200 e 220 mm, recua de fábrica, empurrão reto até a borda, volta inteira na busca e escala do giro), as mesmas 288 lutas deram, com 7 ToF, 169 vitórias, 116 derrotas e 3 empates; com o 5t, 168, 109 e 11; nenhuma queda própria. As derrotas a mais em relação ao robô que só avisa vêm da recua: o adversário do simulador continua empurrando e vem colado na ré.

Na v2.0.1 (03/11), com a correção das marcas de tempo das esperas, as mesmas 288 lutas deram, com 7 ToF, 173 vitórias, 111 derrotas e 4 empates; com 5 e as laterais (o robô), 168, 115 e 5 (antes 170, 114 e 4); com o 5t, 167, 110 e 11; nenhuma queda própria. A marca antiga, `t | 1`, ficava 1 ms no futuro em todo ms par, e `agora - marca` dava 4294967295 no mesmo ms: no empurrão travado, qualquer salto curto da caixa do rastreador zerava a janela de 1 s. O adversário destas baterias quase não some do ToF, então o placar quase não muda; o efeito aparece com a opção `-D` do simulador, que tira o oponente de uma parte das medidas (face inclinada ou preta colada na frente). Com 5 ToF, oponente pesado e escuro, modelo medido (`-R`) e 20% das medidas perdidas (`-D 0.2`), em 16 lutas de 20 s:

| Firmware | Perfil claro (DIP 4 desligada) | Perfil escuro (DIP 4 ligada) |
|---|---|---|
| v2.0.0 | recua em 1 das 16 lutas | recua em 14 das 16 |
| v2.0.1 | recua nas 16 | recua nas 16 |

No robô, em 03/11, a recua só saía com a DIP 4 ligada, pelo mesmo motivo: o perfil escuro aceita retorno mais fraco e perde menos leituras do oponente preto colado.

Com os alcances de 400 e 450 mm, o zigue-zague de pernas fechadas do Fan out (`ZIG_MODO 2`, o novo de então) e a plateia a 60 a 120 cm da borda (30/10, as mesmas 288 lutas): 7 ToF 190 vitórias, 53 derrotas e 45 empates; 5t 190, 51 e 47; nenhuma queda própria e nenhum instante mirando a plateia. Com a plateia a 12 a 80 cm (`-P 0.12:0.8`), os alcances novos fazem o 5t mirar gente por mais de 3 s em 3 lutas e, num round de dojô vazio com o Flank, a vigia não começa: com gente tão perto, os alcances voltam para 140 e 200 mm.

Com o par de trás atrás das rodas, como no editor 3D v11, o 5t teve 5 lutas mirando gente fora do dojô por mais de 3 s (máximo 5,2 s), todas com a localização ainda sem confiança; com o par junto no meio da traseira, nenhuma passou de 0,8 s.

A escolha do par de trás saiu de uma simulação com o rastreador do firmware, robô de 152 mm e oponente preto de 15,2 cm: 500 ataques em linha reta a 0,4 a 1,2 m/s com o robô parado, 300 buscas seguindo o rumo do firmware a partir de posições sorteadas e 240 sequências de rastreio com o oponente andando.

| Robô de 152 mm | 5 | 7, par na frente a ±45° | 7, par atrás a ±160° |
|---|---|---|---|
| Ataques que chegam sem ser vistos | 36% | 36% | 8% |
| Ataques por trás que chegam sem ser vistos | 83% | 82% | 9% |
| Tempo médio de busca com o oponente parado (90% dos casos) | 206 ms (700 ms) | 185 ms (660 ms) | 35 ms (140 ms) |
| Tempo médio de busca com o oponente andando (90% dos casos) | 317 ms (922 ms) | 268 ms (880 ms) | 34 ms (120 ms) |
| Erro de ângulo na frente, 90% dos casos | 7,5° | 6,1° | 7,5° |
| Posições do dojô dentro de algum cone | 58% | 64% | 88% |

O ângulo de ±160° veio de uma varredura: com o par a ±140°, ±150°, ±160° e ±170°, os ataques por trás sem aviso ficaram em 17%, 12%, 9% e 8%. Os alcances limitados de outubro (80 mm nos lados e 200 mm atrás; desde 31/10, 200 e 220 mm) vieram da bateria de 540 lutas com pessoas em volta: no LE e no LD, o maior tempo mirando uma pessoa foi de 49,7 s com 180 mm, 29,8 s com 150 mm, 5,9 s com 120 mm, 29,6 s com 100 mm e 1,0 s com 80 mm (347 a 355 vitórias em todos); no par de trás, com o alcance inteiro de 600 mm ele mirou uma pessoa por até 53 s em 11 lutas, e com 80 mm e 200 mm o máximo foi de 0,5 s e 0,7 s (350 e 352 vitórias).

### Fio, chão e calibração no dojô

Com 144 lutas por caso (3 estratégias, 6 oponentes, claro e escuro, 4 largadas, pessoas em volta), um fio a 45 mm do LE (`-w 45`, 27/10, geometria do editor v11):

| Caso | Vitórias | Derrotas | Empates | Fugas da borda |
|---|---|---|---|---|
| Sem fio | 96 | 28 | 20 | 223 |
| Sem fio, com o fundo aprendido | 96 | 28 | 20 | 223 (as 144 lutas iguais, uma por uma) |
| Fio a 45 mm do LE | 90 | 38 | 16 | 711 |
| Fio a 45 mm do LE, com o fundo aprendido | 95 | 29 | 20 | 269 |
| Fio em 40% das medidas | 94 | 34 | 16 | 274 |
| Fio em 40% das medidas, com o fundo aprendido | 96 | 29 | 19 | 218 |

O chão no cone (`-g 0.6`, 28/10), com 288 lutas por caso:

| Caso | Vitórias | Derrotas | Empates | Fugas da borda | Mirando gente fora do dojô |
|---|---|---|---|---|---|
| Sem chão, filtro desligado (`-F`) | 184 | 64 | 40 | 410 | 9,0 s (as 288 lutas iguais às de antes do filtro) |
| Sem chão, filtro ligado | 185 | 64 | 39 | 482 | 11,3 s |
| Sem chão, filtro ligado e aprendido | 183 | 66 | 39 | 357 | 8,4 s |
| Chão em 60% das medidas, filtro desligado | 180 | 71 | 37 | 615 | 38,5 s |
| Chão em 60%, filtro ligado sem aprender | 184 | 66 | 38 | 499 | 21,9 s |
| Chão em 60%, filtro ligado e aprendido | 182 | 68 | 38 | 421 | 11,9 s |
| Chão em 20%, filtro ligado e aprendido | 182 | 67 | 39 | 427 | 10,4 s |

O dojô vazio com o chão (`-x -g 0.6 -p -W -V`, 12 rounds) entrou na vigia em todos, a uma mediana de 4 s, sem cair; sem o filtro o robô corria atrás das leituras do chão e não entrava.

A calibração no dojô (`-A`, 29/10, CAD final), com 144 lutas por caso:

| Caso | Vitórias | Derrotas | Empates | Mirando gente fora do dojô (soma; pior luta) | Estimativa certa antes do primeiro contato |
|---|---|---|---|---|---|
| `fundo` na largada (`-p -W -V`) | 95 | 29 | 20 | 6,6 s; 1,0 s | 85% |
| `tofcal` no centro (`-A`) | 96 | 28 | 20 | 5,1 s; 1,1 s | 85% |
| FE lendo 126 mm firme, com o `fundo` | 96 | 38 | 10 | 22,3 s; 4,6 s | 41% |
| FE lendo 126 mm firme, com o `tofcal` | 96 | 30 | 18 | 12,1 s; 1,5 s | 78% |
| Chão em 60% das medidas, com o `fundo` | 93 | 31 | 20 | 7,1 s; 0,8 s | 82% |
| Chão em 60% das medidas, com o `tofcal` | 95 | 29 | 20 | 8,3 s; 1,1 s | 84% |

A última coluna é a parte do tempo, antes de encostar, em que o oponente estava no cone de algum sensor e o rastreador o punha a menos de 20° do lugar certo. Com o FE "vendo" 126 mm e só o `fundo`, o rastreador põe o oponente na leitura do FE; com o `tofcal`, a faixa vira fundo e o resultado volta perto do de sem a leitura firme.

### Alcance dos ToF com o modelo medido no robô

Com o modelo medido (`-R -g 0.6 -A -f`, plateia a 60 a 120 cm da borda, 30/10), 432 lutas e 400 posições paradas (`-Z`) por caso, o alcance da frente (`TOF_ALCANCE_MM`) fixo em 600 mm:

| Laterais / par de trás | Oponente visto parado (lado; trás) | Mediana até achar o oponente | Derrotas em 432 lutas | Mirando a plateia |
|---|---|---|---|---|
| 80 / 200 mm (anterior) | 34% (1%; 31%) | 0,61 s | 100 | nenhum instante |
| 140 / 140 mm (e 500 na frente) | 34% (trás 4%) | | 107 | nenhum instante |
| 400 / 450 mm (novo) | 56% (32%; 65%) | 0,15 s | 93 | nenhum instante |

Acima de 400 e 450 mm nada melhorou: o limite passa a ser o sinal do adversário escuro contra o ruído do chão. Com a plateia plana e de frente para o robô e os alcances de 600, 400 e 450 mm desta bateria, nenhum ToF a lê a mais de 48 cm da borda com a ponta da rampa na linha (FC), 44 cm com a traseira na linha (TE e TD) e 40 cm com o robô de lado (LE ou LD); a conta é o `ferramentas/alcance_plateia.py`. Com os alcances de hoje (650, 200 e 220 mm, desde 31/10), os mesmos casos dão 53 cm (FC), 21 cm (TE e TD) e 26 cm de lado (FE; o LE, 20 cm), como diz o comentário do `config.h`.

### Depois de empurrar o oponente para fora

Com `-k 4` (288 lutas, 3 estratégias, 6 oponentes, claro e escuro, pessoas em volta, 7 ToF, 28/10):

| Firmware | Fugas da borda | Atacando o oponente caído | Rumo ao fim do giro (média e mediana do erro até o centro) | Dojô livre à frente | Parado pelo fim de luta |
|---|---|---|---|---|---|
| Anterior | 2772 | 414 s (2,2 s por luta) | 158° e 160° | 24% | nenhuma |
| Novo | 341 | 112 s | 48° e 32° | 83% | 34 de 184 vitórias |
| Novo com o fim por um sensor | 183 | 43 s | 23° e 22° | 95% | 183 de 184 vitórias |

O firmware anterior voltava para cima da faixa atrás do oponente caído, com o rumo quase oposto ao centro. Sem a condição do ataque (oponente perto só conta no ataque ou encostado), o fim de luta parou 4 vezes com o oponente ainda no dojô; com ela, um sensor parou em 182 de 185 vitórias e os dois em 38, nenhuma vez com o oponente no dojô.

Em 17/11 (pedido da equipe) o fim de luta pela borda foi removido do firmware, do painel e dos testes: o robô nunca para sozinho, e só o botão de início, o `stop` e o `go` o levam à ESPERA. As linhas "Novo" e "Novo com o fim por um sensor" ficam como registro do experimento de 28/10. A conferência do `-k` passou a falhar com `fim: o firmware PAROU SOZINHO` se o firmware voltar à ESPERA depois da largada, e o `teste_estados` confere que a fuga com o oponente encostado termina na BUSCA com um ou com os dois sensores da frente no branco.

### Rastreio da DIP 4

Desde 17/11, a DIP 4 liga o rastreio (`DIP4_FUNCAO 1`, explicado no README principal, em Rastreio na DIP 4), e o perfil escuro do simulador sai pelo comando `perfil escuro`: na opção `-d`, o bit 8 é a DIP 4 (rastreio) e o bit 16, que não é pino, liga o perfil escuro. O `--perfil-pela-cor` do `roda_lutas.py` e o `gera_rastros.py` usam o bit 16, e o simulador de combate é compilado com `DIP4_FUNCAO 0`, então nele a DIP 4 continua sendo o perfil escuro contra o robô preto. O oponente `toureiro` (`-o toureiro`) imita o teste de bancada do rastreio: gira em volta do robô a uns 38 cm, para de frente para ele, desvia de lado quando o robô chega a menos de 55 cm a mais de 0,25 m/s e às vezes ataca.

Desde 24/11, a chave toda para baixo (0000) e toda para cima (1111) ligam também o perfil escuro, as duas com o Rush. Na comparação com o firmware de 17/11 (616 lutas: as DIPs 0000, 1000, 0100, 1100, 0010, 1110, 0001, 1001, 0101, 0011 e 1111, os sete oponentes, claro e escuro, pessoas em volta), a saída deu idêntica, linha por linha, com o 0000 e o 1111 do firmware novo iguais ao 0000 e ao 1111 de antes com o perfil escuro pelo comando (bit 16). O `teste_estados` confere as 11 combinações da chave, e o `teste_contagem` passou a guardar o perfil pedido aos ToF, porque o modo autônomo espera o perfil da chave ser aplicado antes de largar.

Com a DIP 4 desligada, o firmware novo deu a saída idêntica, linha por linha, à do firmware anterior em 630 lutas (as três estratégias, os seis oponentes, claro e escuro, com e sem pessoas em volta, e depois de empurrar o oponente para fora). Com `-k` e `--perfil-pela-cor`, 12 sementes, pessoas em volta, 90 s:

| Oponente | Sem rastreio (DIPs 1 a 3) | Com rastreio (DIP 4 junto) |
|---|---|---|
| parado e pesado | 144 vitórias de 144 | 144 de 144 |
| rápido | 53 vitórias e 19 derrotas | 49 e 23 |
| lento | 72 derrotas | 72 derrotas |
| errante | 46 vitórias, 24 derrotas e 2 empates | 43, 27 e 2 |
| toureiro | 71 vitórias e 1 derrota | 72 e 0 |
| espelho | 54 derrotas e 18 empates | 53 e 19 |
| total | 314 vitórias, 170 derrotas e 20 empates | 308, 175 e 21, sem queda própria |

Os oponentes do simulador atacam ou ficam parados e quase não desviam, o caso em que o ataque de sempre leva vantagem. Os ajustes saíram de uma varredura: com o ataque sem esperar perto em 150 mm, o rastreio fazia 188 vitórias em 336 lutas contra 208 sem ele; com 250 mm, 201; e com o ataque sem esperar nos primeiros 0,4 s da luta (o oponente estava parado na contagem), 258 em 420 contra 262. Com o perto em 150 mm, a paciência de 1,5 ou 2,5 s, a tolerância do rumo de 10° e o tempo de trava de 150 ms deram entre 125 e 128 vitórias em 240 lutas, sem diferença clara. O CI roda a bateria do rastreio (`--dips 9,10,12` com o toureiro) com as mesmas exigências das outras: nenhuma queda própria e no máximo 3 s mirando algo fora do dojô.

### Tempos da tarefa dos sensores e I2C rápido

A opção `-I` manda o comando `i2c 400` logo depois do boot (teste de leitura e modo rápido do I2C dos ToF), a variável `I2C_RUIM=N` faz uma leitura de identificação em cada N sair errada acima de 100 kHz, e `TEMPOS=1` mostra no fim da luta os tempos da tarefa dos sensores, como o comando `tempo` do robô. No simulador, o I2C e o passo do mapa não gastam tempo, então os tempos de I2C e o custo do passo só valem no robô; valem aqui os intervalos e quanto tempo antes do passo a medida do sensor central foi lida.

```
TEMPOS=1 teste/sim/luta -s 5 -o espelho -c claro -d 1 -f -t 30        # passo logo depois da medida do sensor central
I2C_RUIM=50 teste/sim/luta -s 3 -o rapido -I -v -t 8 | grep I2C       # teste do modo rápido com leitura errada
```

Mudanças de 10/11, depois da v2.2.0, conferidas aqui (os números desta lista são do firmware da v2.3.0, antes das novas largadas do Fan out, do Rush e do Flank de 10/11 à noite e de 11/11):

- **Mesmas contas, menos tempo.** Com `-DTOF_LE_FRENTE_NO_FIM=0 -DTOF_PASSO_ESPERA_MS=0` (ordem de leitura e passo da v2.2.0), as 288 lutas da bateria com pessoas dão o mesmo arquivo de resultados da v2.2.0, byte a byte: o limite do dojô em lote (`arena_limites`), a busca só com o rumo em procurar e o mapa do painel só sob pedido não mudam nenhuma decisão. O `teste_arena` confere o `arena_limites` contra o `arena_limite` em 120 direções de cada medida, e as raízes por direção caíram de 64 para 1,2.
- **Sensores da frente por último e passo preso ao sensor central.** A medida do sensor central chegava ao passo do mapa lida 10 ms antes, em média (até 21 ms; 16 ms e até 33 ms no perfil escuro), e passou a chegar no mesmo milissegundo, com o passo a cada 21 ms no lugar de 20 ms (34 e 33 ms no escuro). A ordem da leitura muda o sorteio das medidas do simulador, então as lutas deixam de ser as mesmas: na bateria do CI, 156 vitórias, 109 derrotas e 23 empates, contra 159, 107 e 22 da v2.2.0, e em 1440 lutas novas (40 sementes a partir da 100), 787 vitórias e 567 derrotas, contra 766 e 603, sem queda própria nas duas. A diferença fica dentro do erro do sorteio.
- **I2C rápido.** Com `-I`, as mesmas 1440 lutas deram 787 vitórias e 567 derrotas, sem queda própria. O teste com leitura errada mantém os 100 kHz, e um sensor que para de responder com o modo rápido devolve o barramento aos 100 kHz e volta sozinho.
- **Saída para dentro depois da fuga (`BORDA_SAIDA_MM 150`).** Com a fuga feita e o oponente fora de vista, o robô avança 150 mm de frente antes de procurar. O `teste_estados` confere a sequência (giro, avanço reto pela distância, busca), a decisão na hora com o oponente visto no meio do avanço, a fuga normal com a frente no branco e a volta da frente para o centro no fim da abertura do Flank. Na bateria do CI, 155 vitórias, 112 derrotas e 21 empates; nas 1440 lutas novas, 785 e 570, contra 787 e 567 sem a saída, sem queda própria e com as mesmas 3,9 fugas por luta. O simulador não reproduz o robô agarrado na borda que a equipe viu no dojô, então estes números só mostram que a mudança não atrapalha: o efeito vem do teste no dojô.

Com o firmware de 11/11 (Rush pela frente, Flank com a curva de 70° e a varredura a 200°/s, Fan out de 4 pernas), a bateria do CI deu 159 vitórias, 113 derrotas e 16 empates, e as 1440 lutas novas, 774 vitórias, 596 derrotas e 70 empates, sem queda própria nas duas. Com `-I`, as 1440 lutas deram o mesmo resultado, luta por luta. A diferença para os números acima vem das novas largadas, as únicas mudanças do firmware desde a v2.3.0, e não do I2C nem do passo do mapa.

Nenhum desses números mede o ganho de tempo no ESP32: quem mede é o comando `tempo` no robô, antes e depois.

### Outros resultados

- **Vigia (`VIGIA_DOJO_VAZIO 1`; de fábrica ela está desligada desde 30/10).** Com oponente no dojô a vigia não entra: as 288 lutas e as 180 do combate deram o mesmo resultado, luta por luta, com e sem ela. Com o dojô vazio (`-x`, 3 estratégias, 20 sementes, com e sem pessoas, 120 rounds), a vigia começou em todos (mediana de 3,9 s), o robô não caiu e ficou a uma mediana de 3 mm do ponto onde parou; em 9 rounds com pessoas ele saiu da vigia por uma leitura de pessoa, e em 2 um pulso pôs um sensor de linha na faixa branca.
- **Alcances de 650, 200 e 220 mm (31/10).** No combate com a largada sorteada (300 lutas contra o firmware do `dev`, que tinha 600, 400 e 450 mm), só a troca dos alcances deu 78 vitórias e 88 derrotas, contra 99 e 37 (71 lutas piores e 11 melhores); 70 das 71 com o Grupo D de lado ou de costas, perdidas em 1,5 s (mediana), com o adversário batendo antes de ser visto. Largando de frente, nada mudou (126 e 26 contra 125 e 27). No `teste/sim` com pessoas em volta (180 lutas contra oponentes parados e errantes), o tempo até a primeira estimativa certa depois da largada subiu de 0,01 a 0,05 s para 0,4 a 0,8 s, e as vitórias caíram de 177 para 172. Com o dojô vazio depois da vitória (`-k 20`), o robô foi menos vezes para a borda atrás do oponente caído (7,2 fugas por round contra 9,7).
- **Busca guiada pela localização (desfeita).** No PR #114 a varredura sem pista ficou centrada no centro do dojô pela localização. No simulador ela quase não aparecia (o rastreador acha o oponente antes: 100 vitórias e 35 derrotas contra 99 e 37 no combate com a largada sorteada), mas no robô, em 30/10, o robô ia de um lado para o outro com o oponente a 8 cm e virava para longe da caixa do rastreador. Desde o PR seguinte a varredura volta a ficar em volta da frente de quando a busca começou e a busca atrás da caixa gira proporcional ao ângulo. O ataque às cegas chegou a seguir a caixa (30 e 31/10), mas no robô virou toquinho, porque a caixa pula com o oponente colado, e voltou a empurrar reto. No combate contra o firmware do PR #114 congelado, o firmware novo deu 182 vitórias e 17 derrotas largando de frente, contra 181 e 16 (uma luta melhor e uma pior), e 114 e 57 com a largada sorteada, contra 111 e 58 (4 lutas melhores e nenhuma pior).
- **Fundo do chão e o oponente perto.** Com `-R -j 95:11:0.45:FE,FC,FD -W -V -C` (a faixa de 74 a 100 mm aprendida nos três da frente) e o oponente parado a 5 cm da ponta da rampa (`-O 50:0 -o parado`), o firmware anterior levava até 70 ms depois da largada para a primeira estimativa certa e, em 6 de 8 sementes, errava a estimativa em 26% a 46% do tempo até o contato; com o sinal do fundo, a leitura forte dentro da faixa vale, e a estimativa ficou certa desde a largada nas 8 sementes.
- **Perfil escuro.** Contra oponentes escuros e furtivos (240 lutas, com o Rush de então, antes da largada pela frente de 11/11, com e sem a DIP 4), o perfil escuro baixou o tempo até achar um oponente furtivo parado de 1,0 s para 0,5 s e o tempo até vencer o errante escuro de 8,6 s para 4,4 s.
- **Empurrão travado.** Com 360 lutas por versão, soltar o empurrão travado com ré e curva derrubou as vitórias contra o errante de 56 para 28 a 33 e transformou 49 empates contra o espelho em derrotas, com o limite de 1,6 s, 2,5 s ou 4 s; girar sob pressão, girar no eixo ou dar ré em curva também perderam.
- **Abertura do Flank (arco ao lado do oponente, até 03/11).** Com 40 lutas por versão largando de frente: arco de 60° por 1 s, 30 derrotas; 75° por 0,7 s, 12; 80°, 5, mas numa luta o arco deixou o robô na borda de frente para uma pessoa, mirando nela por 4,7 s. Esse arco, hoje de 25° (`ABERTURA_FLANCO_DEG`), só vale com `FLANCO_LARGADA_LINHA 0`: desde 05/11 a abertura de fábrica é a curva até a linha, de `FLANCO_LARGADA_ABRE_DEG` (70°, eram 50° até 10/11) para a esquerda com a roda de dentro parada, reta com tudo até um sensor de linha da frente ver a faixa, ré só até a frente sair do branco, giro parado para dentro, varredura de `FLANCO_VARRE_LADO_DEG` (60°) para cada lado a `FLANCO_VARRE_DPS` (200°/s) e ataque reto no oponente achado (`FLANCO_MIRA_TOL_DEG`, 8°). Os números do arco de 03/11 não valem para ela.

## Combate com dois firmwares (`combate/`)

O `combate` coloca dois robôs com o mesmo firmware no mesmo dojô: o do Grupo D e um adversário igual, com motores de 1000, 600 ou 319 rpm. Cada módulo do firmware entra duas vezes no mesmo programa, uma no namespace `fa` e outra no `fb` (`fw_modulo.cpp`), e o Arduino de mentira (`hal_combate.cpp`) atende o robô da vez com o relógio, a chave DIP, o botão de start, os sensores e o PWM da ponte H.

### Física

| Item | Valor | Origem |
|---|---|---|
| Massa | 980 g em cada robô | pedido da equipe |
| Centro de massa | 26,9 mm à frente do eixo, 24 mm acima do chão | balanço de massa do projeto mecânico |
| Apoios | pneus com 77% do peso, ponta da rampa com 23% | estática com a ponta a 118 mm do eixo |
| Pneu StickyMAX S20 na madeira pintada | atrito 1,15 parado e 1,30 escorregando, com a transição em 5 cm/s | borracha macia em superfície lisa [ROTH; DRISCOLL; HOLT, 1942; GROSCH, 1963]; medidas do pneu [ROBOCORE, 2024]; medir com o robô de rodas travadas puxado por um dinamômetro |
| PLA arrastando no dojô e PLA contra PLA | 0,35 e 0,30 | estimativa |
| Choque entre os robôs | contato contínuo com restituição de 0,4 e rigidez de 30 N/mm | [FLORES et al., 2011]; conferida com 0,2 e 0,6 |
| Gravidade | 9,7847 m/s² | GRS80 na latitude da UFMG com as correções de ar livre e de Bouguer para 830 m [MORITZ, 2000; HOFMANN-WELLENHOF; MORITZ, 2006] |
| Ar | 1,065 kg/m³, Cd de 1 na frente de 14,9 x 5,15 cm | atmosfera padrão a 830 m [ISO, 1975; HOERNER, 1965] |
| JGB37-520, 319, 600 e 1000 rpm | reduções de 18,8, 10 e 6:1; 1,9, 1,1 e 0,6 kgf.cm; 1,2 A travado | [RCDRONE, s.d.] |
| Bateria 3S | 12,0 a 12,5 V sem carga, 0,15 ohm com o BMS e os fios | estimativa |
| Dojô | madeira pintada de 77 cm, faixa de 2,5 cm, Shikiri de 1 x 10 cm afastadas 10 cm | [ROBOCORE, s.d.]; regulamento da CoRA 2026 |

A carga em cada apoio sai do equilíbrio de momentos com o peso, a aceleração e a força do contato, e o pneu sem peso não tem tração. Quando a frente de um robô encosta na lateral ou na traseira do outro, a rampa de 17,7 graus transforma o empurrão em força vertical até o pneu mais próximo do outro ficar sem peso. Os VL53L0X lançam raios no cone de 25 graus contra as faces do outro robô: a face da frente inclinada devolve menos luz, os pneus pretos quase nada e as caixas de redução metálicas aparecem com qualquer cor de PLA [STMICROELECTRONICS, s.d.]. A física à mão deixa de fora a rampa entrando fundo embaixo do outro robô, o tombamento, a deformação do pneu e a poeira no dojô.

### Resultado

Na bateria de 180 lutas (3 estratégias, adversário preto e branco, 1000, 600 e 319 rpm, 10 largadas sorteadas cada, estratégia do adversário sorteada), o Grupo D venceu 75, perdeu 99 e empatou 6, sem nenhuma queda própria, com o firmware de 11/11, a recua de fábrica no Grupo D e o adversário só avisando (as tabelas abaixo são desta bateria). Com a v2.0.1 (03/11), as mesmas lutas deram 18, 152 e 10. Com a v2.0.0 (31/10, à noite), em que a recua saía menos vezes, as mesmas lutas deram 23, 147 e 10. Com o Grupo D também só avisando (até 31/10), as mesmas lutas deram 45, 66 e 69. Com 400 e 450 mm nos lados e atrás (bateria anterior do mesmo dia), as 180 lutas deram 51, 33 e 96.

| Adversário | Vitórias | Derrotas | Empates |
|---|---|---|---|
| 1000 rpm | 39 | 15 | 6 |
| 600 rpm | 25 | 35 | 0 |
| 319 rpm, igual | 11 | 49 | 0 |

| Largada do Grupo D | Vitórias | Derrotas | Empates |
|---|---|---|---|
| de frente para o adversário | 33 | 20 | 1 |
| de lado | 12 | 22 | 2 |
| de costas | 30 | 57 | 3 |

O motor de 1000 rpm tem um terço do torque: travado, ele empurra com uns 7,4 N, abaixo dos 8,5 a 9,6 N que os pneus do Grupo D aguentam. O de 600 rpm empurra com 13,5 N, acima do limite de tração do pneu, então esbarra no mesmo limite do de 319 rpm: contra os dois, o empurrão trava. Só avisando, os robôs ficavam empurrando de frente até o fim (empate); com a recua da v2.0.1, o adversário do simulador, que continua empurrando, vinha colado na ré e tirava o Grupo D na curva, e 115 das 152 derrotas eram contra esses dois motores (84 das 99 no firmware de 11/11). Sem contar a recua, as derrotas vêm da largada de costas e de lado: com 200 e 220 mm nos lados e atrás, o robô só vê quem chega pela lateral ou pela traseira quando ele já está perto. Com o atrito do pneu 20% menor (pó no dojô), na bateria de 27/10, as 180 lutas deram 65 vitórias, 53 derrotas e 62 empates, e o empurrão contra o de 1000 rpm levou uns 13 s; a restituição de 0,2 ou 0,6 quase não muda nada.

### Otimização do ataque com os motores de 319 rpm

O `varre.py` compara uma variante do firmware com o firmware atual congelado numa cópia (`FW_B` no `compila.sh`), nas mesmas lutas sorteadas, com o placar pareado (lutas em que melhorou e em que piorou), porque a diferença entre ajustes é de 1% a 2% e o erro padrão de 1000 lutas é de 1,5%.

```
python teste/combate/varre.py NOME --def K_ATAQUE=2.0f --base COPIA_DO_FIRMWARE --n 1000 --tempo 20 --estrategias rush --largada frente --contra REFERENCIA
```

Os números desta seção são de 20/10 (PR #41), com o Rush de então, sem a arrancada de 04/11 e sem a largada pela frente de 11/11. A colocação decide mais que qualquer parâmetro. Com 400 lutas sorteadas de 90 s, o Rush largando de frente para o adversário fez 119 vitórias, 0 derrotas e 42 empates (161 lutas); com o rumo sorteado, 74, 38 e 49. O Flank de frente perdeu 28 de 125 lutas e o Fan out ganhou 52 de 114 sem perder, então a escolha é o Rush, sempre de frente. O alcance inteiro nos laterais e no par de trás subiria o saldo nas largadas livres, mas com pessoas a 5 a 40 cm da borda o ganho some (362 vitórias com o limite de então, 335 com 600 mm e 342 com 300 mm). O robô largado torto não perde muito: com o desvio do rumo sorteado em torno de 8° ou de 15°, o Rush de frente fez 555 e 532 vitórias em 800 lutas, contra 704 em 1000 no padrão.

Rush de frente, 1000 lutas de 20 s, referência com 704 vitórias, 1 derrota e 295 empates:

| Variante | Vitórias | Derrotas | Pareado (melhorou / piorou) |
|---|---|---|---|
| velocidade de ataque em 85% / 70% da máxima | 688 / 628 | 1 / 1 | 5 / 21 e 9 / 85 |
| `K_MIRA` 4 / 9 | 697 / 681 | 5 / 1 | 16 / 24 e 7 / 30 |
| `ACEL_MAX_MMS2` 4000 / 9000 | 709 / 709 | 1 / 1 | 11 / 6 e 7 / 2 |
| mira do ataque deslocada de +8° / -8° | 713 / 708 | 2 / 1 | 13 / 4 e 10 / 6 |
| `K_ATAQUE` 10 / 4 / 3 / 2 / 1,5 / 1 / 0 | 684 / 708 / 715 / 715 / 712 / 719 / 721 | 1 / 1 / 1 / 1 / 5 / 2 / 3 | 3 / 23, 6 / 2, 14 / 3, 14 / 3, 13 / 7, 18 / 3 e 22 / 5 |
| `CENTRO_DEG`, `ANG_MIRA_CURVA`, `GIRO_MIRA_MAX_DPS` e `APROX_RAPIDA_MMS` | 703 a 705 | 1 | 0 a 2 de cada lado |

O único ajuste que ganha de forma consistente é o giro de correção menor no ataque: com o oponente centrado, o giro pedido tira avanço das rodas. O `K_ATAQUE` ficou em 2 (com 0 o robô não corrige nada e perdeu 3 lutas), com ganho de 1% a 2% também com o rumo desalinhado, com o atrito 20% menor e maior e em lutas de 90 s, e vitórias uns 6% mais rápidas. A aceleração maior piora as largadas de rumo livre (177 derrotas em 800 lutas contra 163), então ficou em 6000. Dos 295 empates de 1000 lutas, 283 são contra os motores de 319 e 600 rpm: o impasse com o oponente de força igual, que nenhum ajuste quebra. O regulamento da CoRA desempata pelo menor peso aferido na balança, então cada grama a menos conta.

### Zigue-zague do Fan out

Varredura de 30/10 (`varre.py --estrategias fanout --largada frente --n 300 --tempo 6`, o Grupo D sempre no Fan out, contra o firmware anterior congelado; as lutas decididas acabam antes de 5 s):

| Variante | Vitórias | Derrotas | Pareado (melhorou / piorou) |
|---|---|---|---|
| zigue-zague anterior (rumo 30° para cada lado, trocando a cada 200 ms) | 125 | 1 | referência |
| sequência do Genesis 2: pivô de 45°, reta de 80 mm, pivô até 15° além do oponente, reta de 160 mm | 78 | 77 | 5 / 107 |
| a mesma, pivô de 30° / 60° | 92 / 69 | 43 / 85 | |
| a mesma, primeira reta de 50 / 120 mm | 88 / 64 | 42 / 118 | |
| a mesma, sem contrapulso | 69 | 90 | |
| a mesma, virando de frente para a investida a 400 mm | 93 | 51 | |
| pivô de 25°, retas de 40 e 100 mm, ataque a 200 mm e virando de frente para a investida (`ZIG_MODO 1`) | 111 | 4 | 10 / 24 |
| pernas fechadas de 70 mm, desvio de 30° / 20° / 15° / 10° | 123 / 134 / 143 / 149 | 0 | |
| pernas fechadas, desvio de 15° e ataque a 200 mm (`ZIG_MODO 2`, padrão em 30/10; hoje o padrão é o `ZIG_MODO 3`) | 148 | 0 | 23 / 0 |
| Rush, para comparar | 156 | 0 | |
| Flank, para comparar | 89 | 52 | |

No dojô de 77 cm o adversário chega em uns 0,45 s, no meio do primeiro pivô, e pega a lateral do robô: quanto mais tempo a frente fica longe do oponente, mais derrotas. Com as largadas sorteadas (300 lutas de 20 s), o padrão de então (`ZIG_MODO 2`) fez 119 vitórias e 12 derrotas, contra 112 e 19 do anterior (14 lutas melhores, 1 pior), sem queda própria. O comprimento da perna (40 a 160 mm), a velocidade (60% a 100%), o lado da primeira perna e o zigue-zague no meio da luta quase não mudaram o placar.

Desde 09/11 o padrão é o zigue-zague do livro (`ZIG_MODO 3`, pedido da equipe): diagonais de 45° em volta da linha da largada. Desde 10/11 ele sai sem reagir ao oponente: 4 pernas (`ZIG_PERNAS 4`, 2 para cada lado, a primeira para a esquerda), a primeira saindo 15 mm da linha (`ZIG_LATERAL1_MM`) e as outras indo de 40 mm de um lado a 40 mm do outro (`ZIG_LATERAL_MM`), uns 23 cm para a frente no total. Só o contato, um ToF colado na frente ou uma medida a até 8 cm na frente (`ZIG_PERTO_MM 80`) levam ao ataque antes do fim das pernas. O zigue-zague funciona melhor com o oponente detectado: visto na largada a até `ZIG_REF_MAX_DEG` (30°) da frente, ele faz da linha até o oponente a referência das pernas, e os zigues se fecham em volta do caminho até o adversário; sem oponente visto, a linha é o rumo da largada e o zigue-zague sai igual, para a frente. Os números de luta deste parágrafo são da versão de 09/11 (10 cm para cada lado e 2 viradas), e a versão atual só aparece nas baterias gerais. Largando de frente (240 lutas de 90 s com o Fan out, `varre.py --estrategias fanout --n 240`), o zigue-zague do livro fez 130 vitórias e 108 derrotas, contra 149 e 91 do firmware de então com o `ZIG_MODO 2`; o adversário do simulador é o próprio firmware, que acompanha o robô sem perder o rumo, então o ganho do zigue-zague contra sensores simples só aparece no dojô. A trava da frente de 10/11 (`ZIG_FRENTE_ANG_DEG 90`) não mudou nenhuma dessas 240 lutas; a espera de 60 ms pelo oponente da frente (`ZIG_CONFIRMA_MS 60`) deu 115 vitórias e 122 derrotas e ficou desligada. Com o dojô vazio e o chão nos cones (`-x -R -g 0.3 -B`, 16 rounds), 12 zigue-zagues acabavam por leitura falsa antes da trava, alguns girando para trás; com a trava, 9, todos com a leitura na frente da linha.

### Manobras do empurrão travado

| N | Manobra | Contra o robô igual (319 rpm, 60 lutas) | Contra o de 1000 rpm (60 lutas) |
|---|---|---|---|
| 0 | nenhuma (padrão até 31/10; hoje o padrão é a 6, recua) | 12 vitórias, 19 derrotas, 29 empates | 44, 14, 2 |
| 1 | lateral | 12, 29, 19 | 45, 14, 1 |
| 2 | torque | 12, 19, 29 | 45, 14, 1 |
| 3 | zigue | 12, 19, 29 | 45, 14, 1 |
| 4 | giro | 13, 38, 9 | 44, 14, 2 |
| 5 | pulso | 12, 19, 29 | 44, 14, 2 |

Contra o robô igual, que continua empurrando, a ré com volta pela lateral trocou 10 dos 29 empates por derrotas e o giro trocou 20, porque o adversário empurrou o Grupo D para fora durante a manobra. Com o chassi anterior, o torque e o zigue-zague tinham trocado 66 e 92 empates por derrotas, então o resultado depende da geometria; as manobras ficam para o teste no dojô.

A manobra 6 (recua, 30/10) dá ré reta com a tensão toda até a linha de trás, faz uma curva de 45° e sai reta 12 cm fora da linha do oponente. Varredura com `varre.py --n 300 --tempo 90 --extra "-x 6"` na primeira versão (PR #114), contra o firmware do `dev` congelado (só avisa), nas mesmas lutas sorteadas para cada versão:

| Versão | Largada de frente (V, D, E) | Largada sorteada (V, D, E) |
|---|---|---|
| só avisa (padrão) | 126, 26, 148 | 78, 89, 133 |
| recua com a ré sempre até a borda e a parada pela localização a 9 cm da borda | 93, 204, 3 | |
| recua com a conferência de 250 ms só no começo da ré | 127, 49, 124 | 81, 113, 106 |
| recua com as conferências (hoje opcionais, `ANTI_TRAVA_RECUA_CONFERE 1`): 160 ms, de novo na borda e no oponente que volta a encostar, e espaço atrás | 126, 30, 144 | 81, 91, 128 |

O adversário do simulador é o mesmo firmware, que continua empurrando e vem colado na ré: sem conferência, na borda de trás ele empurra o Grupo D para fora durante a curva (178 lutas piores em 300). Com a conferência, a ré para em uns 5 cm, o robô volta a empurrar e a recua sai da luta; o que sobra de prejuízo (4 lutas piores de frente, 2 (e 3 melhores) com a largada sorteada) vem de empurrões que travam com a traseira a poucos centímetros da borda, antes de a localização convergir. O modelo térmico chegou a 22 K acima do ambiente em 90 s de empurrão travado, longe do limite de 60 K.

No robô, em 30/10, a conferência cortava a ré logo no começo, e o robô ficava procurando com o adversário na frente. A pedido do Felipe, desde a issue #117 a recua de fábrica vai inteira, com 100%, até um sensor de linha de trás ver a faixa, e as conferências ficam como opção, em `ANTI_TRAVA_RECUA_CONFERE 1` (desligadas de fábrica, com um passo próprio no CI). Contra o firmware do PR #114 congelado (só avisa), nas mesmas 300 lutas largando de frente:

| Versão (issue #117) | Largada de frente (V, D, E) |
|---|---|
| só avisa (padrão) | 182, 17, 101 |
| recua de fábrica: ré inteira até a linha de trás | 158, 141, 1 |
| recua de fábrica na v2.0.1 (03/11), com a correção das marcas de tempo | 137, 161, 2 |
| recua com `ANTI_TRAVA_RECUA_CONFERE 1` | 183, 19, 98 |

Na v2.0.1 a recua sai em mais empurrões travados (a janela de 1 s não zera mais a cada salto curto da caixa), e o adversário que vem colado na ré ganha mais vezes na curva; só avisando, as 300 lutas ficaram iguais (182, 17, 101).

A recua serve contra quem para de empurrar quando perde o contato, o que o simulador não tem. Mesmo assim, desde 31/10 ela é a manobra de fábrica (`ANTI_TRAVA_MANOBRA 6`), a pedido do Felipe depois do teste no robô; `trava 0` volta a só avisar.

### Física do MuJoCo

O MuJoCo [TODOROV; EREZ; TASSA, 2012] entra como segunda física do mesmo simulador (`-F mujoco`), com corpos rígidos de seis graus de liberdade e as malhas do STEP; o firmware, o Arduino de mentira e os sensores são os mesmos. A física à mão continua como padrão, porque roda sem dependências e é mais rápida.

```
pip install mujoco==3.16.0
MUJOCO=1 bash teste/combate/compila.sh nativo teste/combate/combate_mj
python teste/combate/bateria.py teste/combate/combate_mj --sementes 10 --extra "-F mujoco" --json mj.json
MUJOCO=1 bash teste/combate/compila.sh empurrao
python teste/combate/compara_fisicas.py teste/combate/empurrao --lutas 100
```

No empurrão frente a frente sem firmware (100 por linha), a física à mão não decide nenhum empurrão contra os motores de 319 e 600 rpm e decide os 100 contra o de 1000 rpm, em 1,76 s. No MuJoCo, a rampa de um robô entra por baixo da do outro, levanta o nariz dele até uns 12° e todos os empurrões se decidem em menos de 1 s; o robô levantado perde 99 a 100 de 100. Na bateria de 180 lutas com o firmware, o MuJoCo deu 94 vitórias, 86 derrotas e nenhum empate (física à mão: 59, 56 e 65), sem queda própria. A divergência fica aberta: o MuJoCo prevê que entrar por baixo da lâmina do outro ajuda quem entra, e o dojô real mostrou o contrário. O que falta é medida: o atrito do pneu na madeira, a altura real da ponta da rampa, o centro de massa pesado e um vídeo de luta no dojô.

## Integração contínua

O `.github/workflows/compilacao.yml` é o mesmo nos dois branches, e desde 24/11/2026 roda todos os jobs na `main` e no `dev` (até 23/11, a `main` só compilava o firmware, porque não tinha as pastas de teste):

| Job | O que faz e quando falha |
|---|---|
| Firmware | compila para o ESP32 Dev Module nos cores 2.0.17 e 3.3.0, com a VL53L0X 1.3.1, com 5 e 7 sensores, com e sem motores e com o Wi-Fi (partição Minimal SPIFFS), e mostra o uso de flash e RAM |
| Testes no computador | os testes de `unidade/` |
| Lutas simuladas | 288 lutas com pessoas em volta, com 7 ToF e com o 5t; o dojô vazio; o religamento dos ToF (chip travado e chip fora do I2C, parado, na contagem e na luta, precisam voltar sozinhos, e em lutas normais nenhum sensor bom pode ser religado); o I2C rápido (o teste sem erro liga o modo rápido, o teste com leitura errada mantém os 100 kHz, um sensor caído devolve o barramento aos 100 kHz, o passo do mapa sai logo depois da medida do sensor central e 144 lutas com o modo rápido); o fio no LE com o fundo; a calibração no dojô em cada sensor (falha se um sensor não vê o oponente perto ou longe ou se o longe fica a mais de 15% do esperado); a calibração de um sensor só (o vazio dele não pode mudar nada nos outros); 144 lutas com o FE lendo 126 mm firme e a calibração antes; o caso depois de empurrar o oponente para fora; o chão no cone com o aprendizado e o dojô vazio com o chão. Falha com queda própria ou mais de 3 s mirando algo fora do dojô numa luta |
| Combate com dois firmwares | 72 lutas (3 estratégias, 2 cores, 3 motores e 4 sementes), falha com queda própria, e confere os arquivos gerados com o firmware |
| Combate com a física do MuJoCo | 40 empurrões por motor e 54 lutas, com limites para a decisão, o equilíbrio entre robôs iguais e o robô levantado |
| Painel no navegador | os testes de `painel/` num Chrome sem tela |
| Painel e conferências | gera o painel de novo a partir do `painel/painel_src.html` e falha se o versionado estiver diferente, e confere os outros arquivos gerados com o `config.h` |

## Referências

FLORES, Paulo; MACHADO, Margarida; SILVA, Miguel T.; MARTINS, Jorge M. On the continuous contact force models for soft materials in multibody dynamics. **Multibody System Dynamics**, v. 25, n. 3, p. 357-375, 2011. DOI: 10.1007/s11044-010-9237-4.

GROSCH, K. A. The relation between the friction and visco-elastic properties of rubber. **Proceedings of the Royal Society of London A**, v. 274, n. 1356, p. 21-39, 1963.

HOERNER, Sighard F. **Fluid-dynamic drag**: practical information on aerodynamic drag and hydrodynamic resistance. Midland Park: Hoerner, 1965.

HOFMANN-WELLENHOF, Bernhard; MORITZ, Helmut. **Physical geodesy**. 2. ed. Viena: Springer, 2006.

INTERNATIONAL ORGANIZATION FOR STANDARDIZATION. **ISO 2533**: standard atmosphere. Genebra: ISO, 1975.

MORITZ, Helmut. Geodetic Reference System 1980. **Journal of Geodesy**, v. 74, n. 1, p. 128-133, 2000.

RCDRONE. **JGB37-520 DC gear motor**: tabela de especificações. [S.l.]: RCDrone, [s.d.]. Disponível em: https://rcdrone.top/products/jgb37-520-dc-gear-motor. Acesso em: 13 out. 2026.

ROBOCORE. **Regras de Sumô**. São Paulo: RoboCore, [s.d.]. Documento das regras da competição.

ROBOCORE. **Desenho técnico do pneu StickyMAX 32 mm**: borracha de silicone amarela de 20 Shore A, versão 1.1. São Paulo: RoboCore, 2024. Desenho em PDF.

ROTH, F. L.; DRISCOLL, R. L.; HOLT, W. L. Frictional properties of rubber. **Journal of Research of the National Bureau of Standards**, v. 28, p. 439-462, 1942.

STMICROELECTRONICS. **VL53L0X**: world's smallest time-of-flight ranging and gesture detection sensor. Genebra: STMicroelectronics, [s.d.]. Folha de dados.

TODOROV, Emanuel; EREZ, Tom; TASSA, Yuval. MuJoCo: a physics engine for model-based control. In: IEEE/RSJ INTERNATIONAL CONFERENCE ON INTELLIGENT ROBOTS AND SYSTEMS, 2012, Vilamoura. **Anais** [...]. Piscataway: IEEE, 2012. p. 5026-5033. DOI: 10.1109/IROS.2012.6386109.
