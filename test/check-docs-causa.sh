#!/usr/bin/env bash
# Contrato de `outputs[].command` en docs/API.md y docs/API.en.md: el texto que
# dice que la consigna pasa a `null` al terminar su atajo no puede quedar bajo el encabezado «agrega campos sin
# retirar los existentes», y los dos idiomas dicen lo mismo.
# Uso: bash test/check-docs-causa.sh [carpeta-de-docs]   (por defecto docs)
set -uo pipefail
cd "$(dirname "$0")/.."

D=${1:-docs}
fallos=0

check() { # descripción, comando...
  local desc="$1"; shift
  if "$@" >/dev/null 2>&1; then
    echo "ok    $desc"
  else
    echo "FALLA $desc"
    fallos=$((fallos + 1))
  fi
}

# archivo, patrón del encabezado aditivo: la descripción de `command` va antes de él y habla de `null`.
contrato() {
  local doc="$1" aditivo="$2" orden cabecera
  orden=$(grep -n 'outputs\[\]\.command' "$doc" | head -1 | cut -d: -f1)
  cabecera=$(grep -n "$aditivo" "$doc" | head -1 | cut -d: -f1)
  [ -n "$orden" ] && [ -n "$cabecera" ] && [ "$orden" -lt "$cabecera" ] &&
    sed -n "${orden},${cabecera}p" "$doc" | grep -q 'null' &&
    sed -n "${orden},${cabecera}p" "$doc" | grep -q 'origin_id'
}

check "API.md: command y su null van antes del encabezado aditivo" contrato "$D/API.md" 'agrega campos sin retirar los existentes'
check "API.en.md: command y su null van antes del encabezado aditivo" contrato "$D/API.en.md" 'adds fields without removing the existing ones'
check "API.md: dice que ese cambio no es aditivo" grep -q 'no es aditivo' "$D/API.md"
check "API.en.md: dice que ese cambio no es aditivo" grep -q 'is not additive' "$D/API.en.md"

[ "$fallos" -eq 0 ] || { echo "fallos: $fallos"; exit 1; }
echo "fallos: 0"
