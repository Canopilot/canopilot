# Recambio como administrador (lo llama instalar.ps1 con -Verb RunAs) para cuando el supervisor no lo hace
# solo: uno anterior al recambio por nuevo\, o ninguno vivo con el exe tomado. Para al supervisor y al master
# de $Destino, que corren en la sesión de la tarea (S4U), copia lo de nuevo\ y lo borra. El resultado queda
# en recambio.log, porque esta ventana se cierra sola.
param([Parameter(Mandatory)][string]$Destino)
$ErrorActionPreference = 'Continue'
$nuevo = Join-Path $Destino 'nuevo'
$exe = Join-Path $Destino 'cp_master_host.exe'
$resultado = 'no se intentó'
for ($i = 1; $i -le 10; $i++) {
  # taskkill /F como administrador alcanza procesos de otra sesión; la tarea puede relanzar entre medio.
  Get-CimInstance Win32_Process | Where-Object {
    $_.ExecutablePath -eq $exe -or ($_.Name -eq 'powershell.exe' -and $_.CommandLine -like "*$Destino\correr.ps1*")
  } | ForEach-Object { & taskkill.exe /F /PID $_.ProcessId 2>&1 | Out-Null }
  Start-Sleep -Milliseconds 700
  try {
    foreach ($f in 'cp_master_host.exe', 'web\index.html', 'correr.ps1') {
      $origen = Join-Path $nuevo $f
      if (Test-Path -LiteralPath $origen) { Copy-Item -LiteralPath $origen -Destination (Join-Path $Destino $f) -Force -ErrorAction Stop }
    }
    $resultado = 'ok'
    break
  } catch { $resultado = "falló: $($_.Exception.Message)" }
}
if ($resultado -eq 'ok') { Remove-Item -LiteralPath $nuevo -Recurse -Force }
"$(Get-Date -Format s) recambio como administrador: $resultado" | Out-File -LiteralPath (Join-Path $Destino 'recambio.log') -Encoding utf8
if ($resultado -ne 'ok') { exit 1 }
