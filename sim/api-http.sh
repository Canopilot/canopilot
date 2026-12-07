#!/usr/bin/env bash
# Prueba HTTP real del contrato de la API y persistencia; sólo loopback y estado descartable.
# Compilar antes con bash sim/build.sh. No usa el master instalado ni hardware.
set -euo pipefail
cd "$(dirname "$0")/.."
PORT=${API_PORT:-18089}
DEV=${API_DEVICE_PORT:-19109}  # Potencia falso con la válvula de CO2; el Clima con SCD4x va en el puerto siguiente
URL="http://127.0.0.1:$PORT/cp/api"
STATE=$(mktemp -d .build/api-http.XXXXXX)
printf '{}\n' >"$STATE/settings.json"
PID=""; DPID=""
stop_master() { if [ -n "$PID" ]; then kill "$PID" 2>/dev/null || true; wait "$PID" 2>/dev/null || true; PID=""; fi; }
cleanup() {
  stop_master
  if [ -n "$DPID" ]; then kill "$DPID" 2>/dev/null || true; wait "$DPID" 2>/dev/null || true; DPID=""; fi
}
# El estado queda sólo si falló, para mirarlo.
trap 'rc=$?; cleanup; [ "$rc" -ne 0 ] || rm -rf "$STATE"' EXIT
start() {
  .build/sim/cp_master_host.exe --bind 127.0.0.1 --port "$PORT" --state "$STATE" --no-time 1 >"$STATE/host.log" 2>&1 &
  PID=$!
  for i in {1..50}; do
    if curl -fsS --max-time 1 "$URL/ping" > /dev/null 2>&1; then return; fi
    sleep .1
  done
  echo 'api-http: no arrancó el host' >&2; exit 1
}
get() { curl -fsS --max-time 8 "$URL/$1"; }
post() { curl -fsS --max-time 8 -H 'Content-Type: application/json' -d "$2" "$URL/$1"; }
status() { curl -sS --max-time 8 -o "$STATE/response.json" -w '%{http_code}' -H 'Content-Type: application/json' -d "$2" "$URL/$1"; }
shortcut_is() {
  get state | node -e "const s=JSON.parse(require('fs').readFileSync(0,'utf8')).shortcut;if(!($1))process.exit(1)"
}
for busy in "$URL/ping" "http://127.0.0.1:$DEV/sim/state" "http://127.0.0.1:$((DEV+1))/sim/state"; do
  if curl -fsS --max-time 1 "$busy" > /dev/null 2>&1; then
    echo "api-http: puerto ocupado ($busy)" >&2; exit 1
  fi
done
.build/sim/cp_fake_devices.exe --bind 127.0.0.1 --esphome "p:$DEV:potencia" --esphome "c:$((DEV+1)):clima-co2" >"$STATE/devices.log" 2>&1 &
DPID=$!
start
# Un equipo recién conectado o confirmado reabre su inventario: hasta que llega, sus salidas no están disponibles
# (a velocidad 1, hasta el primer ping, unos 10 s). Esperar antes de confirmar o de armar atajos sobre ellas.
settled() {
  local until_s=$((SECONDS + 45))
  while [ "$SECONDS" -lt "$until_s" ]; do
    if get devices | node -e "const d=JSON.parse(require('fs').readFileSync(0,'utf8')).devices;process.exit(d.length&&d.every(x=>x.inventory.known&&!x.inventory.collecting)?0:1)"; then return; fi
    sleep .2
  done
  echo 'api-http: el inventario de los equipos falsos no llegó' >&2; exit 1
}
[ "$(status shortcut '{"id":"presencia"}')" = 409 ]
post time "{\"epoch\":$(date +%s)}" > /dev/null
post devices/add "{\"id\":\"p\",\"driver\":\"esphome\",\"host\":\"127.0.0.1\",\"port\":$DEV}" > /dev/null
post devices/add "{\"id\":\"c\",\"driver\":\"esphome\",\"host\":\"127.0.0.1\",\"port\":$((DEV+1))}" > /dev/null
settled
# La válvula (rol co2_valvula) pide un sensor de CO2 en el cuarto: una lectura <punto>/co2.
post devices/confirm '{"id":"c","kind":"clima","links":[{"entity":"sensor/CO2 clima_scd4x_62","key":"c/scd4x_62/co2"}]}' > /dev/null
post devices/confirm '{"id":"p","kind":"potencia","links":[{"entity":"switch/Valvula CO2","key":"p/co2","role":"co2_valvula"}]}' > /dev/null
settled
post shortcuts '{"shortcuts":[{"id":"presencia","name":"Estoy en el cuarto","minutes":5,"actions":[{"target":"co2","do":"off"}]}]}' > /dev/null
post shortcut '{"id":"presencia"}' > /dev/null
shortcut_is 's.active === true'
[ "$(status manual '{"output":"p/co2","on":true,"minutes":1}')" = 409 ]
curl -fsS --max-time 8 -D "$STATE/headers" "$URL/backup" -o "$STATE/backup.json"
grep -qi 'Content-Disposition: attachment' "$STATE/headers"
curl -fsS --max-time 8 -H 'Content-Type: application/json' --data-binary "@$STATE/backup.json" "$URL/backup" > /dev/null
shortcut_is 's.active === true'
get history | grep -q '"actions":'
get alerts | grep -q '"history":'
get devices | grep -q '"ip":"127.0.0.1"'
get state | grep -q '"phase_progress":'
stop_master
start
shortcut_is 's.remaining_s === null'
shortcut_is 's.active === true'
[ "$(status manual '{"output":"p/co2","on":true,"minutes":1}')" = 409 ]
get backup | grep -q '"id":"p"'
post shortcut/stop '{}' > /dev/null
shortcut_is 's.active === false'
post manual '{"output":"p/co2","on":true,"minutes":1}' > /dev/null
get shortcuts | grep -q '"minutes":5'
echo 'api-http: contrato, respaldo y atajo tras reinicio sin hora y Stop ok'
