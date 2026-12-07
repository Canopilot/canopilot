#!/usr/bin/env bash
# flash.ps1 rechaza secretos de ejemplo en WiFi, rescate y OTA. Corre una copia del script en un dir temporal con
# un esphome falso en .venv/Scripts que sólo registra la llamada: no flashea nada y no toca el .venv real.
# Uso: bash test/check-flash-secrets.sh
set -uo pipefail
cd "$(dirname "$0")/.."
root="$PWD"

csc=/c/Windows/Microsoft.NET/Framework64/v4.0.30319/csc.exe
test -f "$csc" || { echo "omitido (sin csc.exe de Windows)"; exit 0; }
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fallos=0
ok()  { echo "OK    $1"; }
mal() { echo "FALLA $1"; fallos=$((fallos + 1)); }

# Esphome falso: anota sus argumentos en llamadas.log, junto a sí mismo, y sale con 0.
cat > "$tmp/fake.cs" <<'CS'
using System;
using System.IO;
class Fake {
  static int Main(string[] args) {
    File.AppendAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "llamadas.log"), string.Join(" ", args) + Environment.NewLine);
    return 0;
  }
}
CS
MSYS_NO_PATHCONV=1 "$csc" /nologo /out:"$(cygpath -w "$tmp/fake.exe")" "$(cygpath -w "$tmp/fake.cs")" > "$tmp/csc.txt" 2>&1 || { cat "$tmp/csc.txt"; exit 1; }

ejemplo_rescate=$(grep '^fallback_password:' recipes/secrets.example.yaml)
ejemplo_ota=$(grep '^ota_password:' recipes/secrets.example.yaml)
test -n "$ejemplo_rescate" && test -n "$ejemplo_ota" || { echo "el ejemplo no trae fallback_password u ota_password"; exit 1; }

# correr <dir> <linea rescate> <linea OTA>: arma la copia con su secrets.yaml, corre flash.ps1 y deja rc en la variable rc.
correr() {
  local d="$1"
  mkdir -p "$d/tools" "$d/recipes" "$d/.venv/Scripts"
  cp "$root/tools/flash.ps1" "$d/tools/"
  cp "$root/recipes/secrets.example.yaml" "$d/recipes/"
  cp "$tmp/fake.exe" "$d/.venv/Scripts/esphome.exe"
  cp "$tmp/fake.exe" "$d/.venv/Scripts/python.exe"  # sincronizar_nodos.py: el falso sale con 0 sin tocar Nodos/
  printf '%s\n' 'wifi_ssid: "red-propia"' 'wifi_password: "clave-propia-wifi"' "$2" "$3" > "$d/recipes/secrets.yaml"
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$d/tools/flash.ps1")" Nodos/Clima/clima.yaml COM5 >"$d/salida.txt" 2>&1
  rc=$?
}

rescate_propio='fallback_password: "rescate-propio-1234"'
ota_propia='ota_password: "ota-propia-1234"'

correr "$tmp/control" "$rescate_propio" "$ota_propia"
if [[ $rc -eq 0 ]] && grep -qF 'run Nodos/Clima/clima.yaml --device COM5' "$tmp/control/.venv/Scripts/llamadas.log" 2>/dev/null; then
  ok "control: secretos propios llegan a esphome"
else
  mal "control: rc=$rc (se esperaba 0 y una llamada a esphome)"
fi

# afirmar_rechazo <caso> <clave esperada en la salida>
afirmar_rechazo() {
  local d="$tmp/$1"
  if [[ $rc -ne 0 && ! -e "$d/.venv/Scripts/llamadas.log" ]] && grep -qF "$2" "$d/salida.txt"; then
    ok "$1: $2 de ejemplo rechazado sin llamar a esphome"
  else
    local llamo=no
    [[ -e "$d/.venv/Scripts/llamadas.log" ]] && llamo=si
    mal "$1: rc=$rc, llamo a esphome=$llamo (se esperaba rc!=0, sin llamada y '$2' en la salida)"
  fi
}

correr "$tmp/ota" "$rescate_propio" "$ejemplo_ota"
afirmar_rechazo ota ota_password

correr "$tmp/rescate" "$ejemplo_rescate" "$ota_propia"
afirmar_rechazo rescate fallback_password

echo "fallos: $fallos"
test "$fallos" -eq 0
