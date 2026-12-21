#!/usr/bin/env bash
# Recorrido de punta a punta del simulador:
#   1. alta de dispositivos falsos   2. una regla por la API   3. la orden llega al equipo falso
#   4. un controlador de clima reacciona a un sensor falso   5. un nodo sin latido entra en respaldo
# Uso: bash sim/e2e.sh        Imprime "e2e: N/N ok".
set -uo pipefail
cd "$(dirname "$0")/.."

SPEED=20            # reloj x20: los 180 s sin latido del respaldo pasan en 9 s reales
MASTER=${CP_E2E_MASTER_PORT:-18090}
# Todo escucha en loopback: en 0.0.0.0, cada build desde una ruta nueva (otra carpeta, una copia) hace que
# Windows muestre el aviso del firewall en pantalla y deje 4 reglas más para ese exe.
H=127.0.0.1
MQTT=${CP_E2E_MQTT_PORT:-19401}
ZIG_ADMIN=${CP_E2E_ZIG_ADMIN_PORT:-19402}
BIN=.build/sim
export PATH="/c/tools/mingw64/bin:$PATH"

bash sim/build.sh >/dev/null || { echo "e2e: no compila el simulador"; exit 1; }

# Reusar el detector de sockets; nunca enviar altas a un listener ajeno.
source sim/cuarto.sh
B=${CP_E2E_BASE_PORT:-19101}
RIEGO=$B
CLIMA=$((B + 1))
POTENCIA=$((B + 2))
POTENCIA2=$((B + 3))
LATIDO_PORT=$((B + 4))
SHELLY=$((B + 5))
TASMOTA=$((B + 6))
TASMOTAIR=$((B + 7))
escuchando=$(cuarto_escuchando)
declare -A usados=()
for p in "$MASTER" "$MQTT" "$ZIG_ADMIN" "$RIEGO" "$CLIMA" "$POTENCIA" "$POTENCIA2" "$LATIDO_PORT" "$SHELLY" "$TASMOTA" "$TASMOTAIR"; do
  [[ $p =~ ^[0-9]+$ && $p -ge 1024 && $p -le 65535 && -z ${usados[$p]:-} ]] || { echo "e2e: puerto inválido o repetido: $p" >&2; exit 2; }
  usados[$p]=1
  ! grep -qE "(127\\.0\\.0\\.1|0\\.0\\.0\\.0|\\[::\\]):$p[[:space:]]" <<<"$escuchando" || { echo "e2e: puerto $p ocupado" >&2; exit 1; }
