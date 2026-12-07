#!/usr/bin/env bash
# Banco del paso 0, en loopback: roles, reglas que nombran salidas, historial CSV y respaldo.
# La traza junta el POST de una regla, la fila action (orden y causa), el estado del master
# y el /sim/state del equipo falso. No habla con el puerto 8080 ni con otra interfaz.
# Uso: bash sim/banco.sh
# Puertos: BANCO_MASTER_PORT (28580) y BANCO_DEVICE_PORT (28590). Velocidad: BANCO_SPEED (20).
set -euo pipefail
cd "$(dirname "$0")/.."

H=127.0.0.1
MASTER=${BANCO_MASTER_PORT:-28580}
DEV=${BANCO_DEVICE_PORT:-28590}
SPEED=${BANCO_SPEED:-20}
BIN=.build/sim

if [ "$MASTER" = 8080 ] || [ "$DEV" = 8080 ]; then
  echo "banco: el puerto 8080 es el master de la sala" >&2
  exit 2
fi
if ! [[ $MASTER =~ ^[0-9]+$ && $DEV =~ ^[0-9]+$ && $MASTER -ge 1024 && $DEV -ge 1024 && $MASTER -le 65535 && $DEV -le 65535 && $MASTER != "$DEV" ]]; then
  echo "banco: puertos inválidos (master $MASTER, equipo $DEV)" >&2
  exit 2
fi

export PATH="/c/tools/mingw64/bin:$PATH"
bash sim/build.sh >/dev/null
source sim/cuarto.sh
escuchando=$(cuarto_escuchando)
for p in "$MASTER" "$DEV"; do
  ! grep -qE "(127\\.0\\.0\\.1|0\\.0\\.0\\.0|\\[::\\]):$p[[:space:]]" <<<"$escuchando" || { echo "banco: puerto $p ocupado" >&2; exit 1; }
done

mkdir -p .build/banco
STATE=$(mktemp -d .build/banco/run-XXXXXX)
mkdir -p "$STATE/datos"
# Instalación existente con acceso libre, como cuarto.sh y e2e.sh: sin esto, una instalación nueva trae la contraseña de fábrica y la API da 401.
printf '{}\n' >"$STATE/settings.json"
echo "banco: evidencia en $STATE"
git rev-parse HEAD >"$STATE/sha.txt"

