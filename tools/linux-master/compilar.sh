#!/usr/bin/env bash
# Compila el master Linux para x86_64 y ARM64. Corre adentro de debian:bullseye (lo lanza empaquetar.sh con Docker):
# glibc 2.31, así el binario arranca en Raspberry Pi OS bullseye o más nuevo y en Debian/Ubuntu de los últimos años.
# Deja .build/linux-x86_64/cp_master_host.exe y .build/linux-arm64/cp_master_host.exe (sim/build.sh siempre usa .exe).
set -euo pipefail
cd "$(dirname "$0")/../.."
export DEBIAN_FRONTEND=noninteractive
# Bullseye salió del soporte LTS (2026-08-31): deb.debian.org todavía da los índices pero 404 en los paquetes. Sus
# paquetes quedaron en archive.debian.org, cuyo Release ya no se renueva (sin Check-Valid-Until).
if grep -q '^VERSION_CODENAME=bullseye' /etc/os-release; then
  printf '%s\n' 'deb http://archive.debian.org/debian bullseye main' \
    'deb http://archive.debian.org/debian bullseye-updates main' \
    'deb http://archive.debian.org/debian-security bullseye-security main' > /etc/apt/sources.list
fi
apt-get -o Acquire::Check-Valid-Until=false update -qq
apt-get install -y -qq --no-install-recommends g++ g++-aarch64-linux-gnu git ca-certificates > /dev/null
# Desde /: en un worktree, el .git apunta a una ruta del host que el contenedor no ve, y git se corta antes de
# tocar la config global.
git -C / config --global --add safe.directory "$(pwd)"
CXX=g++ SIM_OUT=.build/linux-x86_64 bash sim/build.sh
CXX=aarch64-linux-gnu-g++ SIM_OUT=.build/linux-arm64 bash sim/build.sh
# El binario no tiene que pedir una glibc más nueva que la de bullseye.
for b in .build/linux-x86_64/cp_master_host.exe .build/linux-arm64/cp_master_host.exe; do
  max=$(strings "$b" | grep -o 'GLIBC_2\.[0-9]*' | sort -t. -k2 -n | tail -n 1)
  echo "$b pide hasta $max"
done
