"""Gera as figuras do firmware do relatório final (leitura dos sensores, rastreador, localização,
cinemática e antitravamento) em SVG e PDF, com rsvg-convert e matplotlib.
As figuras saem com largura de 900 a 1050 px e letras de 16 a 19 px, para ficarem legíveis
(cerca de 8 pt) com a largura do texto.
Uso, da raiz: python3 ferramentas/entregas/relatorio/figuras_firmware.py doc/entregas/07_relatorio_final"""
import math, os, subprocess, sys, html, random

OUT = sys.argv[1]
FONT = "Liberation Sans, DejaVu Sans, Arial, sans-serif"
random.seed(7)
F = 17          # letra padrão


def esc(s):
    return html.escape(s, quote=True)


def salva(nome, svg):
    p = os.path.join(OUT, nome + '.svg')
    open(p, 'w', encoding='utf8').write(svg)
    subprocess.run(['rsvg-convert', '-f', 'pdf', '-o', os.path.join(OUT, nome + '.pdf'), p], check=True)


def caixa(x, y, w, h, fill, stroke, rx=6, sw=1.6, extra=''):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}" {extra}/>'


def texto(x, y, s, size=F, weight='normal', anchor='start', fill='#1a1a1a', style=''):
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-family="{FONT}" font-size="{size}" font-weight="{weight}" '
            f'text-anchor="{anchor}" fill="{fill}" {style}>{esc(s)}</text>')


def linhas(x, y, ls, size=F, dy=None, **kw):
    dy = dy or size * 1.28
    return ''.join(texto(x, y + i * dy, l, size=size, **kw) for i, l in enumerate(ls))


def seta(x1, y1, x2, y2, cor='#333', sw=2.4, tracejado=False):
    d = ' stroke-dasharray="7 5"' if tracejado else ''
    return (f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{cor}" stroke-width="{sw}"{d} '
            f'marker-end="url(#ponta{cor[1:]})"/>')


def caminho_seta(d, cor='#333', sw=2.4, tracejado=False):
    t = ' stroke-dasharray="7 5"' if tracejado else ''
    return f'<path d="{d}" fill="none" stroke="{cor}" stroke-width="{sw}"{t} marker-end="url(#ponta{cor[1:]})"/>'


CORES = ['#333', '#1565c0', '#c62828', '#2e7d32', '#e65100', '#6a1b9a', '#757575', '#4fc3f7', '#76ff03', '#ce93d8', '#fff']


def defs():
    m = ''.join(f'<marker id="ponta{c[1:]}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="6" markerHeight="6" '
                f'orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{c}"/></marker>' for c in CORES)
    hach = ('<pattern id="hach" patternUnits="userSpaceOnUse" width="9" height="9" patternTransform="rotate(45)">'
            '<line x1="0" y1="0" x2="0" y2="9" stroke="#9e9e9e" stroke-width="1.6"/></pattern>'
            '<pattern id="hachv" patternUnits="userSpaceOnUse" width="9" height="9" patternTransform="rotate(-45)">'
            '<line x1="0" y1="0" x2="0" y2="9" stroke="#c62828" stroke-width="1.3"/></pattern>')
    return f'<defs>{m}{hach}</defs>'


def svg_ini(W, H):
    return [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
            f'<rect width="{W}" height="{H}" fill="white"/>', defs()]


def bloco(x, y, w, h, cor, titulo, ls, size=F):
    out = [caixa(x, y, w, h, '#fff', cor, rx=9, sw=2.4),
           f'<path d="M{x},{y + 34} L{x},{y + 9} Q{x},{y} {x + 9},{y} L{x + w - 9},{y} Q{x + w},{y} {x + w},{y + 9} L{x + w},{y + 34} Z" fill="{cor}"/>',
           texto(x + w / 2, y + 24, titulo, size, 'bold', 'middle', '#fff'),
           linhas(x + w / 2, y + 34 + size * 1.45, ls, size - 1, anchor='middle')]
    return ''.join(out)


# geometria do robô final (config.h): x para a frente, y para a esquerda, em mm
TOF = [('LE', 54, 72, 90, 200), ('FE', 77, 33, 20, 0), ('FC', 85, 0, 0, 0), ('FD', 77, -33, -20, 0),
       ('LD', 54, -72, -90, 200), ('TE', -27, 12, 160, 220), ('TD', -27, -12, -160, 220)]
CORPO = (118, 31, 74.5)
ALC = 650


def alcance(x, y, ang, lim):
    ux, uy = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    su, ss = x * ux + y * uy, x * x + y * y
    z = -su + math.sqrt(su * su - ss + ALC * ALC)
    return min(z, lim) if lim else z


