"""Estilo comum dos diagramas de blocos do relatório (alimentação, leitura dos sensores, ciclo do
rastreador e cinemática). Mesma linguagem visual dos diagramas de ligações: letra sem serifa,
caixa branca com borda colorida, título em negrito na cor do grupo e detalhe em cinza.

Hierarquia: título da figura (24 px, negrito) > subtítulo (16 px, cinza) > rótulo de grupo
(15 px, negrito, maiúsculas) > título do bloco (18 px, negrito) > detalhe (15,5 px) > rótulo de seta (14,5 px)."""
import html, os, subprocess

FONT = "Liberation Sans, DejaVu Sans, Arial, sans-serif"
TINTA = '#263238'      # texto principal
CINZA = '#546e7a'      # detalhe
SETA = '#37474f'       # conexão comum
COR = {'pot': '#c62828', 'log': '#1565c0', 'ok': '#2e7d32', 'out': '#e65100', 'roxo': '#6a1b9a',
       'cinza': '#78909c', 'terra': '#37474f'}
FUNDO = {'pot': '#fdf1f0', 'log': '#eef4fb', 'ok': '#eff7ef', 'out': '#fff5eb', 'roxo': '#f5effa', 'cinza': '#f4f6f7'}


def esc(s):
    return html.escape(s, quote=True)


def salva(out, nome, svg):
    p = os.path.join(out, nome + '.svg')
    open(p, 'w', encoding='utf8').write(svg)
    subprocess.run(['rsvg-convert', '-f', 'pdf', '-o', os.path.join(out, nome + '.pdf'), p], check=True)


def texto(x, y, s, size=15.5, weight='normal', anchor='start', fill=TINTA, extra=''):
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-family="{FONT}" font-size="{size}" font-weight="{weight}" '
            f'text-anchor="{anchor}" fill="{fill}" {extra}>{esc(s)}</text>')


def inicio(W, H, titulo, sub):
    cores = sorted(set(COR.values()) | {SETA})
    m = ''.join(f'<marker id="p{c[1:]}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" '
                f'markerUnits="userSpaceOnUse" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{c}"/></marker>'
                for c in cores)
    m = m.replace('markerWidth="7" markerHeight="7" markerUnits="userSpaceOnUse"', 'markerWidth="11" markerHeight="11" markerUnits="userSpaceOnUse"')
    return [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
            f'<defs>{m}</defs>', f'<rect width="{W}" height="{H}" fill="white"/>',
            texto(W / 2, 38, titulo, 24, 'bold', 'middle'),
            texto(W / 2, 64, sub, 16, 'normal', 'middle', CINZA)]


def grupo(x, y, w, h, cor, rotulo, direita=False):
    c, f = COR[cor], FUNDO[cor]
    lw = len(rotulo) * 9.6 + 24
    px = x + w - 14 - lw if direita else x + 14
    return (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="12" fill="{f}" stroke="{c}" stroke-opacity="0.45" stroke-width="1.5"/>'
            f'<rect x="{px:.0f}" y="{y - 13}" width="{lw:.0f}" height="26" rx="13" fill="{c}"/>'
            + texto(px + lw / 2, y + 5, rotulo, 14.5, 'bold', 'middle', '#fff', 'letter-spacing="0.6"'))


def no(x, y, w, h, cor, titulo, detalhes=(), num=None, fundo='#fff'):
    c = COR[cor]
    out = [f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="8" fill="{fundo}" stroke="{c}" stroke-width="2.2"/>']
    n = len(detalhes)
    bloco_h = 22 + n * 20
    y0 = y + (h - bloco_h) / 2 + 17
    tx = x + w / 2
    if num is not None:
        out.append(f'<circle cx="{x + 18}" cy="{y + 18}" r="12" fill="{c}"/>')
        out.append(texto(x + 18, y + 23.5, str(num), 14, 'bold', 'middle', '#fff'))
    out.append(texto(tx, y0, titulo, 18, 'bold', 'middle', c))
    for i, d in enumerate(detalhes):
        out.append(texto(tx, y0 + 24 + i * 20, d, 15.5, 'normal', 'middle', CINZA))
    return ''.join(out)


def etiqueta(x, y, s, cor=SETA, size=14.5, anchor='middle', peso='normal'):
    w = len(s) * size * 0.54 + 12
    xr = x - w / 2 if anchor == 'middle' else (x - 6 if anchor == 'start' else x - w + 6)
    return (f'<rect x="{xr:.1f}" y="{y - size + 1:.1f}" width="{w:.1f}" height="{size + 7:.1f}" rx="4" fill="white" fill-opacity="0.95"/>'
            + texto(x, y + 2, s, size, peso, anchor, cor))


def seta(pts, cor=SETA, rot=None, rpos=None, tracejado=None, sw=2.2, ponta=True, duas=False):
    d = 'M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts)
    t = f' stroke-dasharray="{tracejado}"' if tracejado else ''
    mk = f' marker-end="url(#p{cor[1:]})"' if ponta else ''
    if duas:
        mk += f' marker-start="url(#p{cor[1:]})"'
    out = f'<path d="{d}" fill="none" stroke="{cor}" stroke-width="{sw}" stroke-linejoin="round"{t}{mk}/>'
    if rot:
        if rpos is None:
            (x1, y1), (x2, y2) = pts[0], pts[1]
            rpos = ((x1 + x2) / 2, (y1 + y2) / 2 - 9)
        out += etiqueta(rpos[0], rpos[1], rot, cor if cor != SETA else TINTA)
    return out


def legenda(x, y, itens, passo=None):
    out = []
    for cor, tipo, t in itens:
        c = COR.get(cor, cor)
        if tipo == 'caixa':
            out.append(f'<rect x="{x}" y="{y - 12}" width="26" height="16" rx="4" fill="#fff" stroke="{c}" stroke-width="2.2"/>')
        elif tipo == 'linha':
            out.append(f'<line x1="{x}" y1="{y - 4}" x2="{x + 26}" y2="{y - 4}" stroke="{c}" stroke-width="2.4"/>')
        elif tipo == 'trac':
            out.append(f'<line x1="{x}" y1="{y - 4}" x2="{x + 26}" y2="{y - 4}" stroke="{c}" stroke-width="2.4" stroke-dasharray="6 4"/>')
        elif tipo == 'pont':
            out.append(f'<line x1="{x}" y1="{y - 4}" x2="{x + 26}" y2="{y - 4}" stroke="{c}" stroke-width="2.4" stroke-dasharray="2 4" stroke-linecap="round"/>')
        out.append(texto(x + 34, y + 1, t, 15, 'normal', 'start', TINTA))
        x += 34 + len(t) * 8.1 + (passo or 34)
    return ''.join(out)
