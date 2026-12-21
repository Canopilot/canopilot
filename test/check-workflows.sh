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

# Un trabajo que compila o prueba corre código de terceros (paquetes de pip, npm, apt; imágenes): no puede heredar un
# permiso de escritura. A nivel de workflow sólo contents/pages: read; la escritura va en el trabajo que la usa.
hits=$(for f in .github/workflows/*.yml; do
  awk -v f="$f" '/^permissions:/ { en = 1; next } /^[^ #]/ { en = 0 } en && /:[[:space:]]*write/ { print f ":" NR ": " $0 }' "$f"
done)
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-160
  echo "workflows: permiso de escritura a nivel de workflow; ponerlo en el trabajo que lo necesita"
  exit 1
fi
echo "workflows: ningún permiso de escritura a nivel de workflow"

# La Release se crea con todos los paquetes ya probados: si `gh release create` corre en un trabajo que no espera al
# de Linux, releases/latest apunta a la versión nueva y el link del .tar.gz da 404 hasta que (si) termine.
hits=$(awk '/^  [A-Za-z_-]+:[[:space:]]*$/ { job = $1; next } /^    needs:/ { needs[job] = $0 } /gh release create/ { if (needs[job] !~ /linux/) print FILENAME ":" NR ": " job " " needs[job] }' .github/workflows/master-pc.yml)
if [ -n "$hits" ]; then
  echo "$hits" | cut -c1-160
  echo "workflows: gh release create tiene que estar en un trabajo que dependa de «linux»"
  exit 1
fi
echo "workflows: la Release se crea después del paquete de Linux"
