"""Gera os diagramas elétricos do relatório final (alimentação e ligações de sinal) em SVG e PDF, com rsvg-convert.
Uso, da raiz: python3 ferramentas/entregas/relatorio/figuras.py doc/entregas/ doc/entregas/07_relatorio_final"""
import re, subprocess, sys, html, textwrap, os

E = sys.argv[1]            # doc/entregas
OUT = sys.argv[2]          # pasta do relatório
FONT = "Liberation Sans, DejaVu Sans, Arial, sans-serif"


def esc(s):
    return html.escape(s, quote=True)


def salva(nome, svg):
    p = os.path.join(OUT, nome + '.svg')
    open(p, 'w', encoding='utf8').write(svg)
    subprocess.run(['rsvg-convert', '-f', 'pdf', '-o', os.path.join(OUT, nome + '.pdf'), p], check=True)


def caixa(x, y, w, h, fill, stroke, rx=6, sw=1.6):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{rx}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"/>'


def texto(x, y, s, size=13, weight='normal', anchor='start', fill='#1a1a1a', style=''):
    return (f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" font-weight="{weight}" '
            f'text-anchor="{anchor}" fill="{fill}" {style}>{esc(s)}</text>')


def linhas(x, y, ls, size=12, dy=15, **kw):
    return ''.join(texto(x, y + i * dy, l, size=size, **kw) for i, l in enumerate(ls))


# ---------------------------------------------------------------- ligações de sinal ao ESP32
COR = {'borda': '#2e7d32', 'ponte': '#c62828', 'dip': '#6a1b9a', 'tof': '#1565c0', 'i2c': '#0d47a1',
       'botao': '#e65100', 'livre': '#9e9e9e', 'alim': '#424242'}
esq = [('EN', None, ''), ('VP (36)', 'borda', 'TCRT5000 BTD (traseiro direito), saída A0'),
       ('VN (39)', 'borda', 'TCRT5000 BTE (traseiro esquerdo), saída A0'),
       ('D34', 'borda', 'TCRT5000 BFE (frontal esquerdo), saída A0'),
       ('D35', 'borda', 'TCRT5000 BFD (frontal direito), saída A0'),
       ('D32', 'dip', 'Chave DIP, via 3 (Fan out)'), ('D33', 'livre', 'livre'),
       ('D25', 'ponte', 'Ponte H HW-956, IN1 (motor esquerdo)'),
       ('D26', 'ponte', 'Ponte H HW-956, IN2 (motor esquerdo)'),
       ('D27', 'ponte', 'Ponte H HW-956, IN3 (motor direito)'),
       ('D14', 'dip', 'Chave DIP, via 2 (Flank)'), ('D12', 'dip', 'Chave DIP, via 1 (Rush); desligada ao ligar'),
       ('D13', 'ponte', 'Ponte H HW-956, IN4 (motor direito)'), ('GND', 'alim', 'G: terra comum, GND da ponte H'),
       ('VIN', None, '')]
dir_ = [('D23', 'tof', 'VL53L0X FE (frontal esquerdo), XSHUT, 0x31'),
        ('D22', 'i2c', 'SCL dos 7 VL53L0X (barra de pinos soldada)'), ('TX0', None, ''), ('RX0', None, ''),
        ('D21', 'i2c', 'SDA dos 7 VL53L0X (barra de pinos soldada)'),
        ('D19', 'tof', 'VL53L0X FC (frontal central), XSHUT, 0x32'),
        ('D18', 'tof', 'VL53L0X FD (frontal direito), XSHUT, 0x33'),
        ('D5', 'tof', 'VL53L0X LD (lateral direita), XSHUT, 0x34'),
        ('TX2 (17)', 'tof', 'VL53L0X LE (lateral esquerda), XSHUT, 0x30'),
        ('RX2 (16)', 'tof', 'VL53L0X TE (traseiro esquerdo), XSHUT, 0x35'),
        ('D4', 'tof', 'VL53L0X TD (traseiro direito), XSHUT, 0x36'),
        ('D2', 'botao', 'Botão de início; outro terminal no V (3,3 V)'),
        ('D15', 'dip', 'Chave DIP, via 4 (rastreio)'), ('GND', 'alim', 'G: terra comum'),
        ('3V3', 'alim', 'V: 3,3 V do regulador da extensora, comum da chave DIP')]
