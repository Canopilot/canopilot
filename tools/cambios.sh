#!/usr/bin/env bash
# Lista en castellano los merges y commits desde un tag, un hash o una fecha (por defecto, el último tag).
# Sirve para ver qué cambia entre lo instalado y lo nuevo.
# Uso: bash tools/cambios.sh [desde]     desde = tag | hash | AAAA-MM-DD
set -euo pipefail
cd "$(dirname "$0")/.."
desde="${1:-}"
if [ -z "$desde" ]; then
  desde=$(git describe --tags --abbrev=0 2>/dev/null || true)
  if [ -z "$desde" ]; then
    echo "no hay tags en el repo: pasá un tag, un hash o una fecha (AAAA-MM-DD)" >&2
    exit 1
  fi
fi

if [[ "$desde" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]]; then
  rango=(--since="$desde 00:00")
  etiqueta="desde el $desde"
else
  git rev-parse --verify -q "$desde^{commit}" >/dev/null || { echo "no existe «$desde» como tag, hash o fecha" >&2; exit 1; }
  rango=("$desde..HEAD")
  etiqueta="desde $desde"
fi

merges=$(git log --merges --format='  - %ad %h %s' --date=short "${rango[@]}")
commits=$(git log --no-merges --format='  - %ad %h %s' --date=short "${rango[@]}")

echo "Cambios $etiqueta"
echo "Merges:"
if [ -n "$merges" ]; then echo "$merges"; else echo "  (ninguno)"; fi
echo "Commits:"
if [ -n "$commits" ]; then echo "$commits"; else echo "  (ninguno)"; fi