DEVICES= MASTER_PID=
cleanup() {
  local pid
  for pid in "$MASTER_PID" "$DEVICES"; do
    [[ -z $pid ]] || kill "$pid" 2>/dev/null || true
  done
  for pid in "$MASTER_PID" "$DEVICES"; do
    [[ -z $pid ]] || wait "$pid" 2>/dev/null || true
  done
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

"$BIN/cp_fake_devices.exe" --bind "$H" --speed "$SPEED" --esphome potencia1:$DEV:potencia >"$STATE/devices.log" 2>&1 &
DEVICES=$!
"$BIN/cp_master_host.exe" --bind "$H" --port "$MASTER" --speed "$SPEED" --state "$STATE" --data "$STATE/datos" --timing "$STATE/timing.csv" >"$STATE/master.log" 2>&1 &
MASTER_PID=$!

api() { curl -s -m 5 -X POST "http://$H:$MASTER/cp/api/$1" -H "Content-Type: application/json" -d "$2"; }
espera() {
  local fin=$((SECONDS + $1))
  shift
  while [ "$SECONDS" -lt "$fin" ]; do
    if "$@"; then return 0; fi
    sleep 0.2
  done
  "$@"
}
ping_ok() { curl -s -m 2 "http://$H:$MASTER/cp/api/ping" | grep -q '"ok":true'; }
nodo_normal() { curl -s -m 2 "http://$H:$DEV/cp/node" | grep -q '"mode":"normal"'; }
hay_action() { grep -q ',action,potencia1/deshumidificador,on,regla:secar' "$STATE"/datos/*.csv 2>/dev/null; }
hay_state() { grep -q ',state,potencia1/deshumidificador,on' "$STATE"/datos/*.csv 2>/dev/null; }

espera 15 ping_ok || { echo "banco: no arrancó el master" >&2; exit 1; }
kill -0 "$MASTER_PID" && kill -0 "$DEVICES" || { echo "banco: proceso propio no arrancó" >&2; exit 1; }

api devices/add "{\"driver\":\"esphome\",\"host\":\"$H\",\"port\":$DEV,\"id\":\"potencia1\"}" >"$STATE/post-add.json"
CONFIRM='{"id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"ventilador"}]}'
api devices/confirm "$CONFIRM" >"$STATE/post-confirm.json"
grep -q '"ok":true' "$STATE/post-confirm.json" || { echo "banco: confirm rechazado: $(cat "$STATE/post-confirm.json")" >&2; exit 1; }
espera 20 nodo_normal || { echo "banco: potencia1 no volvió a normal ($(curl -s -m 2 "http://$H:$DEV/cp/node"))" >&2; exit 1; }

REGLAS='{"rules":[{"id":"secar","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/deshumidificador","on":true}]},{"id":"ventilar","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/ventilador","on":true}]}]}'
printf '%s' "$REGLAS" >"$STATE/post-reglas.json"
api rules "$REGLAS" >"$STATE/post-reglas-respuesta.json"
grep -q '"ok":true' "$STATE/post-reglas-respuesta.json" || { echo "banco: reglas rechazadas: $(cat "$STATE/post-reglas-respuesta.json")" >&2; exit 1; }

espera 25 hay_action || { echo "banco: no hubo action regla:secar" >&2; cat "$STATE"/datos/*.csv >&2 || true; exit 1; }
espera 15 hay_state || { echo "banco: no hubo state de potencia1/deshumidificador" >&2; cat "$STATE"/datos/*.csv >&2 || true; exit 1; }

curl -s -m 5 "http://$H:$MASTER/cp/api/state" >"$STATE/state.json"
curl -s -m 5 "http://$H:$DEV/sim/state" >"$STATE/sim-state.json"
curl -s -m 5 "http://$H:$MASTER/cp/api/backup" >"$STATE/canopilot-config.json"
curl -s -m 5 "http://$H:$DEV/cp/node" >"$STATE/nodo.json"

ATAJO='{"shortcuts":[{"id":"pausa","name":"Pausa","minutes":1,"actions":[{"target":"deshumidificador","do":"off"}]}]}'
api shortcuts "$ATAJO" >"$STATE/post-atajos.json"
grep -q '"ok":true' "$STATE/post-atajos.json" || { echo "banco: atajos rechazados: $(cat "$STATE/post-atajos.json")" >&2; exit 1; }
api shortcut '{"id":"pausa"}' >"$STATE/post-atajo.json"
grep -q '"ok":true' "$STATE/post-atajo.json" || { echo "banco: atajo rechazado: $(cat "$STATE/post-atajo.json")" >&2; exit 1; }
hay_atajo() { grep -q ',action,potencia1/deshumidificador,off,atajo:pausa' "$STATE"/datos/*.csv 2>/dev/null; }
atajo_activo() {
  curl -fsS -m 2 "http://$H:$MASTER/cp/api/state" >"$STATE/state-atajo.json" &&
    grep -q '"shortcut":{"active":true,"id":"pausa"' "$STATE/state-atajo.json"
}
equipo_en() {
  curl -fsS -m 2 "http://$H:$DEV/sim/state" >"$STATE/sim-$1.json" &&
    grep -qF "\"switch/Salida 1\":$2" "$STATE/sim-$1.json"
}
espera 20 hay_atajo || { echo "banco: el CSV no tiene off atajo:pausa" >&2; cat "$STATE"/datos/*.csv >&2 || true; exit 1; }
espera 10 equipo_en atajo 0 || { echo "banco: el equipo falso no recibió el OFF" >&2; exit 1; }
espera 10 atajo_activo || { echo "banco: el estado no publicó el origen del atajo" >&2; curl -s -m 2 "http://$H:$MASTER/cp/api/state" >&2; exit 1; }
atajo_vencido() { curl -s -m 2 "http://$H:$MASTER/cp/api/state" | grep -q '"shortcut":{"active":false'; }
espera 20 atajo_vencido || { echo "banco: el atajo no venció" >&2; curl -s -m 2 "http://$H:$MASTER/cp/api/state" >&2; exit 1; }
hay_vuelta() {
  awk -F, '
    $3=="action" && $4=="potencia1/deshumidificador" && $6=="atajo:pausa" { visto=1; next }
    visto && $3=="action" && $4=="potencia1/deshumidificador" && $5=="on" && $6=="regla:secar" { found=1 }
    END { exit found ? 0 : 1 }
  ' "$STATE"/datos/*.csv 2>/dev/null
}
espera 20 hay_vuelta || { echo "banco: después del atajo no volvió regla:secar" >&2; cat "$STATE"/datos/*.csv >&2 || true; exit 1; }
espera 15 equipo_en despues 1 || { echo "banco: el equipo falso no recibió el ON" >&2; exit 1; }
curl -s -m 5 "http://$H:$MASTER/cp/api/state" >"$STATE/state-despues.json"

node sim/banco_traza.mjs "$STATE"
echo "banco: ok  traza en $STATE/traza.json"