W, H = 1500, 800
cx, cy, cw, pitch = 600, 110, 300, 38
ch = pitch * 15 + 40
s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
     f'<rect width="{W}" height="{H}" fill="white"/>',
     texto(W / 2, 40, 'Ligações de sinal ao ESP32 DevKit V1 na placa extensora de 30 pinos', 20, 'bold', 'middle'),
     texto(W / 2, 66, 'Cada GPIO usa um trio da extensora: sinal no pino S, 3,3 V no pino V e terra no pino G. '
           'Pinagem do firmware (config.h).', 13, anchor='middle', fill='#444'),
     caixa(cx, cy, cw, ch, '#263238', '#111', rx=10),
     texto(cx + cw / 2, cy + ch / 2 - 10, 'ESP32 DevKit V1', 20, 'bold', 'middle', '#fff'),
     texto(cx + cw / 2, cy + ch / 2 + 16, 'ESP32-WROOM-32D', 14, anchor='middle', fill='#cfd8dc'),
     texto(cx + cw / 2, cy + ch / 2 + 38, 'USB embaixo', 12, anchor='middle', fill='#90a4ae')]
for i, (p, g, d) in enumerate(esq):
    y = cy + 30 + i * pitch
    s.append(texto(cx + 10, y + 5, p, 13, 'bold', fill='#fff'))
    if g:
        c = COR[g]
        s.append(f'<line x1="{cx}" y1="{y}" x2="{cx - 60}" y2="{y}" stroke="{c}" stroke-width="3"/>')
        s.append(f'<circle cx="{cx}" cy="{y}" r="4" fill="{c}"/>')
        s.append(caixa(40, y - 14, cx - 60 - 40, 28, '#fff', c, rx=5, sw=2))
        s.append(texto(cx - 72, y + 5, d, 13, anchor='end', fill=c if g != 'livre' else '#757575'))
for i, (p, g, d) in enumerate(dir_):
    y = cy + 30 + i * pitch
    s.append(texto(cx + cw - 10, y + 5, p, 13, 'bold', 'end', '#fff'))
    if g:
        c = COR[g]
        s.append(f'<line x1="{cx + cw}" y1="{y}" x2="{cx + cw + 60}" y2="{y}" stroke="{c}" stroke-width="3"/>')
        s.append(f'<circle cx="{cx + cw}" cy="{y}" r="4" fill="{c}"/>')
        s.append(caixa(cx + cw + 60, y - 14, W - 40 - (cx + cw + 60), 28, '#fff', c, rx=5, sw=2))
        s.append(texto(cx + cw + 70, y + 5, d, 13, fill=c))
ly = H - 30
leg = [('borda', 'sensores de borda (ADC1)'), ('tof', 'XSHUT dos VL53L0X'), ('i2c', 'barramento I²C'),
       ('ponte', 'ponte H'), ('dip', 'chave DIP'), ('botao', 'botão de início'), ('alim', 'alimentação')]
x = 60
for g, t in leg:
    s.append(f'<rect x="{x}" y="{ly - 11}" width="22" height="12" fill="{COR[g]}"/>')
    s.append(texto(x + 30, ly, t, 13))
    x += 48 + len(t) * 8.2
s.append('</svg>')
salva('eletrico_sinais', ''.join(s))

# ---------------------------------------------------------------- alimentação
W, H = 1500, 640
s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
     f'<rect width="{W}" height="{H}" fill="white"/>', '<defs><marker id="a" markerWidth="10" markerHeight="8" '
     'refX="9" refY="4" orient="auto"><path d="M0,0 L10,4 L0,8 z" fill="#333"/></marker></defs>',
     texto(W / 2, 40, 'Alimentação: circuito de potência e circuito lógico, com terra comum', 20, 'bold', 'middle')]


def bloco(x, y, w, h, tit, ls, cor):
    return (caixa(x, y, w, h, cor + '22', cor, rx=8, sw=2) + texto(x + w / 2, y + 26, tit, 15, 'bold', 'middle', cor)
            + linhas(x + w / 2, y + 48, ls, 12.5, 17, anchor='middle'))


def seta(x1, y1, x2, y2, rot='', cor='#333', ly=-8):
    r = (f'<line x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}" stroke="{cor}" stroke-width="2.4" marker-end="url(#a)"/>')
    if rot:
        r += texto((x1 + x2) / 2, (y1 + y2) / 2 + ly, rot, 12, anchor='middle', fill='#333')
    return r


