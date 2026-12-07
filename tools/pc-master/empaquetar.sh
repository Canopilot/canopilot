#!/usr/bin/env bash
# Arma el zip del master de PC que sube a Releases .github/workflows/master-pc.yml: el exe (enlazado estático, no pide
# nada instalado), la web y estos scripts. Quien lo baja lo descomprime y hace doble clic en instalar.cmd.
# Uso: CANDIDATE_COMMIT=<SHA completo> bash tools/pc-master/empaquetar.sh   -> .build/release/canopilot-master-pc-<versión>.zip
set -euo pipefail
cd "$(dirname "$0")/../.."
export CANDIDATE_COMMIT="${CANDIDATE_COMMIT:?falta CANDIDATE_COMMIT (SHA completo)}"
node tools/candidato.mjs verify
node tools/build_web.mjs --check
node tools/embed_web.mjs --check
bash sim/build.sh
nombre=canopilot-master-pc-$(bash tools/version.sh)
dir=.build/release/$nombre
rm -rf "$dir" "$dir.zip"
mkdir -p "$dir/web"
cp .build/sim/cp_master_host.exe "$dir/"
cp web/index.html "$dir/web/"
cp tools/pc-master/*.ps1 tools/pc-master/instalar.cmd "$dir/"
node tools/candidato.mjs manifest "$dir" master-pc
(cd .build/release && python -m zipfile -c "$nombre.zip" "$nombre")
node tools/candidato.mjs manifest .build/release master-pc-zip "$nombre.zip.candidate.json" "$nombre.zip"
node tools/candidato.mjs verify-manifest .build/release "$nombre.zip.candidate.json"
echo "ok $dir.zip"
