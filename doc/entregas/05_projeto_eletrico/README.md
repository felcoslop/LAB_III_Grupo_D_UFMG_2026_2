# 05 Projeto de engenharia: elétrica e eletrônica

Prazo no cronograma: 11/10/2026. Versão final entregue: `projeto_eletrico.tex` de 11/10/2026, com o esquema e a montagem do Fritzing da mesma data.

| Pasta | Arquivos |
|---|---|
| `entregue/` | `projeto_eletrico.tex` (sem alteração), `SUMO_Esquemático.pdf`, `SUMO_bb.pdf`, `ProjetoEletrico/references.bib`, `imgs/0_default/Logo_UFMG.pdf` e o PDF compilado, [`projeto_eletrico.pdf`](entregue/projeto_eletrico.pdf) |
| `atualizado/` | `projeto_eletrico.tex`, as figuras ao lado dele (logo, `SUMO_Esquematico.pdf` e `SUMO_bb.pdf`), `referencias.bib` e o PDF compilado, [`projeto_eletrico.pdf`](atualizado/projeto_eletrico.pdf) |

## O que mudou na versão atualizada

A versão de 11/10 trazia a distribuição de pinos proposta naquela data. A revisão segue a pinagem do firmware e a montagem final (README, seções [Hardware](../../../README.md#hardware) e [Ligações e montagem](../../../README.md#ligações-e-montagem)):

| Item | Versão de 11/10 | Projeto final |
|---|---|---|
| TCRT5000 | saída digital nos GPIO 34, 35, 32 e 33 | saída analógica A0 nos GPIO 34, 35, 39 (VN) e 36 (VP), D0 sem fio |
| Chave DIP | GPIO 12, 14, 2 e 15, comum no GND | GPIO 12, 14, 32 e 15, comum nos 3,3 V e *pull-down* interno; a via 1 (GPIO 12) desligada na hora de ligar |
| Botão de início | entrada ligada ao GND | GPIO 2 ligado aos 3,3 V, sem resistor (tabela nova) |
| VL53L0X | VCC/VIN em branco, sensores numerados de 1 a 7 | 3,3 V pelo pino V do trio de cada XSHUT, nomes LE, FE, FC, FD, LD, TE e TD e endereços 0x30 a 0x36 |
| Ponte H | "ponte H de canal duplo", PWM a definir | HW-956 de 10 A, PWM de 1 kHz do LEDC no próprio IN, IN1 e IN2 no motor esquerdo e IN3 e IN4 no direito |
| Montagem | protoboard, placa de expansão e placa universal ilhada | só a placa extensora, com um trio S, V e G por GPIO, e as emendas soldadas do SDA e do SCL |
| Alimentação da lógica | célula 18650, chave e TPS63070 | o mesmo, com a KCD1 só na lógica e os 3,3 V nos pinos V e G da extensora |

Também entraram: o total da lista de compras (R$ 342,40), a nota de que a placa universal ilhada não foi usada, a tabela dos componentes do robô montado, o motivo de o botão ficar no 3,3 V (LED azul do DevKit no GPIO 2), o cuidado com o XSHUT (nunca em nível alto) e as ferramentas de verificação do firmware (`lista`, painel e calibrações no dojô).

## Figuras mantidas como entregues

- Esquema elétrico (`SUMO_Esquemático.pdf`) e representação das conexões (`SUMO_bb.pdf`), do Fritzing: o arquivo `.fzz` de origem não está no Overleaf. Cada figura ganhou uma nota da revisão com as cinco diferenças para a montagem final: sensores de borda no D0 dos GPIO 36, 39, 34 e 35 (no robô, A0 nos 34, 35, 39 e 36), chave DIP nos GPIO 15, 14, 33 e 32 com o comum no GND (no robô, 12, 14, 32 e 15 com o comum nos 3,3 V), botão de início entre o GPIO 2 e o GND (no robô, nos 3,3 V), ponte H desenhada como L298N (no robô, HW-956) e ESP32 numa protoboard (no robô, na placa extensora).
