"""Separa as peças do LAB3-B que mudaram desde o projeto mecânico de 18/10 (base, placa da rampa e lateral).

Cada pedaço solto da malha vai para a peça do indice.json cuja caixa contém o centro dele (a menor caixa,
quando mais de uma contém). A malha de entrada é a saída do ferramentas/cad_cotas/limpa_frente1.py, com a
metade direita da rampa trocada pelo espelho da esquerda.

Uso: python separa_pecas.py cad/stl/indice.json modelo_limpo.stl PASTA_DE_SAIDA
Precisa de: pip install trimesh numpy networkx
"""
import json
import sys

import numpy as np
import trimesh

indice, malha, saida = sys.argv[1:4]
pecas = next(a for a in json.load(open(indice)) if a['arquivo'] == 'LAB3-B.stl')['pecas']
m = trimesh.load(malha, force='mesh')
grupos = {p['nome']: [] for p in pecas}
for pedaco in m.split(only_watertight=False):
    centro = pedaco.bounds.mean(axis=0)
    cand = []
    for p in pecas:
        mn, mx = np.array(p['min']) - 0.6, np.array(p['max']) + 0.6
        if np.all(centro >= mn) and np.all(centro <= mx):
            cand.append((np.prod(np.array(p['max']) - np.array(p['min'])), p['nome']))
    if cand:
        grupos[min(cand)[1]].append(pedaco)
for nome in ['Base', 'Frente2', 'Lateral_L']:
    peca = trimesh.util.concatenate(grupos[nome])
    peca.export(f'{saida}/{nome}.stl')
    print(nome, np.round(peca.bounds, 2).tolist(), round(abs(peca.volume) / 1000, 3), 'cm3')
