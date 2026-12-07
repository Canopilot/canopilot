#!/usr/bin/env bash
set -euo pipefail
out="$1"
# Ejecutar el cuerpo real de los wrappers, redirigiendo sólo la ruta SD al sandbox host.
awk '/^struct FileLog :/ {active=1} active {sub(/\r$/, ""); if (/^\/\/ ---- Telegram/) exit; print}' sim/master_host/pc_services.h > "$out/audit-filelog.inc"
awk '/^void SdLog::append/ {active=1} active {sub(/\r$/, ""); if (/^#else/) exit; print}' components/cp_master/cp_master.cpp | sed 's/cp::daily_file_name(record.day)/cp::daily_file_name(record.day, dir)/g;s/cp::record_file_name(record)/cp::record_file_name(record, dir)/g' > "$out/audit-sdlog.inc"
test -s "$out/audit-filelog.inc"
test -s "$out/audit-sdlog.inc"
