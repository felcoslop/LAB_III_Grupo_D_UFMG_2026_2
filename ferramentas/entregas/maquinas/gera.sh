#!/bin/sh
# Gera os diagramas das máquinas de estados (doc/entregas/06_maquinas_de_estados/atualizado/figuras/diagrama_*.pdf)
# a partir dos blocos Mermaid da seção "Máquina de estados" do README, na ordem em que aparecem: geral,
# rastreio, Rush, Flank e Fan out. O mermaid.json tem o tema neutral e o layout elk dos diagramas entregues.
# Precisa de: Mermaid CLI (mmdc) 11.
# Uso, da raiz do repositório: sh ferramentas/entregas/maquinas/gera.sh
set -e
AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../../.." && pwd)
TMP="$AQUI/tmp"
DEST="$RAIZ/doc/entregas/06_maquinas_de_estados/atualizado/figuras"
mkdir -p "$TMP" "$DEST"
python3 - "$RAIZ/README.md" "$TMP" <<'PY'
import re, sys
texto = open(sys.argv[1], encoding='utf-8').read()
secao = texto.split('\n## Máquina de estados\n', 1)[1].split('\n## ', 1)[0]
blocos = re.findall(r'```mermaid\n(.*?)```', secao, re.S)
assert len(blocos) == 5, len(blocos)
for nome, b in zip(['geral', 'rastreio', 'rush', 'flank', 'fanout'], blocos):
    open(f'{sys.argv[2]}/{nome}.mmd', 'w', encoding='utf-8').write(b)
PY
for n in rush flank fanout rastreio; do
  mmdc -i "$TMP/$n.mmd" -o "$DEST/diagrama_$n.pdf" -f -q -c "$AQUI/mermaid.json" -w 1600
done
