#!/usr/bin/env python3
"""Onde pôr as 3 células da bateria 3S e a célula 18650 da lógica, tudo por cima do chassi (fora da base).

Como funciona (leia as premissas no fim da saída):
1. Referência: o centro de massa do projeto (26,9 mm à frente do eixo, 24 mm de altura, Izz 2,5 g.m², 980 g) com as
   células onde o editor 3D v11 (doc/montagem) as pôs: pacote 3S na tampa da frente (x 16 a 77 mm, centro de z 64,5 mm)
   e célula da lógica na tampa de trás (y de 6 a 75 mm).
2. Cada layout candidato move só essas massas (3 x 46,5 g + 3 g do BMS na bateria, 46,5 g + 3 g do TPS na lógica);
   o centro de massa e o Izz novos saem da conta de momentos (não depende do resto da massa, que não foi pesada).
3. Cada layout vira uma bateria de lutas do simulador (opção -G) contra vários adversários; a chave de quem decide é
   o placar, mas só vale a diferença que passar do erro estatístico.
Uso: python posicao_celulas.py [--sementes 6] [--so-conta]
"""
import argparse
import csv
import io
import itertools
import math
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

AQUI = os.path.dirname(os.path.abspath(__file__))
EXE = ".exe" if os.name == "nt" else ""

M_TOTAL = 0.980                 # kg, o do projeto
CG_REF = (26.9, 24.0)           # mm à frente do eixo, mm de altura (balanço de massa do projeto)
IZZ_REF = 2.5                   # g.m² (= 2,5e-3 kg.m²)
M_CEL = 0.0465                  # kg, 18650 de 3200 mAh (LG, ficha do fabricante: 46 a 47 g)
D_CEL, L_CEL = 18.4, 69.0       # mm (comprimento do modelo do editor, com os polos)
PASSO = 19.449                  # mm entre os centros das células no editor 3D
M_BMS, M_TPS = 0.010, 0.003     # kg, estimativas

# tampa onde as células podem ficar: altura da superfície por faixa de x (doc/montagem/README: dois andares)
def z_tampa(x0, x1):
    z = 47.5                    # tampa de trás (x -26 a 15)
    if x1 > 14:
        z = max(z, 53.0)        # cunha de apoio (x 14 a 27)
    if x1 > 27:
        z = 55.5                # tampa da frente (x 15 a 78)
    return z


X_MIN, X_MAX, Y_MAX = -26.0, 78.0, 75.5


class Massa:
    def __init__(self, m, x, y, z):
        self.m, self.x, self.y, self.z = m, x, y, z


def pacote_3s(cx, cy, sentido, empilha=False):
    """três 18650 + BMS. sentido 'x': células deitadas ao longo de x, lado a lado em y; 'y': ao contrário.
    empilha: duas embaixo e uma em cima (mais curto, mais alto)."""
    comp, larg = (L_CEL, 3 * D_CEL + 2 * (PASSO - D_CEL)) if sentido == "x" else (3 * D_CEL + 2 * (PASSO - D_CEL), L_CEL)
    if empilha:
        larg_lado = 2 * D_CEL + (PASSO - D_CEL)
        comp, larg = (L_CEL, larg_lado) if sentido == "x" else (larg_lado, L_CEL)
    x0, x1, y0, y1 = cx - comp / 2, cx + comp / 2, cy - larg / 2, cy + larg / 2
    if x0 < X_MIN or x1 > X_MAX or max(abs(y0), abs(y1)) > Y_MAX:
        return None
    z0 = z_tampa(x0, x1)
    if not empilha:
        zc = z0 + D_CEL / 2
        offs = [(-PASSO, 0), (0, 0), (PASSO, 0)]
        zs = [zc] * 3
    else:
        zc = z0 + D_CEL / 2
        offs = [(-PASSO / 2, 0), (PASSO / 2, 0), (0, 0)]
        zs = [zc, zc, zc + PASSO * math.sqrt(3) / 2]
    ms = []
    for (o, _), z in zip(offs, zs):
        if sentido == "x":
            ms.append(Massa(M_CEL, cx, cy + o, z))
        else:
            ms.append(Massa(M_CEL, cx + o, cy, z))
    ms.append(Massa(M_BMS, cx, cy, max(zs) + D_CEL / 2 + 2))
    return {"massas": ms, "x0": x0, "x1": x1, "y0": y0, "y1": y1, "z_base": z0, "z_topo": max(zs) + D_CEL / 2 + 4}