# ============================================================ 1. leitura dos sensores de distância
def fig_sensores():
    W, H = 920, 640
    s = svg_ini(W, H)
    etapas = [('1. Status do chip', ['só medida completa;', 'alvo muito perto', 'vale até 6 cm'], 'nada à vista'),
              ('2. Fundo', ['peça do próprio robô', 'no cone, aprendida', 'com o dojô vazio'], 'sem informação'),
              ('3. Sinal mínimo', ['retorno mais fraco', 'que o do chão,', 'medido no dojô'], 'nada à vista'),
              ('4. Confirmação', ['duas medidas', 'seguidas na mesma', 'distância'], 'sem informação'),
              ('5. Calibração', ['z = g·bruto + o,', 'dois pontos na', 'memória do ESP32'], None),
              ('6. Mediana de três', ['elimina uma', 'leitura falsa', 'isolada'], None),
              ('7. Dentro do dojô?', ['localização e', 'borda traseira', 'recente'], 'sem informação')]
    bw, bh = 196, 140
    xs = [20, 247, 474, 701]
    ys = [120, 360]
    pos = [(xs[0], ys[0]), (xs[1], ys[0]), (xs[2], ys[0]), (xs[3], ys[0]), (xs[3], ys[1]), (xs[2], ys[1]), (xs[1], ys[1])]
    for i, ((t, ls, desc), (x, y)) in enumerate(zip(etapas, pos)):
        s.append(bloco(x, y, bw, bh, '#1565c0', t, ls))
        if desc:
            c = '#c62828' if desc == 'nada à vista' else '#6a1b9a'
            if y == ys[0]:
                s.append(seta(x + bw / 2, y + bh + 2, x + bw / 2, y + bh + 34, c, 2, True))
                s.append(texto(x + bw / 2, y + bh + 54, desc, 16, 'bold', 'middle', c))
            else:
                s.append(seta(x + bw / 2, y + bh + 2, x + bw / 2, y + bh + 30, c, 2, True))
                s.append(texto(x + bw / 2, y + bh + 50, desc, 16, 'bold', 'middle', c))
    for i in range(3):
        x = xs[i]
        s.append(seta(x + bw + 2, ys[0] + bh / 2, xs[i + 1] - 3, ys[0] + bh / 2, '#1565c0'))
    s.append(caminho_seta(f'M{xs[3] + bw},{ys[0] + bh / 2} L{xs[3] + bw + 12},{ys[0] + bh / 2} L{xs[3] + bw + 12},{ys[1] - 18} '
                          f'L{xs[3] + bw / 2},{ys[1] - 18} L{xs[3] + bw / 2},{ys[1] - 3}', '#1565c0'))
    for i in (3, 2):
        s.append(seta(xs[i] - 2, ys[1] + bh / 2, xs[i - 1] + bw + 3, ys[1] + bh / 2, '#1565c0'))
    # entrada e saída
    s.append(caixa(20, 18, 420, 66, '#f5f5f5', '#9e9e9e', rx=8, sw=1.6))
    s.append(linhas(230, 45, ['Leitura crua de cada VL53L0X', '(distância, sinal e status)'], 17, anchor='middle'))
    s.append(seta(xs[0] + bw / 2, 86, xs[0] + bw / 2, ys[0] - 3, '#757575'))
    s.append(caixa(20, ys[1] + 6, 196, 128, '#fff3e0', '#e65100', rx=9, sw=2))
    s.append(linhas(118, ys[1] + 42, ['Rastreador', 'bayesiano:', '"está a z" ou', '"nada no cone"'], 17, anchor='middle'))
    s.append(seta(xs[1] - 2, ys[1] + bh / 2, 220, ys[1] + bh / 2, '#e65100'))
    s.append(caixa(474, 18, 427, 66, '#fafafa', '#bdbdbd', rx=8, sw=1.2))
    s.append(linhas(490, 44, ['nada à vista: cone vazio, meio do cone improvável', 'sem informação: mapa fica como estava'], 15.5))
    s.append('</svg>')
    salva('fw_sensores', ''.join(s))


