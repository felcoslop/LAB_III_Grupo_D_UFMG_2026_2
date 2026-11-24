#!/bin/bash
# Leva o dev inteiro para a main. Desde 24/11/2026 os dois branches têm a mesma árvore (README, seção Branches e
# pastas); até 23/11, a main ficava sem teste/, site/, ferramentas/, doc/combate/ e doc/montagem/.
# Cria um branch a partir da main com a árvore do dev e o envia para o GitHub; depois é abrir o pull request desse
# branch para a main e fazer o merge.
# Uso, de dentro de um clone do repositório:  bash ferramentas/publica_main.sh [nome-do-branch]
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
  echo "há mudanças sem commit: faça o commit ou o stash antes" >&2; exit 1
fi
git fetch -q origin main dev
b=${1:-publica-$(date +%Y%m%d-%H%M)}
git switch -q -c "$b" origin/main
git read-tree -u --reset origin/dev            # índice e pasta iguais ao dev
if git diff --cached --quiet origin/main; then
  echo "a main já está igual ao dev"; git switch -q -; git branch -q -D "$b"; exit 0
fi
git commit -q -m "Publica o dev na main ($(git rev-parse --short origin/dev))"
git push -q -u origin "$b"
echo "branch $b enviado: abra o pull request dele para a main"
git diff --stat origin/main "$b" | tail -1
