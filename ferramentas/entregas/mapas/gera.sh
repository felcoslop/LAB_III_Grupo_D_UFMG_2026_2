#!/bin/sh
# Gera os quatro mapas conceituais atualizados no Excalidraw (PDF e .excalidraw) em doc/entregas/03_mapas_conceituais/atualizado/.
# O mapas.py descreve os mapas (caixas, posições e setas); o Excalidraw 0.18, empacotado com o esbuild, desenha
# no Chromium do playwright, com a fonte Excalifont, igual ao excalidraw.com.
# Precisa de: Node.js com o playwright (e o Chromium dele) e python3.
# Uso, da raiz do repositório: sh ferramentas/entregas/mapas/gera.sh
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../.." && pwd)
TMP="$AQUI/tmp"
DEST="$RAIZ/doc/entregas/03_mapas_conceituais/atualizado"
mkdir -p "$TMP/www" "$TMP/cenas" "$DEST/figuras" "$DEST/fontes"
cd "$AQUI"
[ -d node_modules/@excalidraw/excalidraw ] || npm install --no-save @excalidraw/excalidraw@0.18.0 react@18.3.1 react-dom@18.3.1 esbuild@0.24.2
./node_modules/.bin/esbuild entry.js --bundle --format=iife --outfile="$TMP/www/bundle.js" --define:process.env.NODE_ENV='"production"' --log-level=error
cp index.html "$TMP/www/"
rm -rf "$TMP/www/fonts" && cp -r node_modules/@excalidraw/excalidraw/dist/prod/fonts "$TMP/www/fonts"
python3 mapas.py "$TMP/cenas"
python3 -m http.server 8765 --directory "$TMP/www" >/dev/null 2>&1 &
SERV=$!
trap 'kill $SERV 2>/dev/null || true' EXIT
sleep 1
for n in mecanico eletrico software geral; do
  NODE_PATH="${NODE_PATH:-$(npm root -g)}" node render.mjs "$TMP/cenas/mapa_$n.json" "$TMP/cenas/mapa_$n.svg" "$DEST/figuras/mapa_$n.pdf"
  NODE_PATH="${NODE_PATH:-$(npm root -g)}" node fonte.mjs "$TMP/cenas/mapa_$n.json" "$DEST/fontes/mapa_$n.excalidraw"
done
