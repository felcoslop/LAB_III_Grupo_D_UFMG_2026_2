# Omniverse: lutas do robô sumô 1 kg (Grupo D)

Simula partidas do robô com o **firmware real** (v2.4.0 da `main`), as **16 posições da chave DIP** e vários tipos de
adversário, e gera cenas **USD animadas** (com o CAD do robô) para tocar no NVIDIA Omniverse / Isaac Sim.

Duas partes independentes:

| parte | onde roda | precisa de GPU? |
|---|---|---|
| simular as lutas e gerar os USD (`preparar.py`, `gera_lutas.py`) | qualquer PC (Windows, Linux, Mac) | não |
| ver as lutas no Isaac Sim (`run_in_isaac.py`) | PC com NVIDIA RTX | sim |

## Passo a passo no PC com a RTX

1. Clonar o repositório e entrar na pasta: `cd LAB_III_Grupo_D_UFMG_2026_2/omniverse`
2. Instalar o **Python 3.10 ou mais novo** (o do sistema serve) e rodar uma vez: `python preparar.py`
   (instala `numpy`, `trimesh`, `usd-core`, o compilador `zig` pelo pip se não houver `g++`, compila o simulador e faz uma luta de teste; uns 3 minutos).
3. Gerar a bateria e os USD: `python gera_lutas.py --nivel padrao` (ver níveis abaixo). Sai em `omniverse/resultados/`.
4. Instalar o Isaac Sim (uma das duas formas) e abrir as lutas:
   - pip: `pip install "isaacsim[all,extscache]" --extra-index-url https://pypi.nvidia.com` (Python 3.10 para Isaac 4.5, 3.11 para 5.x; use um venv separado)
   - ou o Isaac Sim do Omniverse Launcher / zip, usando o `python.bat` (Windows) ou `python.sh` (Linux) da pasta dele no lugar de `python`.
5. `python run_in_isaac.py --pasta resultados/usd` toca todas as lutas, uma depois da outra. Uma só: `--usd resultados/usd/dip01_preto_pla_vs-rush_s1.usda`.
   Filtrar por nome: `--filtro bandeiras`. Câmera de cima: `--camera /Mundo/CameraCima`. PNGs: `--frames pasta`.

Se o script não tocar, abra o `.usda` pela interface (File > Open) e aperte Play: a animação está na linha do tempo do arquivo (50 quadros/s).

## O que a bateria testa

**Chave DIP do Grupo D** (firmware com `DIP4_FUNCAO 1`, o padrão atual): todas as 16 posições, de `0000` a `1111`.
DIP 1 = Rush, DIP 2 = Flank, DIP 3 = Fan out (nenhuma = Rush; com mais de uma vale a de menor número), DIP 4 = rastreio.
`0000` e `1111` ligam também o perfil de oponente escuro. Nos nomes dos arquivos o número é o valor da chave (`dip01` = só a DIP 1,
`dip09` = DIP 1 + DIP 4, `dip15` = tudo ligado).

**Adversários** (`cenarios.py`; o adversário roda o mesmo firmware, com Rush, Flank ou Fan out):

| tipo | variantes |
|---|---|
| cor | preto, branco, MDF cru (o ToF enxerga pior o preto: 5% de refletância contra 60% do branco) |
| corpo | PLA ou chapa de MDF (mais atrito contra o PLA, menos retorno no choque, borda fina rente ao chão) |
| motor | 1000 rpm (rápido), 600 rpm, 319 rpm (lento, igual ao do Grupo D) |
| massa | 0,6 kg (leve), 0,98 kg, 1,0 kg (limite RoboCore) |
| bandeiras laterais | +4 cm ou +7 cm por lado, abertas na largada, pretas, brancas ou de MDF |
| combinações | pesado + rápido + MDF (pior caso), leve + rápido, pesado + lento + bandeiras etc. |

Níveis de `gera_lutas.py`: `rapido` (3 chaves, 4 adversários, minutos), `padrao` (16 chaves x 17 adversários x 3 estratégias do adversário x 5 sementes = 4080 lutas) e `completo` (20 sementes).
Também dá para escolher: `--dips 1,2,4,9 --adversarios pesado_1kg,preto_pla --sementes 10 --usd todas`.
`--usd amostra` (padrão) grava os USD de uma luta por combinação (chaves 1, 2, 4, 9, 10, 12 no nível padrão); `--usd nenhum` só simula.

Saídas em `omniverse/resultados/`: `relatorio.md` (tabelas prontas), `lutas.csv` (todas as lutas), `resumo_dip.csv`, `resumo_adversario.csv`,
`matriz_dip_adversario.csv` e `usd/` (as cenas; os robôs ficam em `usd/assets/` e são referenciados, então copie a pasta `usd` inteira).

