#!/usr/bin/env bash
# flash.ps1 rechaza secretos de ejemplo en WiFi, rescate y OTA, y la master_ip sólo a las recetas que la usan (la
# cámara no le habla al master). Corre una copia del script en un dir temporal con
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
ejemplo_master=$(grep '^master_ip:' recipes/secrets.example.yaml)
test -n "$ejemplo_rescate" && test -n "$ejemplo_ota" && test -n "$ejemplo_master" || { echo "el ejemplo no trae fallback_password, ota_password o master_ip"; exit 1; }

# correr <dir> <linea rescate> <linea OTA> <linea master_ip> [receta] [otros archivos]: arma la copia con su
# secrets.yaml, la receta (por defecto la del Clima) y lo que incluya, corre flash.ps1 y deja rc en la variable rc.
correr() {
  local d="$1" receta="${5:-Nodos/Clima/clima.yaml}"
  mkdir -p "$d/tools" "$d/recipes" "$d/.venv/Scripts" "$d/$(dirname "$receta")"
  cp "$root/tools/flash.ps1" "$d/tools/"
  cp "$root/$receta" "$d/$receta"
  local otro
  for otro in ${6:-}; do mkdir -p "$d/$(dirname "$otro")"; cp "$root/$otro" "$d/$otro"; done
  cp "$root/recipes/secrets.example.yaml" "$d/recipes/"
  cp "$tmp/fake.exe" "$d/.venv/Scripts/esphome.exe"
  cp "$tmp/fake.exe" "$d/.venv/Scripts/python.exe"  # sincronizar_nodos.py: el falso sale con 0 sin tocar Nodos/
  printf '%s\n' 'wifi_ssid: "red-propia"' 'wifi_password: "clave-propia-wifi"' "$2" "$3" "$4" > "$d/recipes/secrets.yaml"
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$d/tools/flash.ps1")" "$receta" COM5 >"$d/salida.txt" 2>&1
  rc=$?
}

rescate_propio='fallback_password: "rescate-propio-1234"'
ota_propia='ota_password: "ota-propia-1234"'
master_propia='master_ip: "192.168.50.10"'

correr "$tmp/control" "$rescate_propio" "$ota_propia" "$master_propia"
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

correr "$tmp/ota" "$rescate_propio" "$ejemplo_ota" "$master_propia"
afirmar_rechazo ota ota_password

correr "$tmp/rescate" "$ejemplo_rescate" "$ota_propia" "$master_propia"
afirmar_rechazo rescate fallback_password

# El Clima usa master_ip (la hora): con la de ejemplo no consigue hora y a los 180 s apaga todo.
correr "$tmp/master" "$rescate_propio" "$ota_propia" "$ejemplo_master"
afirmar_rechazo master master_ip

# La cámara no le habla al master: su receta no usa master_ip, así que la de ejemplo no le impide grabar.
correr "$tmp/camara" "$rescate_propio" "$ota_propia" "$ejemplo_master" Nodos/Camara/camara.yaml
if [[ $rc -eq 0 ]] && grep -qF 'run Nodos/Camara/camara.yaml --device COM5' "$tmp/camara/.venv/Scripts/llamadas.log" 2>/dev/null; then
  ok "camara: master_ip de ejemplo no se exige (la receta no la usa)"
else
  mal "camara: rc=$rc (se esperaba 0 y una llamada a esphome)"
fi

# riego-s3 toma master_ip de riego.yaml por !include: con la de ejemplo también se rechaza.
correr "$tmp/riego-s3" "$rescate_propio" "$ota_propia" "$ejemplo_master" Nodos/Riego/riego-s3.yaml Nodos/Riego/riego.yaml
afirmar_rechazo riego-s3 master_ip

echo "fallos: $fallos"
test "$fallos" -eq 0
