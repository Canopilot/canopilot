#!/usr/bin/env bash
# El ping no espera el tick: con cada tick reteniendo el mutex 3 s (--test-tick-lento-ms), /cp/api/ping tiene que
# contestar en menos de 1 s y decir en tick_age_ms que el tick tarda; /cp/api/state, que sí toma el mutex, tarda
# pero contesta, también con el atraso acumulado.
# Uso: bash sim/test_ping.sh   (antes: bash sim/build.sh)
set -uo pipefail
cd "$(dirname "$0")/.."
H=127.0.0.1
P=${PING_TEST_PORT:-18397}
STATE=$(mktemp -d)
# Sección presente: no es instalación nueva, así que la sala de prueba sigue abierta.
printf '{}\n' >"$STATE/settings.json"
.build/sim/cp_master_host.exe --bind "$H" --port "$P" --state "$STATE" --test-tick-lento-ms 3000 >"$STATE/master.log" 2>&1 &
MAS=$!
trap 'kill "$MAS" 2>/dev/null; wait "$MAS" 2>/dev/null; rm -rf "$STATE"' EXIT

for _ in $(seq 1 100); do curl -s -m 1 "http://$H:$P/cp/api/ping" | grep -q '"ok":true' && break; sleep 0.2; done
fallas=0
rapidos=0
viejo=0
for i in $(seq 1 8); do
  out=$(curl -s -m 1 -w ' %{time_total}' "http://$H:$P/cp/api/ping")
  rc=$?
  if [ $rc -ne 0 ] || ! grep -q '"ok":true' <<<"$out"; then
    echo "ping $i: sin respuesta en 1 s (curl $rc)"
    fallas=$((fallas + 1))
  else
    rapidos=$((rapidos + 1))
    edad=$(sed -n 's/.*"tick_age_ms":\([0-9]*\).*/\1/p' <<<"$out")
    [ "${edad:-0}" -ge 2000 ] && viejo=1
    echo "ping $i: $out"
  fi
  sleep 0.4
done
# Control: lo que toma el mutex sí espera al tick largo (si no, el test no reproduce nada). Pero contesta: el
# ticker atrasado suelta el mutex entre tick y tick. Antes se ponía al día sin soltarlo y state no contestaba nunca.
state_ok=1
t0=$(date +%s%N)
curl -s -f -m 15 "http://$H:$P/cp/api/state" >/dev/null || state_ok=0
lento_ms=$(( ($(date +%s%N) - t0) / 1000000 ))
echo "state: ${lento_ms} ms"
# Y sigue contestando con el atraso acumulado (10 s más de ticks de 3 s).
sleep 10
t0=$(date +%s%N)
curl -s -f -m 15 "http://$H:$P/cp/api/state" >/dev/null || state_ok=0
tarde_ms=$(( ($(date +%s%N) - t0) / 1000000 ))
echo "state, 10 s después: ${tarde_ms} ms"
# tick_age_ms vuelve a cero en cada tick lento: el atraso acumulado lo dice atraso_ms (acá, unos 2 s más cada 3 s).
out=$(curl -s -m 1 "http://$H:$P/cp/api/ping")
atraso=$(sed -n 's/.*"atraso_ms":\([0-9]*\).*/\1/p' <<<"$out")
echo "ping con atraso: $out"

ok=1
[ $fallas -eq 0 ] || { echo "FALLA: $fallas pings no contestaron con el tick largo"; ok=0; }
[ $viejo -eq 1 ] || { echo "FALLA: tick_age_ms nunca pasó de 2 s con ticks de 3 s"; ok=0; }
[ $lento_ms -ge 500 ] || { echo "FALLA: /cp/api/state contestó en ${lento_ms} ms: el tick largo no se reprodujo"; ok=0; }
[ $state_ok -eq 1 ] || { echo "FALLA: /cp/api/state no contestó en 15 s: el ticker atrasado no suelta el mutex"; ok=0; }
[ "${atraso:-0}" -ge 5000 ] || { echo "FALLA: atraso_ms dijo «${atraso:-nada}» con más de 5 s de atraso acumulado"; ok=0; }
if [ $ok -eq 1 ]; then echo "ping: ok ($rapidos/8 rápidos con ticks de 3 s)"; exit 0; fi
exit 1
