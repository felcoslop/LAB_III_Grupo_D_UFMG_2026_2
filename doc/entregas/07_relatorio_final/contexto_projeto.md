# Contexto do projeto final para o relatório

Fatos do robô e do projeto em 24/11/2026, na ordem das seções do relatório final. Cada bloco aponta o lugar do repositório com o detalhe, as figuras e a conta por trás do número. Os itens marcados como **pendente** dependem de dados que o repositório não tem.

## Capa

Universidade Federal de Minas Gerais, Engenharia de Sistemas, ELE635 Laboratório de Projetos III, semestre 2026/2, professor Gustavo Medeiros Freitas. Grupo D: Ana Amantea Leal Marques Afonso (2022055599), Felipe Costa Lopes (2018019648), Luan Borges Teodoro Reis Sena (2023060510) e Nathan Caldeira Silva Ramos (2020098940). Repositório: <https://github.com/felcoslop/LAB_III_Grupo_D_UFMG_2026_2> (chave `grupod2026repositorio` no `referencias.bib`).

## 1. Introdução

**Motivação e regras.** O estudo de caso do semestre é um robô de sumô autônomo da classe Lego/Vex Sumô das regras da RoboCore (`robocore2008sumo`): massa de até 1 kg, base de 15,2 cm por 15,2 cm no início da partida, altura livre, controle autônomo e início 5 s depois do acionamento. O dojô tem 77 cm de diâmetro e faixa de borda branca de 2,5 cm; a partida dura 3 minutos, em até três rodadas, e vence quem fizer primeiro dois pontos de Yukô. A disciplina segue a metodologia do artigo de Nésio, Freitas e Freitas (`nesio2020laboratorio`): requisitos, mapas conceituais, máquinas de estados, Kanban e Scrum, até o protótipo. Fontes: introduções de [`../01_kanban/atualizado/Kanban.tex`](../01_kanban/atualizado/Kanban.tex) e [`../02_analise_de_requisitos/atualizado/AnaliseRequisitos.tex`](../02_analise_de_requisitos/atualizado/AnaliseRequisitos.tex).

**Objetivos.** O objetivo geral é um robô que localiza o oponente e o empurra para fora do dojô sem sair dele, dentro das regras. Os objetivos específicos saem dos requisitos e da demonstração pedida pelo professor (slide "Demonstração e Competição"): três estratégias distintas selecionadas por chave no robô, largada só depois de 5 s, detecção da borda com prioridade sobre o ataque, detecção do oponente em volta do robô, massa e gabarito dentro da classe.

**Impactos da robotização na sociedade.** **Pendente:** não há texto nem referência no repositório; a seção precisa de pesquisa da equipe, com referências novas no `referencias.bib`.

## 2. Trabalhos relacionados

Referências já usadas no projeto: o Sumo Robot Blackbook (`dede2020blackbook`), que orientou o número ímpar de sensores com um central, a confirmação da borda por tempo, o recuo pela leitura dos sensores e o zigue-zague do Fan out; o artigo da disciplina (`nesio2020laboratorio`); o livro de robótica probabilística (`thrun2005probabilistic`), base do rastreador bayesiano e da localização por partículas. Candidatos que precisam de conferência antes de citar: os robôs do desafio de 2024/1 mostrados na apresentação da disciplina, o artigo `CROS_2026_SumoTrap.pdf` dos arquivos do projeto e o levantamento de repositórios de robôs de sumô da equipe (`Projetos de Robô Sumô 1kg.docx`). A apresentação do projeto conceitual de 01/09, com os trabalhos relacionados da equipe, não está no repositório. **Pendente:** escolher e conferir os trabalhos.

## 3. Descrição do projeto

**3.1 Requisitos.** 37 requisitos, 12 funcionais e 25 não funcionais em quatro categorias (qualidade, performance, ambiente e interface, recurso e físicos), 15 de risco alto, com rastreabilidade aos itens 2 a 10 das regras e diagramas SysML. A gestão usou um quadro Kanban no Trello (39 cartões em 13/09) e, a partir de outubro, o repositório no GitHub, com mais de 380 commits entre 02/10 e 24/11/2026. Fontes: [`02_analise_de_requisitos/atualizado`](../02_analise_de_requisitos/atualizado/) e [`01_kanban/atualizado`](../01_kanban/atualizado/).

**3.2 Mapas conceituais.** Mapa geral e três mapas (mecânico, elétrico/eletrônico e software, com o bloco de integrações), redesenhados com o projeto final. Fonte: [`03_mapas_conceituais/atualizado`](../03_mapas_conceituais/atualizado/).

