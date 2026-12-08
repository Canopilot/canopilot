#!/usr/bin/env bash
# Los pasos de los workflows corren con bash -e -o pipefail. Ahí, «algo | grep -q» falla cuando grep corta en el
# primer acierto y «algo» todavía está escribiendo: SIGPIPE (rc 141; curl, rc 23). Con la web de 1,2 MB pasaba en
# la prueba del zip. Se compara sin tubería: grep -q patrón <<< "$texto".
# Uso: bash test/check-workflows.sh
set -uo pipefail
cd "$(dirname "$0")/.."

hits=$(git grep -n -E '\|[[:space:]]*grep[[:space:]]+-[a-zA-Z]*q' -- .github/workflows)
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-160
  echo "workflows: con pipefail, «… | grep -q» puede fallar por SIGPIPE; usar grep -q … <<< \"\$texto\""
  exit 1
fi
echo "workflows: sin tuberías a grep -q"