## Como cada parte funciona

- `../teste/combate` (simulador do grupo) compila o firmware nos dois robôs, com sensores ToF e de linha, chave DIP, botão de largada e 5 s parados. Ganhou aqui opções novas, sem mudar o padrão:
  `-d`/`-D` (chave DIP crua), `-M`/`-W` (massa), `-k mdf` (corpo), `-c mdf` (cor), `-f`/`-g` (bandeiras). As lutas de antes dão o mesmo resultado.
- `compila_sim.py` compila sem bash e gera `build/combate_real` (como o robô roda) e `build/combate_perfil` (DIP 4 = perfil escuro, como a bateria oficial do grupo).
- `build_usd.py` converte o CAD (`../cad/stl`) para o referencial do robô (x_robô = 51 − x, y_robô = −y, z_robô = z + 3, em mm) e anima o rastro. Cena em metros, Z para cima.
- `run_in_isaac.py` abre os USD no Isaac Sim e toca a linha do tempo.

## Limitações (leia antes de tirar conclusões)

- **Não foi testado no Isaac Sim**: o PC de desenvolvimento não tem RTX. Os USD foram abertos e conferidos com a biblioteca `pxr` (caixa do robô de 150 mm, dojô de 770 mm, referências e bandeiras presentes). Se algo não abrir, o erro está provavelmente em `run_in_isaac.py` e não nos arquivos.
- O Omniverse **só mostra** a luta. A física é a do simulador do grupo (contas à mão), que o próprio README do grupo diz divergir do MuJoCo no empurrão. Os placares servem para comparar chaves e adversários entre si, não para prever o dojô real.
- O adversário usa a mesma geometria do robô do Grupo D (CAD LAB3-B): massa, motor, atrito, cor, chapa de MDF e bandeiras mudam, o formato não. As bandeiras entram como caixa de contato inteira na largura nova e como face refletora para o ToF.
- **Regras RoboCore**: 77 cm de dojô, faixa de 2,5 cm, shikiri de 1 x 10 cm, robô de até 1 kg e 15,2 x 15,2 cm, largada 5 s depois do comando. O regulamento original (PDF da RoboCore) não abriu (404), então vêm do `config.h` do firmware e da classe Lego/Vex 1 kg. **Conferir se o regulamento do evento deixa abrir bandeiras depois da largada**; se não deixar, os cenários `bandeiras_*` são só hipótese. Duração da luta (padrão aqui 90 s) e número de rounds não foram conferidos.
- As rodas não giram na animação (o CAD une motor e pneu num sólido só); o rastro tem os ângulos (`angE`, `angD`).
- Massas e materiais do adversário (restituição e atrito do MDF, refletância de 0,45 do MDF cru) são estimativas, não medidas.

## Onde pôr as células (posicao_celulas.py)

`python posicao_celulas.py --so-conta` (só a conta) ou sem a opção (roda lutas). Usa o centro de massa do projeto (26,9 mm à frente do eixo, 24 mm de altura, 980 g) e só move as células (3 x 46,5 g + BMS 10 g + 18650 da lógica 46,5 g + TPS 3 g, estimativas de ficha técnica).

- Varredura do simulador (1080 lutas por ponto, altura fixa em 24 mm): xCg 12 mm = 54,8 %, 16 = 52,0 %, 20 = 47,5 %, 24 = 41,0 %, 26,9 = 38,1 %. Cada 2 mm para trás vale uns 1,5 a 2 pontos de vitória. A altura (16 a 34 mm) não mudou o placar.
- Melhor layout só com as células: bateria 3S deitada ao longo de y em x = 4 mm (sobre a tampa de trás) e célula da lógica centrada em y = 0, perto de x = 46 mm. Dá xCg ≈ 23,1 mm, yCg = 0, Izz 2,38 g.m². Ganho esperado: uns 3 pontos no simulador.
- A célula da lógica fora do centro (y de 6 a 75 mm, como no editor 3D) deixa o centro de massa 2 mm para o lado. Centralizá-la em y = 0 é o ajuste mais barato.
- Todo layout que leva a bateria para trás cai em cima dos furos da chave DIP, do botão e da KCD1 (tampa de trás, x de -26 a 15 mm): é preciso remanejar essas peças.
- Chegar a xCg 10 a 20 mm exige mover outras massas (motores, placa) ou pôr lastro atrás; só mexer nas células não chega.
- Premissas não medidas: massa total, posição do centro de massa e das células. Pese o robô e confira antes de mudar o CAD.