P = '#c62828'; L = '#1565c0'; G = '#424242'
s.append(texto(60, 92, 'Circuito de potência', 16, 'bold', fill=P))
s.append(bloco(60, 110, 230, 110, 'Bateria 3S', ['3 células LG 3200 em série', '11,1 V nominais', '12,6 V a 9,0 V'], P))
s.append(bloco(360, 110, 200, 110, 'BMS 3S de 20 A', ['proteção de carga', 'e descarga', 'da bateria 3S'], P))
s.append(bloco(680, 110, 250, 110, 'Ponte H HW-956', ['bornes VM e GND', '3 V a 18 V, 10 A por canal', 'PWM de 1 kHz'], P))
s.append(bloco(1030, 70, 230, 80, 'Motor esquerdo', ['JGB37-520, 12 V, 319 rpm'], P))
s.append(bloco(1030, 180, 230, 80, 'Motor direito', ['JGB37-520, 12 V, 319 rpm'], P))
s.append(seta(290, 165, 358, 165, 'fio 22 AWG'))
s.append(f'<line x1="560" y1="165" x2="598" y2="165" stroke="#333" stroke-width="2.4"/>'
         f'<circle cx="600" cy="165" r="3.5" fill="#333"/><circle cx="636" cy="165" r="3.5" fill="#333"/>'
         f'<line x1="600" y1="165" x2="632" y2="148" stroke="#333" stroke-width="2.4"/>')
s.append(seta(638, 165, 678, 165))
s.append(texto(618, 136, 'P+ e P−', 12, anchor='middle', fill='#333'))
s.append(linhas(618, 192, ['chave liga/desliga', 'dos motores (no P+)'], 12, 14, anchor='middle', fill=P, weight='bold'))
s.append(seta(930, 140, 1028, 112, 'saída A'))
s.append(seta(930, 190, 1028, 218, 'saída B', ly=16))
s.append(texto(60, 322, 'Circuito lógico', 16, 'bold', fill=L))
s.append(bloco(60, 340, 230, 110, 'Célula 18650', ['íon de lítio', '3,0 V a 4,2 V', 'carrega pelo micro-USB'], L))
s.append(bloco(330, 340, 260, 110, '18650 Battery Shield V3', ['suporte e carregador', 'chave liga/desliga', 'saída USB-A de 5 V'], L))
s.append(bloco(650, 340, 230, 110, 'Cabo USB', ['USB-A no módulo', 'USB-C na extensora', '5 V e GND'], L))
s.append(bloco(980, 320, 440, 160, 'Placa extensora do ESP32', ['entrada USB-C de 5 V e regulador da placa', 'pinos V (3,3 V) e G (terra) de cada trio', 'ESP32 DevKit V1',
                                                              '7 VL53L0X e 4 TCRT5000 (V e G)',
                                                              'comum da chave DIP e botão de início'], L))
s.append(seta(290, 395, 328, 395, ''))
s.append(seta(590, 395, 648, 395, '5 V'))
s.append(seta(880, 395, 978, 395, '5 V e GND'))
s.append(f'<path d="M805 220 V 280 H 1460 V 400 H 1424" fill="none" stroke="{G}" stroke-width="2.4" '
         'stroke-dasharray="8 5" marker-end="url(#a)"/>')
s.append(texto(1000, 300, 'GND da ponte H no pino G da extensora: terra comum', 13, 'bold', 'middle', G))
s.append(caixa(60, 520, 1380, 80, '#f5f5f5', '#bdbdbd', rx=6, sw=1))
s.append(linhas(80, 548, ['Os motores recebem só a bateria 3S, pela chave liga/desliga dos motores e pela ponte H. A chave do módulo 18650 Battery Shield V3',
                         'liga e desliga toda a lógica, e o terra comum é necessário para a ponte H interpretar os sinais IN1 a IN4 do ESP32.'], 13.5, 20))
s.append('</svg>')
salva('eletrico_alimentacao', ''.join(s))

