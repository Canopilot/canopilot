# Flashea un nodo: la primera vez por USB (COMx); después, por WiFi (IP o nombre.local).
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Clima/clima.yaml COMn
#      powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Clima/clima.yaml <ip-del-nodo>
# Mismo entorno que compile_all.ps1 (T18, sin MSYSTEM). Al final queda mirando el log del equipo: Ctrl+C sale.
param(
  [Parameter(Mandatory = $true)][string]$Recipe,
  [Parameter(Mandatory = $true)][string]$Device
)

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$env:ESPHOME_ESP_IDF_PREFIX = 'C:\ESPHome\idf'
$env:PYTHONIOENCODING = 'utf-8'
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue

# Un nodo flasheado con la WiFi de ejemplo nunca se conecta y sólo se arregla volviendo al USB.
if (-not (Test-Path 'recipes/secrets.yaml')) {
  Write-Host 'Falta recipes/secrets.yaml: copiá secrets.example.yaml y poné tu WiFi.'
  exit 1
}
$ejemplo = Get-Content 'recipes/secrets.example.yaml' | Where-Object { $_ -match '^(wifi_ssid|wifi_password|fallback_password|ota_password|master_ip):' }
$propio = Get-Content 'recipes/secrets.yaml' | Where-Object { $_ -match '^(wifi_ssid|wifi_password|fallback_password|ota_password|master_ip):' }
foreach ($linea in $propio) {
  if ($ejemplo -contains $linea) {
    Write-Host "recipes/secrets.yaml sigue con un valor de ejemplo ($($linea.Split(':')[0])): completalo antes de flashear."
    exit 1
  }
}

# Con el master_ip de ejemplo el nodo no consigue hora y a los 180 s apaga todo: también se exige propio (arriba).
# Lo común se copia a comun/ y el build va a .build/esphome/<receta>, como en compile_all.ps1: la carpeta del nodo
# se publica tal cual y el binario lleva la WiFi.
& (Join-Path $root '.venv\Scripts\python.exe') tools/sincronizar_nodos.py | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host 'Falló tools/sincronizar_nodos.py.'; exit 1 }
$env:ESPHOME_DATA_DIR = Join-Path $root (".build\esphome\" + [IO.Path]::GetFileNameWithoutExtension($Recipe))
& (Join-Path $root '.venv\Scripts\esphome.exe') run $Recipe --device $Device
exit $LASTEXITCODE
