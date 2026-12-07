#!/usr/bin/env bash
# Tests de la web en la página real: arma el cuarto simulado (sim/cuarto.sh) y corre los tests de test/web/
# (tests/NN-tema.js, armados por test/web/run.mjs) en un celular de 390 px con el navegador propio.
# En tandas paralelas: cada una con su cuarto (master y equipos) y su navegador corre los tests de un tramo de trozos;
# al final, un único resumen «web: ok/total».
# Uso: bash sim/web_test.sh [filtro] [--archivos 03,05]
#   WEB_TEST_TANDAS=N   tandas (por defecto la mitad de los núcleos, entre 1 y 4)
#   La tanda i (desde 0) usa el master WEB_TEST_MASTER+i y los equipos desde WEB_TEST_BASE+10*i (seis puertos).
set -uo pipefail
cd "$(dirname "$0")/.."
source sim/cuarto.sh
M0=${WEB_TEST_MASTER:-8093}
B0=${WEB_TEST_BASE:-9121}
N=${WEB_TEST_TANDAS:-$(($(nproc 2>/dev/null || echo 2) / 2))}
((N < 1)) && N=1
((N > 4)) && N=4
# El HTML y la API tienen que salir del mismo checkout. El simulador de uso interactivo puede seguir corriendo.
export SIM_OUT=${SIM_OUT:-.build/sim/web-test-$M0}
bash sim/build.sh || exit 1
LOGS=$(mktemp -d)
pids=()
parar() {
  local p
  for p in "${pids[@]}"; do kill "$p" 2>/dev/null || true; done
  for p in "${pids[@]}"; do wait "$p" 2>/dev/null || true; done
}
trap parar EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# tanda <i>: un cuarto propio y el runner con --tanda i/N. Sale con el código del runner.
tanda() {
  local i=$1 t0=$SECONDS rc
  shift
  trap cuarto_parar EXIT
  trap 'exit 143' TERM
  cuarto_arrancar $((M0 + i)) $((B0 + 10 * i)) >/dev/null
  cuarto_esperar || exit 1
  sleep 5
  timeout 900 node test/web/run.mjs "http://$H:$M/cp/#estado" "$@" --tanda "$i/$N"
  rc=$?
  echo "tanda $((i + 1))/$N: $((SECONDS - t0)) s"
  return $rc
}
for ((i = 0; i < N; i++)); do
  ( tanda "$i" "$@" ) > "$LOGS/$i.log" 2>&1 &
  pids+=("$!")
done
rc=0 ok=0 total=0
for ((i = 0; i < N; i++)); do
  wait "${pids[$i]}"
  r=$?
  ((rc == 0)) && rc=$r
  # Cada tanda imprime su «web: a/b ok»; se renombra para que el único «web: » sea el total de abajo.
  sed "s/^web: /tanda $((i + 1))\/$N: /" "$LOGS/$i.log"
  linea=$(grep -E '^web: [0-9]+/[0-9]+ ok' "$LOGS/$i.log" | tail -n 1)
  if [[ $linea =~ ^web:\ ([0-9]+)/([0-9]+) ]]; then
    ok=$((ok + BASH_REMATCH[1]))
    total=$((total + BASH_REMATCH[2]))
  else
    echo "  FALLA  la tanda $((i + 1))/$N no terminó (rc $r)"
    ((rc == 0)) && rc=1
  fi
done
pids=()
rm -rf "$LOGS"
echo "web: $ok/$total ok ($N tandas)"
exit $rc
