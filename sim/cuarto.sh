#!/usr/bin/env bash
# Sala simulada típico: 2 Clima, potencia (deshumidificador, CO2, aire), riego, un virtual `clima`,
# un controlador de HR y una regla. Todo en loopback. Para `source` desde vivo.sh y web_test.sh.
#   source sim/cuarto.sh
#   cuarto_arrancar PUERTO_MASTER PUERTO_BASE_EQUIPOS   (usa 7 puertos desde la base; el base+5 es un ESPHome «candidato» que contesta y no está registrado: lo usan los tests de alta; el base+6, una Potencia con contacto y piso por salida, sin registrar)
#   trap cuarto_parar EXIT
# Deja H, M, STATE y la función api RUTA JSON. Hace falta haber corrido sim/build.sh.
# Opcionales (sim/vivo.sh): SIM_VELOCIDAD (5 por defecto) y SIM_DERIVA=SEMILLA para que el clima se mueva solo;
# los tests no los usan porque esperan valores fijos. SIM_DATOS=1 guarda historial en $STATE/datos.

# Sockets TCP en escucha, en el formato de `netstat -an | grep -i listen`. Windows (Git Bash) sigue con netstat.
# En Linux: netstat si existe; si no, ss; si tampoco, /proc/net/tcp y tcp6 (direcciones en hex, little-endian).
cuarto_escuchando() {
  local f sl la rem st resto ip_hex port
  if command -v netstat >/dev/null 2>&1; then
    netstat -an | grep -i "listen"
  elif command -v ss >/dev/null 2>&1; then
    ss -ltn | awk 'NR > 1 { a = $4; sub(/^\*:/, "0.0.0.0:", a); print a, "LISTEN" }'
  elif [[ -r /proc/net/tcp ]]; then
    for f in /proc/net/tcp /proc/net/tcp6; do
      [[ -r $f ]] || continue
      while read -r sl la rem st resto; do
        [[ $st == 0A ]] || continue # 0A = LISTEN
        ip_hex=${la%:*}
        port=$((16#${la#*:}))
        if [[ $ip_hex == 00000000000000000000000000000000 ]]; then
          echo "[::]:$port LISTEN"
        elif [[ ${#ip_hex} -eq 8 ]]; then
          echo "$((16#${ip_hex:6:2})).$((16#${ip_hex:4:2})).$((16#${ip_hex:2:2})).$((16#${ip_hex:0:2})):$port LISTEN"
        fi
      done <"$f"
    done
  else
    echo "cuarto: sin netstat, ss ni /proc/net/tcp; no se chequean los puertos" >&2
  fi
  return 0
}

cuarto_arrancar() {
  H=127.0.0.1
  M=$1
  local b=$2 bin=${SIM_OUT:-.build/sim} p
  # Puertos fijos: si otra corrida en paralelo los tiene, los tests le hablarían a su master
  # y fallarían sin causa visible. Mejor cortar acá con el motivo. Se mira la tabla de sockets y no un curl: en
  # Windows un puerto cerrado de loopback no rechaza al instante (reintenta ~2 s) y un timeout corto parece "ocupado".
  local escuchando
  escuchando=$(cuarto_escuchando)
  for p in "$M" "$b" $((b + 1)) $((b + 2)) $((b + 3)) $((b + 4)) $((b + 5)) $((b + 6)); do
    ! grep -qE "(127\.0\.0\.1|0\.0\.0\.0|\[::\]):$p[[:space:]]" <<<"$escuchando" ||
      { echo "cuarto: el puerto $p ya está ocupado (¿otra corrida en paralelo?)" >&2; exit 1; }
  done
  STATE=$(mktemp -d)
  # Este recorrido parte de una instalación existente, con el acceso libre.
  printf '{}\n' >"$STATE/settings.json" || exit 1
  # Servir las fuentes actuales: el HTML generado del repo puede ser anterior al arreglo que se está probando.
  node tools/build_web.mjs --output "$STATE/web.html" >"$STATE/web-build.log" 2>&1 ||
    { cat "$STATE/web-build.log" >&2; exit 1; }
  local v=${SIM_VELOCIDAD:-5} deriva=()
  [[ -n ${SIM_DERIVA:-} ]] && deriva=(--deriva "$SIM_DERIVA")
  local aire=()
  [[ ${WEB_TEST_AIRE:-0} == 1 ]] && aire=(--esphome aire:$((b + 4)):aire)
  "$bin/cp_fake_devices.exe" --bind "$H" --state "$STATE" --speed "$v" "${deriva[@]}" "${aire[@]}" --esphome clima1:$b:clima-co2 \
    --esphome clima2:$((b + 1)):clima --esphome potencia:$((b + 2)):potencia --esphome riego:$((b + 3)):riego --esphome candidato:$((b + 5)):clima --esphome tiempos:$((b + 6)):potencia-tiempos \
    >"$STATE/devices.log" 2>&1 &
  DEV=$!
  local datos=()
  [[ -n ${SIM_DATOS:-} ]] && mkdir -p "$STATE/datos" && datos=(--data "$STATE/datos")  # historial en disco (capturas sin el aviso «Sin historial»)
  "$bin/cp_master_host.exe" --bind "$H" --port "$M" --speed "$v" --state "$STATE" --web "$STATE/web.html" "${datos[@]}" >"$STATE/master.log" 2>&1 &
  MAS=$!
  local i
  for i in $(seq 1 50); do curl -s -m 1 "http://$H:$M/cp/api/ping" | grep -q ok && break; sleep 0.2; done
  # Si alguien tomó el puerto entre el chequeo y el arranque, el master propio murió y el ping contestó otro.
  kill -0 "$MAS" 2>/dev/null && kill -0 "$DEV" 2>/dev/null ||
    { echo "cuarto: el master o los equipos no arrancaron (ver $STATE)" >&2; kill "$DEV" "$MAS" 2>/dev/null; exit 1; }
  # El master contesta antes de que los equipos simulados abran sus puertos (con la PC cargada, segundos después):
  # sin esta espera el POST de abajo falla y la sala no arranca. Tope 20 s, mirando la tabla de sockets.
  local listos=0
  for i in $(seq 1 40); do
    escuchando=$(cuarto_escuchando)
    listos=1
    for p in "$b" $((b + 1)) $((b + 2)) $((b + 3)); do
      grep -qE "(127\.0\.0\.1|0\.0\.0\.0|\[::\]):$p[[:space:]]" <<<"$escuchando" || { listos=0; break; }
    done
    ((listos)) && break
    sleep 0.5
  done
  ((listos)) || { echo "cuarto: los equipos simulados no abrieron sus puertos en 20 s (ver $STATE)" >&2; exit 1; }
  # Esta sala representa un riego ya instalado; un equipo de la sala vacía arranca con 0 como el firmware.
  curl -fsS -m 5 -X POST "http://$H:$((b + 3))/number/Zona%20max%20abierta/set?value=300" >/dev/null || exit 1
  local d
  for d in clima1:$b clima2:$((b + 1)) potencia:$((b + 2)) riego:$((b + 3)); do
    api devices/add "{\"driver\":\"esphome\",\"host\":\"$H\",\"port\":${d#*:},\"id\":\"${d%%:*}\"}"
  done
  if [[ ${WEB_TEST_AIRE:-0} == 1 ]]; then
    api devices/add "{\"driver\":\"esphome\",\"host\":\"$H\",\"port\":$((b + 4)),\"id\":\"aire\"}"
  fi
  local c
  for c in clima2; do
    confirmar "{\"id\":\"$c\",\"kind\":\"clima\",\"links\":[{\"entity\":\"sensor/Temperatura clima_sht4x_44\",\"key\":\"$c/clima/temp\"},{\"entity\":\"sensor/Humedad clima_sht4x_44\",\"key\":\"$c/clima/rh\"}]}"
  done
  # La válvula de CO2 se arma sólo con un sensor de CO2 en la sala: el SCD41 del clima1 va antes que la Potencia.
  confirmar '{"id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura clima_sht4x_44","key":"clima1/clima/temp"},{"entity":"sensor/Humedad clima_sht4x_44","key":"clima1/clima/rh"},{"entity":"sensor/CO2 clima_scd4x_62","key":"clima1/scd4x_62/co2"}]}'
  if [[ ${WEB_TEST_AIRE:-0} == 1 ]]; then
    confirmar '{"id":"potencia","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia/deshumidificador","role":"deshumidificador"},{"entity":"switch/Valvula CO2","key":"potencia/co2","role":"co2_valvula"}]}'
    confirmar '{"id":"aire","kind":"aire","links":[{"entity":"switch/Aire","key":"aire/aire","role":"aire","apagar_sin_dueno":false}]}'
  else
    confirmar '{"id":"potencia","kind":"potencia","links":[{"entity":"switch/Salida 1","key":"potencia/deshumidificador","role":"deshumidificador"},{"entity":"switch/Valvula CO2","key":"potencia/co2","role":"co2_valvula"},{"entity":"climate/Aire","key":"potencia/aire","role":"aire"}]}'
  fi
  confirmar '{"id":"riego","kind":"riego","links":[{"entity":"switch/Bomba","key":"riego/bomba","role":"bomba"},{"entity":"switch/Zona 1","key":"riego/zona1","role":"zona1"},{"entity":"binary_sensor/Flujo","key":"riego/flujo","role":"flujo"}]}'
  api virtuals '{"virtuals":[{"id":"clima","name":"Clima","op":"average","points":["clima1/clima","clima2/clima"]}]}'
  api controllers '{"controllers":[{"id":"hr","variable":"rh","source":{"op":"single","points":["clima"]},"targets":[{"phase":"vege","day":60,"night":60}],"band":5,"outputs":[{"role":"deshumidificador","direction":"lowers"}]}]}'
  api rules '{"rules":[{"id":"aviso_calor","when":{"kind":"sensor","key":"clima/temp","compare":"above","value":30,"sustain_min":0},"do":[{"kind":"notify","text":"Hace calor: {clima/temp}"}]}]}'
  [[ ${WEB_TEST_AIRE:-0} == 1 ]] || api manual '{"output":"potencia/aire","on":true,"mode":"cool","temp":24}'
}

# Espera (tope 30 s) a que lleguen los sensores de los 4 equipos y a que el virtual `clima` publique.
cuarto_esperar() {
  local i s
  for i in $(seq 1 60); do
    s=$(curl -s -m 2 "http://$H:$M/cp/api/state")
    [[ $s == *'"key":"clima2/clima/temp","value"'* && $s == *'"key":"riego/flujo","value"'* &&
      $s == *'"key":"clima/rh","value"'* && $s == *'"key":"clima/temp","value"'* &&
      $s == *'"key":"clima1/scd4x_62/co2","value"'* ]] && return 0
    sleep 0.5
  done
  echo "cuarto: los sensores no llegaron en 30 s"
  return 1
}

cuarto_parar() {
  local pid
  for pid in "${DEV:-}" "${MAS:-}"; do [[ -z $pid ]] || kill "$pid" 2>/dev/null || true; done
  for pid in "${DEV:-}" "${MAS:-}"; do [[ -z $pid ]] || wait "$pid" 2>/dev/null || true; done
}

api() { curl -s -m 5 -X POST "http://$H:$M/cp/api/$1" -H "Content-Type: application/json" -d "$2"; echo " <- $1"; }
# Confirma un equipo, reintentando hasta 20 s: el master valida contra lo que el equipo ya publicó (la Potencia
# con válvula de CO2 tiene que haber mandado «CO2 tope por hora») y ese inventario llega segundos después del alta.
# Un confirm rechazado no cambia nada, así que reintentar es seguro; si nunca entra, la sala no arranca.
confirmar() {
  local i r
  for i in $(seq 1 40); do
    r=$(curl -s -m 5 -X POST "http://$H:$M/cp/api/devices/confirm" -H "Content-Type: application/json" -d "$1")
    [[ $r == *'"ok":true'* ]] && break
    sleep 0.5
  done
  echo "$r <- devices/confirm"
  [[ $r == *'"ok":true'* ]] || { echo "cuarto: devices/confirm no entró en 20 s: $r" >&2; exit 1; }
}
