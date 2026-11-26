# 02 Análise de requisitos

Prazo no cronograma: 20/09/2026. Versão final entregue: `AnaliseRequisitos.tex`, corrigido, com os diagramas SysML corrigidos de 27/09/2026.

| Pasta | Arquivos |
|---|---|
| `entregue/` | `AnaliseRequisitos.tex` (sem alteração), `diagrama_requisitos_funcionais_corrigido.pdf`, `diagrama_requisitos_nao_funcionais_corrigido.pdf`, `referencias.bib`, `imgs/0_default/Logo_UFMG.pdf` e o PDF compilado, [`AnaliseRequisitos.pdf`](entregue/AnaliseRequisitos.pdf) |
| `atualizado/` | `AnaliseRequisitos.tex`, as figuras ao lado dele (logo e os dois diagramas), `referencias.bib` e o PDF compilado, [`AnaliseRequisitos.pdf`](atualizado/AnaliseRequisitos.pdf) |

## O que mudou na versão atualizada

Os 37 requisitos, os identificadores, as fontes e a classificação continuam os mesmos. Mudou a redação dos requisitos que dependiam de componentes ou de decisões do projeto final:

| Requisito | Antes | Projeto final |
|---|---|---|
| RF04 e RF06 | estados `SEARCH` e `ATTACK` | estados `BUSCA` e `ATAQUE` |
| RF05 | fusão das cinco leituras VL53L0X | fusão das sete leituras no rastreador bayesiano |
| RF10 | três estratégias por chave seletora | três estratégias nas vias 1 a 3 da chave DIP e o rastreio na via 4 |
| RF11 | Wi-Fi e Bluetooth desabilitados no firmware | Bluetooth desabilitado; Wi-Fi só fora da luta (painel e gravação), desligado no aperto do botão de início |
| RP02 | cinco VL53L0X no barramento | sete VL53L0X |
| RP04 | nove sensores, entrada de 12,6 V a 9,0 V | onze sensores, alimentados pela célula 18650 da lógica (4,2 V a 3,0 V) em 3,3 V, pelos pinos V e G da placa extensora |
| RAI06 | PWM de até 2 kHz | PWM de até 2 kHz, com 1 kHz no firmware |
| RAI07 | cinco VL53L0X | sete VL53L0X |
| RRF03 | pack 3S para tudo | pack 3S para os motores e célula 18650 no módulo 18650 Battery Shield V3, com saída USB de 5 V até a placa extensora, para a lógica |
| RRF05 | cinco XSHUT, quatro saídas digitais dos TCRT5000 | sete XSHUT, quatro saídas analógicas no ADC1, quatro vias da chave DIP, botão de início e IN1 a IN4 |
| RRF06 | impressão 3D e usinagem | impressão 3D em PLA, com a célula da lógica no gabarito |

Também mudaram a lista de componentes da metodologia (ESP32 DevKit V1 com a placa extensora, sete VL53L0X, TCRT5000 lido no analógico, HW-956, pneus de 32 mm e célula separada para a lógica), a conta da latência do RP01 (pneus de 32 mm, cerca de 0,53 m/s e 11 mm em 20 ms, com a borda lida a cada volta do laço, de cerca de 1 ms) e o parágrafo da conclusão sobre os valores pendentes, porque o diâmetro das rodas ficou definido.

## Figuras mantidas como entregues

- Diagramas de requisitos funcionais e não funcionais em SysML (27/09/2026): o arquivo de origem não está no Overleaf, e um diagrama redesenhado não sairia igual. Cada figura ganhou uma nota da revisão com os blocos cuja redação mudou (RF04, RF05, RF06, RF10 e RF11 no primeiro; RP02, RP04, RAI06, RAI07, RRF03, RRF05 e RRF06 no segundo). Identificadores, fontes e relacionamentos dos diagramas continuam valendo.