# ---------------------------------------------------------------- ligações completas
# Todos os módulos com os pinos e os fios, no lugar do desenho de protoboard do Fritzing. Cada GPIO usa um
# trio S, V e G da extensora; os fios do trio aparecem lado a lado: sinal (cor do grupo), V (3,3 V) e G (terra).
W, H = 1700, 1180
VC, GC, PC, UC = '#d81b60', '#212121', '#b71c1c', '#ad1457'
X0, X1, Y0, Y1 = 640, 1060, 110, 930
s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
     f'<rect width="{W}" height="{H}" fill="white"/>',
     texto(W / 2, 38, 'Ligações elétricas do robô: módulos, pinos e fios da montagem final', 21, 'bold', 'middle'),
     texto(W / 2, 63, 'Sem protoboard: cada GPIO usa um trio da placa extensora (sinal no S, 3,3 V no V e terra no G), '
           'com jumpers fêmea-fêmea nos pinos machos. Pinagem do firmware (config.h).', 13.5, anchor='middle', fill='#444')]


def fio(pts, cor, w=2.2, dash=''):
    d = 'M' + ' L'.join(f'{x},{y}' for x, y in pts)
    da = f' stroke-dasharray="{dash}"' if dash else ''
    return f'<path d="{d}" fill="none" stroke="{cor}" stroke-width="{w}" stroke-linejoin="round"{da}/>'


def pino(x, y, cor='#f9a825'):
    return f'<rect x="{x - 3.5}" y="{y - 3.5}" width="7" height="7" fill="{cor}" stroke="#5d4037" stroke-width="0.8"/>'


def modulo(x, y, w, h, tit, sub, cor, fundo='#eceff1'):
    r = caixa(x, y, w, h, fundo, cor, rx=6, sw=2) + texto(x + w / 2, y + 22, tit, 14, 'bold', 'middle', cor)
    if sub:
        r += texto(x + w / 2, y + 40, sub, 12, anchor='middle', fill='#455a64')
    return r


def rot(x, y, t, size=11.5, cor='#eceff1', ang=-90, weight='bold', anchor='start'):
    return (f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" font-weight="{weight}" fill="{cor}" '
            f'text-anchor="{anchor}" transform="rotate({ang} {x} {y})">{esc(t)}</text>')


# placa extensora com o ESP32
s.append(caixa(X0, Y0, X1 - X0, Y1 - Y0, '#37474f', '#1c262b', rx=10, sw=2))
s.append(caixa(770, 400, 160, 250, '#212c31', '#101619', rx=8, sw=1.5))
s.append(linhas(850, 470, ['ESP32', 'DevKit V1', '', 'ESP32-WROOM-32D'], 15, 22, anchor='middle', fill='#fff', weight='bold'))
s.append(texto(850, 625, 'sobre a extensora', 11.5, anchor='middle', fill='#b0bec5'))
s.append(texto((X0 + X1) / 2, Y0 + 290 - 30, 'Placa extensora de 30 pinos', 15, 'bold', 'middle', '#fff'))


def trio_dir(y, gpio, cor_s, nome, linhas_mod):
    """Trio na borda direita da extensora até o módulo à direita (pinos S, V e G em y, y+18, y+36)."""
    r = ''
    for k, (lab, c) in enumerate([('S', cor_s), ('V', VC), ('G', GC)]):
        yy = y + 18 * k
        r += fio([(X1, yy), (1150, yy)], c) + pino(X1, yy) + pino(1150, yy, '#90a4ae')
        r += texto(X1 - 10, yy + 4, lab, 11.5, 'bold', 'end', '#eceff1')
        r += texto(1158, yy + 4, linhas_mod[k], 11.5, fill='#263238')
    r += texto(X1 - 30, y + 22, f'GPIO {gpio}', 12, 'bold', 'end', '#fff')
    return r


def trio_esq(y, gpio, cor_s, ls):
    r = ''
    for k, (lab, c) in enumerate([('S', cor_s), ('V', VC), ('G', GC)]):
        yy = y + 18 * k
        r += fio([(560, yy), (X0, yy)], c) + pino(X0, yy) + pino(560, yy, '#90a4ae')
        r += texto(X0 + 10, yy + 4, lab, 11.5, 'bold', fill='#eceff1')
        r += texto(552, yy + 4, ls[k], 11.5, anchor='end', fill='#263238')
    r += texto(X0 + 30, y + 22, f'GPIO {gpio}', 12, 'bold', fill='#fff')
    return r