def celula_logica(cx, cy, sentido):
    comp = L_CEL
    x0, x1, y0, y1 = (cx - comp / 2, cx + comp / 2, cy - D_CEL / 2, cy + D_CEL / 2) if sentido == "x" else \
                     (cx - D_CEL / 2, cx + D_CEL / 2, cy - comp / 2, cy + comp / 2)
    if x0 < X_MIN or x1 > X_MAX or max(abs(y0), abs(y1)) > Y_MAX:
        return None
    z = z_tampa(x0, x1) + D_CEL / 2
    return {"massas": [Massa(M_CEL, cx, cy, z), Massa(M_TPS, cx, cy, z + 8)], "x0": x0, "x1": x1, "y0": y0, "y1": y1,
            "z_base": z - D_CEL / 2, "z_topo": z + D_CEL / 2 + 4}


# referência do editor 3D v11 (doc/montagem/README: tampa da frente x 16 a 77, tampa de trás y de 6 a 75)
REF_PACOTE = pacote_3s(46.5, 0.0, "y")
REF_LOGICA = celula_logica(-8.0, 40.5, "y")


def soma(blocos):
    ms = [m for b in blocos for m in b["massas"]]
    M = sum(m.m for m in ms)
    return M, sum(m.m * m.x for m in ms), sum(m.m * m.y for m in ms), sum(m.m * m.z for m in ms), ms


def avalia(pacote, logica):
    """CG (x à frente do eixo, y, altura) e Izz novos, a partir das massas que se mexem."""
    M0, sx0, sy0, sz0, ms0 = soma([REF_PACOTE, REF_LOGICA])
    M1, sx1, sy1, sz1, ms1 = soma([pacote, logica])
    # centro de massa do resto do robô, tirado da referência (xCg, hCg do projeto, y = 0)
    resto = M_TOTAL - M0
    rx = (M_TOTAL * CG_REF[0] - sx0) / resto
    ry = 0.0                       # o resto do robô é simétrico: o único assimétrico da referência é a célula da lógica (y 6 a 75 mm)
    rz = (M_TOTAL * CG_REF[1] - sz0) / resto
    x = (resto * rx + sx1) / M_TOTAL
    y = (resto * ry + sy1) / M_TOTAL
    z = (resto * rz + sz1) / M_TOTAL
    # Izz em torno do eixo vertical: troca só a parte das massas que se mexem
    def izz(ms, cx, cy):
        return sum(m.m * ((m.x - cx) ** 2 + (m.y - cy) ** 2) for m in ms) * 1e-6      # kg.m²
    d_izz = (izz(ms1, x, y) - izz(ms0, CG_REF[0], 0.0)) * 1000                       # g.m²
    return {"xCg": x, "yCg": y, "hCg": z, "izz": IZZ_REF + d_izz}


def candidatos():
    """pacote 3S (3 formas) x célula da lógica (deitada ao longo de y, no meio), sem se sobreporem em x."""
    packs = []
    for sentido, empilha in (("x", False), ("y", False), ("x", True)):
        for cx in range(-20, 76, 4):
            p = pacote_3s(cx, 0.0, sentido, empilha)
            if p:
                packs.append((f"3S {'empilhada ' if empilha else ''}sentido {sentido} x={cx}", p))
    logs = []
    for cx in range(-14, 70, 4):
        for sentido in ("y",):
            c = celula_logica(cx, 0.0, sentido)
            if c:
                logs.append((f"lógica sentido {sentido} x={cx}", c))
    out = []
    for (n1, p), (n2, c) in itertools.product(packs, logs):
        if p["x1"] + 2 > c["x0"] and c["x1"] + 2 > p["x0"]:      # 2 mm de folga entre as duas
            continue
        # a tampa de trás (x -26 a 15) leva a chave DIP, o botão e a KCD1: quem cai ali tira esses itens do lugar
        conflito = any(b["x0"] < 15 and b["x1"] > -26 for b in (p, c))
        out.append((n1, n2, p, c, conflito))
    return out