done
mkdir -p .build/e2e
STATE=$(mktemp -d .build/e2e/run-XXXXXX)
# El recorrido de control parte de una instalación existente.
printf '{}\n' >"$STATE/settings.json" || exit 1
echo "e2e: evidencia en $STATE"
DEVICES= MASTER_PID= LATIDO= LATIDOR=
cleanup() {
  local pid
  for pid in "$LATIDOR" "$LATIDO" "$MASTER_PID" "$DEVICES"; do
    [[ -z $pid ]] || kill "$pid" 2>/dev/null || true
  done
  for pid in "$LATIDOR" "$LATIDO" "$MASTER_PID" "$DEVICES"; do
    [[ -z $pid ]] || wait "$pid" 2>/dev/null || true
  done
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
"$BIN/cp_fake_devices.exe" --bind "$H" --speed "$SPEED" --esphome riego1:$RIEGO:riego --esphome clima1:$CLIMA:clima \
  --esphome potencia1:$POTENCIA:potencia --esphome potencia2:$POTENCIA2:potencia-s3 --shelly enchufe1:$SHELLY --tasmota tasmota1:$TASMOTA --tasmota tasmotair:$TASMOTAIR:ir \
  --zigbee "z2m:$MQTT:$ZIG_ADMIN" >"$STATE/devices.log" 2>&1 &
DEVICES=$!
echo "$DEVICES" >> "$STATE/pids"
"$BIN/cp_master_host.exe" --bind "$H" --port "$MASTER" --speed "$SPEED" --state "$STATE" >"$STATE/master.log" 2>&1 &
MASTER_PID=$!
echo "$MASTER_PID" >> "$STATE/pids"

total=0
passed=0
check() {  # check "descripción" comando...
  local what="$1"
  shift
  total=$((total + 1))
  if "$@"; then
    passed=$((passed + 1))
    echo "  ok     $what"
  else
    echo "  FALLA  $what"
    echo "         última respuesta: ${LAST:0:400}"
  fi
}
api() { curl -s -m 5 -X POST "http://$H:$MASTER/cp/api/$1" -H "Content-Type: application/json" -d "$2"; }
get() { curl -s -m 5 "http://$H:$1$2"; }
apiu() { printf '%s' "$2" | curl -s -m 5 -X POST "http://$H:$MASTER/cp/api/$1" -H "Content-Type: application/json" --data-binary @-; }  # cuerpo con tildes: por stdin
CONFIRM_FAIL=0
# Cada confirm se guarda. Si el master no lo acepta, se imprime acá: antes iba a /dev/null y el rechazo se veía recién en un check de más adelante.
confirm_post() {
  local tag="$1" body="$2" resp
  if [[ ${3:-} == u ]]; then resp=$(apiu devices/confirm "$body"); else resp=$(api devices/confirm "$body"); fi
  printf '%s\n' "$resp" > "$STATE/confirm-$tag.json"
  if ! grep -q '"ok":true' <<<"$resp"; then
    CONFIRM_FAIL=1
    echo "  FALLA  confirm $tag"
    echo "         respuesta: ${resp:0:400}"
  fi
}
wait_for() {  # wait_for segundos comando...: reintenta hasta que el comando dé 0, con tope de reloj real
  local end=$((SECONDS + $1))
  shift
  while [ "$SECONDS" -lt "$end" ]; do
    if "$@"; then return 0; fi
    sleep 0.2
  done
  "$@"
}
stays() {  # stays segundos comando...: el comando tiene que dar 0 en todas las muestras durante ese tiempo
  local end=$((SECONDS + $1))
  shift
  while [ "$SECONDS" -lt "$end" ]; do
    if ! "$@"; then return 1; fi
    sleep 0.5
  done
}
LAST=""
has() { LAST=$(get "$1" "$2"); grep -q "$3" <<<"$LAST"; }

kill -0 "$MASTER_PID" 2>/dev/null && kill -0 "$DEVICES" 2>/dev/null || { echo "e2e: proceso propio no arrancó"; exit 1; }
wait_for 10 has "$MASTER" /cp/api/ping '"ok":true' || { echo "e2e: no arrancó el master"; exit 1; }
wait_for 10 has $RIEGO /cp/node mode || { echo "e2e: no arrancaron los equipos falsos"; exit 1; }
kill -0 "$MASTER_PID" 2>/dev/null && kill -0 "$DEVICES" 2>/dev/null || { echo "e2e: listener ajeno o proceso muerto"; exit 1; }

# 1. Alta de dispositivos falsos (en la sala se descubren por mDNS; acá, por IP y puerto).
for spec in esphome:riego1:$RIEGO esphome:clima1:$CLIMA esphome:potencia1:$POTENCIA shelly:enchufe1:$SHELLY tasmota:tasmota1:$TASMOTA; do
  IFS=: read -r driver id port <<<"$spec"
  api devices/add "{\"driver\":\"$driver\",\"host\":\"$H\",\"port\":$port,\"id\":\"$id\"}" >/dev/null
done
check "alta: aparecen los 5 equipos nuevos" wait_for 5 has "$MASTER" /cp/api/state '"total":0,"new":5'
confirm_post riego1 '{"id":"riego1","kind":"riego","user":"","password":"","links":[{"entity":"switch/Bomba","key":"riego1/bomba","role":"bomba"},{"entity":"switch/Zona 1","key":"riego1/zona1","role":"zona1"},{"entity":"binary_sensor/Flujo","key":"riego1/flujo","role":"flujo"}]}'
confirm_post clima1 '{"id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura clima_sht4x_44","key":"clima1/temp"},{"entity":"sensor/Humedad clima_sht4x_44","key":"clima1/rh"}]}'
confirm_post potencia1 '{"id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"ventilador"}]}'
confirm_post enchufe1 '{"id":"enchufe1","kind":"extractor","links":[{"entity":"switch:0","key":"enchufe1/extractor","role":"extractor"}]}'
confirm_post tasmota1 '{"id":"tasmota1","kind":"humidificador","links":[{"entity":"POWER1","key":"tasmota1/humi","role":"humidificador"},{"entity":"SHT3X.Humidity","key":"tasmota1/rh"}]}'
check "alta: los 5 quedan confirmados" has "$MASTER" /cp/api/state '"total":5,"new":0'
check "alta: el master detecta cp_node en riego1 (dado de alta por IP)" wait_for 10 has "$MASTER" /cp/api/devices '"id":"riego1","driver":"esphome","host":"127.0.0.1","port":'"$RIEGO"',"name":"","cp_node":true'
check "alta: el master recibe el sensor de clima1 por SSE" wait_for 10 has "$MASTER" /cp/api/state '"key":"clima1/rh"'
check "alta: el master sondea el Tasmota" wait_for 20 has "$MASTER" /cp/api/state '"key":"tasmota1/rh"'

# FileStore real (también Windows): rechazar el cambio antes de publicar memoria o mandar protecciones.
# No hay reglas/controladores; cambiamos sólo el rol de Salida 2, nunca CO2.
filestore_role() {
  has "$MASTER" /cp/api/devices '"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"'"$1"'"'
}
filestore_protection() {
  LAST=$(get "$POTENCIA" /sim/state)
  grep -q '"number/Salida 2 min apagado":'"$1"'[,}]' <<<"$LAST" &&
    grep -q '"number/Salida 2 min prendido":'"$1"'[,}]' <<<"$LAST" &&
    grep -q '"number/Salida 2 max prendido":0[,}]' <<<"$LAST" &&
    grep -q '"number/Salida 2 descanso":'"$2"'[,}]' <<<"$LAST" &&
    grep -q '"switch/Salida 2":'"${3:-0}"'[,}]' <<<"$LAST"
}
filestore_confirm() {
  api devices/confirm '{"id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"'"$1"'"}]}'
}
# Ventilador tiene una base ON permanente. Extractor sin controlador deja este ensayo sin órdenes automáticas.
LAST=$(filestore_confirm extractor)
check "FileStore: setup confirma el rol inocuo extractor" grep -q '"ok":true' <<<"$LAST"
check "FileStore: rol inicial y salida sin protecciones ni ON" wait_for 10 filestore_protection 0 0
check "FileStore: el rol inicial está en memoria" filestore_role extractor
# La configuración agrupada usa config; hosts anteriores guardan devices por separado.
CONFIG_FILE="$STATE/config.json"
[[ -f $CONFIG_FILE ]] || CONFIG_FILE="$STATE/devices.json"
cp "$CONFIG_FILE" "$STATE/filestore-before.json" || { echo "e2e: falta configuración persistida"; exit 1; }
# Un directorio no vacío falla incluso como administrador y no depende de permisos POSIX en Windows.
mkdir "$CONFIG_FILE.tmp" && printf 'fixture\n' >"$CONFIG_FILE.tmp/block" || exit 1
LAST=$(curl -s -m 5 -o "$STATE/filestore-failed-response.json" -w '%{http_code}' \
  -X POST "http://$H:$MASTER/cp/api/devices/confirm" -H 'Content-Type: application/json' \
  -d '{"id":"potencia1","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"deshumidificador"}]}')
FILESTORE_STATUS=$LAST
printf '%s\n' "$FILESTORE_STATUS" >"$STATE/filestore-failed-status.txt"
LAST=$(cat "$STATE/filestore-failed-response.json")
check "FileStore: guardado bloqueado devuelve HTTP 500 y ok false" \
  test "$FILESTORE_STATUS:$(grep -o '"ok":false' <<<"$LAST")" = '500:"ok":false'
check "FileStore: falla conserva byte a byte el archivo anterior" cmp -s "$CONFIG_FILE" "$STATE/filestore-before.json"
check "FileStore: falla conserva extractor en memoria" filestore_role extractor
printf '%s\n' "$LAST" >"$STATE/filestore-after-failure-devices.json"
check "FileStore: falla no manda protecciones de compresor ni ON al equipo" stays 2 filestore_protection 0 0
printf '%s\n' "$LAST" >"$STATE/filestore-after-failure-node.json"
rm "$CONFIG_FILE.tmp/block" && rmdir "$CONFIG_FILE.tmp" || exit 1
# Aire no va en una salida del Potencia: el compresor de este ensayo es un deshumidificador.
LAST=$(filestore_confirm deshumidificador)
check "FileStore: reintentar sin bloqueo confirma el cambio" grep -q '"ok":true' <<<"$LAST"
check "FileStore: reintento publica deshumidificador en memoria" filestore_role deshumidificador
check "FileStore: reintento persiste deshumidificador" grep -q '"key":"potencia1/ventilador","role":"deshumidificador"' "$CONFIG_FILE"
check "FileStore: reintento manda protecciones al equipo falso" wait_for 10 filestore_protection 300 900
check "FileStore: reemplazo exitoso consume el temporal" test ! -e "$CONFIG_FILE.tmp"
# Reiniciar sólo nuestro master y con el mismo directorio: prueba el contrato de carga, no otra confirmación.
kill "$MASTER_PID" 2>/dev/null
wait "$MASTER_PID" 2>/dev/null || true
MASTER_PID=
"$BIN/cp_master_host.exe" --bind "$H" --port "$MASTER" --speed "$SPEED" --state "$STATE" >"$STATE/master-restart.log" 2>&1 &
MASTER_PID=$!
echo "$MASTER_PID" >> "$STATE/pids"
wait_for 10 has "$MASTER" /cp/api/ping '"ok":true' && kill -0 "$MASTER_PID" 2>/dev/null || exit 1
check "FileStore: reinicio recupera deshumidificador desde el mismo state" filestore_role deshumidificador
check "FileStore: reinicio conserva las protecciones del equipo falso" stays 2 filestore_protection 300 900
# Restituir el fixture que usa el resto del recorrido. El firmware anterior no resetea numbers al quitar un rol.
LAST=$(filestore_confirm ventilador)
check "FileStore: restaura ventilador para las reglas siguientes" filestore_role ventilador
for setting in 'min apagado' 'min prendido' 'max prendido' descanso; do
  api devices/setting '{"device":"potencia1","entity":"number/Salida 2 '"$setting"'","value":0}' >/dev/null
done
check "FileStore: restaura salida libre y ventilación de base" wait_for 10 filestore_protection 0 0 1

# 2 y 3. Una regla por la API y la orden llega al equipo falso.
api rules '{"rules":[{"id":"ventilar","when":{"kind":"every","minutes":1},"do":[{"kind":"switch","output":"potencia1/ventilador","on":true}]}]}' >/dev/null
check "regla: se guarda por la API" has "$MASTER" /cp/api/rules '"id":"ventilar"'
check "regla: la orden llega al ESPHome falso (Salida 2 prendida)" wait_for 15 has $POTENCIA /sim/state '"switch/Salida 2":1'
api manual '{"output":"enchufe1/extractor","on":true}' >/dev/null
check "manual: la orden llega al Shelly falso" wait_for 10 has $SHELLY /sim/state '"on":true'
api manual '{"output":"tasmota1/humi","on":true}' >/dev/null
check "manual: la orden llega al Tasmota falso" wait_for 10 has $TASMOTA /sim/state '"POWER1":true'
# Sin protección del compresor: este check mide que la orden manual llegue al aire, no la espera de 3 min.
confirm_post potencia1-aire '{"id":"potencia1","kind":"potencia","user":"","password":"","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"ventilador"},{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]}'
api manual '{"output":"potencia1/aire","on":true,"mode":"cool","temp":23}' >/dev/null
check "manual: el aire falso queda en frío" wait_for 10 has $POTENCIA /sim/state '"climate/Aire":"COOL"'
# R4: con rol aire el climate/ es el aire de la página Aire, que lo prende en frío al confirmarlo (decisión 1, también en
# Manual), así que según quién llegue primero son una o dos órdenes. Lo que mide sigue igual: que no haya un loop.
aire_ordenes=$(get "$POTENCIA" /sim/state | grep -o '"climate_commands":[0-9]*' | cut -d: -f2)
check "manual: al aire le llegan a lo sumo dos órdenes (prenderlo y el manual)" test "${aire_ordenes:-9}" -le 2
# La segunda orden legítima puede llegar después de la muestra: un loop es pasar de dos, no cambiar la cuenta.
aire_hasta_dos() { has $POTENCIA /sim/state '"climate_commands":[0-2],'; }
check "manual: sin reenvíos en loop" stays 5 aire_hasta_dos

# Un Tasmota IR. El master le suma IRHVAC al inventario (Status 2 dice «(ir)»); con el rol Aire y
# la marca de la página Aire, el manual sale como IRHVAC con FanSpeed Auto y queda como estado asumido.
confirm_post potencia1-sin-aire '{"id":"potencia1","kind":"potencia","user":"","password":"","links":[{"entity":"switch/Salida 1","key":"potencia1/deshumidificador","role":"deshumidificador"},{"entity":"switch/Salida 2","key":"potencia1/ventilador","role":"ventilador"}]}'
api devices/add "{\"driver\":\"tasmota\",\"host\":\"$H\",\"port\":$TASMOTAIR,\"id\":\"tasmotair\"}" >/dev/null
check "tasmota IR: el master ofrece IRHVAC para atar" wait_for 20 has "$MASTER" /cp/api/devices '"id":"tasmotair".*"IRHVAC"'
confirm_post tasmotair '{"id":"tasmotair","kind":"aire","links":[{"entity":"IRHVAC","key":"tasmotair/aire","role":"aire","protection":false}]}'
check "tasmota IR: la página Aire lo toma como irhvac sin marca" wait_for 10 has "$MASTER" /cp/api/state '"via":"irhvac","assistant":false,"configured":false'
LAST=$(api aire/equipment '{"device":"tasmotair","protocol":"MIDEA"}')
check "tasmota IR: la marca se guarda" grep -q '"ok":true' <<<"$LAST"
api manual '{"output":"tasmotair/aire","on":true,"mode":"cool","temp":22}' >/dev/null
check "tasmota IR: el manual llega como IRHVAC con marca, frío, 22 y ventilador Auto" wait_for 10 has $TASMOTAIR /sim/state '"irhvac":{"Vendor":"MIDEA","Power":"On","Mode":"Cool","FanSpeed":"Auto","Temp":22}'
check "tasmota IR: el master da la orden por hecha (estado asumido)" wait_for 10 has "$MASTER" /cp/api/state '"key":"tasmotair/aire"[^}]*"observed":true'

# Ajustes del nodo (number): el master los lista con límites y los cambia por POST number/<nombre>/set.
last_has() { grep -q "$1" <<<"$LAST"; }
check "ajustes: el master lista los number de riego1 con unidad y límites" wait_for 10 has "$MASTER" /cp/api/devices '"entity":"number/Bomba max","name":"Bomba max","value":600,"unit":"s","min":1,"max":3600'
LAST=$(api devices/setting '{"device":"riego1","entity":"number/Bomba max","value":900}')
check "ajustes: un valor dentro de los límites llega al number del equipo falso" wait_for 10 has $RIEGO /sim/state '"number/Bomba max":900'
check "ajustes: el master muestra el valor nuevo" wait_for 10 has "$MASTER" /cp/api/devices '"entity":"number/Bomba max","name":"Bomba max","value":900'
LAST=$(api devices/setting '{"device":"riego1","entity":"number/Bomba max","value":5000}')
check "ajustes: un valor fuera de los límites se rechaza" last_has '"ok":false'
check "ajustes: el rechazado no llegó al equipo falso" stays 2 has $RIEGO /sim/state '"number/Bomba max":900'

# Un switch de configuración (Escalonar lámparas) es un ajuste con kind switch, nunca una salida para atar; la espera va de a 0,5 s.
# switch/Lámparas es la alimentación: con rol luz el confirm se rechaza, el equipo queda en new y el ajuste no sale.
lacks() { LAST=$(get "$1" "$2"); ! grep -q "$3" <<<"$LAST"; }
api devices/add "{\"driver\":\"esphome\",\"host\":\"$H\",\"port\":$POTENCIA2,\"id\":\"potencia2\"}" >/dev/null
confirm_post potencia2 '{"id":"potencia2","kind":"potencia","links":[{"entity":"switch/Lámparas","key":"potencia2/lamparas","role":""}]}' u
check "tilde: el master lo lista como ajuste kind switch con valor 1" wait_for 10 has "$MASTER" /cp/api/devices '"entity":"switch/Escalonar lámparas","name":"Escalonar lámparas","value":1,"unit":null,"min":null,"max":null,"step":null,"config":true,"kind":"switch"'
check "tilde: la espera entre lámparas llega con paso 0,5 y límites 0,5 a 30" wait_for 10 has "$MASTER" /cp/api/devices '"entity":"number/Espera entre lámparas","name":"Espera entre lámparas","value":2,"unit":"s","min":0.5,"max":30,"step":0.5,"config":true,"kind":"number"'
check "tilde: no se ofrece para atar como salida, pero sí las salidas comunes" lacks "$MASTER" /cp/api/devices '"seen":\[[^]]*switch/Escalonar'
check "tilde: las salidas comunes del nodo sí se ofrecen" has "$MASTER" /cp/api/devices '"seen":\[[^]]*switch/Salida 6'
LAST=$(apiu devices/setting '{"device":"potencia2","entity":"switch/Escalonar lámparas","value":0}')
check "tilde: destildar llega al equipo falso" wait_for 10 has $POTENCIA2 /sim/state '"switch/Escalonar lámparas":0'
check "tilde: el master muestra el valor nuevo" wait_for 10 has "$MASTER" /cp/api/devices '"name":"Escalonar lámparas","value":0'
LAST=$(apiu devices/setting '{"device":"potencia2","entity":"switch/Escalonar lámparas","value":2}')
check "tilde: un valor que no es 0 o 1 se rechaza" last_has '"ok":false'
LAST=$(apiu devices/setting '{"device":"potencia2","entity":"number/Espera entre lámparas","value":1.5}')
check "espera: medio segundo llega al equipo falso sin redondear" wait_for 10 has $POTENCIA2 /sim/state '"number/Espera entre lámparas":1.5'

# Zigbee2MQTT nativo: CONNECT autenticado, catálogo retained, alta explícita, ida y vuelta MQTT.
api settings "{\"mqtt_host\":\"$H\",\"mqtt_port\":$MQTT,\"mqtt_user\":\"sim\",\"mqtt_password\":\"fixture\"}" >/dev/null
check "zigbee: broker conectado y 3 dispositivos vistos, sin Coordinator" wait_for 10 has "$MASTER" /cp/api/settings '"connected":true,"last_error":"","devices_seen":3'
check "zigbee: plug descubierto NEW con state y power desde exposes" has "$MASTER" /cp/api/devices '"id":"zig-plug","driver":"zigbee2mqtt".*"status":"new"'
check "zigbee: unidad de potencia conservada" has "$MASTER" /cp/api/devices '"property":"power","type":"numeric","output":false,"unit":"W"'
check "zigbee: un equipo NEW nunca recibe comandos" has "$ZIG_ADMIN" /sim/state '"commands":0'
confirm_post zig-plug '{"id":"zig-plug","kind":"plug","links":[{"entity":"state","key":"zig-plug/relay","role":"ventilador"},{"entity":"power","key":"zig-plug/power"}]}'
confirm_post zig-clima '{"id":"zig-clima","kind":"clima","links":[{"entity":"temperature","key":"zig-clima/temp"},{"entity":"humidity","key":"zig-clima/rh"}]}'
confirm_post zig-soil '{"id":"zig-soil","kind":"suelo","links":[{"entity":"soil_moisture","key":"zig-soil/moisture"}]}'
api manual '{"output":"zig-plug/relay","on":true}' >/dev/null
check "zigbee: comando /set enciende el enchufe falso" wait_for 10 has "$ZIG_ADMIN" /sim/state '"on":true'
check "zigbee: estado MQTT vuelve como observación ON" wait_for 10 has "$MASTER" /cp/api/state '"key":"zig-plug/relay"[^}]*"observed":true'
check "zigbee: potencia vuelve como lectura del sensor" wait_for 10 has "$MASTER" /cp/api/state '"key":"zig-plug/power","value":80'
# Reconexión obliga a un nuevo SUBSCRIBE y replay retained. No se mata ningún proceso ajeno.
curl -s -m 5 -X POST "http://$H:$ZIG_ADMIN/sim/drop" >/dev/null
check "zigbee: reconecta y vuelve a suscribir al broker" wait_for 10 has "$ZIG_ADMIN" /sim/state '"connects":2'
check "zigbee: temperatura retained llega al link confirmado tras reconectar" wait_for 10 has "$MASTER" /cp/api/state '"key":"zig-clima/temp","value":24'
check "zigbee: humedad retained llega" has "$MASTER" /cp/api/state '"key":"zig-clima/rh","value":60'
check "zigbee: sensor de suelo retained llega" has "$MASTER" /cp/api/state '"key":"zig-soil/moisture","value":42'
api manual '{"output":"zig-plug/relay","on":false}' >/dev/null
check "zigbee: OFF también llega y se observa" wait_for 10 has "$ZIG_ADMIN" /sim/state '"on":false'
check "zigbee: keepalive recibe PINGRESP" wait_for 25 has "$ZIG_ADMIN" /sim/state '"pings":[1-9]'

# 4. Controlador de clima reaccionando a un sensor falso.
api controllers '{"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima1"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]}' >/dev/null
curl -s -m 5 -X POST "http://$H:$CLIMA/sim/set?entity=sensor/Humedad%20clima_sht4x_44&value=80" >/dev/null
check "controlador: con HR 80 prende el deshumidificador en el equipo falso" wait_for 15 has $POTENCIA /sim/state '"switch/Salida 1":1'
check "controlador: el estado muestra dueño y causa" has "$MASTER" /cp/api/state 'controlador:hr (demand)'
# Banda 5 sobre 60: el deshumidificador apaga en <= 57,5. 58 queda adentro y el que ya estaba prendido sigue.
curl -s -m 5 -X POST "http://$H:$CLIMA/sim/set?entity=sensor/Humedad%20clima_sht4x_44&value=57.5" >/dev/null
check "controlador: con HR 57,5 el master decide apagar el deshumidificador" wait_for 15 has "$MASTER" /cp/api/state '"key":"potencia1/deshumidificador","climate":false,"on":false,"owner":"controlador"'
check "controlador: el deshumidificador queda apagado en el equipo falso" wait_for 10 stays 3 has $POTENCIA /sim/state '"switch/Salida 1":0'

# 4b. Restaurar guarda y deja la revisión pendiente en el master, para todos los navegadores; el contacto y
# las órdenes vuelven después, con los streams reabiertos. «Listo» (revision: null) la cierra.
get "$MASTER" /cp/api/backup >"$STATE/respaldo.json"
restaurar() { LAST=$(curl -s -m 10 -X POST "http://$H:$MASTER/cp/api/backup" -H "Content-Type: application/json" --data-binary @"$STATE/respaldo.json"); grep -q '"ok":true' <<<"$LAST"; }
cerrar_revision() { api views '{"revision":null}' | grep -q '"ok":true' && lacks "$MASTER" /cp/api/views '"revision"'; }
check "restauración: el master acepta su propio respaldo" restaurar
check "restauración: la revisión pendiente queda en el master" has "$MASTER" /cp/api/views '"revision":{"kind":"restore"'
check "restauración: el controlador vuelve a mandar el deshumidificador" wait_for 20 has "$MASTER" /cp/api/state '"key":"potencia1/deshumidificador","climate":false,"on":false,"owner":"controlador"'
check "restauración: «Listo» cierra la revisión" cerrar_revision

# 4c. Actualizar el firmware de un nodo desde Equipos: el nodo ofrece la versión del sitio (entidad update), el master le
# manda el install y la primera vez falla sin reiniciarse (Equipos lo dice); al reintentar, el nodo se reinicia (90 s
# simulados sin stream, más que device_silent_min) y vuelve con la versión nueva, sin aviso de señal en el medio.
api settings '{"device_silent_min":1}' >/dev/null
curl -s -m 5 -X POST "http://$H:$POTENCIA/sim/update?version=0.10.1&fail=1" >/dev/null
check "firmware: el master ve la actualización que ofrece potencia1" wait_for 10 has "$MASTER" /cp/api/devices '"update":{"installing":null,"available":"0.10.1","current":"0.10.0","failed":false}'
actualizar() { LAST=$(api devices/update '{"id":"potencia1"}'); grep -q '"ok":true' <<<"$LAST"; }
check "firmware: Actualizar manda el install" actualizar
check "firmware: la instalación falla sin reiniciarse y Equipos lo dice enseguida" wait_for 5 has "$MASTER" /cp/api/devices '"update":{"installing":null,"available":"0.10.1","current":"0.10.0","failed":true}'
check "firmware: el reintento manda el install" actualizar
check "firmware: los dos install llegan al nodo" wait_for 5 has $POTENCIA /sim/state '"installs":2'
check "firmware: Equipos dice que se está actualizando" has "$MASTER" /cp/api/devices '"installing":"0.10.1"'
sin_aviso_potencia() { lacks "$MASTER" "/cp/api/alerts?history=0" '"key":"sin-senal:potencia1"'; }
check "firmware: reiniciándose, potencia1 no avisa sin señal" stays 7 sin_aviso_potencia
check "firmware: potencia1 vuelve con la versión nueva" wait_for 15 has "$MASTER" /cp/api/devices '"update":{"installing":null,"available":null,"current":"0.10.1","failed":false}'
check "firmware: tampoco avisó al volver" sin_aviso_potencia
api settings '{"device_silent_min":5}' >/dev/null

# 5. Un nodo simulado sin latido entra en respaldo.
check "respaldo: con el master vivo, riego1 sigue en normal más de 180 s simulados" stays 12 has $RIEGO /cp/node '"mode":"normal"'
# 5b. Latido adelantado: el equipo sella cada latido 1 ms por delante del próximo tick y tiene que
# quedarse en normal con latidos llegando. Sin la tolerancia de cp_core pasa a respaldo en cada tick.
"$BIN/cp_fake_devices.exe" --bind "$H" --speed "$SPEED" --latido-adelanto-ms 1 --esphome latido1:$LATIDO_PORT:riego >"$STATE/latido.log" 2>&1 &
LATIDO=$!
echo "$LATIDO" >> "$STATE/pids"
latir() {
  # El subshell también espera a su curl/sleep al ser terminado.
  local hijo=
  trap '[[ -z $hijo ]] || kill "$hijo" 2>/dev/null; [[ -z $hijo ]] || wait "$hijo" 2>/dev/null; exit 0' TERM INT
  while :; do
    curl -s -m 2 -X POST "http://$H:$LATIDO_PORT/cp/hb" >/dev/null & hijo=$!; wait "$hijo"
    sleep 2 & hijo=$!; wait "$hijo"
  done
}
latir &
LATIDOR=$!
echo "$LATIDOR" >> "$STATE/pids"
wait_for 10 has $LATIDO_PORT /cp/node mode || { echo "e2e: no arrancó latido1"; exit 1; }
check "latido adelantado: con latido cada 2 s, latido1 sigue en normal más de 180 s simulados" stays 12 has $LATIDO_PORT /cp/node '"mode":"normal"'
kill "$LATIDOR" "$LATIDO" 2>/dev/null
kill "$MASTER_PID" 2>/dev/null
check "respaldo: sin latido 180 s (simulados), riego1 entra en respaldo" wait_for 20 has $RIEGO /cp/node '"mode":"respaldo"'

# La contraseña de fábrica cierra toda la API: sin clave 401, desde otra página 403.
clave_http() { bash test/api-clave-http.sh "$BIN/cp_master_host.exe" >"$STATE/api-clave-http.log" 2>&1 || { grep FALLA "$STATE/api-clave-http.log"; return 1; }; }
check "contraseña: sin clave la API da 401 y desde otra página 403 (test/api-clave-http.sh)" clave_http

# Pruebas con su propio master en loopback: cada una arranca y apaga lo suyo.
suelta() { local n=$1; shift; "$@" >"$STATE/$n.log" 2>&1 || { tail -20 "$STATE/$n.log"; return 1; }; }
check "/sim/log pide la clave web (test/sim-log-clave.sh)" suelta sim-log-clave bash test/sim-log-clave.sh
check "master de PC: un flag desconocido sale con error y --version no arranca nada (test/host-argumentos.sh)" suelta host-argumentos bash test/host-argumentos.sh "$BIN/cp_master_host.exe"
check "PWA: manifiesto e íconos por HTTP, mismo origen (sim/pwa-http.mjs)" suelta pwa-http node sim/pwa-http.mjs
check "cuarto: un puerto ocupado corta antes de arrancar (sim/test_cuarto.sh)" suelta test-cuarto bash sim/test_cuarto.sh
check "banco: roles, reglas, historial y respaldo en loopback (sim/banco.sh)" suelta banco bash sim/banco.sh
check "API HTTP: respaldo con atajo activo y reinicio con FileStore (sim/api-http.sh)" suelta api-http bash sim/api-http.sh
check "manual del Aire: extender suma plazo sin reenviar la orden (test/manual-extend-e2e.sh)" suelta manual-extend bash test/manual-extend-e2e.sh
py=python3; python3 -c 1 >/dev/null 2>&1 || py=python
check "SSE del master de PC con sockets reales (sim/e2e_sse_aba.py)" suelta sse-aba "$py" sim/e2e_sse_aba.py
# El soak mide días simulados y sólo corre en Windows; acá va su sonda corta, para que el arnés no quede viejo.
# A 60: el corte por no ver la válvula 180 s son 3 s reales. A 200 eran 0,9 s, y una pausa de la PC lo disparaba.
if [ "${OS:-}" = Windows_NT ]; then
  check "soak: la sonda corta del ensayo de días (sim/soak.sh --probe-only)" suelta soak bash sim/soak.sh --probe-only --speed 60 --port 41500
fi

echo "e2e: $passed/$total ok"
[ "$passed" -eq "$total" ] && [ "$CONFIRM_FAIL" -eq 0 ]