# sete VL53L0X à direita, barras de pinos do SDA e do SCL
tofs = [('LE', 17, '0x30', 'lateral esquerda'), ('FE', 23, '0x31', 'frontal esquerdo'), ('FC', 19, '0x32', 'frontal central'),
        ('FD', 18, '0x33', 'frontal direito'), ('LD', 5, '0x34', 'lateral direita'), ('TE', 16, '0x35', 'traseiro esquerdo'),
        ('TD', 4, '0x36', 'traseiro direito')]
XSDA, XSCL = 1515, 1600
ys = []
barras_pos = len(s)
for i, (n, g, end, desc) in enumerate(tofs):
    y = 140 + i * 108
    s.append(modulo(1150, y - 12, 270, 66, '', '', COR['tof'], '#e3f2fd'))
    s.append(texto(1285, y + 14, f'VL53L0X {n}', 14, 'bold', 'middle', COR['tof']))
    s.append(texto(1285, y + 32, f'{desc}, {end}', 11.5, anchor='middle', fill='#455a64'))
    s.append(trio_dir(y, g, COR['tof'], n, ['XSHUT', 'VIN', 'GND']))
    ya, yc = y + 2, y + 34
    s.append(fio([(1420, ya), (XSDA, ya)], COR['i2c']) + pino(1420, ya, '#90a4ae'))
    if i < len(tofs) - 1:   # o SCL passa por cima da barra do SDA, sem contato
        s.append(fio([(1420, yc), (XSDA - 13, yc)], '#0097a7') + fio([(XSDA + 13, yc), (XSCL, yc)], '#0097a7')
                 + f'<path d="M{XSDA - 13},{yc} A13,13 0 0 1 {XSDA + 13},{yc}" fill="none" stroke="white" stroke-width="6"/>'
                 + f'<path d="M{XSDA - 13},{yc} A13,13 0 0 1 {XSDA + 13},{yc}" fill="none" stroke="#0097a7" stroke-width="2.2"/>')
    else:
        s.append(fio([(1420, yc), (XSCL, yc)], '#0097a7'))
    s.append(pino(1420, yc, '#90a4ae'))
    s.append(texto(1412, ya + 4, 'SDA', 11, 'bold', 'end', COR['i2c']) + texto(1412, yc + 4, 'SCL', 11, 'bold', 'end', '#0097a7'))
    ys.append((ya, yc))
barras = []
for xb, cor, lab, k in ((XSDA, COR['i2c'], 'SDA', 0), (XSCL, '#0097a7', 'SCL', 1)):
    ytop, ybot = ys[0][k] - 20, ys[-1][k] + 12
    barras.append(caixa(xb - 8, ytop, 16, ybot - ytop, '#424242', '#212121', rx=2, sw=1))
    s.append(''.join(pino(xb, ya_yc[k]) for ya_yc in ys) + pino(xb, ytop + 8))
    yl = ys[-1][1] + 26 + 16 * k
    s.append(texto(xb, yl, f'barra {lab}', 12, 'bold', 'middle', cor))
s.insert(barras_pos, ''.join(barras))
# barras até os GPIO 21 e 22, por cima
s.append(fio([(XSDA, ys[0][0] - 12), (XSDA, 98), (1000, 98), (1000, Y0)], COR['i2c']) + pino(1000, Y0))
s.append(fio([(XSCL, ys[0][1] - 12), (XSCL, 86), (960, 86), (960, Y0)], '#0097a7') + pino(960, Y0))
s.append(rot(1000 - 4, Y0 + 12, 'S21', 11.5, '#eceff1', 90))
s.append(rot(960 - 4, Y0 + 12, 'S22', 11.5, '#eceff1', 90))

# quatro TCRT5000 à esquerda
tcrt = [('BFE', 34, 'frontal esquerdo'), ('BFD', 35, 'frontal direito'), ('BTE', 39, 'traseiro esquerdo'), ('BTD', 36, 'traseiro direito')]
for i, (n, g, desc) in enumerate(tcrt):
    y = 145 + i * 105
    s.append(modulo(330, y - 30, 230, 100, f'TCRT5000 {n}', desc, COR['borda'], '#e8f5e9'))
    s.append(trio_esq(y + 6, g, COR['borda'], ['A0', 'VCC', 'GND']))
    s.append(texto(552, y + 64, 'D0 sem fio', 11, anchor='end', fill='#9e9e9e'))