# ============================================================ 2. mapa do rastreador
def fig_rastreador():
    W, H = 1060, 830
    S = 0.56
    CX, CY = 400, 410
    P = lambda x, y: (CX - y * S, CY - x * S)
    s = svg_ini(W, H)
    dcx, dcy, R = 40, 140, 385
    X0, Y0 = P(dcx, dcy)
    s.append(f'<clipPath id="mapa"><circle cx="{CX}" cy="{CY}" r="{ALC * S}"/></clipPath>')
    s.append(f'<g clip-path="url(#mapa)"><rect x="0" y="0" width="{W}" height="{H}" fill="url(#hachv)" opacity="0.6"/>'
             f'<circle cx="{X0}" cy="{Y0}" r="{R * S}" fill="white"/></g>')
    s.append(f'<circle cx="{X0}" cy="{Y0}" r="{R * S}" fill="none" stroke="#111" stroke-width="3"/>')
    for k in range(26):
        r = 150 + 20 * k
        if r > ALC:
            break
        s.append(f'<circle cx="{CX}" cy="{CY}" r="{r * S:.1f}" fill="none" stroke="#d0d0d0" stroke-width="0.7"/>')
    for b in range(120):
        a = math.radians(3 * b)
        x1, y1 = P(150 * math.cos(a), 150 * math.sin(a))
        x2, y2 = P(ALC * math.cos(a), ALC * math.sin(a))
        s.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="#dcdcdc" stroke-width="0.6"/>')
    a0, r0 = 28.0, 300.0
    for db in range(-6, 7):
        for dr in range(-5, 6):
            a = a0 + 3 * db
            r = r0 + 20 * dr
            w = math.exp(-0.5 * ((3 * db) / 7.0) ** 2 - 0.5 * ((20 * dr) / 38.0) ** 2)
            if w < 0.04:
                continue
            a1, a2 = math.radians(a - 1.5), math.radians(a + 1.5)
            ri, re = r - 10, r + 10
            pts = [P(ri * math.cos(a1), ri * math.sin(a1)), P(re * math.cos(a1), re * math.sin(a1)),
                   P(re * math.cos(a2), re * math.sin(a2)), P(ri * math.cos(a2), ri * math.sin(a2))]
            s.append('<path d="M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) +
                     f' Z" fill="#e65100" fill-opacity="{0.12 + 0.8 * w:.2f}"/>')
    for nome, x, y, ang, lim in TOF:
        z = alcance(x, y, ang, lim)
        pa, pb = math.radians(ang - 12.5), math.radians(ang + 12.5)
        x0, y0 = P(x, y)
        x1, y1 = P(x + z * math.cos(pa), y + z * math.sin(pa))
        x2, y2 = P(x + z * math.cos(pb), y + z * math.sin(pb))
        s.append(f'<path d="M{x0:.1f},{y0:.1f} L{x1:.1f},{y1:.1f} A{z * S:.1f},{z * S:.1f} 0 0 0 {x2:.1f},{y2:.1f} Z" '
                 f'fill="#1565c0" fill-opacity="0.10" stroke="#1565c0" stroke-width="1.4"/>')
        tx, ty = P(x + (z + 34) * math.cos(math.radians(ang)), y + (z + 34) * math.sin(math.radians(ang)))
        s.append(texto(tx, ty + 6, nome, 18, 'bold', 'middle', '#1565c0'))
    f, t, l = CORPO
    m = 70
    xa, ya = P(f + m, l + m)
    xb, yb = P(-t - m, -l - m)
    s.append(f'<rect x="{xa:.1f}" y="{ya:.1f}" width="{xb - xa:.1f}" height="{yb - ya:.1f}" rx="{m * S:.1f}" fill="url(#hach)" stroke="#9e9e9e"/>')
    xa, ya = P(f, l)
    xb, yb = P(-t, -l)
    s.append(caixa(round(xa, 1), round(ya, 1), round(xb - xa, 1), round(yb - ya, 1), '#263238', '#111', rx=4))
    s.append(texto(CX, CY + 24, 'robô', 17, 'bold', 'middle', '#fff'))
    s.append(seta(CX, CY + 4, CX, CY - 52, '#fff', 2.4))
    ox, oy = r0 * math.cos(math.radians(a0)), r0 * math.sin(math.radians(a0))
    q = 76
    rot = math.radians(15)
    pts = [P(ox + u * math.cos(rot) - v * math.sin(rot), oy + u * math.sin(rot) + v * math.cos(rot))
           for u, v in [(-q, -q), (q, -q), (q, q), (-q, q)]]
    s.append('<path d="M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) + ' Z" fill="none" stroke="#e65100" '
             'stroke-width="2.4" stroke-dasharray="8 5"/>')
    ex, ey = P(ox, oy)
    s.append(f'<circle cx="{ex:.1f}" cy="{ey:.1f}" r="5" fill="#bf360c"/>')
    bx = 790
    s.append(caixa(bx - 14, 40, 270, 730, '#fafafa', '#ccc', rx=8, sw=1.2))
    leg = [('p', ['Crença sobre o', 'centro do oponente', '(mais escuro, mais', 'provável)']),
           ('q', ['Oponente de 15,2 cm', 'na posição estimada']),
           ('c', ['Cone de 25° e', 'alcance de cada', 'sensor']),
           ('h', ['Corpo do robô e', 'folga: oponente', 'impossível']),
           ('v', ['Fora do dojô pela', 'localização:', 'probabilidade zero']),
           ('d', ['Borda do dojô', '(77 cm)']),
           ('g', ['Grade: 120', 'direções de 3° e', 'anéis de 2 cm'])]
    y = 78
    for tipo, ls in leg:
        if tipo == 'p':
            s.append(f'<rect x="{bx}" y="{y - 15}" width="28" height="20" fill="#e65100" fill-opacity="0.7"/>')
        elif tipo == 'q':
            s.append(f'<rect x="{bx}" y="{y - 15}" width="28" height="20" fill="none" stroke="#e65100" stroke-width="2.4" stroke-dasharray="6 3"/>')
        elif tipo == 'c':
            s.append(f'<path d="M{bx},{y + 5} L{bx + 28},{y - 15} L{bx + 28},{y + 5} Z" fill="#1565c0" fill-opacity="0.15" stroke="#1565c0"/>')
        elif tipo == 'h':
            s.append(f'<rect x="{bx}" y="{y - 15}" width="28" height="20" fill="url(#hach)" stroke="#9e9e9e"/>')
        elif tipo == 'v':
            s.append(f'<rect x="{bx}" y="{y - 15}" width="28" height="20" fill="url(#hachv)" stroke="#c62828"/>')
        elif tipo == 'd':
            s.append(f'<line x1="{bx}" y1="{y - 5}" x2="{bx + 28}" y2="{y - 5}" stroke="#111" stroke-width="3"/>')
        else:
            s.append(f'<rect x="{bx}" y="{y - 15}" width="28" height="20" fill="none" stroke="#bdbdbd" stroke-width="1.5"/>')
        s.append(linhas(bx + 38, y, ls, 17.5, 22))
        y += 22 * len(ls) + 24
    s.append(texto(CX, 812, 'Vista de cima, frente do robô para cima, em escala', 17, anchor='middle', fill='#555'))
    s.append('</svg>')
    salva('fw_rastreador', ''.join(s))


