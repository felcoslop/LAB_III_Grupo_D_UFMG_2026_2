#!/bin/sh
# Gera os diagramas de blocos do relatório final no Excalidraw, com o mesmo motor e a mesma fonte dos mapas conceituais:
# eletrico_alimentacao, fw_sensores, fw_rastreador_ciclo e fw_cinematica (PDF ao lado do .tex e .excalidraw em fontes/).
# O diagramas_excalidraw.py descreve as cenas; o render.mjs e o fonte.mjs dos mapas desenham e gravam a fonte editável.
# Precisa de: Node.js com o playwright (e o Chromium dele) e python3.
# Uso, da raiz do repositório: sh ferramentas/entregas/relatorio/diagramas.sh
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../.." && pwd)
MAPAS="$RAIZ/ferramentas/entregas/mapas"
TMP="$MAPAS/tmp"
DEST="$RAIZ/doc/entregas/07_relatorio_final"
mkdir -p "$TMP/www" "$TMP/diagramas" "$DEST/fontes"
cd "$MAPAS"
[ -d node_modules/@excalidraw/excalidraw ] || npm install --no-save @excalidraw/excalidraw@0.18.0 react@18.3.1 react-dom@18.3.1 esbuild@0.24.2
./node_modules/.bin/esbuild entry.js --bundle --format=iife --outfile="$TMP/www/bundle.js" --define:process.env.NODE_ENV='"production"' --log-level=error
cp index.html "$TMP/www/"
rm -rf "$TMP/www/fonts" && cp -r node_modules/@excalidraw/excalidraw/dist/prod/fonts "$TMP/www/fonts"
python3 "$AQUI/diagramas_excalidraw.py" "$TMP/diagramas"
python3 -m http.server 8765 --directory "$TMP/www" >/dev/null 2>&1 &
SERV=$!
trap 'kill $SERV 2>/dev/null || true' EXIT
sleep 1
for n in eletrico_alimentacao fw_sensores fw_rastreador_ciclo fw_cinematica; do
  NODE_PATH="${NODE_PATH:-$(npm root -g)}" node render.mjs "$TMP/diagramas/$n.json" "$TMP/diagramas/$n.svg" "$DEST/$n.pdf"
  NODE_PATH="${NODE_PATH:-$(npm root -g)}" node fonte.mjs "$TMP/diagramas/$n.json" "$DEST/fontes/$n.excalidraw"
done
cp "$DEST/eletrico_alimentacao.pdf" "$RAIZ/doc/entregas/05_projeto_eletrico/atualizado/eletrico_alimentacao.pdf"
