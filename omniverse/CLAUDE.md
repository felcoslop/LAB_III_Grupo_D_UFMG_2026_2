# CLAUDE.md: rodar as lutas do sumô 1 kg no NVIDIA Omniverse / Isaac Sim

Contexto: esta pasta (`omniverse/`) simula lutas do robô sumô 1 kg do Grupo D (UFMG, ELE635) com o firmware real e gera cenas USD animadas para o Isaac Sim. Leia `README.md` desta pasta para os detalhes. Responda em português.

## O que o usuário quer

Rodar tudo neste PC (com GPU NVIDIA RTX) e ver as lutas no Isaac Sim. Faça os passos abaixo na ordem, sem pedir confirmação a cada um, e relate o que deu certo ou errado.

## Passos

1. Trabalhe sempre dentro de `omniverse/` (esta pasta). Não altere o README da raiz do repositório nem o firmware.
2. Confira `python --version` (3.10 ou mais novo). Rode `python preparar.py` (instala numpy, trimesh, usd-core, ziglang se não houver g++, compila o simulador e faz uma luta e um USD de teste; uns 3 minutos). Tem de terminar sem erro.
3. Gere a bateria: `python gera_lutas.py --nivel rapido` primeiro (minutos), depois `--nivel padrao` (4080 lutas, mais demorado; rode em segundo plano). Saída em `resultados/` (`relatorio.md`, CSVs e `usd/`). Mostre ao usuário o `relatorio.md`.
4. Isaac Sim: veja se já existe (`pip show isaacsim` ou pasta do Omniverse Launcher/zip). Se não, em um venv separado: `pip install "isaacsim[all,extscache]" --extra-index-url https://pypi.nvidia.com` (Python 3.10 para Isaac 4.5, 3.11 para 5.x). Confirme com `nvidia-smi` que há driver RTX.
5. Tocar as lutas: `python run_in_isaac.py --usd resultados/usd/<arquivo>.usda` (uma) ou `--pasta resultados/usd` (todas); filtros `--filtro bandeiras`, câmera `--camera /Mundo/CameraCima`, PNGs `--frames pasta`. Com o Isaac Sim do Launcher/zip, use o `python.bat` / `python.sh` dele no lugar de `python`.

## Avisos importantes

- `run_in_isaac.py` **nunca foi testado** (foi escrito num PC sem RTX). Se falhar, corrija o script (versões do Isaac mudam módulos como `omni.kit.viewport.utility`) ou abra o `.usda` pela interface (File > Open) e aperte Play; a animação está na linha do tempo (50 quadros/s, Z para cima, metros). Relate ao usuário o que precisou mudar.
- O Omniverse só **mostra** a luta. A física é a do simulador do grupo (`../teste/combate`); os placares servem para comparar chaves DIP e adversários entre si, não para prever o dojô real.
- Os USD referenciam `usd/assets/`: não mova um `.usda` sozinho, copie a pasta `usd` inteira.
- Compilar o simulador sem bash: `python compila_sim.py` (gera `build/combate_real` e `build/combate_perfil`). Em Windows sem g++ ele usa o zig do pip.
- `resultados/` e `build/` são ignorados pelo git. Não faça commit deles.
- Não faça push nem mude o firmware sem o usuário pedir.

## Mapa dos arquivos

| arquivo | para quê |
|---|---|
| `preparar.py` | instala dependências, compila, luta e USD de teste |
| `cenarios.py` | 16 chaves DIP e 17 adversários (cor, MDF, PLA, motor, massa, bandeiras) |
| `gera_lutas.py` | roda a bateria, relatório, CSVs e USD |
| `build_usd.py` | rastro da luta + CAD (`../cad/stl`) para USD |
| `run_in_isaac.py` | abre e toca os USD no Isaac Sim |
| `posicao_celulas.py` | análise do centro de massa e da posição das células (seção no README) |

## Chave DIP (firmware v2.4.0)

DIP 1 = Rush, DIP 2 = Flank, DIP 3 = Fan out, DIP 4 = rastreio (sempre mira o adversário). Mais de uma estratégia ligada: vale a de menor número. 0000 e 1111 ligam o perfil de oponente escuro (Rush). Nos arquivos o número é o valor da chave (`dip09` = DIP 1 + DIP 4).

## Regras assumidas (RoboCore, classe 1 kg)

Dojô de 77 cm, faixa de 2,5 cm, shikiri 1 x 10 cm, robô até 1 kg e 15,2 x 15,2 cm, largada 5 s depois do comando. Bandeiras laterais só podem abrir depois dos 5 s (confirmado pelo grupo).
