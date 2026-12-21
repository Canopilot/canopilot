# Compila recetas con el ESPHome del venv (2026.11.3).
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File tools/compile_all.ps1 [-MasterIp <ip>] [recipes/x.yaml ...]
#      (sin argumentos: todas las de recipes/)
# -MasterIp pasa la IP como sustitución explícita, sin default. Ejemplo de compilación: -MasterIp 192.0.2.1.
#
# Dos trampas de esta PC que el script esquiva:
# - T18: ESP-IDF necesita una ruta corta y fuera de AppData -> ESPHOME_ESP_IDF_PREFIX.
# - idf.py corrido con MSYSTEM en el entorno (Git Bash) no compila nada y ESPHome igual imprime
#   "Successfully compiled program.". Por eso se borra MSYSTEM y el éxito se decide por el .bin.
[CmdletBinding(PositionalBinding = $false)]
param(
  [Parameter(Position = 0, ValueFromRemainingArguments = $true)][string[]]$Recipes,
  [ValidatePattern('\A[0-9A-Fa-f:.]+\z')]
  [ValidateScript({ $parsedIp = $null; [Net.IPAddress]::TryParse($_, [ref]$parsedIp) })][string]$MasterIp
)

$ErrorActionPreference = 'Continue'
# Prioridad baja: compilar a prioridad normal dejó la API del master (esta misma PC) respondiendo vacío 1-2 min.
# Los procesos hijos (esphome, idf.py, ninja, gcc) heredan la clase.
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch {}
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$env:ESPHOME_ESP_IDF_PREFIX = 'C:\ESPHome\idf'
$env:PYTHONIOENCODING = 'utf-8'
Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
$esphome = Join-Path $root '.venv\Scripts\esphome.exe'
$substitution = if ($MasterIp) { " -s master_ip `"$MasterIp`"" } else { '' }

if (-not (Test-Path 'recipes/secrets.yaml')) { Copy-Item 'recipes/secrets.example.yaml' 'recipes/secrets.yaml' }
if (-not $Recipes -or $Recipes.Count -eq 0) {
  $Recipes = Get-ChildItem 'recipes/*.yaml' | Where-Object { $_.Name -notlike 'secrets*' } | ForEach-Object { "recipes/$($_.Name)" }
}

# Las recetas de Nodos/ compilan contra su copia en comun/: se regenera antes de compilar.
& (Join-Path $root '.venv\Scripts\python.exe') tools/sincronizar_nodos.py | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Output 'falló tools/sincronizar_nodos.py'; exit 2 }

New-Item -ItemType Directory -Force '.build/compile' | Out-Null
$ok = 0
$failed = 0
foreach ($recipe in $Recipes) {
  $file = Split-Path -Leaf $recipe
  $recipeName = [IO.Path]::GetFileNameWithoutExtension($file)
  $log = ".build/compile/$recipeName.log"
  # Build fuera de la carpeta de la receta: las de Nodos/ se publican tal cual y el binario lleva la WiFi.
  $env:ESPHOME_DATA_DIR = Join-Path $root ".build\esphome\$recipeName"
  $started = Get-Date
  # Redirige cmd y no PowerShell: `*>` de PowerShell 5.1 escribe el log en UTF-16 y grep no lo lee.
  & cmd.exe /d /c "`"$esphome`"$substitution compile `"$recipe`" > `"$log`" 2>&1"
  $exit = $LASTEXITCODE
  $secs = [math]::Round(((Get-Date) - $started).TotalSeconds, 1)

  $sizes = Select-String -Path $log -Pattern '^(RAM|Flash):' | ForEach-Object { $_.Line }
  $success = Select-String -Path $log -Pattern 'Successfully compiled program\.' -Quiet
  # Con un build viejo en disco, un compile que no hizo nada igual muestra tamaños y .bin viejos.
  # Estas líneas delatan que idf.py no construyó.
  $fake = Select-String -Path $log -Pattern 'MSys/Mingw is no longer supported|Firmware not found' -Quiet
  # Frescura: firmware.ota.bin se regenera en cada compile real, aunque ninja no tenga nada que hacer.
  # Su ruta sale del log ("INFO Created: ...\firmware.ota.bin"); si no aparece, no hubo firmware.
  $otaLine = Select-String -Path $log -Pattern '^INFO Created: (.+firmware\.ota\.bin)\s*$' | Select-Object -First 1
  $ota = if ($otaLine) { $otaLine.Matches[0].Groups[1].Value } else { $null }
  $fresh = $ota -and (Test-Path -LiteralPath $ota) -and ((Get-Item -LiteralPath $ota).LastWriteTime -ge $started)

  if ($exit -eq 0 -and $success -and -not $fake -and $fresh -and $sizes) {
    Write-Output "ok     $recipe  ($secs s)"
    $sizes | ForEach-Object { Write-Output "         $_" }
    $ok++
  } else {
    Write-Output "FALLA  $recipe  (exit=$exit, ota fresco=$([bool]$fresh), log: $log)"
    Select-String -Path $log -Pattern 'error|ERROR|FAILED' | Select-Object -First 20 | ForEach-Object { Write-Output "         $($_.Line)" }
    $failed++
  }
}

Write-Output "compile: $ok ok, $failed failed"
if ($failed -ne 0) { exit 1 }
