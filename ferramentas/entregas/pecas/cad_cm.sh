#!/bin/sh
# Gera as cinco vistas do CAD final com as cotas em centímetros, para o projeto mecânico atualizado
# (doc/entregas/04_projeto_mecanico/atualizado/cad_*.png). As mesmas vistas em milímetros, do README,
# saem do ferramentas/cad_cotas/roda.sh; aqui a página converte cada número das cotas e dos rótulos para cm.
# Precisa de: Node.js com o playwright (e o Chromium dele), python3 com trimesh, numpy e networkx.
# Uso, da raiz do repositório: sh ferramentas/entregas/pecas/cad_cm.sh
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../.." && pwd)
COTAS="$RAIZ/ferramentas/cad_cotas"
TMP="$AQUI/tmp_cm"
mkdir -p "$TMP"
[ -d "$AQUI/node_modules/three" ] || (cd "$AQUI" && npm install --no-save three@0.160.0)
cp "$AQUI/node_modules/three/build/three.module.min.js" "$TMP/three.module.js"
sed "s#from 'three'#from './three.module.js'#" "$AQUI/node_modules/three/examples/jsm/loaders/STLLoader.js" > "$TMP/STLLoader.js"
python3 - "$COTAS/pagina.html" "$TMP/pagina.html" <<'PY'
import sys
t = open(sys.argv[1], encoding='utf-8').read()
conv = """const emCm=s=>typeof s==='string'?s.replace(/em mm/g,'em cm').replace(/\\d+(?:,\\d+)?/g,m=>(parseFloat(m.replace(',','.'))/10).toFixed(2).replace('.',',')):s;
{const c=window.cota;window.cota=(a,b,o,t,op)=>c(a,b,o,emCm(t),op);}
{const x=window.texto;window.texto=(p,t,op)=>x(p,emCm(t),op);}
{const x=window.titulo;window.titulo=(a,b)=>x(a,b?b.replace(/em mm/g,'em cm'):b);}
window.pronto=true;"""
assert t.count('window.pronto=true;') == 1
open(sys.argv[2], 'w', encoding='utf-8').write(t.replace('window.pronto=true;', conv))
PY
python3 "$COTAS/limpa_frente1.py" "$RAIZ/cad/stl/LAB3-B.stl" "$TMP/modelo_limpo.stl"
for f in Topo Topo_2 Haste_L Haste_R Suporte_L Suporte_R Roda_Motor_D Roda_Motor_L; do cp "$RAIZ/cad/stl/$f.stl" "$TMP/"; done
NODE_PATH="${NODE_PATH:-$(npm root -g)}" node "$COTAS/gera_cotas.mjs" "$TMP" "$RAIZ/doc/entregas/04_projeto_mecanico/atualizado" "${1:-2}"