# ponte H, bateria 3S, BMS, chave dos motores e motores
s.append(modulo(330, 560, 230, 200, 'Ponte H HW-956', 'MOSFET, 10 A por canal', COR['ponte'], '#ffebee'))
for k, (lab, gl, c) in enumerate([('IN1', 'S25', COR['ponte']), ('IN2', 'S26', COR['ponte']), ('IN3', 'S27', COR['ponte']),
                                   ('IN4', 'S13', COR['ponte']), ('GND', 'G', GC)]):
    yy = 620 + k * 26
    s.append(fio([(560, yy), (X0, yy)], c) + pino(X0, yy) + pino(560, yy, '#90a4ae'))
    s.append(texto(552, yy + 4, lab, 11.5, 'bold', 'end', '#263238'))
    s.append(texto(X0 + 10, yy + 4, gl, 11.5, 'bold', fill='#eceff1'))
s.append(texto(X0 + 50, 676, 'GPIO 25, 26,', 12, 'bold', fill='#fff') + texto(X0 + 50, 692, '27 e 13; G', 12, 'bold', fill='#fff'))
s.append(texto(338, 628, 'VM (+)', 11.5, 'bold', fill=PC) + texto(338, 704, 'GND', 11.5, 'bold', fill=GC))
for k, x in enumerate((360, 395, 495, 530)):
    s.append(fio([(x, 760), (x, 840)], '#2e7d32' if k % 2 == 0 else '#f9a825', 2.6) + pino(x, 760))
    s.append(rot(x - 6, 790, f'OUT{k + 1}', 10.5, '#263238', -90, anchor='end'))
s.append(modulo(320, 840, 115, 62, 'Motor', 'esquerdo', COR['ponte'], '#ffebee'))
s.append(modulo(455, 840, 115, 62, 'Motor', 'direito', COR['ponte'], '#ffebee'))
s.append(texto(445, 922, 'JGB37-520, 12 V, 319 rpm', 11.5, anchor='middle', fill='#455a64'))
s.append(modulo(30, 360, 200, 140, 'Bateria 3S', '3 × LG 3200, 11,1 V', PC, '#ffebee'))
for k in range(3):
    s.append(caixa(45 + k * 60, 420, 50, 64, '#1565c0', '#0d47a1', rx=8, sw=1.2))
    s.append(texto(70 + k * 60, 457, f'C{k + 1}', 13, 'bold', 'middle', '#fff'))
s.append(modulo(30, 545, 200, 120, 'BMS 3S de 20 A', '', PC, '#fff3e0'))
for k, (x, lab) in enumerate(((55, 'B−'), (100, 'B1'), (145, 'B2'), (190, 'B+'))):
    s.append(fio([(x, 500), (x, 545)], GC if k == 0 else ('#ef6c00' if k < 3 else PC), 2.2) + pino(x, 545))
    s.append(texto(x + 5, 528, lab, 11, 'bold', fill='#263238'))
s.append(texto(120, 595, 'saída P+ e P−,', 12, anchor='middle', fill='#455a64'))
s.append(texto(120, 612, 'fio 22 AWG soldado', 12, anchor='middle', fill='#455a64'))
# P+ pela chave dos motores até o VM, P- até o GND da ponte
s.append(fio([(230, 625), (254, 625)], PC, 3) + f'<circle cx="256" cy="625" r="3.5" fill="{PC}"/>'
         + f'<line x1="256" y1="625" x2="292" y2="606" stroke="{PC}" stroke-width="3"/>'
         + f'<circle cx="296" cy="625" r="3.5" fill="{PC}"/>' + fio([(296, 625), (330, 625)], PC, 3) + pino(230, 625))
s.append(fio([(230, 648), (262, 648), (262, 700), (330, 700)], GC, 3) + pino(230, 648))
s.append(texto(225, 619, 'P+', 11, 'bold', 'end', PC) + texto(225, 652, 'P−', 11, 'bold', 'end', GC))
s.append(linhas(280, 566, ['chave', 'liga/desliga', 'dos motores'], 11.5, 13.5, anchor='middle', fill=PC, weight='bold'))

