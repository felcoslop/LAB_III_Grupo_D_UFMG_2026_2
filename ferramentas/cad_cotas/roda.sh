#!/bin/sh
# Gera doc/img/cad_*.png (imagens do CAD com cotas) a partir de cad/stl/.
# Precisa de: Node.js com o playwright (e o Chromium dele), python3 com trimesh, numpy e networkx.
# Uso, da raiz do repositório: sh ferramentas/cad_cotas/roda.sh [escala, 2 de fábrica]
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../.." && pwd)
TMP="$AQUI/tmp"
mkdir -p "$TMP"
[ -d "$AQUI/node_modules/three" ] || (cd "$AQUI" && npm install --no-save three@0.160.0)
cp "$AQUI/node_modules/three/build/three.module.min.js" "$TMP/three.module.js"
sed "s#from 'three'#from './three.module.js'#" "$AQUI/node_modules/three/examples/jsm/loaders/STLLoader.js" > "$TMP/STLLoader.js"
cp "$AQUI/pagina.html" "$TMP/"
python3 "$AQUI/limpa_frente1.py" "$RAIZ/cad/stl/LAB3-B.stl" "$TMP/modelo_limpo.stl"
for f in Topo Topo_2 Haste_L Haste_R Suporte_L Suporte_R Roda_Motor_D Roda_Motor_L; do cp "$RAIZ/cad/stl/$f.stl" "$TMP/"; done
NODE_PATH="${NODE_PATH:-$(npm root -g)}" node "$AQUI/gera_cotas.mjs" "$TMP" "$RAIZ/doc/img" "${1:-2}"
