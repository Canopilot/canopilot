# Una entrada para todos los Clima. Flashear usa el binario ya compilado.
[CmdletBinding()]
param(
  [Parameter(Position=0)][ValidateSet('validar','compilar','flashear','logs')][string]$Accion='validar',
  [string]$Dispositivo,
  [switch]$C3   # ESP32-C3 SuperMini: clima-c3.yaml
)
$ErrorActionPreference='Stop'
$repoRoot=(Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$python=Join-Path $repoRoot '.venv\Scripts\python.exe'
$config=Join-Path $PSScriptRoot $(if ($C3) { 'clima-c3.yaml' } else { 'clima.yaml' })
$privateDir=Join-Path $repoRoot $(if ($C3) { '.build\clima-c3' } else { '.build\clima' })
# Build fuera de la carpeta del nodo (se publica tal cual y el binario lleva la WiFi); mismo lugar que compile_all.ps1.
$dataDir=Join-Path $repoRoot ('.build\esphome\'+[IO.Path]::GetFileNameWithoutExtension($config))
if (-not (Test-Path -LiteralPath $python)) { throw 'Falta .venv con ESPHome 2026.8.2 en el repositorio.' }
if ($Accion -in @('flashear','logs') -and [string]::IsNullOrWhiteSpace($Dispositivo)) { throw 'Indicá -Dispositivo COMn, una IP o un nombre .local.' }
$version=(& $python -c "import importlib.metadata; print(importlib.metadata.version('esphome'))").Trim()
if ($LASTEXITCODE -ne 0 -or $version -ne '2026.8.2') { throw 'Este Clima requiere ESPHome 2026.8.2; validar una versión nueva antes de cambiarla.' }
$secretPath=Join-Path $repoRoot 'recipes\secrets.yaml'
if (-not (Test-Path -LiteralPath $secretPath)) { throw 'Falta recipes/secrets.yaml con los datos de la instalación.' }
$example=Get-Content -LiteralPath (Join-Path $repoRoot 'recipes\secrets.example.yaml')
$secrets=Get-Content -LiteralPath $secretPath
foreach ($key in @('wifi_ssid','wifi_password','fallback_password','ota_password')) {
  $pattern='^'+$key+':'
  $line=@($secrets | Where-Object { $_ -match $pattern })
  if ($line.Count -ne 1) { throw "Falta o se repite $key en recipes/secrets.yaml." }
  if ($example -contains $line[0]) { throw "Completá ${key}: todavía tiene el valor del ejemplo." }
}
$secretLink=Join-Path $PSScriptRoot 'secrets.yaml'
if (-not (Test-Path -LiteralPath $secretLink)) {
  [IO.File]::WriteAllText($secretLink,"!include ../../recipes/secrets.yaml`n",(New-Object Text.UTF8Encoding($false)))
}
New-Item -ItemType Directory -Force -Path $privateDir | Out-Null
$env:PYTHONIOENCODING='utf-8'
# T18: en Windows, siempre; sin prefijo ESP-IDF va a AppData y la ruta pasa el límite de 260 caracteres.
if ($env:OS -eq 'Windows_NT') { $env:ESPHOME_ESP_IDF_PREFIX='C:\ESPHome\idf' }
$env:ESPHOME_DATA_DIR=$dataDir
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
$manifestPath=Join-Path $privateDir 'firmware.json'
$buildDir=Join-Path $dataDir 'build\cp-clima\build'
function Get-SourceStamp {
  $files=@($config,(Join-Path $PSScriptRoot 'clima.yaml'),$secretPath,$secretLink,(Join-Path $PSScriptRoot 'comun\packages\cp-node-base.yaml'))
  $files+=@(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'components'),(Join-Path $PSScriptRoot 'comun\components') -File -Recurse |
    Where-Object { $_.Extension -in @('.py','.h','.cpp','.yaml') } | Select-Object -ExpandProperty FullName)
  $fingerprints=foreach ($file in ($files | Sort-Object -Unique)) { (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash }
  $sha=[Security.Cryptography.SHA256]::Create()
  try { return ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($fingerprints -join ''))))).Replace('-','') }
  finally { $sha.Dispose() }
}
function Invoke-Checked([string]$Command,[string[]]$ExtraArgs=@()) {
  $log=Join-Path $privateDir ($Command+'.log')
  # ESPHome escribe su log en stderr: con 'Stop', PowerShell 5.1 lo toma como error y corta. Vale el código de salida.
  $ErrorActionPreference='Continue'
  & $python -m esphome $Command $config @ExtraArgs *> $log
  $rc=$LASTEXITCODE
  $ErrorActionPreference='Stop'
  if ($rc -ne 0) { throw "Falló ESPHome $Command. Log privado: $log" }
  return $log
}
Push-Location $repoRoot
try {
  & $python (Join-Path $repoRoot 'tools\sincronizar_nodos.py') | Out-Null
  if ($LASTEXITCODE -ne 0) { throw 'Falló tools/sincronizar_nodos.py.' }
  switch ($Accion) {
    'validar' { $null=Invoke-Checked 'config'; Write-Output 'CLIMA_CONFIG OK (ESPHome 2026.8.2)' }
    'compilar' {
      $started=[DateTime]::UtcNow
      $stamp=Get-SourceStamp
      $log=Invoke-Checked 'compile'
      if (-not (Select-String -LiteralPath $log -Pattern 'Successfully compiled program' -Quiet)) { throw 'ESPHome no confirmó compilación exitosa.' }
      $artifacts=foreach ($name in @('firmware.factory.bin','firmware.ota.bin')) {
        $path=Join-Path $buildDir $name
        if (-not (Test-Path -LiteralPath $path)) { throw "Falta el binario $name." }
        $item=Get-Item -LiteralPath $path
        if ($item.Length -eq 0 -or $item.LastWriteTimeUtc -lt $started.AddSeconds(-2)) { throw "El binario $name no es nuevo; no se acepta una compilación vieja." }
        [pscustomobject]@{path=$path;bytes=$item.Length;sha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash}
      }
      if ((Get-SourceStamp) -ne $stamp) { throw 'Los fuentes cambiaron durante la compilación; repetir compilar.' }
      @{version='2026.8.2';built_utc=[DateTime]::UtcNow.ToString('o');sources=$stamp;artifacts=@($artifacts)} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
      Write-Output 'CLIMA_BUILD OK. Binarios privados de esta instalación:'
      $artifacts | ForEach-Object { Write-Output ($_.path+' | '+$_.bytes+' bytes | SHA256 '+$_.sha256) }
    }
    'flashear' {
      if (-not (Test-Path -LiteralPath $manifestPath)) { throw 'Primero ejecutar clima.ps1 compilar.' }
      $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
      if ($manifest.sources -ne (Get-SourceStamp)) { throw 'Cambió el firmware o la instalación: volver a compilar antes de cargar.' }
      foreach ($artifact in $manifest.artifacts) {
        if (-not (Test-Path -LiteralPath $artifact.path) -or (Get-FileHash -LiteralPath $artifact.path -Algorithm SHA256).Hash -ne $artifact.sha256) { throw 'Binario ausente o modificado: volver a compilar.' }
      }
      # Como en Invoke-Checked: con la salida redirigida, el stderr de ESPHome corta bajo 'Stop'. Vale el código de salida.
      $ErrorActionPreference='Continue'
      & $python -m esphome upload $config --device $Dispositivo
      if ($LASTEXITCODE -ne 0) { throw 'Falló la carga del firmware.' }
    }
    'logs' {
      $ErrorActionPreference='Continue'
      & $python -m esphome logs $config --device $Dispositivo
      if ($LASTEXITCODE -ne 0) { throw 'No se pudo abrir el log del nodo.' }
    }
  }
} finally { Pop-Location }