# ============================================================ 3. ciclo do rastreador
def fig_ciclo():
    W, H = 920, 700
    s = svg_ini(W, H)
    bw, bh = 330, 172
    pos = {'pred': (70, 120), 'corr': (520, 120), 'rest': (520, 400), 'est': (70, 400)}
    cor = {'pred': '#1565c0', 'corr': '#2e7d32', 'rest': '#c62828', 'est': '#e65100'}
    tit = {'pred': 'Predição', 'corr': 'Correção', 'rest': 'Restrições', 'est': 'Estimativa'}
    txt = {'pred': ['difusão pelo movimento do', 'oponente (até 1,5 m/s); mapa', 'gira junto com o robô;',
                    'existência +0,2 % e −1 %'],
           'corr': ['cada célula vezes a', 'verossimilhança de cada', 'sensor; sem leitura, o meio',
                    'do cone fica improvável'],
           'rest': ['zera o corpo do robô e o', 'lado de fora do dojô;', '0,3 % espalhado para',
                    'reencontrar o oponente'],
           'est': ['pico e média em ±18° e', '±10 cm: ângulo, distância,', 'incerteza e existência;',
                   'visto acima de 0,5']}
    for k, (x, y) in pos.items():
        s.append(bloco(x, y, bw, bh, cor[k], tit[k], txt[k], 18))
    s.append(seta(402, 206, 516, 206))
    s.append(seta(685, 294, 685, 396))
    s.append(seta(518, 486, 404, 486))
    s.append(caminho_seta('M70,486 L40,486 L40,206 L66,206'))
    s.append(linhas(460, 336, ['um passo a cada', 'medida, cerca', 'de 20 ms'], 17, anchor='middle', fill='#555'))
    ent = [(70, 18, ['Giro estimado pela cinemática'], (235, 116)),
           (520, 18, ['Leituras tratadas dos sete sensores'], (685, 116)),
           (520, 610, ['Localização no dojô'], (685, 576))]
    for x, y, ls, (tx, ty) in ent:
        s.append(caixa(x, y, bw, 56, '#f5f5f5', '#9e9e9e', rx=8, sw=1.6))
        s.append(linhas(x + bw / 2, y + 34, ls, 17, anchor='middle'))
        if y < 100:
            s.append(seta(tx, y + 58, tx, ty, '#757575', 2.2, True))
        else:
            s.append(seta(tx, y - 2, tx, ty, '#757575', 2.2, True))
    s.append(caixa(70, 610, bw, 72, '#fff3e0', '#e65100', rx=8, sw=2))
    s.append(linhas(235, 640, ['Máquina de estados: visto,', 'centro, caixa e confirmado'], 17, anchor='middle'))
    s.append(seta(235, 574, 235, 606, '#e65100', 2.2, True))
    s.append('</svg>')
    salva('fw_rastreador_ciclo', ''.join(s))


# ============================================================ 4. verossimilhança e motor (matplotlib)
def _mpl():
    import matplotlib
    matplotlib.use('pdf')
    import matplotlib.pyplot as plt
    from matplotlib.ticker import FuncFormatter
    plt.rcParams.update({'font.family': 'Liberation Sans', 'font.size': 10, 'pdf.fonttype': 42})
    return plt, FuncFormatter(lambda v, _: f'{v:g}'.replace('.', ','))


