#!/usr/bin/env bash
# Un disco lento no frena al master: con cada fila del registro tardando 3 s (--test-disco-lento-ms), guardar un ajuste
# y pedir el estado contestan en menos de 1,5 s, la fila llega igual al archivo, y una nota contesta recién guardada.
# Uso: bash sim/test_disco_lento.sh   (antes: bash sim/build.sh)
set -uo pipefail
cd "$(dirname "$0")/.."
H=127.0.0.1
P=${DISCO_TEST_PORT:-18399}
DIR=$(mktemp -d)
mkdir -p "$DIR/estado" "$DIR/datos"
echo '{"web_password_enabled":false}' >"$DIR/estado/settings.json"
"${MASTER_EXE:-.build/sim/cp_master_host.exe}" --bind "$H" --port "$P" --state "$DIR/estado" --data "$DIR/datos" \
  --test-disco-lento-ms 3000 >"$DIR/master.log" 2>&1 &
MAS=$!
trap 'kill "$MAS" 2>/dev/null; wait "$MAS" 2>/dev/null; rm -rf "$DIR"' EXIT
falla() { echo "FALLA: $*"; exit 1; }
ms() { awk -v t="$1" 'BEGIN { printf "%d", t * 1000 }'; }
API="http://$H:$P/cp/api"

for _ in $(seq 1 100); do curl -s -m 1 "$API/ping" | grep -q '"ok":true' && break; sleep 0.2; done
sleep 10  # lo que anota el arranque

t=$(curl -s -m 30 -o "$DIR/r" -w '%{time_total}' -X POST -H 'Content-Type: application/json' -d '{"room_down_min":7}' "$API/settings")
grep -q '"ok":true' "$DIR/r" || falla "no guardó el ajuste: $(head -c 200 "$DIR/r")"
e=$(curl -s -m 30 -o /dev/null -w '%{time_total}' "$API/state")
echo "ajuste $(ms "$t") ms, estado $(ms "$e") ms"
[ "$(ms "$t")" -lt 1500 ] || falla "guardar un ajuste esperó al disco"
[ "$(ms "$e")" -lt 1500 ] || falla "el estado esperó al disco"

for _ in $(seq 1 60); do grep -q room_down_min "$DIR/datos/log/master.log" 2>/dev/null && break; sleep 0.5; done
grep -q room_down_min "$DIR/datos/log/master.log" || falla "la fila del ajuste no llegó al registro"

curl -s -m 30 -X POST -H 'Content-Type: application/json' -d '{"text":"nota-disco-lento"}' "$API/note" | grep -q '"ok":true' || falla "la nota no contestó ok"
grep -q nota-disco-lento "$DIR"/datos/*.csv || falla "la nota contestó ok sin estar en el disco"
echo "disco lento: ok"
