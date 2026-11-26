"""Gera as figuras novas do relatório final em SVG e PDF (rsvg-convert e Graphviz).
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
        ('3V3', 'alim', 'V: 3,3 V do TPS63070, comum da chave DIP')]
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
s.append(bloco(60, 340, 230, 110, 'Célula 18650', ['íon de lítio', '3,0 V a 4,2 V'], L))
s.append(bloco(360, 340, 200, 110, 'Chave KCD1', ['liga e desliga', 'só a lógica'], L))
s.append(bloco(630, 340, 250, 110, 'TPS63070', ['conversor buck-boost', 'saída de 3,3 V', 'por jumper'], L))
s.append(bloco(980, 320, 440, 160, 'Placa extensora do ESP32', ['pinos V (3,3 V) e G (terra) de cada trio', 'ESP32 DevKit V1',
                                                              '7 VL53L0X (VIN e GND)', '4 TCRT5000 (VCC e GND)',
                                                              'comum da chave DIP e botão de início'], L))
s.append(seta(290, 395, 358, 395, '+ da célula'))
s.append(seta(560, 395, 628, 395, 'entrada'))
s.append(seta(880, 395, 978, 395, '3,3 V e GND'))
s.append(f'<path d="M755 220 V 280 H 1460 V 400 H 1424" fill="none" stroke="{G}" stroke-width="2.4" '
         'stroke-dasharray="8 5" marker-end="url(#a)"/>')
s.append(texto(1000, 300, 'GND da ponte H no pino G da extensora: terra comum', 13, 'bold', 'middle', G))
s.append(caixa(60, 520, 1380, 80, '#f5f5f5', '#bdbdbd', rx=6, sw=1))
s.append(linhas(80, 548, ['Os motores nunca recebem a saída do TPS63070, que não admite carga indutiva. A chave KCD1 corta só a célula da lógica,',
                         'e o terra comum é necessário para a ponte H interpretar os sinais IN1 a IN4 do ESP32.'], 13.5, 20))
s.append('</svg>')
salva('eletrico_alimentacao', ''.join(s))

# ---------------------------------------------------------------- situação final do Kanban
kan = open(E + '01_kanban/atualizado/Kanban.tex', encoding='utf8').read()
info = {}
for m in re.finditer(r'^(?:\\rowcolor\{lightgray\}\s*)?(.+?) & (\d+) & ([^&]+?) & ([^&\\]+?) \\\\', kan, re.M):
    info[m.group(1).strip()] = (m.group(2), m.group(3).strip(), m.group(4).strip())
sit = kan[kan.index('label{tab:situacao}'):]
cards = []
frente = None
for ln in sit.splitlines():
    mf = re.match(r'\\multicolumn\{3\}\{l\}\{\\textit\{(.+?)\}\}', ln)
    if mf:
        frente = mf.group(1)
        continue
    m = re.match(r'^(?:\\rowcolor\{lightgray\}\s*)?(.+?) & (.+?) & (.+?) \\\\', ln)
    if m and frente and not m.group(1).startswith('\\textbf'):
        cards.append((frente, m.group(1).strip(), m.group(2).strip()))
    if '\\end{xltabular}' in ln:
        break
assert len(cards) == 39, len(cards)


def limpa(t):
    t = t.replace('$\\leq$', '≤').replace('$\\times$', '×').replace('$\\rightarrow$', '→').replace('\\,', ' ')
    t = t.replace('``', '“').replace("''", '”').replace('\\_', '_').replace('{', '').replace('}', '')
    return t


grupo = {'Concluída': 'Concluídos', 'Entregue': 'Concluídos', 'Concluída com mudança': 'Concluídos com mudança',
         'Alterada': 'Concluídos com mudança', 'Parcial': 'Parciais ou em andamento',
         'Em andamento': 'Parciais ou em andamento', 'Sem registro no repositório': 'Sem registro no repositório'}
cores = {'Projeto Mecânico': '#c62828', 'Projeto Elétrico': '#ef6c00', 'Software (Máquina de Estados)': '#1565c0',
         'Documentação': '#2e7d32'}
cols = ['Concluídos', 'Concluídos com mudança', 'Parciais ou em andamento', 'Sem registro no repositório']
por = {c: [] for c in cols}
for f, n, st in cards:
    comp, atr, resp = info.get(n, ('', '', ''))
    por[grupo[st]].append((f, limpa(n), comp, resp))
cw, gap, x0 = 300, 18, 30
sub = {'Concluídos': 2, 'Concluídos com mudança': 1, 'Parciais ou em andamento': 1, 'Sem registro no repositório': 1}
W = x0 * 2 + sum(sub[c] * cw + (sub[c] - 1) * 10 for c in cols) + gap * (len(cols) - 1)
card_h = 62
rows = max((len(por[c]) + sub[c] - 1) // sub[c] for c in cols)
H = 150 + rows * (card_h + 10) + 70
s = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
     f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
     texto(W / 2, 36, 'Situação final dos 39 cartões do quadro Kanban do projeto', 20, 'bold', 'middle')]
x = x0
for c in cols:
    n = sub[c]
    wcol = n * cw + (n - 1) * 10
    s.append(caixa(x - 8, 56, wcol + 16, H - 56 - 50, '#eceff1', '#cfd8dc', rx=10, sw=1))
    s.append(texto(x + wcol / 2, 84, f'{c} ({len(por[c])})', 16, 'bold', 'middle', '#263238'))
    for k, (f, nome, comp, resp) in enumerate(por[c]):
        cx_ = x + (k % n) * (cw + 10)
        cy_ = 104 + (k // n) * (card_h + 10)
        cor = cores[f]
        s.append(caixa(cx_, cy_, cw, card_h, '#ffffff', '#b0bec5', rx=6, sw=1))
        s.append(f'<rect x="{cx_}" y="{cy_}" width="7" height="{card_h}" rx="3" fill="{cor}"/>')
        ls = textwrap.wrap(nome, 40)[:2]
        s.append(linhas(cx_ + 16, cy_ + 20, ls, 12.5, 16, weight='bold'))
        rod = (f'complexidade {comp} · ' if comp else '') + (resp if resp else '')
        s.append(texto(cx_ + 16, cy_ + card_h - 9, rod[:52], 11, fill='#546e7a'))
    x += wcol + gap
lx = x0
for f, cor in cores.items():
    s.append(f'<rect x="{lx}" y="{H - 34}" width="22" height="12" fill="{cor}"/>')
    s.append(texto(lx + 30, H - 23, f, 13))
    lx += 60 + len(f) * 7.3
s.append('</svg>')
salva('kanban_final', ''.join(s))

# ---------------------------------------------------------------- diagramas SysML de requisitos
req = open(E + '02_analise_de_requisitos/atualizado/AnaliseRequisitos.tex', encoding='utf8').read()
corpo = req[req.index('label{tab:req}'):req.index('\\end{xltabular}', req.index('label{tab:req}'))]
reqs = []
for ln in corpo.splitlines():
    m = re.match(r'^(?:\\rowcolor\{lightgray\}\s*)?(R[A-Z]*\d\d) & (.+) & (.+?) & ([IT]) & ([AMB]) \\\\', ln)
    if m:
        reqs.append(m.groups())
assert len(reqs) == 37, len(reqs)


def tx(t):
    t = re.sub(r'\\texttt\{([^}]*)\}', r'\1', t)
    t = re.sub(r'\\textit\{([^}]*)\}', r'\1', t)
    t = t.replace('I\\textsuperscript{2}C', 'I²C').replace('$\\times$', '×').replace('--', '–')
    t = re.sub(r'(\d+(?:,\d+)?)\\,mm', lambda m: (('%.3f' % (float(m.group(1).replace(',', '.')) / 10)).rstrip('0').rstrip('.').replace('.', ',') + ' cm'), t)
    t = t.replace('\\,', ' ').replace('\\', '').replace('{', '').replace('}', '')
    t = t.replace('desde que não se separe fisicamente', 'desde que continue como uma peça única')
    t = t.replace('avançar para empurrá-lo', 'avançar para empurrar o oponente')
    return t


fontes_nome = {'2': 'Item 2: especificações dos robôs', '3': 'Item 3: a partida', '4': 'Item 4: o dojô',
               '5.1': 'Item 5.1: os robôs', '5.2': 'Item 5.2: restrições', '6': 'Itens 6 a 8: partida e duração',
               '9': 'Item 9: Yukô e violações', '10': 'Item 10: penalidades', 'K': 'Quadro Kanban: decisões de projeto',
               'D': 'Documentação dos componentes'}


def fontes(f):
    r = set()
    f = tx(f)
    for m in re.finditer(r'R?(\d+)(?:\.(\d+))?', f):
        a, b = m.group(1), m.group(2)
        if a == '5':
            r.add('5.' + (b if b in ('1', '2') else '1'))
        elif a in ('6', '7', '8'):
            r.add('6')
        elif a in ('2', '3', '4', '9', '10'):
            r.add(a)
    if re.search(r'(^|[ ;,])K($|[ ,;])', f):
        r.add('K')
    if re.search(r'(^|[ ;,])D($|[ ,;])', f):
        r.add('D')
    return sorted(r, key=lambda k: list(fontes_nome).index(k))


cats = {'RF': 'Requisitos funcionais', 'RQ': 'Requisitos de qualidade', 'RP': 'Requisitos de performance',
        'RAI': 'Requisitos de ambiente e interface', 'RRF': 'Requisitos de recurso e físicos'}
risco = {'A': 'alto', 'M': 'médio', 'B': 'baixo'}
verif = {'I': 'inspeção', 'T': 'teste'}


def sysml(nome, prefixos, titulo):
    sel = [r for r in reqs if re.match(r'(RF|RQ|RP|RAI|RRF)', r[0]).group(1) in prefixos]
    usadas = []
    for r in sel:
        for k in fontes(r[2]):
            if k not in usadas:
                usadas.append(k)
    usadas.sort(key=lambda k: list(fontes_nome).index(k))
    g = ['digraph G {', 'graph [rankdir=TB, nodesep=0.25, ranksep=1.1, fontname="Liberation Sans", splines=true, '
         'newrank=true, labelloc=t, fontsize=20, label=<<B>' + esc(titulo) + '</B><BR/><FONT POINT-SIZE="12">Setas tracejadas: «trace» do requisito para a fonte.</FONT>>];',
         'node [shape=plain, fontname="Liberation Sans"]; edge [style=dashed, arrowhead=open, color="#555555", penwidth=1.1];']
    g.append('subgraph cluster_fontes { label=<<B>Fontes</B>>; fontsize=15; style="rounded,filled"; fillcolor="#f3f3f3"; color="#9e9e9e";')
    for k in usadas:
        g.append(f'F{k.replace(".", "_")} [label=<<TABLE BORDER="1" CELLBORDER="0" CELLPADDING="6" BGCOLOR="#ffffff" COLOR="#616161">'
                 f'<TR><TD><FONT POINT-SIZE="10">«block»</FONT></TD></TR><TR><TD><B>{esc(fontes_nome[k])}</B></TD></TR></TABLE>>];')
    g.append('}')
    linhas_ids = []
    for p in prefixos:
        g.append(f'subgraph cluster_{p} {{ label=<<B>{esc(cats[p])}</B>>; fontsize=15; style="rounded"; color="#2e7d32"; penwidth=1.5;')
        doc = [r for r in sel if re.match(r'(RF|RQ|RP|RAI|RRF)', r[0]).group(1) == p]
        for (rid, desc, fon, ver, ris) in doc:
            ls = textwrap.wrap(tx(desc), 46)
            corpo_t = '<BR ALIGN="LEFT"/>'.join(esc(l) for l in ls) + '<BR ALIGN="LEFT"/>'
            g.append(f'{rid} [label=<<TABLE BORDER="1" CELLBORDER="0" CELLSPACING="0" CELLPADDING="4" COLOR="#2e7d32">'
                     f'<TR><TD BGCOLOR="#c8e6c9"><FONT POINT-SIZE="10">«requirement»</FONT><BR/><B>{rid}</B></TD></TR>'
                     f'<TR><TD ALIGN="LEFT" BALIGN="LEFT"><FONT POINT-SIZE="10">text = {corpo_t}</FONT></TD></TR>'
                     f'<TR><TD ALIGN="LEFT"><FONT POINT-SIZE="10">source = {esc(tx(fon))}<BR ALIGN="LEFT"/>'
                     f'verifyMethod = {verif[ver]}; risk = {risco[ris]}<BR ALIGN="LEFT"/></FONT></TD></TR></TABLE>>];')
        for i in range(0, len(doc), 4):
            row = [r[0] for r in doc[i:i + 4]]
            g.append('{ rank=same; ' + '; '.join(row) + '; }')
            for a, b in zip(row, row[1:]):
                g.append(f'{a} -> {b} [style=invis];')
            linhas_ids.append(row)
        g.append('}')
    for a, b in zip(linhas_ids, linhas_ids[1:]):
        g.append(f'{a[0]} -> {b[0]} [style=invis, weight=10];')
    for (rid, desc, fon, ver, ris) in sel:
        for k in fontes(fon):
            g.append(f'F{k.replace(".", "_")} -> {rid} [dir=back];')
    if linhas_ids:
        g.append('{ rank=same; ' + '; '.join('F' + k.replace('.', '_') for k in usadas) + '; }')
    
    g.append('}')
    dotp = os.path.join(OUT, nome + '.dot')
    open(dotp, 'w', encoding='utf8').write('\n'.join(g))
    subprocess.run(['dot', '-Tsvg', dotp, '-o', os.path.join(OUT, nome + '.svg')], check=True)
    subprocess.run(['rsvg-convert', '-f', 'pdf', '-o', os.path.join(OUT, nome + '.pdf'), os.path.join(OUT, nome + '.svg')], check=True)
    os.remove(dotp)


sysml('requisitos_funcionais', ['RF'], 'Diagrama de requisitos funcionais (SysML)')
sysml('requisitos_qualidade_performance', ['RQ', 'RP'], 'Diagrama de requisitos de qualidade e de performance (SysML)')
sysml('requisitos_ambiente_fisicos', ['RAI', 'RRF'], 'Diagrama de requisitos de ambiente, interface, recurso e físicos (SysML)')
print('ok')
