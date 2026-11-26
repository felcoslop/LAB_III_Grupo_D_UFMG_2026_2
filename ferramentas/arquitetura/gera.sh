#!/bin/sh
# Refaz os diagramas de doc/arquitetura/ com o Archify (github.com/tt-a1i/archify).
# Uso, da raiz do repositório: sh ferramentas/arquitetura/gera.sh
set -e
RAIZ=$(pwd)
TMP="$RAIZ/ferramentas/arquitetura/tmp_archify"
COMMIT=95586bc667fa97ed73588efc13d2f14a5b3c4241
if [ ! -d "$TMP/archify" ]; then
  git clone -q https://github.com/tt-a1i/archify.git "$TMP"
  git -C "$TMP" checkout -q "$COMMIT"
  (cd "$TMP/archify" && npm install --silent >/dev/null 2>&1 || true)
fi
CLI="$TMP/archify/bin"
SAIDA="$RAIZ/doc/arquitetura"
REV="$TMP/revisao"
node "$CLI/archify.mjs" finalize architecture "$SAIDA/fontes/sistema.architecture.json" "$SAIDA/sistema.html" --quality showcase --out-dir "$REV/sistema" --json >/dev/null
node "$CLI/archify.mjs" finalize lifecycle "$SAIDA/fontes/maquina.lifecycle.json" "$SAIDA/maquina.html" --quality standard --out-dir "$REV/maquina" --json >/dev/null
rm -f "$SAIDA/sistema.svg" "$SAIDA/maquina.svg"
node "$CLI/export-svg.mjs" "$SAIDA/sistema.html" "$SAIDA/sistema.svg" light
node "$CLI/export-svg.mjs" "$SAIDA/maquina.html" "$SAIDA/maquina.svg" light
rm -f "$SAIDA"/*.finalize*.json "$SAIDA"/*.delivery.json "$SAIDA"/*.browser-check.json
echo "diagramas em doc/arquitetura/"
