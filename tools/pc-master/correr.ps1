# Supervisor del master en la PC (ARQUITECTURA §4): lo arranca, y lo vuelve a arrancar a los 5 s si se cae,
# si su tick lleva más de $TickMaxS s sin avanzar (tick_age_ms del ping) o si no contesta /cp/api/ping durante
# 1 min. El ping no espera al tick: un tick lento (disco, una compilación) ya no lo hace fallar. A este supervisor lo lanza la tarea
# "Canopilot master" del Programador de tareas (tarea.ps1): al prender la PC, sin esperar sesión, y de nuevo
# cada 1 min, así que si muere vuelve solo. Si latido.txt tiene una URL, se llama una vez por minuto mientras
# el master contesta: es el aviso de afuera cuando cae la PC entera (healthchecks.io o parecido).
# La salida va a master.log; al arrancar, si pasa de 10 MB se rota a master.log.1. Mientras corre, Windows no
# suspende la PC sola (abajo, SetThreadExecutionState).
# Recambio: lanzado por la tarea (S4U), el master corre en otra sesión de Windows y nadie más que este
# supervisor lo puede parar sin administrador. Por eso instalar.ps1 deja el build en nuevo\ con un archivo
# "listo" al final, y el supervisor para a su master, copia, borra nuevo\ y sale para que la tarea lo relance.
# Renombrar listo a "tomado" es el candado con instalar.ps1: el primero que lo renombra se queda con el
# recambio. Lo reemplazado queda en anterior\, y si una copia falla a mitad se vuelve a eso.
# sin-contestar: se escribe al terminar un recambio y se borra la primera vez que el master nuevo contesta el ping.
# Mientras esté, la versión instalada nunca anduvo: el próximo recambio no la guarda en anterior\ (pisaría la última
# que sí anduvo, y reinstalar sobre una versión que no arranca dejaría sin copia buena).
param([int]$Puerto = 8080, [string]$Lan = '', [int]$TickMaxS = 120)
$ErrorActionPreference = 'Continue'
Set-Location -LiteralPath $PSScriptRoot

# Uno solo por puerto en toda la PC (Global: la tarea corre fuera de la sesión del escritorio). Un segundo
# supervisor pelearía el puerto y reiniciaría en loop; los relanzamientos de cada minuto salen acá.
$propio = $false
try {
  $mutex = New-Object System.Threading.Mutex($false, "Global\canopilot-master-supervisor-$Puerto")
  try { $propio = $mutex.WaitOne(0) } catch { $propio = $true }  # abandonado: el anterior murió sin soltarlo
} catch { }  # sin permiso para abrirlo: lo tiene otro proceso, que ya supervisa
if (-not $propio) { exit 0 }

$exe = Join-Path $PSScriptRoot 'cp_master_host.exe'
$log = Join-Path $PSScriptRoot 'master.log'
$latido = Join-Path $PSScriptRoot 'latido.txt'
$nuevo = Join-Path $PSScriptRoot 'nuevo'
$listo = Join-Path $nuevo 'listo'
$tomado = Join-Path $nuevo 'tomado'
$anterior = Join-Path $PSScriptRoot 'anterior'
$sinContestar = Join-Path $PSScriptRoot 'sin-contestar'
$archivos = 'cp_master_host.exe', 'web\index.html', 'correr.ps1'
$utf8 = New-Object System.Text.UTF8Encoding($false)
function Anotar([string]$texto) {
  [IO.File]::AppendAllText($log, ('== {0:yyyy-MM-dd HH:mm:ss} {1}' -f (Get-Date), $texto) + "`r`n", $utf8)
}
function Tomar {  # $true si este supervisor se quedó con el recambio pendiente
  try { Move-Item -LiteralPath $listo -Destination $tomado -ErrorAction Stop; return $true } catch { return $false }
}
function Copiar([string]$desde, [string]$hacia) {  # el exe recién parado puede tardar en soltarse
  foreach ($f in $archivos) {
    $origen = Join-Path $desde $f
    if (-not (Test-Path -LiteralPath $origen)) { continue }
    for ($i = 1; ; $i++) {
      try { Copy-Item -LiteralPath $origen -Destination (Join-Path $hacia $f) -Force -ErrorAction Stop; break }
      catch { if ($i -ge 20) { return "$f`: $($_.Exception.Message)" }; Start-Sleep -Milliseconds 500 }
    }
  }
  return $null
}
# 'ok', 'trabado' (contesta, pero el tick lleva más de $TickMaxS s sin avanzar) o 'mudo' (no contesta).
# Un master anterior no manda tick_age_ms: con contestar alcanza, como antes.
function Estado {
  try { $r = Invoke-RestMethod "http://127.0.0.1:$Puerto/cp/api/ping" -TimeoutSec 5 } catch { return 'mudo' }
  if (-not $r.ok) { return 'mudo' }
  if ($null -ne $r.tick_age_ms -and [int64]$r.tick_age_ms -gt [int64]$TickMaxS * 1000) {
    $script:edadTick = [int64]$r.tick_age_ms
    return 'trabado'
  }
  return 'ok'
}

