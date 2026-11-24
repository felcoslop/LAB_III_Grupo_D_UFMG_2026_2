#!/bin/sh
# Gera os desenhos da base, da placa da rampa e da lateral do LAB3-B (doc/entregas/04_projeto_mecanico/atualizado/figuras/lab3b_*.png).
# Precisa de: Node.js com o playwright (e o Chromium dele), python3 com trimesh, numpy, networkx e Pillow.
# Uso, da raiz do repositório: sh ferramentas/entregas/pecas/gera.sh
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../.." && pwd)
TMP="$AQUI/tmp"
mkdir -p "$TMP/folhas"
[ -d "$AQUI/node_modules/three" ] || (cd "$AQUI" && npm install --no-save three@0.160.0)
cp "$AQUI/node_modules/three/build/three.module.min.js" "$TMP/three.module.js"
sed "s#from 'three'#from './three.module.js'#" "$AQUI/node_modules/three/examples/jsm/loaders/STLLoader.js" > "$TMP/STLLoader.js"
cp "$RAIZ/ferramentas/cad_cotas/pagina.html" "$TMP/"
python3 "$RAIZ/ferramentas/cad_cotas/limpa_frente1.py" "$RAIZ/cad/stl/LAB3-B.stl" "$TMP/modelo_limpo.stl"
python3 "$AQUI/separa_pecas.py" "$RAIZ/cad/stl/indice.json" "$TMP/modelo_limpo.stl" "$TMP"
printf '[{"nome":"base","arquivo":"Base.stl"},{"nome":"frente","arquivo":"Frente2.stl"},{"nome":"lateral","arquivo":"Lateral_L.stl"}]' > "$TMP/pecas.json"
cd "$TMP"
NODE_PATH="${NODE_PATH:-$(npm root -g)}" node "$AQUI/folhas.mjs"
python3 "$AQUI/compoe.py" base frente lateral
for n in base frente lateral; do cp "folhas/folha_$n.png" "$RAIZ/doc/entregas/04_projeto_mecanico/atualizado/figuras/lab3b_$n.png"; done
