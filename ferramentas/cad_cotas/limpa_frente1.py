"""Prepara o LAB3-B.stl para as imagens com cotas.

No STL de 16/11/2026, a metade direita da rampa (Frente1) veio como 1218 pedaços soltos e duas
cópias de um pedaço de 241 triângulos. A forma coincide com o espelho da Frente2 (até 1 mm), mas a
malha solta aparece como um leque de triângulos no desenho. Para as imagens, esses pedaços saem e o
espelho da Frente2 (o sólido de 1686 triângulos) entra no lugar. O STL do repositório não muda.

Uso: python limpa_frente1.py cad/stl/LAB3-B.stl SAIDA.stl
Precisa de: pip install trimesh numpy networkx
"""
import sys

import numpy as np
import trimesh

m = trimesh.load(sys.argv[1], force="mesh")
pedacos = m.split(only_watertight=False)
frente2 = [p for p in pedacos if len(p.faces) == 1686]
if len(frente2) != 1:
    sys.exit("Frente2 (1686 triângulos) não encontrada: o STL mudou, confira o script")
espelho = frente2[0].copy()
espelho.apply_transform(np.diag([1, -1, 1, 1]))
espelho.invert()


def da_frente1(p):
    # as duas cópias de 241 triângulos e os pedaços pequenos da metade direita da rampa
    b = p.bounds
    return len(p.faces) == 241 or (len(p.faces) < 100 and b[0][1] > -0.01 and b[1][0] < 2 and b[0][0] > -50)


fica = [p for p in pedacos if not da_frente1(p)]
saida = trimesh.util.concatenate(fica + [espelho])
saida.export(sys.argv[2])
print(f"{len(pedacos) - len(fica)} pedaços da Frente1 trocados pelo espelho da Frente2; {len(saida.faces)} triângulos")