def fig_verossimilhanca():
    plt, vir = _mpl()
    import numpy as np
    fig, ax = plt.subplots(1, 2, figsize=(7.2, 3.0))
    e = np.linspace(100, 650, 600)
    z = 300.0
    sg = 12 + 0.03 * z
    eps, U = 0.02, 1.0 / 650
    g = (1 - eps) * np.exp(-0.5 * ((z - e) / sg) ** 2) / (sg * np.sqrt(2 * np.pi)) + eps * U
    ax[0].plot(e / 10, g / g.max(), color='#2e7d32', lw=2)
    ax[0].axvline(z / 10, color='#555', ls='--', lw=1)
    ax[0].text(z / 10 + 1.5, 0.92, 'leitura z = 30 cm', color='#333')
    ax[0].annotate('σ = 1,2 cm + 3 % de z', xy=(z / 10 + sg / 10, 0.6), xytext=(35, 0.62),
                   arrowprops=dict(arrowstyle='->', color='#555'))
    ax[0].annotate('leituras espúrias (ε)', xy=(55, 0.01), xytext=(38, 0.3), arrowprops=dict(arrowstyle='->', color='#555'))
    ax[0].set_xlabel('leitura esperada da célula (cm)')
    ax[0].set_ylabel('peso relativo')
    ax[0].set_title('a) Sensor com leitura', loc='left', fontsize=10.5)
    ang = np.linspace(-40, 40, 400)
    w = 1 - 0.95 * np.clip((12.5 - np.abs(ang)) / 4 + 0.5, 0, 1)
    ax[1].plot(ang, w, color='#c62828', lw=2)
    ax[1].axvspan(-12.5, 12.5, color='#1565c0', alpha=0.08)
    ax[1].text(0, 0.2, 'cone de 25°', ha='center', color='#1565c0')
    ax[1].set_xlabel('direção da célula em relação ao eixo (graus)')
    ax[1].set_ylim(0, 1.08)
    ax[1].set_title('b) Sensor sem leitura', loc='left', fontsize=10.5)
    for a in ax:
        a.xaxis.set_major_formatter(vir)
        a.yaxis.set_major_formatter(vir)
        a.spines['top'].set_visible(False)
        a.spines['right'].set_visible(False)
        a.grid(alpha=0.25)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, 'fw_verossimilhanca.pdf'))
    plt.close(fig)


def fig_motor():
    plt, vir = _mpl()
    import numpy as np
    r = 16.0
    kv = (12 - 1.5) / (319 * 2 * math.pi / 60 * r)
    v = np.linspace(0, 560, 200)
    fig, ax = plt.subplots(figsize=(7.0, 3.0))
    ax.plot(v / 10, 1.5 + kv * v, color='#2e7d32', lw=2, label='tensão pedida (sem aceleração)')
    ax.axhline(10.9, color='#c62828', ls='--', lw=1.3, label='disponível, bateria nominal (10,9 V)')
    ax.axhline(12.4, color='#e65100', ls=':', lw=1.3, label='disponível, bateria cheia (12,4 V)')
    vmax, vch = (10.9 - 1.5) / kv, (12.4 - 1.5) / kv
    ax.plot([vmax / 10], [10.9], 'o', color='#c62828')
    ax.plot([vch / 10], [12.4], 'o', color='#e65100')
    ax.annotate(f'{vmax / 10:.1f} cm/s'.replace('.', ','), xy=(vmax / 10, 10.9), xytext=(vmax / 10 - 16, 8.2),
                arrowprops=dict(arrowstyle='->', color='#555'))
    ax.annotate(f'{vch / 10:.1f} cm/s'.replace('.', ','), xy=(vch / 10, 12.4), xytext=(vch / 10 - 5, 9.2),
                arrowprops=dict(arrowstyle='->', color='#555'))
    ax.annotate('kS = 1,5 V', xy=(0, 1.5), xytext=(4, 3.4), arrowprops=dict(arrowstyle='->', color='#555'))
    ax.set_xlabel('velocidade da roda no chão (cm/s)')
    ax.set_ylabel('tensão no motor (V)')
    ax.set_xlim(0, 60)
    ax.set_ylim(0, 13.5)
    ax.xaxis.set_major_formatter(vir)
    ax.yaxis.set_major_formatter(vir)
    ax.grid(alpha=0.25)
    ax.spines['top'].set_visible(False)
    ax.spines['right'].set_visible(False)
    ax.legend(loc='lower right', fontsize=9, frameon=True)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, 'fw_motor.pdf'))
    plt.close(fig)


