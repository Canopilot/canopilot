#!/usr/bin/env bash
set -euo pipefail
out="$1"
# Cada bloque se corta en una marca del código real. Si la marca cambia (un comentario reescrito, una línea movida),
# el awk falla acá con el nombre del bloque, en vez de volcar el resto del archivo y romper la compilación del test.
fin() { echo "extract-scheduler: no encontré el fin del bloque $1 en $2 (¿cambió su marca?)" >&2; exit 1; }

# Bloque real de recuperación de ticks, como en el witness suministrado. Termina en el comentario «El nombre de la sala».
awk '
  /const uint32_t now = clock.millis\(\);/ { active=1; }
  /\/\/ host-timing[[:space:]]*$/ { next; }
  active { if (/\/\/ El nombre de la sala/) { done=1; exit; } sub(/\r$/, ""); print; }
  END { exit !done }
' sim/master_host/main.cpp > "$out/host-tick.inc" || fin host-tick sim/master_host/main.cpp
test -s "$out/host-tick.inc"

# Callback HTTP real: el test sustituye sólo el transporte por barreras deterministas.
awk '
  /pc::DeviceDispatch device_http\(/ { active=1; sub(/pc::DeviceDispatch device_http\(/, "auto send = "); }
  active { sub(/\r$/, ""); if ($0 ~ /^  \}\);/) { print "  };"; done=1; exit; } print; }
  END { exit !done }
' sim/master_host/main.cpp > "$out/host-dispatch.inc" || fin host-dispatch sim/master_host/main.cpp
test -s "$out/host-dispatch.inc"

# Invocación y finalización real de API bajo el mutex (incluye la invalidación del despacho).
awk '
  /r = master.api\(req.method/ { active=1; }
  active { sub(/\r$/, ""); if (/sample.end_us/) { done=1; exit; } print; }
  END { exit !done }
' sim/master_host/main.cpp > "$out/host-dispatch-api.inc" || fin host-dispatch-api sim/master_host/main.cpp
test -s "$out/host-dispatch-api.inc"

# Worker ESP32: incluye la apertura y su control previo, también usado al reintentar digest.
awk '
  /auto send_once = \[&\]\(\)/ { active=1; }
  active { sub(/\r$/, ""); print; if ($0 ~ /^      \};/) { done=1; exit; } }
  END { exit !done }
' components/cp_master/cp_master.cpp > "$out/esp-http-send.inc" || fin esp-http-send components/cp_master/cp_master.cpp
test -s "$out/esp-http-send.inc"
