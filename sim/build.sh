#!/usr/bin/env bash
# Compila el simulador en la PC: master_host (cp_core + API + SPA) y los dispositivos falsos.
# Incremental: los objetos de components/cp_core se comparten entre los dos binarios (.build/sim/obj).
# Uso: bash sim/build.sh
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/lib/compilar.sh
cp_cxx_elegir

OUT=${SIM_OUT:-.build/sim}
OBJ="$OUT/obj"
mkdir -p "$OUT"

WIN_DEF=()
WIN_LIBS=()
case "$(uname -s)" in MINGW* | MSYS* | CYGWIN*) WIN_DEF=(-D_WIN32_WINNT=0x0A00); WIN_LIBS=(-lws2_32 -static) ;; esac

CP_FLAGS=(-std=c++17 -O1 -Wall -Wextra -Icomponents/cp_core -isystem third_party/arduinojson -isystem third_party/cpp-httplib -pthread "${WIN_DEF[@]}")
# Avisos falsos de g++ 13 (master.cpp, room.cpp, pca9554_caliente): se apagan sólo fuera de MinGW.
[ "$CP_MINGW" = 1 ] || CP_FLAGS+=(-Wno-format-truncation -Wno-maybe-uninitialized)
# Versión visible (Ajustes y /cp/api/state). Sin git, «dev» como en el ESP32. Cambia con cada commit: va sólo a las
# fuentes que la usan, compiladas en su propia carpeta (compilar.sh stamp), y el resto no se recompila.
# CP_VERSION_FIJA: la que calculó empaquetar.sh afuera del contenedor.
CP_VER=${CP_VERSION_FIJA:-$(bash tools/version.sh 2>/dev/null || echo dev)}

# Windows no deja reescribir un .exe que corre: un sim/vivo.sh parado con un corte forzado deja vivos sus .exe, y el
# linker sólo diría «Permission denied».
libre() {
  if [ -e "$1" ] && ! (: >> "$1") 2>/dev/null; then
    echo "error: $1 está corriendo (¿quedó un sim/vivo.sh?). Pararlo desde PowerShell:" >&2
    echo "  Get-CimInstance Win32_Process | ? { \$_.ExecutablePath -like '*\\.build\\sim\\${1##*/}' } | % { Stop-Process -Id \$_.ProcessId -Force }" >&2
    exit 1
  fi
}

# enlazar <exe> <objeto...>: sólo si falta, si cambió el comando o si un objeto es más nuevo. Así web y e2e, que llaman
# a este script, no reescriben un .exe al día mientras otra suite lo corre.
enlazar() {
  local exe=$1 o
  shift
  local cmd="$CXX -pthread $* -o $exe ${WIN_LIBS[*]}"
  if [ -e "$exe" ] && [ "$(cat "$exe.cmd" 2>/dev/null)" = "$cmd" ]; then
    for o in "$@"; do [ "$o" -nt "$exe" ] && break; done
    [ "$o" -nt "$exe" ] || return 0
  fi
  libre "$exe"
  rm -f "$exe.cmd"
  "$CXX" -pthread "$@" -o "$exe" "${WIN_LIBS[@]}"
  printf '%s\n' "$cmd" > "$exe.cmd"
}

MASTER=(sim/master_host/main.cpp components/cp_core/*.cpp)
mapfile -t VERSIONADAS < <(grep -l 'CP_VERSION' "${MASTER[@]}")
COMUNES=()
for s in "${MASTER[@]}"; do [[ " ${VERSIONADAS[*]} " == *" $s "* ]] || COMUNES+=("$s"); done
cp_compilar "$OBJ" "${COMUNES[@]}"
COMUN_FLAGS=("${CP_FLAGS[@]}")
CP_FLAGS+=("-DCP_VERSION=\"$CP_VER\"")
cp_compilar "$OBJ/version" "${VERSIONADAS[@]}"
CP_FLAGS=("${COMUN_FLAGS[@]}")
objs=()
for s in "${COMUNES[@]}"; do objs+=("$(cp_objeto "$OBJ" "$s")"); done
for s in "${VERSIONADAS[@]}"; do objs+=("$(cp_objeto "$OBJ/version" "$s")"); done
enlazar "$OUT/cp_master_host.exe" "${objs[@]}"
echo "ok $OUT/cp_master_host.exe"

if [ -d sim/devices ]; then
  DEVICES=(sim/devices/main.cpp components/cp_core/proto_esphome.cpp components/cp_core/profile.cpp components/cp_core/node_light.cpp components/cp_core/mqtt_wire.cpp)
  cp_compilar "$OBJ" "${DEVICES[@]}"
  objs=()
  for s in "${DEVICES[@]}"; do objs+=("$(cp_objeto "$OBJ" "$s")"); done
  enlazar "$OUT/cp_fake_devices.exe" "${objs[@]}"
  echo "ok $OUT/cp_fake_devices.exe"
fi
