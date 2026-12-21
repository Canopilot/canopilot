#!/usr/bin/env bash
# El master de PC arranca sólo con los flags que conoce: uno desconocido, o uno sin su valor, sale con 2 sin abrir el
# puerto; --version imprime la versión y sale con 0; los flags del lanzador de la sala siguen arrancando.
# Cada caso lleva --bind 127.0.0.1 y un puerto alto: un exe viejo que los ignora no toca el 8080 de la sala.
# Uso: bash test/host-argumentos.sh [exe]   (antes: bash sim/build.sh). Sale 1 si algo no cuadra.
set -uo pipefail
cd "$(dirname "$0")/.."
BIN=${1:-.build/sim/cp_master_host.exe}
[ -x "$BIN" ] || { echo "falta $BIN: correr antes bash sim/build.sh"; exit 1; }
PUERTO=${HOST_ARGS_PUERTO:-28196}
ESTADO=$(mktemp -d .build/host-argumentos.XXXXXX)
trap 'rm -rf "$ESTADO"' EXIT
BASE=(--bind 127.0.0.1 --port "$PUERTO" --state "$ESTADO/estado")
FALLOS=0
falla() { echo "FALLA $1"; FALLOS=$((FALLOS + 1)); }

# corre <nombre> args...: salida en $ESTADO/<nombre>.out, código en RC (124: siguió corriendo 5 s, o sea arrancó).
corre() {
  local n=$1
  shift
  timeout 5 "$BIN" "$@" >"$ESTADO/$n.out" 2>&1
  RC=$?
}

corre version "${BASE[@]}" --version
if [ "$RC" = 0 ] && grep -qE '^cp_master_host [^ ]+$' "$ESTADO/version.out"; then
  echo "ok    --version: $(cat "$ESTADO/version.out")"
else
  falla "--version: esperaba la versión y 0; dio $RC: $(head -c 200 "$ESTADO/version.out")"
fi

corre ayuda "${BASE[@]}" --help
if [ "$RC" = 0 ] && grep -q '^Uso: cp_master_host' "$ESTADO/ayuda.out"; then echo "ok    --help"; else falla "--help: dio $RC"; fi

corre desconocido "${BASE[@]}" --puerto 9000
if [ "$RC" = 2 ] && grep -q -- '--puerto' "$ESTADO/desconocido.out"; then
  echo "ok    flag desconocido: sale con 2 y lo nombra"
else
  falla "flag desconocido: esperaba 2; dio $RC"
fi

corre sin_valor "${BASE[@]}" --data
if [ "$RC" = 2 ] && grep -q -- '--data' "$ESTADO/sin_valor.out"; then
  echo "ok    flag sin valor: sale con 2"
else
  falla "flag sin valor: esperaba 2; dio $RC"
fi

corre suelto "${BASE[@]}" 8080
if [ "$RC" = 2 ]; then echo "ok    valor suelto: sale con 2"; else falla "valor suelto: esperaba 2; dio $RC"; fi

# Los flags de tools/pc-master/correr.ps1 y del servicio de Linux, con los servicios de red apagados.
mkdir -p "$ESTADO/datos"
"$BIN" "${BASE[@]}" --web web/index.html --data "$ESTADO/datos" --sntp 0 --mdns 0 --lan 127.0.0.1 --esperar-ntp 0 \
  --speed 1 --no-time 0 --test-tick-lento-ms 0 >"$ESTADO/arranca.out" 2>&1 &
PID=$!
ok=0
for _ in $(seq 50); do
  curl -s -m 1 "http://127.0.0.1:$PUERTO/cp/api/ping" | grep -q '"ok":true' && { ok=1; break; }
  sleep 0.2
done
kill "$PID" 2>/dev/null
wait "$PID" 2>/dev/null
if [ "$ok" = 1 ]; then echo "ok    los flags del lanzador arrancan el master"; else falla "los flags del lanzador no arrancaron: $(tail -3 "$ESTADO/arranca.out")"; fi

[ "$FALLOS" = 0 ]
