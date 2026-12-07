#!/usr/bin/env bash
# API HTTP + aire falso: extender no retransmite su comando. Sólo loopback, puertos altos.
# Compilar antes con bash sim/build.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
MASTER=${CP_E2E_MASTER_PORT:-28190}
DEVICE=${CP_E2E_AIR_PORT:-29103}
STATE=$(mktemp -d .build/manual-extend-e2e.XXXXXX)
printf '{}\n' >"$STATE/settings.json"
URL="http://127.0.0.1:$MASTER/cp/api"
SIM="http://127.0.0.1:$DEVICE/sim/state"
MASTER_PID=""; DEVICE_PID=""
cleanup() {
  for pid in "$MASTER_PID" "$DEVICE_PID"; do
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
  done
}
trap cleanup EXIT
# No conectarse a procesos previos ni arrancar si alguno de los puertos ya tiene un listener.
powershell.exe -NoProfile -Command "if (Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object { \$_.LocalPort -eq $MASTER -or \$_.LocalPort -eq $DEVICE }) { exit 1 }" || {
  echo 'manual-extend-e2e: puerto ocupado'; exit 1;
}
.build/sim/cp_fake_devices.exe --bind 127.0.0.1 --esphome "p:$DEVICE:potencia" >"$STATE/devices.log" 2>&1 &
DEVICE_PID=$!
.build/sim/cp_master_host.exe --bind 127.0.0.1 --port "$MASTER" --state "$STATE" >"$STATE/master.log" 2>&1 &
MASTER_PID=$!
get() { curl -fsS --max-time 5 "$URL/$1"; }
post() { curl -fsS --max-time 5 -H 'Content-Type: application/json' -d "$2" "$URL/$1"; }
wait_has() {
  for i in {1..50}; do
    if curl -fsS --max-time 1 "$1" 2>/dev/null | grep -q "$2"; then return 0; fi
    sleep .2
  done
  return 1
}
wait_has "$URL/ping" '"ok":true'
wait_has "$SIM" '"climate_commands":0'
post devices/add "{\"id\":\"p\",\"driver\":\"esphome\",\"host\":\"127.0.0.1\",\"port\":$DEVICE}" > /dev/null
post devices/confirm '{"id":"p","kind":"potencia","links":[{"entity":"climate/Aire","key":"p/aire","role":"aire","protection":false}]}' > /dev/null
post manual '{"output":"p/aire","on":true,"mode":"cool","temp":23.5,"minutes":30}' > /dev/null
wait_has "$SIM" '"climate/Aire":"COOL"'
wait_has "$SIM" '"climate_commands":1,'
get state > "$STATE/before.json"
post manual/extend '{"key":"p/aire","minutes":15}' > "$STATE/extended.json"
get state > "$STATE/after.json"
export CP_EXTEND_E2E_STATE="$STATE"
powershell.exe -NoProfile -Command '
  $s = $env:CP_EXTEND_E2E_STATE
  $before = Get-Content -Raw "$s/before.json" | ConvertFrom-Json
  $after = Get-Content -Raw "$s/after.json" | ConvertFrom-Json
  $r = Get-Content -Raw "$s/extended.json" | ConvertFrom-Json
  $b = $before.outputs | Where-Object key -eq "p/aire"
  $a = $after.outputs | Where-Object key -eq "p/aire"
  if (!$r.ok -or $r.key -ne "p/aire" -or !$a.manual_cmd.on -or $a.manual_cmd.mode -ne "cool" -or $a.manual_cmd.temp -ne 23.5) { exit 1 }
  if ($r.manual_remaining_s - $b.manual_remaining_s -lt 895 -or $r.manual_remaining_s - $b.manual_remaining_s -gt 900) { exit 1 }
  if ([Math]::Abs($r.manual_until_s - $a.manual_until_s) -gt 1 -or [Math]::Abs($r.manual_remaining_s - $a.manual_remaining_s) -gt 1) { exit 1 }
'
echo '  ok API y /state: +15 minutos, cool/23.5 conservados'
for i in {1..6}; do
  curl -fsS --max-time 5 "$SIM" | grep -q '"climate_commands":1,'
  sleep .5
done
echo '  ok aire falso: una sola orden, sin reenvío al extender'
echo "manual-extend-e2e: 2/2 ok (master=$MASTER, aire=$DEVICE; logs=$STATE)"
