#!/usr/bin/env bash
# Compila recetas desde bash delegando en tools/compile_all.ps1: ESP-IDF no compila bajo MSYS/Git Bash.
# Uso: bash tools/compile_all.sh [-MasterIp <ip>] [recipes/x.yaml ...]
# -MasterIp se reenvía a PowerShell; no agrega un default a las recetas.
cd "$(dirname "$0")/.." || exit 1
exec powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/compile_all.ps1 "$@"
