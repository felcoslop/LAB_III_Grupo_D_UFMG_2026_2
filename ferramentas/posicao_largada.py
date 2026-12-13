"""Posição de largada: para cada posição do robô do Grupo D na metade dele (regra da CoRA 2026), em quantas posições do
adversário ele o vê parado na contagem com os três ToF da frente (e com os laterais).

O adversário (15,2 x 15,2 cm) é sorteado em posições e orientações válidas na metade dele: o quadrado inteiro além da
borda de dentro da linha Shikiri (4 cm do centro) e dentro do dojô de 77 cm. Cada ToF solta 9 raios no cone de 25 graus
(peso gaussiano, mais forte no centro do feixe); o adversário conta como visto quando os raios que batem nele dentro do
alcance somam pelo menos COBRE do peso do feixe (um alvo preto precisa ocupar boa parte do feixe para o VL53L0X medir).
Posições e ângulos dos ToF e o corpo do robô vêm do config.h (LAB3-B). Coordenadas em mm, centro do dojô na origem, a
metade do Grupo D em x < 0 e a do adversário em x > 0.

Uso: python3 ferramentas/posicao_largada.py [quantidade de adversários sorteados, 6000 por padrão]
"""
import sys
import numpy as np

R = 385.0                     # raio do dojô (77 cm, com a faixa branca)
SHIKIRI = 40.0                # borda de dentro das linhas: 10 cm entre as bordas de fora, 1 cm de largura
LADO = 152.0                  # adversário de 15,2 x 15,2 cm
TOF = {"LE": (54, 72, 90), "FE": (83, 33, 20), "FC": (90, 0, 0), "FD": (83, -33, -20), "LD": (54, -72, -90)}
CORPO = dict(frente=118.0, tras=31.0, meia=74.5)   # ponta da rampa, face de trás e meia largura, a partir do eixo
ALC_FRENTE = {"claro": 550.0, "longo": 700.0}      # ALCANCE_PRETO_MM e ESCURO_ALCANCE_MM (robô preto)
ALC_LADO = 200.0                                    # TOF_ALCANCE_LATERAL_MM
ANG = np.radians(np.linspace(-12.5, 12.5, 9))
PESO = np.exp(-0.5 * (np.degrees(ANG) / 7.0) ** 2)
PESO /= PESO.sum()
COBRE = 0.35


def cantos(cx, cy, h, f, t, m):
    c, s = np.cos(h), np.sin(h)
    return [(cx + px * c - py * s, cy + px * s + py * c) for px, py in [(f, m), (f, -m), (-t, m), (-t, -m)]]


def sorteia(n, rng):
    out = []
    while len(out) < n:
        cx, cy, h = rng.uniform(SHIKIRI, R), rng.uniform(-R, R), rng.uniform(-np.pi, np.pi)
        if all(x >= SHIKIRI and x * x + y * y <= R * R for x, y in cantos(cx, cy, h, LADO / 2, LADO / 2, LADO / 2)):
            out.append((cx, cy, h))
    return out


def lados(cx, cy, h):
    cs = cantos(cx, cy, h, LADO / 2, LADO / 2, LADO / 2)
    o = [cs[0], cs[1], cs[3], cs[2]]
    return [(o[i], o[(i + 1) % 4]) for i in range(4)]


def raio(sx, sy, a, quad):
    dx, dy, melhor = np.cos(a), np.sin(a), np.inf
    for (x0, y0), (x1, y1) in quad:
        ex, ey = x1 - x0, y1 - y0
        den = dx * ey - dy * ex
        if abs(den) < 1e-9:
            continue
        t = ((x0 - sx) * ey - (y0 - sy) * ex) / den
        u = ((x0 - sx) * dy - (y0 - sy) * dx) / den
        if t > 0 and 0 <= u <= 1:
            melhor = min(melhor, t)
    return melhor


def visto(rx, ry, rh, nomes, alc_frente, adversarios):
    sens = []
    for n in nomes:
        x, y, a = TOF[n]
        c, s = np.cos(rh), np.sin(rh)
        sens.append((rx + x * c - y * s, ry + x * s + y * c, rh + np.radians(a), ALC_LADO if n[0] == "L" else alc_frente))
    vistos = 0
    for quad in adversarios:
        for sx, sy, sa, alc in sens:
            if sum(p for da, p in zip(ANG, PESO) if raio(sx, sy, sa + da, quad) <= alc) >= COBRE:
                vistos += 1
                break
    return vistos / len(adversarios)


def valida(rx, ry, rh):
    cs = cantos(rx, ry, rh, CORPO["frente"], CORPO["tras"], CORPO["meia"])
    return all(x <= -SHIKIRI and x * x + y * y <= R * R for x, y in cs)


CASOS = [
    ("encostado na linha, no meio, de frente (eixo a 16 cm)", -158, 0, 0),
    ("no meio, de frente, eixo a 20 cm", -200, 0, 0),
    ("no meio, de frente, eixo a 25 cm", -250, 0, 0),
    ("no meio, de frente, eixo a 30 cm", -300, 0, 0),
    ("eixo a 25 cm e 10 cm de lado, mirando o centro", -250, 100, np.arctan2(-100, 250)),
    ("canto: eixo a 23 cm e 20 cm de lado, mirando o centro", -230, 200, np.arctan2(-200, 230)),
    ("canto: eixo a 23 cm e 20 cm de lado, de frente reto", -230, 200, 0),
]

if __name__ == "__main__":
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 6000
    adv = [lados(*a) for a in sorteia(n, np.random.default_rng(3))]
    for nome, rx, ry, rh in CASOS:
        if not valida(rx, ry, rh):
            print(f"{nome}: posição fora da regra")
            continue
        r3 = {k: visto(rx, ry, rh, ["FE", "FC", "FD"], a, adv) for k, a in ALC_FRENTE.items()}
        r5 = visto(rx, ry, rh, ["LE", "FE", "FC", "FD", "LD"], ALC_FRENTE["claro"], adv)
        print(f"{nome:56s} 3 da frente: {r3['claro'] * 100:4.0f}% (claro) {r3['longo'] * 100:4.0f}% (longo)"
              f" | com os laterais: {r5 * 100:4.0f}%", flush=True)
