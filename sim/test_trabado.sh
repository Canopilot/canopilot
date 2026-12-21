#!/usr/bin/env bash
# Un master trabado que vuelve lo dice: con un tick reteniendo el mutex 65 s (--test-trabado-s) y «Se cayó la sala» en 1 min,
# el historial de avisos tiene «El master estuvo sin atender 2 min». El de PC repone los segundos de a uno: sin mirar el
# atraso, no ve ningún hueco.
# Uso: bash sim/test_trabado.sh   (antes: bash sim/build.sh; tarda 80 s)
set -uo pipefail
cd "$(dirname "$0")/.."
H=127.0.0.1
P=${TRABADO_TEST_PORT:-18398}
STATE=$(mktemp -d)
printf '{"room_down_min":1}\n' >"$STATE/settings.json"
.build/sim/cp_master_host.exe --bind "$H" --port "$P" --state "$STATE" --test-trabado-s 65 >"$STATE/master.log" 2>&1 &
MAS=$!
trap 'kill "$MAS" 2>/dev/null; wait "$MAS" 2>/dev/null; rm -rf "$STATE"' EXIT

for _ in $(seq 1 50); do curl -s -m 1 "http://$H:$P/cp/api/ping" | grep -q '"ok":true' && break; sleep 0.2; done
curl -s -m 5 "http://$H:$P/cp/api/settings" | grep -q '"room_down_min":1' || { echo "FALLA: el ajuste no quedó en 1 min"; exit 1; }
sleep 75
visto=$(curl -s -m 10 "http://$H:$P/cp/api/alerts?history=1")
if grep -q 'El master estuvo sin atender 2 min' <<<"$visto"; then echo "trabado: ok"; exit 0; fi
echo "FALLA: el master estuvo 65 s sin atender y no lo dijo: ${visto:0:300}"
exit 1
