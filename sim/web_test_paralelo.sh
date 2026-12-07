#!/usr/bin/env bash
# Suite web repartida en N cuartos simulados a la vez (cada uno con su master, sus equipos y su navegador).
# Uso: bash sim/web_test_paralelo.sh [N] [trozos]    N por defecto 4; trozos opcional, p. ej. 02,160,170
# Sin trozos corren todos. Un trozo que usa helpers de otro lo arrastra (test/web/armar.mjs), así que un test
# puede correr en más de un cuarto: el resumen cuenta por cuarto, y cualquier FALLA en cualquiera es fallo.
set -uo pipefail
cd "$(dirname "$0")/.."
N=${1:-4}
PEDIDOS=${2:-}
export SIM_OUT=${SIM_OUT:-.build/sim/paralelo}
bash sim/build.sh >"$SIM_OUT.build.log" 2>&1 || { tail -20 "$SIM_OUT.build.log"; exit 1; }

if [[ -n $PEDIDOS ]]; then
  IFS=, read -ra TROZOS <<<"$PEDIDOS"
else
  mapfile -t TROZOS < <(ls test/web/tests | grep -vE '^(00|99)-' | sed -E 's/^([0-9]+)-.*/\1/')
fi
(( N > ${#TROZOS[@]} )) && N=${#TROZOS[@]}

LOGS=.build/web-paralelo
rm -rf "$LOGS"; mkdir -p "$LOGS"
BASE_M=${WEB_PAR_MASTER:-8300}
BASE_B=${WEB_PAR_BASE:-9600}

pids=()
for ((i = 0; i < N; i++)); do
  grupo=()
  for ((j = i; j < ${#TROZOS[@]}; j += N)); do grupo+=("${TROZOS[j]}"); done
  lista=$(IFS=,; echo "${grupo[*]}")
  (
    source sim/cuarto.sh
    trap cuarto_parar EXIT
    cuarto_arrancar $((BASE_M + i)) $((BASE_B + 10 * i)) >/dev/null
    cuarto_esperar || exit 1
    sleep 5
    timeout 900 node test/web/run.mjs "http://$H:$M/cp/#estado" --archivos "$lista"
  ) >"$LOGS/cuarto-$i.log" 2>&1 &
  pids+=($!)
done

rc=0
for ((i = 0; i < N; i++)); do
  wait "${pids[i]}" || rc=1
  echo "cuarto $i: $(grep -E '^web: ' "$LOGS/cuarto-$i.log" | tail -1 || echo 'sin resumen') (log: $LOGS/cuarto-$i.log)"
done
grep -h -A1 '  FALLA' "$LOGS"/cuarto-*.log | grep -v '^--$' | sort -u
exit $rc
