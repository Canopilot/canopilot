#!/usr/bin/env bash
# Arma el paquete del master Linux que sube a Releases .github/workflows/master-pc.yml: un binario para ARM64
# (Raspberry Pi 3 o más nueva con sistema de 64 bits) y otro para x86_64, la web y el instalador. Quien lo baja lo
# descomprime y corre «sudo ./instalar.sh». Se compila en Debian bullseye (glibc 2.31) para que corra en Raspberry Pi
# OS bullseye o más nuevo y en cualquier Debian/Ubuntu de los últimos años.
# Uso: CANDIDATE_COMMIT=<SHA completo> bash tools/linux-master/empaquetar.sh  -> .build/release/canopilot-master-linux-<versión>.tar.gz
# Necesita Docker: compila adentro de debian:bullseye (tools/linux-master/compilar.sh), en CI y en la PC igual.
set -euo pipefail
cd "$(dirname "$0")/../.."
export CANDIDATE_COMMIT="${CANDIDATE_COMMIT:?falta CANDIDATE_COMMIT (SHA completo)}"
node tools/candidato.mjs verify
node tools/build_web.mjs --check
node tools/embed_web.mjs --check
# Antes del contenedor: en Linux, Docker corre como root y la .build que creara él quedaría sin permiso para el
# usuario que arma el paquete («mkdir: cannot create directory '.build/release'»).
mkdir -p .build/release
# La versión, afuera: adentro, el git de un worktree no se ve y daría la versión sin «-dev».
version=$(bash tools/version.sh)
MSYS_NO_PATHCONV=1 docker run --rm -e CP_VERSION_FIJA="$version" -v "$(pwd -W 2>/dev/null || pwd):/w" -w /w \
  debian:bullseye bash tools/linux-master/compilar.sh
nombre=canopilot-master-linux-$version
dir=.build/release/$nombre
rm -rf "$dir" "$dir.tar.gz"
mkdir -p "$dir/web"
install -m 755 .build/linux-x86_64/cp_master_host.exe "$dir/cp_master_host-x86_64"
install -m 755 .build/linux-arm64/cp_master_host.exe "$dir/cp_master_host-arm64"
cp web/index.html "$dir/web/"
install -m 755 tools/linux-master/instalar.sh tools/linux-master/vigia.sh "$dir/"
cp tools/linux-master/canopilot-master.service tools/linux-master/canopilot-vigia.service tools/linux-master/canopilot-vigia.timer "$dir/"
node tools/candidato.mjs manifest "$dir" master-linux
tar -C .build/release -czf "$dir.tar.gz" "$nombre"
node tools/candidato.mjs manifest .build/release master-linux-tar "$nombre.tar.gz.candidate.json" "$nombre.tar.gz"
node tools/candidato.mjs verify-manifest .build/release "$nombre.tar.gz.candidate.json"
echo "ok $dir.tar.gz"
