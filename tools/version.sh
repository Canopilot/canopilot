#!/usr/bin/env bash
# Versión del master: la de VERSION (una sola para todo el proyecto; los nodos la copian con
# tools/sincronizar_nodos.py y el master del ESP32 la toma en components/cp_master). Sola si HEAD es su tag vX.Y.Z y
# no hay cambios; si no, X.Y.Z-dev: un build que todavía no es esa versión. Sin git (una copia suelta) va sola.
# Sin fechas ni hashes. Uso: bash tools/version.sh   (sim/build.sh la pasa como CP_VERSION; sin ella el código usa «dev»)
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(tr -d '[:space:]' < VERSION)
if ! git rev-parse --verify -q HEAD >/dev/null 2>&1; then
  echo "$version"
elif git diff-index --quiet HEAD -- && [ -n "$(git tag --points-at HEAD -l "v$version")" ]; then
  echo "$version"
else
  echo "$version-dev"
fi
