#!/usr/bin/env bash
# /sim/log del master de PC pide la misma clave web que /cp/api: el firewall deja entrar a la LAN y a Tailscale.
# Sólo loopback, puerto alto. Uso: bash test/sim-log-clave.sh   (antes: bash sim/build.sh). Sale 1 si algo no cuadra.
set -uo pipefail
cd "$(dirname "$0")/.."
BIN=.build/sim/cp_master_host.exe
[ -x "$BIN" ] || { echo "falta $BIN: correr antes bash sim/build.sh"; exit 1; }
PUERTO=${SIM_LOG_PUERTO:-28195}
ESTADO=$(mktemp -d .build/sim-log-clave.XXXXXX)
B="http://127.0.0.1:$PUERTO"
"$BIN" --bind 127.0.0.1 --port "$PUERTO" --state "$ESTADO" >"$ESTADO/master.log" 2>&1 &
PID=$!
trap 'kill $PID 2>/dev/null; wait $PID 2>/dev/null; rm -rf "$ESTADO"' EXIT
codigo() { curl -s -o /dev/null -w '%{http_code}' "$@"; }
for _ in $(seq 50); do [ "$(codigo "$B/cp/api/ping")" = 200 ] && break; sleep 0.2; done
# Instalación nueva: la contraseña de fábrica ya está activa.
FALLOS=0
verifica() { # descripción, código esperado, código obtenido
  if [ "$3" = "$2" ]; then echo "ok    $1 -> $3"; else echo "FALLA $1: esperaba $2 y dio $3"; FALLOS=$((FALLOS + 1)); fi
}
verifica "/cp/api/state sin clave" 401 "$(codigo "$B/cp/api/state")"
verifica "/sim/log sin clave" 401 "$(codigo "$B/sim/log")"
verifica "/sim/log con clave mala" 401 "$(codigo -u admin:otra "$B/sim/log")"
verifica "/sim/log con la contraseña de fábrica" 200 "$(codigo -u admin:canopilot "$B/sim/log")"
[ "$FALLOS" = 0 ]
