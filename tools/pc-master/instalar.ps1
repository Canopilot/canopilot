# Instala (o actualiza) el master de Canopilot en esta PC (ARQUITECTURA §4): copia el exe, la web y el
# supervisor a $Destino, abre el firewall para la red local y registra la tarea que lo mantiene prendido
# 24/7: al prender la PC sin esperar sesión, y relanzado cada 1 min si muere (tarea.ps1).
# Del zip de Releases (tools/pc-master/empaquetar.sh): doble clic en instalar.cmd; el exe y la web vienen al lado.
# Desde el repo, compilar antes:  bash sim/build.sh
# Uso:             powershell -NoProfile -ExecutionPolicy Bypass -File tools/pc-master/instalar.ps1
# La config (estado/), los datos (datos/) y el puerto se conservan al actualizar. Desinstalar (como administrador):
# Unregister-ScheduledTask 'Canopilot master', las reglas del grupo "canopilot" del firewall y la carpeta.
param(
  [string]$Destino = (Join-Path $env:USERPROFILE 'canopilot-master'),
  [int]$Puerto = 8080,
  [string]$Lan = ''  # IP de la PC en la red de los nodos; vacío = mDNS pregunta por todas las interfaces
)
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot 'cp_master_host.exe'
$web = Join-Path $PSScriptRoot 'web\index.html'
if (-not (Test-Path -LiteralPath $exe)) {
  $repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
  $exe = Join-Path $repo '.build\sim\cp_master_host.exe'
  $web = Join-Path $repo 'web\index.html'
  if (-not (Test-Path -LiteralPath $exe)) { throw "falta $exe; compilar antes con: bash sim/build.sh" }
}