**3.3 Máquinas de estados.** Autômato finito determinístico M = (Σ, Q, δ, q₀, F) com 15 estados (ESPERA, CONTAGEM, BUSCA, MIRA, ATAQUE, FLANCO, ATAQUE_RE, DESTRAVA, RECUO, GIRO_BORDA, AVANCO_BORDA, SAIDA_LATERAL, LEQUE, RASTREIO e DESLIGADO), alfabeto de 34 condições verdadeiras ou falsas e a classe da borda com 5 valores (|Σ| = 5 · 2³⁴), q₀ = ESPERA e F = {DESLIGADO}. Cada estratégia é um autômato próprio: Rush com 12 estados, Flank e Fan out com 13, e mais o RASTREIO com a via 4 da chave. No simulador, as 15628 transições de 576 lutas, em 54 pares de estados, estão todas na tabela de δ. Fontes: [`06_maquinas_de_estados/atualizado`](../06_maquinas_de_estados/atualizado/) e README, seção [Máquina de estados](../../../README.md#máquina-de-estados).

| Chave (vias 1234) | Estratégia | Perfil do oponente | Ataque |
|---|---|---|---|
| 0000 | Rush | escuro | direto |
| 1000 | Rush | claro | direto |
| 0100 | Flank | claro | direto |
| 0010 | Fan out | claro | direto |
| 0001, 1001, 0101 e 0011 | Rush, Rush, Flank e Fan out | claro | rastreio |
| 1111 | Rush | escuro | rastreio |

As estratégias: o Rush acha o oponente na frente (varredura parada de 60° para cada lado da linha de largada), alinha e vai reto com o PWM em 100%; o Flank faz uma curva de 70° para a esquerda até a faixa, freia, gira para o centro, varre 60° para cada lado e ataca o oponente achado, com arcos a 25° do oponente só depois do primeiro contato; o Fan out faz um zigue-zague de 60° com pernas de uns 16 cm que segue o oponente e ataca a menos de 15 cm. O rastreio troca o avanço às cegas por giro parado até o rumo do oponente travar. O robô nunca para sozinho: só o botão de início e o comando `stop` levam à ESPERA.

## 4. Projetos de engenharia

**4.1 Mecânica.** Chassi LAB3-B (16/11/2026) em PLA, de dois andares, com 14,90 cm por 14,90 cm e 5,65 cm de altura na quina da rampa, 0,30 cm de folga em cada eixo; 17 peças impressas, 181,5 cm³ (cerca de 225 g de PLA maciço); rampa com a ponta da lâmina a 0,3 cm do chão, a 19° do chão, e placas a 62°, em V de 17° para cada lado; eixo das rodas a 11,80 cm da ponta e 3,10 cm da traseira; vão livre de 0,3 cm. Massa estimada do robô completo: 832,6 g, com 167,4 g de margem (**pendente:** pesagem). Fontes: [`04_projeto_mecanico/atualizado`](../04_projeto_mecanico/atualizado/) e [`cad/README.md`](../../../cad/README.md).

**4.2 Elétrica e eletrônica.** ESP32 DevKit V1 (ESP32-WROOM-32D) na placa extensora de 30 pinos, sem protoboard; sete VL53L0X (LE, FE, FC, FD, LD, TE e TD) no I2C dos GPIO 21 e 22 (SDA e SCL juntos em duas barras de pinos macho com a base soldada), com XSHUT nos GPIO 17, 23, 19, 18, 5, 16 e 4 e endereços 0x30 a 0x36; quatro TCRT5000 pela saída A0 nos GPIO 34, 35, 39 e 36; ponte H HW-956 de 10 A nos GPIO 25, 26, 27 e 13, com PWM de 1 kHz; chave DIP nos GPIO 12, 14, 32 e 15 e botão de início no GPIO 2, ligados aos 3,3 V; bateria 3S de células LG 3200 com BMS de 20 A na ponte H, com uma chave liga/desliga dos motores no P+ do BMS, e célula 18650 separada, no módulo 18650 Battery Shield V3 (chave liga/desliga, carga por micro-USB e saída USB-A de 5 V), ligada por um cabo USB-A para USB-C à entrada USB-C da extensora, cujo regulador dá os 3,3 V dos pinos V, para a lógica. Compras: R$ 342,40 na lista do projeto elétrico (com os motorredutores e a placa universal, que não foi usada) e R$ 443,24 na lista do projeto mecânico (com o filamento e os pneus, sem a placa universal). Fontes: [`05_projeto_eletrico/atualizado`](../05_projeto_eletrico/atualizado/) e README, seção [Hardware](../../../README.md#hardware).

## 5. Implementação do protótipo

O firmware fica em `firmware/sumo_esp32/` (Arduino IDE, cores 2.0.17 e 3.3.0 da Espressif). Uma tarefa do FreeRTOS no núcleo 0 lê os sete VL53L0X e roda o rastreador bayesiano (grade polar de 120 direções de 3° por anéis de 2 cm); o laço no núcleo 1, de cerca de 1 ms, lê a borda, roda a localização no dojô (filtro de 600 partículas, sem encoder nem IMU), decide o estado e comanda os motores, de modo que a reação à borda nunca espera o I2C. A cinemática converte o avanço e o giro pedidos por cada estado no PWM de cada roda, com o modelo do JGB37-520 (319 rpm, 18,8:1): 478 mm/s em linha reta, 432°/s no giro e 38 mm de distância de parada na borda, no pior caso. O Wi-Fi do próprio robô liga só fora da luta e serve o painel de calibração e telemetria (`painel/`, também pela USB) e a gravação do firmware pelo navegador; ele desliga no aperto do botão de início. O firmware compilado ocupa cerca de 1,18 MB, 60% da partição de 1,97 MB com gravação pelo Wi-Fi. Versões: v1.0.0 (16/10), v2.1.0 (06/11, os três modos), v2.3.0 (10/11), V2.4.0 (15/11, Fan out final testado no dojô) e, depois, o rastreio na DIP 4 e a remoção do fim de luta (17/11) e a chave com 0000 e 1111 (24/11). Fontes: README, seções [Como o robô luta](../../../README.md#como-o-robô-luta), [Cinemática das rodas](../../../README.md#cinemática-das-rodas), [Uso](../../../README.md#uso) e [Arquitetura e código](../../../README.md#arquitetura-e-código).

## 6. Validação experimental e resultados

**No computador.** Testes de unidade da cinemática, da máquina de estados, da localização, da chave DIP, do botão, da calibração e do PWM; o painel num navegador de verdade contra um robô de mentira; lutas simuladas com o firmware de verdade (física das rodas, VL53L0X com cone, ruído e leituras falsas, TCRT5000 analógico e pessoas em volta do dojô); combate com dois firmwares, também com a física do MuJoCo. Resultados que valem como comparação entre versões: com o rastreio, 308 vitórias e 175 derrotas em 1008 lutas de 90 s, contra 314 e 170 do ataque direto, sem nenhuma queda própria; as 630 lutas com a via 4 desligada saíram idênticas, linha por linha, às do firmware anterior. O integrador contínuo do GitHub não roda os jobs pelo menos desde 11/11, por um problema de cobrança da conta, e os testes foram rodados fora do GitHub. Fonte: [`teste/README.md`](../../../teste/README.md).

**No robô.** O README registra testes no dojô: alcances dos sensores laterais e traseiros escolhidos no robô em 30/10, leitura falsa firme de 126 mm do FE em 29/10 (origem da calibração dos sensores no dojô), empurrão até a borda em 05/11 (origem da regra da frente livre), desligamento do Wi-Fi no aperto do botão ajustado em 09/11, primeira perna do zigue-zague em 10/11 e o Fan out final testado em 15/11. **Pendente:** resultados das demonstrações de 27/10 (parte elétrica e chassi), 17/11 (modo autônomo) e 01/12 (protótipos), da competição de 01/12, tempos medidos e fotos e vídeos.

## 7. Discussão, conclusões e lições aprendidas

Lições registradas no repositório, com a seção do README que as explica:

- A saída digital D0 dos TCRT5000 entrega só 0 ou 3,3 V e não separa arranhão de faixa; o firmware final lê o A0, com limiares calibrados no dojô (Hardware).
- O GPIO 12 decide a tensão da memória flash na partida, e a via 1 da chave DIP ligada ali impede o ESP32 de iniciar (Hardware).
- O LED azul do DevKit no GPIO 2 deixa a leitura do botão no limite com o *pull-up*; o botão passou para os 3,3 V com *pull-down* (Ligações e montagem).
- O ruído dos fios dos motores gerava apertos falsos no botão; parar a luta passou a exigir 80 ms seguidos (Hardware e O robô nunca para sozinho).
- O VL53L0X vê o chão e quinas do próprio chassi no cone; a calibração no dojô vazio tira essas leituras (Calibração dos ToF no dojô).
- O esquema do Fritzing ficou diferente da montagem em cinco pontos, e a pinagem do firmware passou a valer como referência (Ligações e montagem).
- O simulador compara versões do firmware, mas não prova o comportamento do robô: sem encoder, o robô não mede o próprio movimento, e tudo se acerta com calibração no robô real (`teste/README.md`).
- O Wi-Fi ficou só fora da luta, para não tirar processamento nem precisão do robô no combate (Arquitetura e código e Pelo Wi-Fi).
- O fim de luta pela borda parava o robô sozinho em situações indesejadas e saiu; o robô só para pelo botão ou pelo comando `stop` (O robô nunca para sozinho).
- O rastreio da via 4 veio da observação do robô de outro grupo, que acompanha o oponente com giro parado (Rastreio na DIP 4).
- O chassi passou por três versões (18/10, 20/10 e LAB3-B de 16/11) até caber com folga e acomodar os sensores e os motorredutores ([`cad/README.md`](../../../cad/README.md)).

**Pendente:** a conclusão depende do resultado da competição.
