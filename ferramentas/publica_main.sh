#!/bin/bash
# Leva o que está no dev para a main, sem as pastas que ficam só no dev (teste/, site/, ferramentas/, doc/combate/ e doc/montagem/).
# Cria um branch a partir da main com a árvore do dev menos essas pastas e o envia para o GitHub; depois é abrir o
# pull request desse branch para a main (o CI da main só compila o firmware) e fazer o merge.
# Uso, de dentro de um clone do repositório:  bash ferramentas/publica_main.sh [nome-do-branch]
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
  echo "há mudanças sem commit: faça o commit ou o stash antes" >&2; exit 1
fi
SO_DEV="teste site ferramentas doc/combate doc/montagem"
git fetch -q origin main dev
b=${1:-publica-$(date +%Y%m%d-%H%M)}
git switch -q -c "$b" origin/main
git read-tree -u --reset origin/dev            # índice e pasta iguais ao dev
git rm -r -q -f --ignore-unmatch $SO_DEV       # menos as pastas que ficam só no dev
if git diff --cached --quiet origin/main; then
  echo "a main já está igual ao dev (sem $SO_DEV)"; git switch -q -; git branch -q -D "$b"; exit 0
fi
git commit -q -m "Publica o dev na main ($(git rev-parse --short origin/dev), sem ${SO_DEV// /, })"
git push -q -u origin "$b"
echo "branch $b enviado: abra o pull request dele para a main"
echo "depois do merge, leve o histórico da main para o dev sem mudar arquivos: git merge -s ours origin/main (num branch do dev)"
git diff --stat origin/main "$b" | tail -1
