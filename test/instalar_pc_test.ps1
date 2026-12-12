# instalar.ps1 de la PC (tools/pc-master) sin tocar Windows: corre una copia en una carpeta temporal, y los comandos
# que tocan el sistema (la tarea, el firewall, los procesos, la red) son funciones de este script, que PowerShell elige
# antes que el programa o el cmdlet del mismo nombre. El supervisor es Start-Sleep: si encuentra nuevo\listo, hace el
# recambio como correr.ps1. El master contesta el ping sólo en el puerto de la tarea.
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File test/instalar_pc_test.ps1 [-Instalador otra-copia.ps1]
param([string]$Instalador = (Join-Path $PSScriptRoot '..\tools\pc-master\instalar.ps1'))
$ErrorActionPreference = 'Stop'
$global:Raiz = Join-Path ([IO.Path]::GetTempPath()) ('cp-instalar-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$global:Fallas = 0

function global:XmlTarea([int]$puerto) {
  "<Task><Actions><Exec><Arguments>-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$global:Destino\correr.ps1`" -Puerto $puerto</Arguments></Exec></Actions></Task>"
}
function global:schtasks.exe {
  $global:LASTEXITCODE = 1
  if (-not $global:TareaXml) { return }
  $global:LASTEXITCODE = 0
  if ($args -contains '/xml') { return $global:TareaXml }
}
function global:netsh.exe { $global:LASTEXITCODE = 0 }  # las reglas del firewall ya están
function global:Get-NetTCPConnection { }
function global:Get-NetIPConfiguration { }
function global:Get-CimInstance { }
function global:Get-Process { }
function global:Stop-Process { }
function global:Write-Host([string]$Object) { $global:Salida += , $Object }
function global:Start-Process {
  param($FilePath, $ArgumentList, $Verb, [switch]$Wait, [switch]$PassThru, $WorkingDirectory, $WindowStyle)
  $global:Lanzados += , "$ArgumentList"
  if ("$ArgumentList" -match 'tarea\.ps1.*-Puerto (\d+)') { $global:TareaXml = XmlTarea $Matches[1] }
  if ($PassThru) { [pscustomobject]@{ExitCode = 0} }
}
function global:Start-Sleep {
  param($Milliseconds, $Seconds)
  $nuevo = Join-Path $global:Destino 'nuevo'
  if (Test-Path -LiteralPath "$nuevo\listo") {
    Copy-Item -LiteralPath "$nuevo\cp_master_host.exe", "$nuevo\correr.ps1" -Destination $global:Destino -Force
    Copy-Item -LiteralPath "$nuevo\web\index.html" -Destination "$global:Destino\web" -Force
    Microsoft.PowerShell.Management\Remove-Item -LiteralPath $nuevo -Recurse -Force
  }
}
function global:Invoke-RestMethod {
  param($Uri, $TimeoutSec)
  $global:Pings += , $Uri
  if ($global:TareaXml -match '-Puerto (\d+)' -and $Uri -eq "http://127.0.0.1:$($Matches[1])/cp/api/ping") {
    return [pscustomobject]@{ok = $true}
  }
  throw 'no responde'
}
# Fuera de la carpeta del test no se borra nada (el acceso directo de Inicio de esta PC, por ejemplo).
function global:Remove-Item {
  [CmdletBinding()] param([string]$LiteralPath, [switch]$Recurse, [switch]$Force)
  if ($LiteralPath.StartsWith($global:Raiz)) {
    Microsoft.PowerShell.Management\Remove-Item -LiteralPath $LiteralPath -Recurse:$Recurse -Force:$Force
  }
}

# Sin [bool]: `$lista -match x` da la lista de lo que coincide, y vacía cuenta como falso.
function Exigir($condicion, [string]$motivo) { if (-not $condicion) { throw $motivo } }

function Caso([string]$nombre, [scriptblock]$preparar, [hashtable]$parametros, [scriptblock]$comprobar) {
  $global:Destino = Join-Path $global:Raiz "$nombre\destino"
  $paquete = Join-Path $global:Raiz "$nombre\paquete"
  New-Item -ItemType Directory -Force -Path "$paquete\web", $global:Destino | Out-Null
  Copy-Item -LiteralPath $Instalador -Destination "$paquete\instalar.ps1"
  Set-Content -LiteralPath "$paquete\cp_master_host.exe" -Value "exe $nombre"
  Set-Content -LiteralPath "$paquete\web\index.html" -Value 'web'
  Set-Content -LiteralPath "$paquete\correr.ps1" -Value '# correr'
  $global:TareaXml = $null; $global:Salida = @(); $global:Pings = @(); $global:Lanzados = @()
  & $preparar
  $fallo = $null
  try { & "$paquete\instalar.ps1" -Destino $global:Destino @parametros } catch { $fallo = $_.Exception.Message }
  try {
    & $comprobar $fallo
    [Console]::WriteLine("ok     $nombre")
  } catch {
    $global:Fallas++
    [Console]::WriteLine("FALLA  ${nombre}: $($_.Exception.Message)")
    [Console]::WriteLine('       salida: ' + ($global:Salida -join ' | '))
    if ($fallo) { [Console]::WriteLine("       error: $fallo") }
  }
}
$yaInstalado = {
  New-Item -ItemType Directory -Force -Path "$global:Destino\estado" | Out-Null
  Set-Content -LiteralPath "$global:Destino\estado\settings.json" -Value '{}'
  $global:TareaXml = XmlTarea 8081
}

try {
  Caso 'nueva' {} @{} {
    param($fallo)
    Exigir (-not $fallo) "falló: $fallo"
    Exigir ($global:Lanzados -match 'tarea\.ps1.*-Puerto 8080') 'no registró la tarea en el puerto 8080'
    Exigir ($global:Salida -match 'es canopilot') 'no dice la contraseña de fábrica'
    Exigir (-not ($global:Salida -match 'quedaron como estaban')) 'dice que la config quedó, y es nueva'
    Exigir ($global:Salida -contains "log: $global:Destino\master.log") 'el log no va en su propio renglón'
    Exigir (-not ($global:Salida -match '^listo:.*log:')) 'el renglón de listo sigue con el log'
  }
  Caso 'actualizar' $yaInstalado @{} {
    param($fallo)
    Exigir (-not $fallo) "falló: $fallo"
    Exigir ($global:Pings.Count -gt 0 -and -not ($global:Pings -notmatch ':8081/')) ('no siguió en el puerto de la tarea: ' + ($global:Pings | Select-Object -Unique))
    Exigir ($global:Salida -match 'quedaron como estaban') 'no dice que la config y la clave quedaron'
    Exigir (-not ($global:Salida -match 'es canopilot')) 'repite la contraseña de fábrica al actualizar'
    Exigir (-not ($global:Lanzados -match 'tarea\.ps1')) 'volvió a registrar la tarea'
  }
  Caso 'actualizar-mismo-puerto' $yaInstalado @{Puerto = 8081} {
    param($fallo)
    Exigir (-not $fallo) "falló: $fallo"
    Exigir ($global:Salida -match 'quedaron como estaban') 'no terminó la actualización'
  }
  Caso 'actualizar-otro-puerto' $yaInstalado @{Puerto = 8082} {
    param($fallo)
    Exigir ($fallo -match '8081' -and $fallo -match '-Puerto 8082') "no explica que hay que desinstalar para cambiar el puerto: $fallo"
    Exigir (-not (Test-Path -LiteralPath "$global:Destino\cp_master_host.exe")) 'copió el build antes de cortar'
  }
} finally {
  Microsoft.PowerShell.Management\Remove-Item -LiteralPath $global:Raiz -Recurse -Force -ErrorAction SilentlyContinue
}
if ($global:Fallas) { [Console]::WriteLine("instalar_pc_test: $($global:Fallas) fallas"); exit 1 }
[Console]::WriteLine('instalar_pc_test: ok')
