"""Troca o chassi antigo pelo LAB3-B (16/11/2026) nas malhas das páginas 3D da montagem e do combate.

Montagem (doc/montagem/pecas.js): base, frente e laterais passam a ser as peças do LAB3-B; o resto
(topo, hastes, suportes, componentes e fios) continua. Combate (doc/combate/malhas.js): a malha "base"
passa a ser a base com a rampa do LAB3-B e a "corpo", as laterais do LAB3-B com o topo.
Referencial: x_robô = 51 - x, y_robô = -y, z_robô = z + 3 (giro de 180 graus em z, sem espelhar).

Uso, da raiz do repositório: python ferramentas/entregas/pecas/lab3b_paginas.py
Precisa de: pip install trimesh numpy networkx scipy fast-simplification
"""
import base64, json, os, subprocess, sys, tempfile
import numpy as np, trimesh

sys.path.insert(0, 'ferramentas')
from exporta_pecas import compacta  # noqa: E402

tmp = tempfile.mkdtemp()
subprocess.run([sys.executable, 'ferramentas/cad_cotas/limpa_frente1.py', 'cad/stl/LAB3-B.stl', tmp + '/limpo.stl'], check=True)
pecas = next(a for a in json.load(open('cad/stl/indice.json')) if a['arquivo'] == 'LAB3-B.stl')['pecas']
grupos = {p['nome']: [] for p in pecas}
for pedaco in trimesh.load(tmp + '/limpo.stl', force='mesh').split(only_watertight=False):
    c = pedaco.bounds.mean(0)
    cand = [(np.prod(np.subtract(p['max'], p['min'])), p['nome']) for p in pecas
            if np.all(c >= np.array(p['min']) - 0.6) and np.all(c <= np.array(p['max']) + 0.6)]
    if cand:
        grupos[min(cand)[1]].append(pedaco)


def robo(nomes, extra=()):
    m = trimesh.util.concatenate([p for n in nomes for p in grupos[n]] + [trimesh.load(f, force='mesh') for f in extra])
    v = m.vertices
    m = trimesh.Trimesh(np.c_[51 - v[:, 0], -v[:, 1], v[:, 2] + 3], m.faces, process=True)
    if m.volume < 0:
        m.invert()
    return m


def le(arq):
    t = open(arq, encoding='utf-8').read()
    return t[:t.index('{')], json.loads(t[t.index('{'):t.rindex('}') + 1]), t[t.rindex('}') + 1:]


# montagem
pre, d, pos = le('doc/montagem/pecas.js')
for nome, partes in [('base', ['Base']), ('frente', ['Frente1', 'Frente2']), ('laterais', ['Lateral_L', 'Lateral_R'])]:
    m = robo(partes)
    d[nome] = compacta(m, np.zeros((len(m.faces), 3), np.uint8), False)
    print('montagem', nome, d[nome]['nv'], d[nome]['min'], d[nome]['max'])
# tampa superior em duas partes e hastes sobre as rodas (02/12/2026), no mesmo referencial do CAD
for nome, arqs in [('topo', ['cad/stl/Topo.stl', 'cad/stl/Topo_2.stl']), ('hastes', ['cad/stl/Haste_L.stl', 'cad/stl/Haste_R.stl'])]:
    m = robo([], arqs)
    d[nome] = compacta(m, np.zeros((len(m.faces), 3), np.uint8), False)
    print('montagem', nome, d[nome]['nv'], d[nome]['min'], d[nome]['max'])
open('doc/montagem/pecas.js', 'w', encoding='utf-8').write(pre + json.dumps(d, separators=(',', ':')) + pos)

# combate (referencial do three.js: x para a frente, y para cima, z = -y_robô)
pre, d, pos = le('doc/combate/malhas.js')
for nome, partes, extra in [('base', ['Base', 'Frente1', 'Frente2'], ()), ('corpo', ['Lateral_L', 'Lateral_R'], ['cad/stl/Topo.stl', 'cad/stl/Topo_2.stl'])]:
    # sem simplificar: a decimação some com as placas finas da rampa
    m = robo(partes, extra)
    v = m.vertices
    m = trimesh.Trimesh(np.c_[v[:, 0], v[:, 2], -v[:, 1]], m.faces, process=True)
    if m.volume < 0:
        m.invert()
    sm = trimesh.graph.smooth_shade(m, angle=np.radians(35))
    vv, f = sm.vertices, sm.faces
    d[nome] = {'p': base64.b64encode(np.round(vv / 0.01).astype(np.int16).tobytes()).decode(),
               'n': base64.b64encode(np.round(sm.vertex_normals * 127).astype(np.int8).tobytes()).decode(),
               'i': base64.b64encode((f.astype(np.uint16) if len(vv) < 65536 else f.astype(np.uint32)).tobytes()).decode(),
               'i32': len(vv) >= 65536, 'nv': int(len(vv))}
    print('combate', nome, len(f), np.round(m.bounds, 1).tolist())
open('doc/combate/malhas.js', 'w', encoding='utf-8').write(pre + json.dumps(d, separators=(',', ':')) + pos)
