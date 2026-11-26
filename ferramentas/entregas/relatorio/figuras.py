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
        ('D22', 'i2c', 'SCL dos 7 VL53L0X (emenda soldada)'), ('TX0', None, ''), ('RX0', None, ''),
        ('D21', 'i2c', 'SDA dos 7 VL53L0X (emenda soldada)'),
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
s.append(bloco(630, 110, 250, 110, 'Ponte H HW-956', ['bornes VM e GND', '3 V a 18 V, 10 A por canal', 'PWM de 1 kHz'], P))
s.append(bloco(980, 70, 230, 80, 'Motor esquerdo', ['JGB37-520, 12 V, 319 rpm'], P))
s.append(bloco(980, 180, 230, 80, 'Motor direito', ['JGB37-520, 12 V, 319 rpm'], P))
s.append(seta(290, 165, 358, 165, 'fio 22 AWG'))
s.append(seta(560, 165, 628, 165, 'B+ e B−'))
s.append(seta(880, 140, 978, 112, 'saída A'))
s.append(seta(880, 190, 978, 218, 'saída B', ly=16))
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
s.append(f'<path d="M755 220 V 280 H 1460 V 400 H 1424" fill="none" stroke="{G}" stroke-width="2.4" '
         'stroke-dasharray="8 5" marker-end="url(#a)"/>')
s.append(texto(1000, 300, 'GND da ponte H no pino G da extensora: terra comum', 13, 'bold', 'middle', G))
s.append(caixa(60, 520, 1380, 80, '#f5f5f5', '#bdbdbd', rx=6, sw=1))
s.append(linhas(80, 548, ['Os motores recebem só a bateria 3S, pela ponte H. A chave do módulo 18650 Battery Shield V3 liga e desliga toda a lógica,',
                         'e o terra comum é necessário para a ponte H interpretar os sinais IN1 a IN4 do ESP32.'], 13.5, 20))
s.append('</svg>')
salva('eletrico_alimentacao', ''.join(s))

print('ok')
