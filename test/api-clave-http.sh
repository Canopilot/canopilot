#!/usr/bin/env bash
# El POST /cp/api/backup del master de PC valida la lista de cámaras en el servidor HTTP, antes de Master::api_.
# Una instalación nueva ya trae admin/canopilot: sin esa clave, una lista inválida da 401, no 400. También las
# otras escrituras que no pasan por ese ruteo (cámaras). Sólo loopback. Uso: bash test/api-clave-http.sh [binario]
# Sale 1 si algo no cuadra. No habla con la LAN: sin mDNS y sin SNTP.
set -uo pipefail
cd "$(dirname "$0")/.."
BIN=${1:-.build/sim/cp_master_host.exe}
[ -x "$BIN" ] || { echo "falta $BIN: correr antes bash sim/build.sh"; exit 1; }
PUERTO=${API_CLAVE_PUERTO:-28196}
ESTADO=$(mktemp -d .build/api-clave-http.XXXXXX)
mkdir -p "$ESTADO/estado" "$ESTADO/datos"
WEB=$(mktemp -d)
printf '<!doctype html><title>canopilot</title>' > "$WEB/index.html"
B="http://127.0.0.1:$PUERTO"
"$BIN" --bind 127.0.0.1 --port "$PUERTO" --web "$WEB/index.html" --state "$ESTADO/estado" --data "$ESTADO/datos" \
  --sntp 0 --mdns 0 >"$ESTADO/master.log" 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; wait $PID 2>/dev/null; rm -rf "$ESTADO" "$WEB"' EXIT
codigo() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
for _ in $(seq 50); do [ "$(codigo "$B/cp/api/ping")" = 200 ] && break; sleep 0.2; done
FALLOS=0
verifica() {
  if [ "$3" = "$2" ]; then echo "ok    $1 -> $3"; else echo "FALLA $1: esperaba $2 y dio $3"; FALLOS=$((FALLOS + 1)); fi
}
distinto_de() {
  if [ "$3" != "$2" ]; then echo "ok    $1 -> $3"; else echo "FALLA $1: no quería $2 y dio $3"; FALLOS=$((FALLOS + 1)); fi
}
CAMARAS='{"camaras":[{}]}'
# Instalación nueva: admin / canopilot ya activos. No hay alta.
verifica "página sin clave" 401 "$(codigo "$B/cp/")"
verifica "estado sin clave" 401 "$(codigo "$B/cp/api/state")"
verifica "setup sin clave" 401 "$(codigo "$B/cp/api/setup")"
verifica "cámaras sin clave" 401 "$(codigo -X POST "$B/cp/api/cameras")"
verifica "respaldo sin clave" 401 "$(codigo -X POST -d "$CAMARAS" "$B/cp/api/backup")"
entrada=$(curl -s -D - "$B/cp/")
if printf '%s' "$entrada" | grep -qi 'content-type: text/html' && printf '%s' "$entrada" | grep -q '<b>admin</b>' &&
   printf '%s' "$entrada" | grep -q '<b>canopilot</b>'; then
  echo "ok    la entrada sin clave es HTML y nombra admin / canopilot"
else echo "FALLA la entrada sin clave no nombra admin / canopilot"; FALLOS=$((FALLOS + 1)); fi
if curl -s "$B/cp/api/state" | grep -q canopilot; then echo "FALLA la API sin clave muestra la contraseña"; FALLOS=$((FALLOS + 1))
else echo "ok    la API sin clave no muestra la contraseña"; fi
verifica "página con la contraseña de fábrica" 200 "$(codigo -u admin:canopilot "$B/cp/")"
verifica "setup con la contraseña de fábrica" 404 "$(codigo -u admin:canopilot "$B/cp/api/setup")"
estado=$(curl -s -u admin:canopilot "$B/cp/api/state")
if printf '%s' "$estado" | grep -q '"factory_password":true'; then
  echo "ok    estado publica el booleano de fábrica"
else
  echo "FALLA estado no publica factory_password"; FALLOS=$((FALLOS + 1))
fi
if printf '%s' "$estado" | grep -q 'canopilot'; then
  echo "FALLA el estado incluye la contraseña"; FALLOS=$((FALLOS + 1))
else
  echo "ok    el estado no incluye la contraseña"
fi
verifica "backup con cámaras inválidas, sin clave" 401 \
  "$(codigo -X POST -H 'Content-Type: application/json' -d "$CAMARAS" "$B/cp/api/backup")"
verifica "backup {}, sin clave" 401 \
  "$(codigo -X POST -H 'Content-Type: application/json' -d '{}' "$B/cp/api/backup")"
verifica "devices/confirm sin clave" 401 \
  "$(codigo -X POST -H 'Content-Type: application/json' -d '{}' "$B/cp/api/devices/confirm")"
verifica "shortcut sin clave" 401 \
  "$(codigo -X POST -H 'Content-Type: application/json' -d '{}' "$B/cp/api/shortcut")"
verifica "cameras sin clave" 401 \
  "$(codigo -X POST -H 'Content-Type: application/json' -d '[]' "$B/cp/api/cameras")"
verifica "cameras foto sin clave" 401 \
  "$(codigo -X POST "$B/cp/api/cameras/cama/photo")"
distinto_de "backup con cámaras inválidas, con clave" 401 \
  "$(codigo -u admin:canopilot -X POST -H 'Content-Type: application/json' -d "$CAMARAS" "$B/cp/api/backup")"
distinto_de "shortcut con clave" 401 \
  "$(codigo -u admin:canopilot -X POST -H 'Content-Type: application/json' -d '{}' "$B/cp/api/shortcut")"
verifica "ping sigue sin clave" 200 "$(codigo "$B/cp/api/ping")"
# CSRF: un sitio ajeno no puede postear aunque el navegador mande la clave.
verifica "POST con clave desde otro origen" 403 \
  "$(codigo -u admin:canopilot -X POST -H 'Origin: https://malo.example' -H 'Content-Type: application/json' -d '{}' "$B/cp/api/shortcut")"
# Las cámaras tienen su propio ruteo (cams_api): el mismo corte, también con text/plain (pedido simple, sin preflight).
for ruta in cameras cameras/probe cameras/cama/photo; do
  verifica "POST $ruta con clave desde otro origen" 403 \
    "$(codigo -u admin:canopilot -X POST -H 'Origin: https://malo.example' -H 'Content-Type: text/plain' -d '[]' "$B/cp/api/$ruta")"
done
distinto_de "POST cameras con clave desde la misma web" 403 \
  "$(codigo -u admin:canopilot -X POST -H "Origin: $B" -H 'Content-Type: application/json' -d '[]' "$B/cp/api/cameras")"
distinto_de "POST con clave desde la misma web" 403 \
  "$(codigo -u admin:canopilot -X POST -H "Origin: $B" -H 'Content-Type: application/json' -d '{}' "$B/cp/api/shortcut")"
[ "$FALLOS" = 0 ]
