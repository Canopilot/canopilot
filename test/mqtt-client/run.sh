#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
CXX="${CXX:-/c/tools/mingw64/bin/g++.exe}"
export PATH="$(dirname "$CXX"):$PATH"
mkdir -p .build/test
WIN_LIBS=()
case "$(uname -s)" in MINGW* | MSYS* | CYGWIN*) WIN_LIBS=(-D_WIN32_WINNT=0x0A00 -lws2_32 -static) ;; esac
"$CXX" -std=c++17 -O1 -Wall -Wextra -Werror -pthread \
  -Icomponents/cp_core -Isim/master_host -isystem third_party/arduinojson -isystem third_party/cpp-httplib \
  test/mqtt-client/test_mqtt_client.cpp components/cp_core/mqtt_wire.cpp \
  -o .build/test/mqtt_client_tests.exe "${WIN_LIBS[@]}"
.build/test/mqtt_client_tests.exe