# lógica: módulo da bateria, cabo USB até a extensora; chave DIP e botão embaixo
s.append(modulo(40, 980, 360, 110, '18650 Battery Shield V3', 'célula 18650 da lógica no suporte', '#1565c0', '#e3f2fd'))
s.append(caixa(70, 1040, 150, 34, '#1565c0', '#0d47a1', rx=12, sw=1.2) + texto(145, 1062, 'célula 18650', 12, 'bold', 'middle', '#fff'))
s.append(linhas(310, 1046, ['chave ON/OFF', 'carga micro-USB', 'saída USB-A 5 V'], 11.5, 15, anchor='middle', fill='#263238'))
s.append(fio([(400, 1020), (680, 1020), (680, Y1)], UC, 5) + pino(680, Y1))
s.append(texto(540, 1010, 'cabo USB-A para USB-C: 5 V e GND', 12.5, 'bold', 'middle', UC))
s.append(rot(684, Y1 - 10, 'USB-C', 11.5, '#eceff1', -90))
dip = [(760, 'S12', 'via 1 (Rush)'), (795, 'S14', 'via 2 (Flank)'), (830, 'S32', 'via 3 (Fan out)'), (865, 'S15', 'via 4 (rastreio)')]
s.append(modulo(740, 1000, 145, 70, 'Chave DIP', '4 vias', COR['dip'], '#f3e5f5'))
for x, lab, d in dip:
    s.append(fio([(x, 1000), (x, Y1)], COR['dip']) + pino(x, Y1) + pino(x, 1000, '#90a4ae'))
    s.append(rot(x + 4, Y1 - 10, lab, 11.5, '#eceff1', -90))
s.append(fio([(760, 1070), (760, 1088), (920, 1088), (920, Y1)], VC) + pino(920, Y1))
for x in (795, 830, 865):
    s.append(fio([(x, 1070), (x, 1088)], VC) + f'<circle cx="{x}" cy="1088" r="3" fill="{VC}"/>')
s.append(rot(924, Y1 - 10, 'V15', 11.5, '#eceff1', -90))
s.append(texto(812, 1108, 'vias 1 a 4 no S; lado comum unido no V (3,3 V)', 11.5, anchor='middle', fill='#263238'))
s.append(modulo(950, 1000, 110, 70, 'Botão', 'de início', COR['botao'], '#fff3e0'))
s.append(fio([(980, 1000), (980, Y1)], COR['botao']) + pino(980, Y1) + fio([(1030, 1000), (1030, Y1)], VC) + pino(1030, Y1))
s.append(rot(984, Y1 - 10, 'S2', 11.5, '#eceff1', -90) + rot(1034, Y1 - 10, 'V2', 11.5, '#eceff1', -90))
s.append(texto(1005, 1088, 'sem resistor', 11.5, anchor='middle', fill='#263238'))

# legenda
lx, ly = 1110, 985
s.append(caixa(lx, ly - 22, 560, 182, '#fafafa', '#bdbdbd', rx=6, sw=1))
leg = [(COR['tof'], 'XSHUT dos VL53L0X'), (COR['i2c'], 'SDA (barra de pinos)'), ('#0097a7', 'SCL (barra de pinos)'),
       (COR['borda'], 'A0 dos TCRT5000 (ADC1)'), (COR['ponte'], 'IN1 a IN4 da ponte H'), (COR['dip'], 'chave DIP'),
       (COR['botao'], 'botão de início'), (VC, '3,3 V (pino V do trio)'), (GC, 'terra (pino G), comum a tudo'),
       (PC, 'potência da bateria 3S'), (UC, 'cabo USB de 5 V da lógica'), ('#f9a825', 'pino macho')]
s.append(linhas(lx + 14, ly + 6 * 21 + 2, ['Barra de pinos: pedaço de barra de pinos macho com a base dos 8 pinos soldada entre si;',
                                          'a barra do SDA vai ao S do GPIO 21 e a do SCL, ao S do GPIO 22.'], 11.5, 15, fill='#263238'))
for i, (c, t) in enumerate(leg):
    x = lx + 14 + (i % 2) * 280; y = ly + (i // 2) * 21
    if c == '#f9a825':
        s.append(pino(x + 11, y - 4))
    else:
        s.append(f'<line x1="{x}" y1="{y - 4}" x2="{x + 22}" y2="{y - 4}" stroke="{c}" stroke-width="3.5"/>')
    s.append(texto(x + 30, y, t, 12))
s.append('</svg>')
salva('eletrico_ligacoes', ''.join(s))

print('ok')
