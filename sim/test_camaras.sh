#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
CXX="${CXX:-/c/tools/mingw64/bin/g++.exe}"
export PATH="$(dirname "$CXX"):$PATH"
mkdir -p .build/test
WIN_LIBS=()
case "$(uname -s)" in MINGW* | MSYS* | CYGWIN*) WIN_LIBS=(-D_WIN32_WINNT=0x0A00 -lws2_32 -static) ;; esac
"$CXX" -std=c++17 -O1 -Wall -Wextra -Werror -Wno-format-truncation -Icomponents/cp_core -Itest \
  -isystem third_party/arduinojson -isystem third_party/cpp-httplib \
  sim/test_camaras.cpp components/cp_core/*.cpp -o .build/test/camaras_tests.exe -pthread "${WIN_LIBS[@]}"
.build/test/camaras_tests.exe