# Que Windows no suspenda la PC sola mientras corre el supervisor: con la PC dormida no hay master. Es el mismo
# pedido que hace un reproductor de video (SetThreadExecutionState con ES_CONTINUOUS | ES_SYSTEM_REQUIRED,
# 2147483649): la pantalla se apaga igual, y no frena lo que hace la persona (cerrar la tapa, el botón de encendido,
# Suspender en Inicio). Vale para este hilo mientras viva: si el supervisor sale, la tarea lo relanza y lo vuelve a pedir.
try {
  Add-Type -Namespace Canopilot -Name Energia -MemberDefinition `
    '[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint estado);'
  [void][Canopilot.Energia]::SetThreadExecutionState(2147483649)
  # La segunda vez devuelve el estado anterior: si trae ES_SYSTEM_REQUIRED, el pedido quedó puesto.
  if ([Canopilot.Energia]::SetThreadExecutionState(2147483649) -band 1) { Anotar 'la PC no se suspende sola mientras corre el master' }
  else { Anotar 'no se pudo pedir que la PC no se suspenda: dejá Suspender en Nunca' }
} catch { Anotar "no se pudo pedir que la PC no se suspenda ($_): dejá Suspender en Nunca" }

$flags = "--port $Puerto --web web\index.html --state estado --data datos --sntp 1 --mdns 1"
if ($Lan) { $flags += " --lan $Lan" }
$ultimoLatido = [datetime]::MinValue
while ($true) {
  if ((Test-Path -LiteralPath $log) -and (Get-Item -LiteralPath $log).Length -gt 10MB) {
    Move-Item -LiteralPath $log -Destination "$log.1" -Force
  }
  Anotar "arranca el master: $flags"
  # cmd agrega la salida tal cual (UTF-8) al log; Start-Process sólo sabe pisar el archivo.
  $p = Start-Process -FilePath cmd.exe -ArgumentList "/d /c `"`"$exe`" $flags >> `"$log`" 2>&1`"" `
    -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
  $null = $p.Handle  # sin tomar el handle ya, ExitCode sale vacío cuando termina
  [void]$p.WaitForExit(10000)  # que termine de arrancar antes del primer ping
  # Por encima de lo normal: una compilación con todos los núcleos lo dejaba sin contestar 1 min y se lo mataba.
  Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } |
    ForEach-Object { try { $_.PriorityClass = 'AboveNormal' } catch { Anotar "no se pudo subir la prioridad: $_" } }
  $fallas = 0
  $colgado = $false
  $trabado = $false
  $recambio = $false
  while (-not $p.HasExited) {
    if (Tomar) {
      $recambio = $true
      Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Stop-Process -Force
      break
    }
    $estado = Estado
    if ($estado -eq 'trabado') {
      $trabado = $true
      Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Stop-Process -Force
      break
    }
    if ($estado -eq 'ok') {
      $fallas = 0
      if (Test-Path -LiteralPath $sinContestar) { Remove-Item -LiteralPath $sinContestar -Force -ErrorAction SilentlyContinue }
      if ((Test-Path -LiteralPath $latido) -and ((Get-Date) - $ultimoLatido).TotalSeconds -ge 60) {
        $ultimoLatido = Get-Date
        $url = (Get-Content -LiteralPath $latido -TotalCount 1).Trim()
        try { Invoke-WebRequest -UseBasicParsing -TimeoutSec 10 $url | Out-Null } catch { }
      }
    } else {
      $fallas++
      if ($fallas -ge 4) {  # 4 pings de 15 s: 1 min sin contestar
        $colgado = $true
        Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Stop-Process -Force
        break
      }
    }
    [void]$p.WaitForExit(15000)  # espera 15 s, pero si se cae se entera en el acto
  }
  $p.WaitForExit()
  # Un master que muere al arrancar no llega al loop de arriba: el recambio pendiente puede ser su arreglo.
  if (-not $recambio) { $recambio = Tomar }
  # Recién ahora: mientras el master corre, cmd tiene tomado el log y la nota se perdería.
  if ($recambio) {
    Anotar 'recambio: se paró el master para instalar lo que hay en nuevo\'
    $fallo = $null
    $faltan = @($archivos | Where-Object { -not (Test-Path -LiteralPath (Join-Path $nuevo $_)) })
    if ($faltan) { $fallo = "faltan en nuevo\: $($faltan -join ', ')" }
    else {
      # Lo instalado que nunca contestó no se guarda: anterior\ sigue siendo la última versión que sí anduvo.
      if ((Test-Path -LiteralPath $sinContestar) -and (Test-Path -LiteralPath $anterior)) {
        Anotar 'la versión instalada nunca contestó: anterior\ queda como está'
      } else {
        if (Test-Path -LiteralPath $anterior) { Remove-Item -LiteralPath $anterior -Recurse -Force }
        New-Item -ItemType Directory -Force -Path "$anterior\web" | Out-Null
        $fallo = Copiar $PSScriptRoot $anterior
        if ($fallo) { $fallo = "sin respaldo en anterior\ ($fallo)" }
      }
      if (-not $fallo) {
        $fallo = Copiar $nuevo $PSScriptRoot
        if ($fallo) {
          $vuelta = Copiar $anterior $PSScriptRoot
          if ($vuelta) { $fallo += "; y al volver atrás: $vuelta" }
        }
      }
    }
    if ($fallo) {
      # Sin borrar nuevo\ y sin "listo": no se reintenta en loop, y instalar.ps1 ve que falló.
      Move-Item -LiteralPath $tomado -Destination "$listo.fallo" -Force
      Anotar "recambio fallido ($fallo): sigue la versión anterior"
    } else {
      [IO.File]::WriteAllText($sinContestar, (Get-Date -Format s), $utf8)
      Remove-Item -LiteralPath $nuevo -Recurse -Force
      Anotar 'recambio hecho: el supervisor sale para que la tarea lo relance con lo nuevo'
      exit 0
    }
  }
  if ($colgado) { Anotar 'el master no contestaba hace 1 min: se lo mató' }
  if ($trabado) { Anotar ("el tick del master no avanzaba hace {0} s: se lo mató" -f [math]::Round($edadTick / 1000)) }
  Anotar "el master terminó (código $($p.ExitCode)): se reinicia en 5 s"
  Start-Sleep -Seconds 5
}
