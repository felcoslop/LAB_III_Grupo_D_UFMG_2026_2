#!/bin/bash
# Compila um .tex das entregas com latexmk numa pasta temporária e copia o PDF para a pasta do .tex.
# Uso: compila_tex.sh PASTA ARQUIVO.tex ["data da capa"] [PDF de saída]
# A data, quando vem, troca o \today da capa sem mexer no .tex.
cd "$1" || exit 1
base="${2%.tex}"
data="$3"
rm -rf /tmp/texbuild_$$; mkdir -p /tmp/texbuild_$$
if [ -n "$data" ]; then
  pre="\\AddToHook{begindocument/end}{\\def\\today{$data}}"
else pre=""; fi
latexmk -pdf -interaction=nonstopmode -halt-on-error -outdir=/tmp/texbuild_$$ \
  -pdflatex="pdflatex %O '$pre\\input{%S}'" "$2" > /tmp/texbuild_$$.log 2>&1
rc=$?
if [ $rc -ne 0 ]; then tail -40 /tmp/texbuild_$$.log; grep -n '^!' /tmp/texbuild_$$/*.log | head; exit $rc; fi
cp /tmp/texbuild_$$/$base.pdf "./${4:-$base.pdf}"
grep -E 'Warning.*(undefined|Citation|Reference)' /tmp/texbuild_$$/$base.log | sort -u | head -20
grep -c 'Overfull' /tmp/texbuild_$$/$base.log | sed 's/^/overfull: /'
pdfinfo "./${4:-$base.pdf}" | grep Pages
rm -rf /tmp/texbuild_$$ /tmp/texbuild_$$.log
