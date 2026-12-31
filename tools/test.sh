#!/usr/bin/env bash
# Tests host de cp_core y handlers extraídos: compila test/*.cpp contra components/cp_core/*.cpp y corre el binario.
# Incremental: cada fuente es un objeto en .build/test/obj; se recompila sólo si cambió su .cpp o un header de su .d.
# Uso: bash tools/test.sh [filtro]   (el filtro es un substring del nombre del test)
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/lib/compilar.sh
cp_cxx_elegir

OUT=.build/test
OBJ="$OUT/obj"
mkdir -p "$OBJ"

# Los extract escriben siempre sus .inc: se generan aparte y sólo se copian si cambiaron,
# para que su mtime no obligue a recompilar a los que los incluyen.
rm -rf "$OUT/gen"
mkdir -p "$OUT/gen"
bash test/extract-recipes.sh "$OUT/gen"
bash test/extract-scheduler.sh "$OUT/gen"
bash test/extract-audit.sh "$OUT/gen"
bash test/extract-cp-node-http.sh "$OUT/gen"
bash test/extract-api-job-lifecycle.sh "$OUT/gen"
bash test/extract-cp-master-http-query.sh "$OUT/gen"
bash test/extract-api-writes.sh "$OUT/gen"
for f in "$OUT"/gen/*; do
  dst="$OUT/$(basename "$f")"
  cmp -s "$f" "$dst" || cp -f "$f" "$dst"
done
bash test/check-docs-alarma.sh
bash test/check-docs-causa.sh
bash test/check-flash-secrets.sh
bash test/check-retirados.sh
bash test/check-workflows.sh

# ArduinoJson como -isystem: es la misma 7.4.3 que trae ESPHome en target (third_party/README.md).
CP_FLAGS=(-std=c++17 -Wall -Wextra -Werror -O1 -pthread -Icomponents/cp_core -Itest -I"$OUT" -isystem third_party/arduinojson)
# g++ de Linux avisa truncados que MinGW no da: se apaga sólo fuera de MinGW.
[ "$CP_MINGW" = 1 ] || CP_FLAGS+=(-Wno-format-truncation)

fuentes=(test/*.cpp components/cp_core/*.cpp)
cp_compilar "$OBJ" "${fuentes[@]}"

# Enlazar siempre: es barato y así el binario refleja la lista actual de objetos.
objs=()
for s in "${fuentes[@]}"; do objs+=("$(cp_objeto "$OBJ" "$s")"); done
"$CXX" -pthread "${objs[@]}" -o "$OUT/cp_tests.exe"
# Sin filtro, también los dos binarios que se compilan aparte: el FileStore del master de PC y el cliente MQTT.
# Van antes, para que la última línea sea el resumen de cp_tests.
if [ "$#" -eq 0 ]; then
  # El FileStore usa los objetos de cp_core ya compilados; lo suyo va en otro directorio porque lleva otras flags.
  objs=("$(cp_objeto "$OUT/obj-file-store" sim/test_file_store.cpp)")
  for s in components/cp_core/*.cpp; do objs+=("$(cp_objeto "$OBJ" "$s")"); done
  WIN_LIBS=()
  CP_FLAGS+=(-Wno-format-truncation -isystem third_party/cpp-httplib)
  [ "$CP_MINGW" = 0 ] || { CP_FLAGS+=(-D_WIN32_WINNT=0x0A00); WIN_LIBS=(-lws2_32 -static); }
  cp_compilar "$OUT/obj-file-store" sim/test_file_store.cpp
  "$CXX" -pthread "${objs[@]}" -o "$OUT/file_store_tests.exe" "${WIN_LIBS[@]}"
  "$OUT/file_store_tests.exe"
  bash test/mqtt-client/run.sh
fi
"$OUT/cp_tests.exe" "$@"
