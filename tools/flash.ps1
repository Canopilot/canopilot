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
# master_ip sólo se exige si la receta la usa (la cámara no le habla al master). Se siguen sus !include de .yaml,
# porque las variantes (riego-s3, clima-c3…) la toman de la receta base; si falta un archivo, se exige.
function Test-UsaMasterIp([string]$ruta, [int]$prof = 0) {
  if ($prof -gt 6 -or -not (Test-Path -LiteralPath $ruta)) { return $true }
  $texto = Get-Content -LiteralPath $ruta -Raw
  if ($texto -match '!secret master_ip') { return $true }
  $dir = Split-Path -Parent $ruta
  foreach ($m in [regex]::Matches($texto, '!include\s+(?:\{\s*file:\s*)?([^\s,{}$]+\.ya?ml)')) {
    if (Test-UsaMasterIp (Join-Path $dir $m.Groups[1].Value) ($prof + 1)) { return $true }
  }
  return $false
}
$claves = 'wifi_ssid|wifi_password|fallback_password|ota_password'
if (Test-UsaMasterIp $Recipe) { $claves += '|master_ip' }
$ejemplo = Get-Content 'recipes/secrets.example.yaml' | Where-Object { $_ -match "^($claves):" }
$propio = Get-Content 'recipes/secrets.yaml' | Where-Object { $_ -match "^($claves):" }
foreach ($linea in $propio) {
  if ($ejemplo -contains $linea) {
    Write-Host "recipes/secrets.yaml sigue con un valor de ejemplo ($($linea.Split(':')[0])): completalo antes de flashear."
    exit 1
  }
}

# Con el master_ip de ejemplo el nodo no consigue hora y a los 180 s apaga todo: se exige propio a quien la usa (arriba).
# Lo común se copia a comun/ y el build va a .build/esphome/<receta>, como en compile_all.ps1: la carpeta del nodo
# se publica tal cual y el binario lleva la WiFi.
& (Join-Path $root '.venv\Scripts\python.exe') tools/sincronizar_nodos.py | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host 'Falló tools/sincronizar_nodos.py.'; exit 1 }
$env:ESPHOME_DATA_DIR = Join-Path $root (".build\esphome\" + [IO.Path]::GetFileNameWithoutExtension($Recipe))
& (Join-Path $root '.venv\Scripts\esphome.exe') run $Recipe --device $Device
exit $LASTEXITCODE
