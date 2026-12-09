#!/usr/bin/env bash
set -euo pipefail
out="$1"
# Bloque real de recuperación de ticks, como en el witness suministrado.
awk '
  /const uint32_t now = clock.millis\(\);/ { active=1; }
  /\/\/ host-timing[[:space:]]*$/ { next; }
  active { if (/\/\/ El nombre de la sala/) exit; sub(/\r$/, ""); print; }
' sim/master_host/main.cpp > "$out/host-tick.inc"
test -s "$out/host-tick.inc"

# Callback HTTP real: el test sustituye sólo el transporte por barreras deterministas.
awk '
  /pc::DeviceDispatch device_http\(/ { active=1; sub(/pc::DeviceDispatch device_http\(/, "auto send = "); }
  active { sub(/\r$/, ""); if ($0 ~ /^  \}\);/) { print "  };"; exit; } print; }
' sim/master_host/main.cpp > "$out/host-dispatch.inc"
test -s "$out/host-dispatch.inc"

# Invocación y finalización real de API bajo el mutex (incluye la invalidación del despacho).
awk '
  /r = master.api\(req.method/ { active=1; }
  active { sub(/\r$/, ""); if (/sample.end_us/) exit; print; }
' sim/master_host/main.cpp > "$out/host-dispatch-api.inc"
test -s "$out/host-dispatch-api.inc"

# Worker ESP32: incluye la apertura y su control previo, también usado al reintentar digest.
awk '
  /auto send_once = \[&\]\(\)/ { active=1; }
  active { sub(/\r$/, ""); print; if ($0 ~ /^      \};/) exit; }
' components/cp_master/cp_master.cpp > "$out/esp-http-send.inc"
test -s "$out/esp-http-send.inc"