# 0. La tarea es una por PC. Si lanza el supervisor de otra carpeta (otro usuario, u otro -Destino), esto no es una
# actualización: seguir dejaría esta carpeta sin tarea y el ping del final lo contestaría el master de la otra.
$ErrorActionPreference = 'Continue'
$xml = (& schtasks.exe /query /tn 'Canopilot master' /xml 2>$null) -join "`n"
$ErrorActionPreference = 'Stop'
if ($xml -match '-File (?:"|&quot;)([^"&]+)\\correr\.ps1' -and $Matches[1].TrimEnd('\') -ne $Destino.TrimEnd('\')) {
  throw "esta PC ya tiene un master de Canopilot, que corre desde $($Matches[1]). Va uno por PC: para " +
    "actualizarlo, instalá en esa carpeta (o con la cuenta de Windows que lo instaló); para moverlo, desinstalá ese primero."
}
# Al actualizar, el puerto es el de la tarea: no se vuelve a registrar, así que otro -Puerto no llegaría al master.
if ($xml -match '-Puerto (\d+)') {
  $puertoTarea = [int]$Matches[1]
  if (-not $PSBoundParameters.ContainsKey('Puerto')) { $Puerto = $puertoTarea }
  elseif ($Puerto -ne $puertoTarea) {
    throw "el master ya está instalado en el puerto $puertoTarea. Para cambiarlo, desinstalalo y volvé a instalar con -Puerto $Puerto"
  }
}
# Instalación nueva: el master todavía no guardó sus ajustes (al arrancar guarda la contraseña de fábrica).
$nueva = -not (Test-Path -LiteralPath (Join-Path $Destino 'estado\settings.json'))

# El puerto: si lo tiene otro programa, el master arranca y muere en bucle (master.log: «¿puerto tomado?»). El
# master de esta carpeta, al actualizar, también lo tiene: ese no cuenta.
$ocupa = Get-NetTCPConnection -LocalPort $Puerto -State Listen -ErrorAction SilentlyContinue |
  ForEach-Object { Get-Process -Id $_.OwningProcess -ErrorAction SilentlyContinue } |
  Where-Object { $_.ProcessName -ne 'cp_master_host' } | Select-Object -First 1
if ($ocupa) {
  throw "el puerto $Puerto lo usa otro programa ($($ocupa.ProcessName), PID $($ocupa.Id)). Cerralo y volvé a " +
    "instalar, o instalá en otro puerto: instalar.ps1 -Puerto 8081"
}

# 1. Firewall antes del primer arranque (ver firewall.ps1). Sin administrador, Get-NetFirewallRule no ve
#    ninguna regla: netsh sí, y su código de salida no depende del idioma de Windows.
function ReglasListas {
  foreach ($nombre in @('Canopilot master: web', 'Canopilot master: hora y descubrimiento')) {
    & netsh.exe advfirewall firewall show rule name="$nombre" | Out-Null
    if ($LASTEXITCODE -ne 0) { return $false }
  }
  return $true
}
if (-not (ReglasListas)) {
  Write-Host 'Pidiendo permiso de administrador para el firewall...'
  $fw = Join-Path $PSScriptRoot 'firewall.ps1'
  $p = Start-Process -FilePath powershell.exe -Verb RunAs -Wait -PassThru -ArgumentList `
    "-NoProfile -ExecutionPolicy Bypass -File `"$fw`" -Puerto $Puerto -Destino `"$Destino`""
  if (-not (ReglasListas)) {
    throw "no quedaron las reglas del firewall (código $($p.ExitCode)): no arranco el master para que Windows no lo bloquee"
  }
}

# 2 y 3. Copiar el build. Con la tarea registrada, el master corre en otra sesión de Windows y sólo su
#    supervisor lo puede parar: el build va a nuevo\ y el supervisor hace el recambio (correr.ps1). Sin tarea
#    (primera instalación) se para lo que corra y se copia directo, reintentando.
function Schtasks([string[]]$a) {
  # schtasks avisa por stderr que la tarea no existe, y con 'Stop' PowerShell 5.1 corta el script ahí.
  $ErrorActionPreference = 'Continue'
  & schtasks.exe @a 2>&1 | Out-Null
  return $LASTEXITCODE
}
$viejo = Join-Path $Destino 'cp_master_host.exe'
foreach ($d in @($Destino, "$Destino\web", "$Destino\estado", "$Destino\datos")) {
  New-Item -ItemType Directory -Force -Path $d | Out-Null
}
$build = [ordered]@{ 'cp_master_host.exe' = $exe; 'web\index.html' = $web
                     'correr.ps1' = (Join-Path $PSScriptRoot 'correr.ps1') }
function CopiarDirecto([string]$desde) {
  foreach ($f in $build.Keys) {
    $origen = if ($desde) { Join-Path $desde $f } else { $build[$f] }
    Copy-Item -LiteralPath $origen -Destination (Join-Path $Destino $f) -Force -ErrorAction Stop
  }
}
$tarea = Schtasks '/query', '/tn', 'Canopilot master'
if ($tarea -eq 0) {
  $nuevo = Join-Path $Destino 'nuevo'
  if (Test-Path -LiteralPath $nuevo) { Remove-Item -LiteralPath $nuevo -Recurse -Force }
  New-Item -ItemType Directory -Force -Path "$nuevo\web" | Out-Null
  foreach ($f in $build.Keys) { Copy-Item -LiteralPath $build[$f] -Destination (Join-Path $nuevo $f) -Force }
  $listo = Join-Path $nuevo 'listo'
  Set-Content -LiteralPath $listo -Value (Get-Date -Format s)  # último: el recambio arranca con esto
  Write-Host 'Esperando que el supervisor haga el recambio...'
  for ($i = 0; $i -lt 60 -and (Test-Path -LiteralPath $nuevo); $i++) { Start-Sleep -Milliseconds 500 }
  $retirado = $false  # renombrar listo es el candado: si lo renombro yo, el supervisor ya no lo toma
  if (Test-Path -LiteralPath $nuevo) {
    try { Move-Item -LiteralPath $listo -Destination "$listo.retirado" -ErrorAction Stop; $retirado = $true } catch { }
  }
  if ((Test-Path -LiteralPath $nuevo) -and -not $retirado) {
    # Lo tomó el supervisor y todavía copia (reintenta si el exe tarda en soltarse).
    for ($i = 0; $i -lt 120 -and (Test-Path -LiteralPath $nuevo) -and -not (Test-Path -LiteralPath "$listo.fallo"); $i++) {
      Start-Sleep -Milliseconds 500
    }
    if (Test-Path -LiteralPath $nuevo) { throw "el supervisor no pudo hacer el recambio: ver $Destino\master.log" }
  }
  if ($retirado) {
    # No lo tomó: supervisor anterior al recambio, o ninguno vivo. Primero directo (si nada tiene el exe).
    try { CopiarDirecto $nuevo; Remove-Item -LiteralPath $nuevo -Recurse -Force }
    catch {
      Write-Host 'El master en uso no se deja parar sin administrador: pidiendo permiso una vez...'
      Start-Process -FilePath powershell.exe -Verb RunAs -Wait -ArgumentList `
        "-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'recambio-admin.ps1')`" -Destino `"$Destino`""
      if (Test-Path -LiteralPath $nuevo) { throw "no se pudo hacer el recambio (ver $Destino\recambio.log)" }
    }
  }
} else {
  for ($intento = 1; ; $intento++) {
    Get-CimInstance Win32_Process -Filter "Name = 'powershell.exe'" |
      Where-Object { $_.CommandLine -like "*$Destino\correr.ps1*" } |
      ForEach-Object { Stop-Process -Id $_.ProcessId -Force }
    Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $viejo } | Stop-Process -Force
    Start-Sleep -Milliseconds 500
    try { CopiarDirecto ''; break } catch { if ($intento -ge 5) { throw } }
  }
}
if ((Get-FileHash -LiteralPath $viejo).Hash -ne (Get-FileHash -LiteralPath $exe).Hash) {
  throw "el exe instalado no es el del build: $viejo"
}

# 4. Arranque 24/7: la tarea "Canopilot master" (tarea.ps1). Registrarla pide administrador una sola vez.
$ps = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$argumentos = "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$Destino\correr.ps1`" -Puerto $Puerto"
if ($Lan) { $argumentos += " -Lan $Lan" }
if ($tarea -ne 0) {
  Write-Host 'Pidiendo permiso de administrador para la tarea que lo mantiene prendido...'
  # Tras el primer permiso esta consola ya no es la ventana del frente y Windows suele dejar el segundo en la barra.
  Write-Host 'Si no aparece la ventana de permiso, tocá el escudo que titila en la barra de tareas.'
  $argTarea = "-NoProfile -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'tarea.ps1')`" " +
    "-Destino `"$Destino`" -Usuario `"$([Security.Principal.WindowsIdentity]::GetCurrent().Name)`" -Puerto $Puerto"
  if ($Lan) { $argTarea += " -Lan $Lan" }
  Start-Process -FilePath powershell.exe -Verb RunAs -Wait -ArgumentList $argTarea
  $tarea = Schtasks '/query', '/tn', 'Canopilot master'
}
$lnk = Join-Path ([Environment]::GetFolderPath('Startup')) 'Canopilot master.lnk'
if ($tarea -eq 0) {
  Remove-Item -LiteralPath $lnk -ErrorAction SilentlyContinue  # el arranque anterior: con la tarea sobra
} else {
  Write-Warning "no quedó la tarea `"Canopilot master`" (ver $Destino\tarea.log): si se cae el supervisor o se reinicia la PC, el master no vuelve solo"
}

# 5. Arrancar ya (por la tarea; si no está, directo) y comprobar.
if ((Schtasks '/run', '/tn', 'Canopilot master') -ne 0) {
  Start-Process -FilePath $ps -ArgumentList $argumentos -WorkingDirectory $Destino -WindowStyle Hidden
}
$ok = $false
for ($i = 0; $i -lt 40 -and -not $ok; $i++) {
  Start-Sleep -Milliseconds 500
  try { $ok = (Invoke-RestMethod "http://127.0.0.1:$Puerto/cp/api/ping" -TimeoutSec 2).ok } catch { }
}
if ($ok) {
  # Renglones cortos: la ventana de instalar.cmd corta los largos.
  Write-Host "listo: el master responde en http://localhost:$Puerto"
  Write-Host "log: $Destino\master.log"
  # Lo que hace falta para seguir desde el celular: la IP de esta PC en la red de la casa (la de la puerta de enlace).
  $ip = $Lan
  if (-not $ip) {
    $ip = Get-NetIPConfiguration -ErrorAction SilentlyContinue |
      Where-Object { $_.IPv4DefaultGateway -and $_.NetAdapter.Status -eq 'Up' } |
      ForEach-Object { $_.IPv4Address.IPAddress } | Select-Object -First 1
  }
  if ($ip) { Write-Host "Desde el celular o otra PC de la casa: http://${ip}:$Puerto/cp/" }
  if ($nueva) { Write-Host 'Usuario admin. La primera vez la contraseña es canopilot: cambiala en Ajustes.' }
  else { Write-Host 'Tu configuración y tu clave quedaron como estaban.' }
}
else {
  $msg = "el master no responde en el puerto $Puerto; mirar $Destino\master.log"
  if (Test-Path -LiteralPath (Join-Path $Destino 'anterior\cp_master_host.exe')) {
    $msg += ". La versión anterior quedó en $Destino\anterior: para volver, instalá de nuevo el zip anterior (guía «Si la versión nueva no arranca»)"
  }
  throw $msg
}