# ============================================================ 5. localização no dojô
def fig_localizacao():
    W, H = 1000, 560
    s = svg_ini(W, H)
    S = 0.56
    R = 385

    def painel(CX, CY, rob, head, nuvem, titulo, toque=None, op=None):
        P = lambda x, y: (CX + x * S, CY - y * S)
        s.append(texto(CX, 34, titulo, 19, 'bold', 'middle'))
        s.append(f'<circle cx="{CX}" cy="{CY}" r="{R * S}" fill="#fff" stroke="#111" stroke-width="2"/>')
        s.append(f'<circle cx="{CX}" cy="{CY}" r="{(R - 12.5) * S}" fill="none" stroke="#ddd" stroke-width="{25 * S}"/>')
        s.append(f'<circle cx="{CX}" cy="{CY}" r="{(R - 25) * S}" fill="#2b2b2b"/>')
        for xx in (-90, 90):
            x1, y1 = P(xx, 100)
            x2, y2 = P(xx, -100)
            s.append(f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="#a1887f" stroke-width="5"/>')
        for (x, y) in nuvem:
            px, py = P(x, y)
            s.append(f'<circle cx="{px:.1f}" cy="{py:.1f}" r="2.4" fill="#ffb300" fill-opacity="0.8"/>')
        cx0, cy0 = P(0, 0)
        s.append(f'<path d="M{cx0 - 10},{cy0} L{cx0 + 10},{cy0} M{cx0},{cy0 - 10} L{cx0},{cy0 + 10}" stroke="#4fc3f7" stroke-width="3"/>')
        rx, ry = rob
        h = math.radians(head)
        pts = [P(rx + u * math.cos(h) - v * math.sin(h), ry + u * math.sin(h) + v * math.cos(h))
               for u, v in [(118, 74.5), (118, -74.5), (-31, -74.5), (-31, 74.5)]]
        s.append('<path d="M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) + ' Z" fill="#c62828" stroke="#fff" stroke-width="1.5"/>')
        fx, fy = P(rx + 100 * math.cos(h), ry + 100 * math.sin(h))
        bx0, by0 = P(rx, ry)
        s.append(seta(bx0, by0, fx, fy, '#fff', 2.4))
        for (u, v) in [(71, 62), (71, -62), (-24, 71), (-24, -71)]:
            qx, qy = P(rx + u * math.cos(h) - v * math.sin(h), ry + u * math.sin(h) + v * math.cos(h))
            cor = '#2e7d32'
            if toque and (u, v) in toque:
                cor = '#76ff03'
                s.append(f'<circle cx="{qx:.1f}" cy="{qy:.1f}" r="10" fill="none" stroke="#76ff03" stroke-width="2.4"/>')
            s.append(f'<circle cx="{qx:.1f}" cy="{qy:.1f}" r="5" fill="{cor}"/>')
        if op:
            ox, oy = op
            pts = [P(ox + u, oy + v) for u, v in [(76, 76), (76, -76), (-76, -76), (-76, 76)]]
            s.append('<path d="M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) + ' Z" fill="#455a64" stroke="#fff"/>')

    nuvem = []
    while len(nuvem) < 260:
        d = random.uniform(120, 300)
        a = random.uniform(-35, 35)
        nuvem.append((-200 + d * math.cos(math.radians(a)), d * math.sin(math.radians(a))))
    painel(250, 285, (-200, 0), 0, nuvem, 'a) Largada', op=(200, 0))
    nuvem = []
    while len(nuvem) < 260:
        r_, t_ = random.gauss(0, 12), random.gauss(0, 22)
        nuvem.append((r_ * 0.6 + t_ * 0.8 + 6, r_ * 0.8 - t_ * 0.6 - 4))
    a = math.radians(35)
    painel(750, 285, (300 * math.cos(a), 300 * math.sin(a)), 35, nuvem, 'b) Depois de toques na borda',
           toque=[(71, 62), (71, -62)])
    itens = [('#ffb300', 'hipóteses do centro (partículas)'), ('#4fc3f7', 'centro real'),
             ('#2e7d32', 'borda no preto'), ('#76ff03', 'borda no branco')]
    x, y = 40, 530
    for cor, t in itens:
        s.append(f'<circle cx="{x}" cy="{y - 6}" r="7" fill="{cor}"/>')
        s.append(texto(x + 14, y, t, 17))
        x += 14 + len(t) * 8.6 + 34
    s.append('</svg>')
    salva('fw_localizacao', ''.join(s))


# ============================================================ 6. cinemática
def fig_cinematica():
    W, H = 920, 710
    s = svg_ini(W, H)
    etapas = [('Pedido do estado', ['avanço v', 'giro ω'], '#2e7d32'),
              ('1. Desaturação', ['avanço cai,', 'giro fica'], '#2e7d32'),
              ('2. Limitador', ['até 6 m/s²; fuga', 'da borda sem limite'], '#2e7d32'),
              ('3. Cinemática inversa', ['vE = v − ω·B/2', 'vD = v + ω·B/2'], '#2e7d32'),
              ('4. Feed-forward', ['u = kS·sinal(v)', '+ kV·v + kA·a'], '#2e7d32'),
              ('PWM de cada roda', ['u dividido pela', 'tensão no motor'], '#c62828')]
    bw, bh = 270, 112
    xs = [20, 325, 630]
    pos = [(xs[0], 20), (xs[1], 20), (xs[2], 20), (xs[2], 182), (xs[1], 182), (xs[0], 182)]
    for (t, ls, c), (x, y) in zip(etapas, pos):
        s.append(bloco(x, y, bw, bh, c, t, ls))
    s.append(seta(xs[0] + bw + 2, 76, xs[1] - 3, 76))
    s.append(seta(xs[1] + bw + 2, 76, xs[2] - 3, 76))
    s.append(seta(xs[2] + bw / 2, 134, xs[2] + bw / 2, 178))
    s.append(seta(xs[2] - 2, 238, xs[1] + bw + 3, 238))
    s.append(seta(xs[1] - 2, 238, xs[0] + bw + 3, 238))
    # ponte e modelo inverso
    s.append(caixa(20, 340, 270, 64, '#ffebee', '#c62828', rx=8, sw=2))
    s.append(linhas(155, 366, ['Ponte H HW-956 e', 'motores JGB37-520'], 17, anchor='middle'))
    s.append(seta(155, 296, 155, 336, '#c62828'))
    s.append(caixa(325, 340, 575, 64, '#e8f5e9', '#2e7d32', rx=8, sw=2))
    s.append(linhas(612, 366, ['Modelo ao contrário, com atraso de 60 ms:', 'avanço, giro e aquecimento estimados'], 17, anchor='middle'))
    s.append(seta(292, 372, 321, 372, '#2e7d32', 2.2, True))
    for xx, t in [(420, 'rastreador'), (612, 'localização'), (800, 'limite térmico')]:
        s.append(seta(xx, 406, xx, 436, '#2e7d32', 2, True))
        s.append(texto(xx, 458, t, 17, 'bold', 'middle', '#2e7d32'))
    # robô diferencial
    CX, CY = 640, 610
    s.append(caixa(CX - 62, CY - 70, 124, 120, '#263238', '#111', rx=6))
    for sx in (-1, 1):
        s.append(caixa(CX + sx * 76 - 11, CY - 18, 22, 50, '#ffeb3b', '#555', rx=4))
    s.append(f'<line x1="{CX - 76}" y1="{CY + 7}" x2="{CX + 76}" y2="{CY + 7}" stroke="#fff" stroke-width="1.6" stroke-dasharray="4 3"/>')
    s.append(seta(CX - 76, CY - 22, CX - 76, CY - 66, '#1565c0', 3))
    s.append(seta(CX + 76, CY - 22, CX + 76, CY - 100, '#1565c0', 3))
    s.append(texto(CX - 90, CY - 42, 'vE', 18, 'bold', 'end', '#1565c0'))
    s.append(texto(CX + 90, CY - 76, 'vD', 18, 'bold', 'start', '#1565c0'))
    s.append(f'<line x1="{CX - 76}" y1="{CY + 62}" x2="{CX + 76}" y2="{CY + 62}" stroke="#333" stroke-width="1.5" '
             'marker-start="url(#ponta333)" marker-end="url(#ponta333)"/>')
    s.append(texto(CX + 100, CY + 68, 'B = 12,68 cm', 17, anchor='start'))
    s.append(f'<path d="M{CX - 28},{CY - 84} A36,36 0 0 1 {CX + 28},{CY - 84}" fill="none" stroke="#e65100" '
             'stroke-width="2.6" marker-start="url(#pontae65100)"/>')
    s.append(texto(CX - 44, CY - 96, 'ω', 20, 'bold', 'end', '#e65100'))
    s.append(linhas(40, 580, ['Robô diferencial visto de cima:', 'giro positivo para a esquerda;', 'bitola B entre os pneus'],
                    17, fill='#333'))
    s.append('</svg>')
    salva('fw_cinematica', ''.join(s))


# ============================================================ 7. antitravamento
def fig_antitrava():
    W, H = 920, 760
    s = svg_ini(W, H)
    x0, y0, x1 = 30, 56, 890
    X = lambda t: x0 + (x1 - x0) * t / 5.0
    s.append(texto(20, 30, 'a) Fases no pior caso, contra o limite de 5 s sem progresso', 19, 'bold'))
    fases = [(0, 1.0, '#9e9e9e', 'detecção', '1 s'), (1.0, 2.6, '#1565c0', 'ré até a faixa', '1,6 s'),
             (2.6, 2.95, '#6a1b9a', 'curva', ''), (2.95, 3.35, '#2e7d32', 'saída', ''),
             (3.35, 5.0, '#fff3e0', 'folga', '1,65 s')]
    for a, b, c, t1, t2 in fases:
        s.append(f'<rect x="{X(a):.1f}" y="{y0}" width="{X(b) - X(a):.1f}" height="50" fill="{c}" stroke="#fff" stroke-width="2"/>')
        cor = '#e65100' if c == '#fff3e0' else '#fff'
        if t2:
            s.append(linhas((X(a) + X(b)) / 2, y0 + 22, [t1, t2], 16, 19, anchor='middle', fill=cor, weight='bold'))
    s.append(texto((X(2.6) + X(2.95)) / 2, y0 + 78, 'curva 0,35 s', 15, 'bold', 'end', '#6a1b9a'))
    s.append(texto((X(2.95) + X(3.35)) / 2, y0 + 78, ' saída 0,4 s', 15, 'bold', 'start', '#2e7d32'))
    for t in range(6):
        s.append(f'<line x1="{X(t):.1f}" y1="{y0 + 50}" x2="{X(t):.1f}" y2="{y0 + 58}" stroke="#333"/>')
        s.append(texto(X(t), y0 + 100, f'{t} s', 15, anchor='middle', fill='#555'))
    s.append(f'<line x1="{X(5):.1f}" y1="{y0 - 6}" x2="{X(5):.1f}" y2="{y0 + 58}" stroke="#c62828" stroke-width="4"/>')
    # b) detecção
    s.append(texto(20, 210, 'b) Detecção', 19, 'bold'))
    gx, gy, gw, gh = 30, 230, 380, 250
    s.append(caixa(gx, gy, gw, gh, '#fff', '#bdbdbd', rx=0, sw=1.2))
    s.append(f'<rect x="{gx}" y="{gy + gh / 2 - 30}" width="{gw}" height="60" fill="#e3f2fd"/>')
    s.append(texto(gx + gw - 8, gy + gh / 2 + 52, 'tolerância: 2,5 cm e 12°', 16, anchor='end', fill='#1565c0'))
    pts = []
    for k in range(101):
        t = k / 100
        val = gh / 2 + 12 * math.sin(9 * t) * (1 - t) + (80 * (0.18 - t) if t < 0.18 else 0)
        pts.append((gx + 8 + (gw - 16) * t, gy + val))
    s.append('<path d="M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts) + '" fill="none" stroke="#e65100" stroke-width="2.6"/>')
    ta, tb = gx + 8 + (gw - 16) * 0.22, gx + 8 + (gw - 16) * 0.92
    s.append(f'<line x1="{ta:.1f}" y1="{gy + 26}" x2="{tb:.1f}" y2="{gy + 26}" stroke="#333" stroke-width="1.6" '
             'marker-start="url(#ponta333)" marker-end="url(#ponta333)"/>')
    s.append(texto((ta + tb) / 2, gy + 52, '1 s (0,6 s com motor quente)', 16, anchor='middle'))
    s.append(f'<line x1="{tb:.1f}" y1="{gy}" x2="{tb:.1f}" y2="{gy + gh}" stroke="#c62828" stroke-width="2.4"/>')
    s.append(texto(tb - 6, gy + gh - 12, 'disparo', 16, 'bold', 'end', '#c62828'))
    s.append(texto(gx + gw / 2, gy + gh + 26, 'tempo', 16, anchor='middle', fill='#555'))
    s.append(linhas(gx, gy + gh + 62, ['Distância da caixa do oponente', 'com o robô no ATAQUE e o', 'oponente a menos de 10 cm'],
                    16, fill='#333'))
    # c) trajetória
    s.append(texto(450, 210, 'c) Manobra recua, vista de cima', 19, 'bold'))
    S = 0.58
    CX, CY = 668, 470
    R = 385
    P = lambda x, y: (CX + x * S, CY - y * S)
    s.append(f'<circle cx="{CX}" cy="{CY}" r="{(R - 12.5) * S}" fill="#2b2b2b" stroke="#e0e0e0" stroke-width="{25 * S}"/>')
    s.append(f'<circle cx="{CX}" cy="{CY}" r="{R * S}" fill="none" stroke="#111" stroke-width="1.5"/>')

    def robo(x, y, h, cor, op=False, opac=1.0):
        hh = math.radians(h)
        cs = [(76, 76), (76, -76), (-76, -76), (-76, 76)] if op else [(118, 74.5), (118, -74.5), (-31, -74.5), (-31, 74.5)]
        pts = [P(x + u * math.cos(hh) - v * math.sin(hh), y + u * math.sin(hh) + v * math.cos(hh)) for u, v in cs]
        return ('<path d="M' + ' L'.join(f'{a:.1f},{b:.1f}' for a, b in pts) +
                f' Z" fill="{cor}" fill-opacity="{opac}" stroke="#fff" stroke-width="1.3"/>')
    s.append(robo(200, 0, 180, '#455a64', True))
    s.append(texto(P(200, 0)[0], P(200, 0)[1] + 6, 'oponente', 15, 'bold', 'middle', '#fff'))
    s.append(robo(-6, 0, 0, '#c62828', opac=0.35))
    s.append(robo(-300, 0, 0, '#c62828', opac=0.35))
    s.append(robo(-300, 0, 45, '#c62828'))
    p1, p2 = P(-20, -120), P(-280, -120)
    s.append(seta(p1[0], p1[1], p2[0], p2[1], '#4fc3f7', 3.4))
    s.append(texto((p1[0] + p2[0]) / 2, p1[1] + 26, '1. ré', 17, 'bold', 'middle', '#4fc3f7'))
    q1 = P(-300 + 130 * math.cos(math.radians(45)), 130 * math.sin(math.radians(45)))
    q2 = P(-300 + 250 * math.cos(math.radians(45)), 250 * math.sin(math.radians(45)))
    s.append(seta(q1[0], q1[1], q2[0], q2[1], '#76ff03', 3.4))
    s.append(texto(q2[0] + 8, q2[1] + 6, '3. saída', 17, 'bold', 'start', '#76ff03'))
    c1 = P(-300 + 70, 0)
    c2 = P(-300 + 49.5, 49.5)
    s.append(f'<path d="M{c1[0]:.1f},{c1[1]:.1f} A{70 * S:.1f},{70 * S:.1f} 0 0 0 {c2[0]:.1f},{c2[1]:.1f}" '
             'fill="none" stroke="#ce93d8" stroke-width="3" marker-end="url(#pontace93d8)"/>')
    s.append(texto(P(-150, -40)[0], P(-150, -40)[1], '2. curva de 45°', 17, 'bold', 'start', '#ce93d8'))
    s.append('</svg>')
    salva('fw_antitrava', ''.join(s))


fig_sensores()
fig_rastreador()
fig_ciclo()
fig_verossimilhanca()
fig_motor()
fig_localizacao()
fig_cinematica()
fig_antitrava()
print('ok')