def roda(exe, cg, dip, adv, estr_b, semente):
    from cenarios import ADVERSARIOS, opcoes
    dips_b = {"rush": 1, "flank": 2, "fanout": 4}
    cmd = [exe, "-s", str(semente), "-d", str(dip), "-D", str(dips_b[estr_b]), "-t", "90", "-G",
           f"{cg['xCg']:.2f},{cg['hCg']:.2f},{cg['izz']:.3f}"] + opcoes(ADVERSARIOS[adv])
    saida = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.strip().splitlines()[-1]
    c = next(csv.reader(io.StringIO(saida)))
    return int(c[5]), int(c[6])      # vencedor, motivo


def bateria(exe, cg, sementes):
    from cenarios import DIP_PURAS
    advs = ["preto_pla", "branco_pla", "rapido_1000rpm", "pesado_1kg", "pesado_rapido_mdf", "bandeiras_40_preto"]
    tarefas = [(d, a, e, s) for d in DIP_PURAS for a in advs for e in ("rush", "flank", "fanout") for s in range(1, sementes + 1)]
    r = [roda(exe, cg, *t) for t in tarefas]
    v = sum(1 for w, _ in r if w == 0)
    d = sum(1 for w, _ in r if w == 1)
    return v, d, len(r)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sementes", type=int, default=6)
    ap.add_argument("--so-conta", action="store_true", help="só o centro de massa, sem rodar lutas")
    ap.add_argument("--exe", default=os.path.join(AQUI, "build", "combate_real" + EXE))
    ap.add_argument("--saida", default=os.path.join(AQUI, "resultados", "celulas"))
    a = ap.parse_args()
    os.makedirs(a.saida, exist_ok=True)

    ref = avalia(REF_PACOTE, REF_LOGICA)
    print("referencia (editor 3D v11):", {k: round(v, 2) for k, v in ref.items()})

    linhas = []
    for n1, n2, p, c, conflito in candidatos():
        cg = avalia(p, c)
        linhas.append({"pacote": n1, "logica": n2, "conflito_chaves": conflito, "z_topo": max(p["z_topo"], c["z_topo"]), **cg})
    # só o centro de massa decide a ordem (o simulador mostrou que a altura não muda o placar); y perto de zero
    viaveis = [l for l in linhas if abs(l["yCg"]) < 0.5]
    viaveis.sort(key=lambda l: l["xCg"])
    if not a.so_conta:
        escolhidos = viaveis[:: max(1, len(viaveis) // 12)][:12]
        todas = [("referencia", ref)] + [(l["pacote"], l) for l in escolhidos]
        with ThreadPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) - 1)) as ex:
            res = list(ex.map(lambda t: bateria(a.exe, t[1], a.sementes), todas))
        ref["vit"], ref["der"], ref["n"] = res[0]
        for l, r in zip(escolhidos, res[1:]):
            l["vit"], l["der"], l["n"] = r
    with open(os.path.join(a.saida, "layouts.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=list(linhas[0].keys()) + ["vit", "der", "n"], extrasaction="ignore")
        w.writeheader()
        w.writerows(linhas)
    print(f"{len(linhas)} combinações, {len(viaveis)} com o centro de massa centrado em y")
    mostra = viaveis if a.so_conta else [l for l in viaveis if "vit" in l]
    for l in mostra[:20] if a.so_conta else mostra:
        print({k: (round(v, 2) if isinstance(v, float) else v) for k, v in l.items()})


if __name__ == "__main__":
    main()
