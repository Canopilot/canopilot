# Registra la tarea "Canopilot master" del Programador de tareas (lo llama instalar.ps1 como administrador).
# Lanza el supervisor (correr.ps1) al prender la PC, sin esperar a que alguien inicie sesión, y de nuevo cada
# 1 min: si el supervisor vive, el relanzamiento sale enseguida por su mutex; si murió, vuelve. Corre como el
# usuario con S4U (no guarda su contraseña). Sus procesos quedan en otra sesión de Windows: el usuario no los
# puede parar sin administrador, y `schtasks /end` mata al supervisor pero deja huérfano al master. Por eso
# instalar.ps1 actualiza por recambio (nuevo\, lo hace el propio supervisor: correr.ps1).
param([Parameter(Mandatory)][string]$Destino, [Parameter(Mandatory)][string]$Usuario,
      [int]$Puerto = 8080, [string]$Lan = '')
$ErrorActionPreference = 'Stop'
$ps = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
$argumentos = "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$Destino\correr.ps1`" -Puerto $Puerto"
if ($Lan) { $argumentos += " -Lan $Lan" }
$accion = New-ScheduledTaskAction -Execute $ps -Argument $argumentos -WorkingDirectory $Destino
$alPrender = New-ScheduledTaskTrigger -AtStartup
$cadaMinuto = New-ScheduledTaskTrigger -Once -At (Get-Date).AddMinutes(1) -RepetitionInterval (New-TimeSpan -Minutes 1)
$quien = New-ScheduledTaskPrincipal -UserId $Usuario -LogonType S4U -RunLevel Limited
# Sin límite de tiempo: el default (72 h) mataría al supervisor cada tres días.
$ajustes = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances IgnoreNew `
  -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable
# La ventana elevada se cierra sola: el resultado queda en tarea.log, que instalar.ps1 nombra si falla.
try {
  Register-ScheduledTask -TaskName 'Canopilot master' -Action $accion -Trigger $alPrender, $cadaMinuto `
    -Principal $quien -Settings $ajustes -Force | Out-Null
  "$(Get-Date -Format s) tarea registrada para $Usuario" | Out-File -LiteralPath "$Destino\tarea.log" -Encoding utf8
} catch {
  "$(Get-Date -Format s) falló: $_" | Out-File -LiteralPath "$Destino\tarea.log" -Encoding utf8
  exit 1
}
