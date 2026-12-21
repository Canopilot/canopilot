# El recambio de correr.ps1 (tools/pc-master) con el supervisor de verdad, en una carpeta temporal y en un puerto de
# prueba: nunca el 8080 ni la carpeta del master real. El master es un exe de juguete (se compila acá): se queda
# dormido, y sale en el acto si su web\index.html dice ROTA. Un hilo del test contesta el ping en el puerto de prueba.
# Hace de tarea programada: relanza el supervisor cuando sale tras un recambio.
# Lo que prueba: anterior\ guarda la última versión que contestó el ping, y una versión que nunca contestó (la rota,
# instalada una y otra vez) no la pisa.
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File test/correr_pc_test.ps1 [-Supervisor otra-copia.ps1]
param([string]$Supervisor = (Join-Path $PSScriptRoot '..\tools\pc-master\correr.ps1'), [int]$Puerto = 38417)
$ErrorActionPreference = 'Stop'
$raiz = Join-Path ([IO.Path]::GetTempPath()) ('cp-correr-' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$fuente = Join-Path $raiz 'fuente'
$dir = Join-Path $raiz 'master'
New-Item -ItemType Directory -Force -Path "$fuente\web", "$dir\web" | Out-Null
Copy-Item -LiteralPath $Supervisor -Destination "$fuente\correr.ps1"

Add-Type -OutputType ConsoleApplication -OutputAssembly "$fuente\cp_master_host.exe" -TypeDefinition @'
using System; using System.IO; using System.Threading;
public static class Falso {
  public static void Main() {
    string w = Path.Combine(Directory.GetCurrentDirectory(), "web", "index.html");
    if (File.Exists(w) && File.ReadAllText(w).Contains("ROTA")) { Console.Error.WriteLine("no arranca"); Environment.Exit(1); }
    Thread.Sleep(Timeout.Infinite);
  }
}
'@

$oyente = [powershell]::Create()
[void]$oyente.AddScript({
  param($p)
  $l = New-Object Net.Sockets.TcpListener([Net.IPAddress]::Loopback, $p)
  $l.Start()
  $resp = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Type: application/json`r`nContent-Length: 11`r`nConnection: close`r`n`r`n{`"ok`":true}")
  while ($true) {
    # Bloqueado en AcceptTcpClient, Stop() no vuelve nunca y la prueba queda colgada en la limpieza.
    while (-not $l.Pending()) { Start-Sleep -Milliseconds 100 }
    $c = $l.AcceptTcpClient()
    try { $s = $c.GetStream(); $b = New-Object byte[] 4096; [void]$s.Read($b, 0, 4096); $s.Write($resp, 0, $resp.Length) } catch { } finally { $c.Close() }
  }
}).AddArgument($Puerto)
$null = $oyente.BeginInvoke()

$global:Sup = $null
function Lanzar {
  $global:Sup = Start-Process powershell.exe -WindowStyle Hidden -PassThru -ArgumentList `
    "-NoProfile -ExecutionPolicy Bypass -File `"$dir\correr.ps1`" -Puerto $Puerto"
}
function Esperar([scriptblock]$cond, [int]$seg, [string]$que) {
  for ($i = 0; $i -lt $seg * 2; $i++) { if (& $cond) { return }; Start-Sleep -Milliseconds 500 }
  throw "no pasó en $seg s: $que"
}
function Web([string]$ruta) { (Get-Content -LiteralPath $ruta -Raw).Trim() }
# Lo que hace instalar.ps1: el build a nuevo\ y listo al final. Después espera el recambio y relanza el supervisor,
# que sale con 0 al terminar (lo relanza la tarea).
function Instalar([string]$version) {
  $n = Join-Path $dir 'nuevo'
  New-Item -ItemType Directory -Force -Path "$n\web" | Out-Null
  Copy-Item -LiteralPath "$fuente\cp_master_host.exe", "$fuente\correr.ps1" -Destination $n
  Set-Content -LiteralPath "$n\web\index.html" -Value $version
  Set-Content -LiteralPath "$n\listo" -Value 'listo'
  Esperar { -not (Test-Path -LiteralPath $n) } 90 "el recambio a $version"
  Esperar { $global:Sup.HasExited } 30 'que el supervisor salga tras el recambio'
  Lanzar
}
function Exigir($condicion, [string]$motivo) { if (-not $condicion) { throw $motivo } }

$fallas = 0
try {
  # Versión A instalada y andando: contesta el ping.
  Copy-Item -LiteralPath "$fuente\cp_master_host.exe", "$fuente\correr.ps1" -Destination $dir
  Set-Content -LiteralPath "$dir\web\index.html" -Value 'A'
  Lanzar
  Esperar { (Test-Path -LiteralPath "$dir\master.log") -and ((Get-Content -LiteralPath "$dir\master.log" -Raw) -match 'arranca el master') } 30 'que arranque A'
  Start-Sleep -Seconds 14  # el primer ping de A sale tras 10 s

  Instalar 'ROTA-B1'
  Exigir ((Web "$dir\anterior\web\index.html") -eq 'A') 'tras instalar B (que no arranca), anterior\ no tiene A'
  Exigir ((Web "$dir\web\index.html") -eq 'ROTA-B1') 'no quedó B instalada'
  [Console]::WriteLine('ok     B rota: anterior\ guarda A')

  Instalar 'ROTA-B2'
  Exigir ((Web "$dir\web\index.html") -eq 'ROTA-B2') 'no quedó B2 instalada'
  Exigir ((Web "$dir\anterior\web\index.html") -eq 'A') ('reinstalar una versión rota pisó anterior\: tiene ' + (Web "$dir\anterior\web\index.html"))
  [Console]::WriteLine('ok     B rota otra vez: anterior\ sigue siendo A')

  Instalar 'C'
  Exigir ((Web "$dir\anterior\web\index.html") -eq 'A') 'instalar C sobre una rota pisó anterior\'
  Esperar { -not (Test-Path -LiteralPath "$dir\sin-contestar") } 60 'que C conteste y se borre sin-contestar'
  [Console]::WriteLine('ok     C contesta: sin-contestar se borra')

  Instalar 'D'
  Exigir ((Web "$dir\anterior\web\index.html") -eq 'C') ('con C andando, anterior\ tendría que ser C y es ' + (Web "$dir\anterior\web\index.html"))
  [Console]::WriteLine('ok     D sobre una que contestó: anterior\ guarda C')
} catch {
  $fallas++
  [Console]::WriteLine("FALLA  $($_.Exception.Message)")
  if (Test-Path -LiteralPath "$dir\master.log") { [Console]::WriteLine((Get-Content -LiteralPath "$dir\master.log" -Tail 12) -join "`n") }
} finally {
  # Sólo lo mío: el supervisor de prueba y los exe que corren desde la carpeta temporal.
  if ($global:Sup -and -not $global:Sup.HasExited) { Stop-Process -Id $global:Sup.Id -Force -ErrorAction SilentlyContinue }
  Get-Process cp_master_host -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($raiz) } | Stop-Process -Force
  $oyente.Stop(); $oyente.Dispose()
  Start-Sleep -Milliseconds 500
  Remove-Item -LiteralPath $raiz -Recurse -Force -ErrorAction SilentlyContinue
}
if ($fallas) { [Console]::WriteLine('correr_pc_test: fallas'); exit 1 }
[Console]::WriteLine('correr_pc_test: ok')
