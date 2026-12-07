#!/usr/bin/env bash
# Test de sim/cuarto.sh: si un puerto que el cuarto necesita ya está en escucha (otra corrida en paralelo),
# cuarto_arrancar corta con su mensaje antes de arrancar nada. Sin netstat (Linux sin net-tools) ese chequeo
# no corría y dos corridas se pisaban en silencio.
set -uo pipefail
cd "$(dirname "$0")/.."

PIDS=()
trap 'kill "${PIDS[@]}" 2>/dev/null; wait 2>/dev/null' EXIT

# Pone un servidor HTTP en loopback en el puerto $1 y espera a que conteste.
ocupar() {
  python3 -m http.server "$1" --bind 127.0.0.1 >/dev/null 2>&1 &
  PIDS+=($!)
  local i
  for i in $(seq 1 50); do curl -s -m 1 -o /dev/null "http://127.0.0.1:$1/" && return 0; sleep 0.2; done
  echo "no se pudo ocupar el puerto $1" >&2
  exit 2
}

fallas=0

# cuarto_arrancar MASTER BASE: tiene que salir con 1 y el mensaje de siempre para el puerto $3 ocupado.
probar_corte() {
  local m=$1 b=$2 ocupado=$3 salida rc
  salida=$(timeout 30 bash -c 'source sim/cuarto.sh; trap cuarto_parar EXIT; cuarto_arrancar "$1" "$2"' _ "$m" "$b" 2>&1)
  rc=$?
  if [[ $rc -eq 1 && $salida == *"cuarto: el puerto $ocupado ya está ocupado"* ]]; then
    echo "ok: puerto $ocupado ocupado -> corta (exit $rc)"
  else
    echo "FALLA: puerto $ocupado ocupado -> exit $rc; últimas líneas: $(tail -n 3 <<<"$salida" | tr '\n' ' ')"
    fallas=$((fallas + 1))
  fi
}

ocupar 8297
probar_corte 8297 9297 8297   # puerto master ocupado
ocupar 9298
probar_corte 8298 9297 9298   # puerto de un equipo (base + 1) ocupado

if [[ $fallas -eq 0 ]]; then
  echo "test_cuarto: OK"
else
  echo "test_cuarto: $fallas falla(s)"
  exit 1
fi
