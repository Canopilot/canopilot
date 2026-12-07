#requires -Version 5.1
<#
.SYNOPSIS
Diagnostico de solo lectura despues del flash y del alta en Equipos.
.EXAMPLE
powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <ip-del-nodo>
.PARAMETER Clave
Clave segura de admin del master: -Clave (Read-Host -AsSecureString).
Tambien acepta CP_CLAVE; si falta, la pide ante HTTP 401. Nunca se imprime
ni se envia al nodo. No escribir la clave literal en el comando.
.PARAMETER PuertoHttp
Puerto HTTP del nodo; 80 en placa, configurable para simulacion aislada.
.PARAMETER PuertoOta
Puerto OTA ESPHome para ESP32 (3232); solo se abre y cierra TCP.
.PARAMETER SinOta
Omite la conexion OTA para el simulador o un nodo sin OTA.
.NOTES
No envia POST, heartbeat ni comandos. Master comprueba alive o la edad del
ultimo contacto si la API los publica; sin esa telemetria solo informa INFO.
#>
param(
    [Parameter(Mandatory = $true)][ValidateNotNullOrEmpty()][string]$Nodo,
    [string]$Master = '',
    [Security.SecureString]$Clave,
    [ValidateRange(1, 65535)][int]$PuertoHttp = 80,
    [ValidateRange(1, 65535)][int]$PuertoOta = 3232,
    [switch]$SinOta
)

$ErrorActionPreference = 'Stop'
$script:fallas = 0
$timeoutMs = 3000
if (-not $Master) {
    # Sin -Master: el master_ip de recipes/secrets.yaml, puerto 8080.
    $sec = Join-Path (Split-Path -Parent $PSScriptRoot) 'recipes/secrets.yaml'
    $m = Select-String -LiteralPath $sec -Pattern '^master_ip:\s*"?([^"\s]+)' -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $m) { throw 'Falta master_ip en recipes/secrets.yaml; pasalo con -Master <ip>:8080.' }
    $Master = $m.Matches[0].Groups[1].Value + ':8080'
}

function Resultado([string]$Chequeo, [bool]$Bien, [string]$Causa, [string]$Paso) {
    if ($Bien) { $marca = 'OK' } else { $marca = 'FALLA'; $script:fallas++ }
    if ($Bien) { Write-Output "$marca $Chequeo | $Causa" }
    else { Write-Output "$marca $Chequeo | $Causa | Siguiente: $Paso" }
}

function NumeroValido($Valor) {
    return $null -ne $Valor -and $Valor -is [ValueType] -and $Valor -isnot [bool] -and
        -not [double]::IsNaN([double]$Valor) -and -not [double]::IsInfinity([double]$Valor)
}

function Direcciones([string]$Nombre) {
    $ip = $null
    if ([Net.IPAddress]::TryParse($Nombre, [ref]$ip)) { return $ip }
    try {
        $task = [Net.Dns]::GetHostAddressesAsync($Nombre)
        if ($task.Wait($timeoutMs)) { return $task.Result }
    } catch { }
}

function TcpAbierto([string]$Nombre, [int]$Puerto) {
    # Resolver primero evita que DNS vuelva ilimitado el timeout de conexion.
    foreach ($ip in @(Direcciones $Nombre)) {
        $tcp = New-Object Net.Sockets.TcpClient($ip.AddressFamily)
        try {
            $task = $tcp.ConnectAsync($ip, $Puerto)
            if ($task.Wait($timeoutMs) -and $tcp.Connected) { return $true }
        } catch { } finally { $tcp.Close() }
    }
    return $false
}

function LeerJson([uri]$Uri, [bool]$EsMaster = $false) {
    $response = $null
    $reader = $null
    try {
        $request = [Net.HttpWebRequest]::Create($Uri)
        $request.Method = 'GET'
        $request.Timeout = $timeoutMs
        $request.ReadWriteTimeout = $timeoutMs
        $request.Proxy = $null
        # No seguir redirects: evita reenviar credenciales a otra direccion.
        $request.AllowAutoRedirect = $false
        if ($EsMaster -and $script:conClave) {
            $credencial = New-Object Management.Automation.PSCredential('admin', $script:Clave)
            $token = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes('admin:' + $credencial.GetNetworkCredential().Password))
            $request.Headers['Authorization'] = 'Basic ' + $token
        }
        $response = $request.GetResponse()
        if ([int]$response.StatusCode -ne 200) { throw 'HTTP' }
        $reader = New-Object IO.StreamReader($response.GetResponseStream())
        $json = $reader.ReadToEnd() | ConvertFrom-Json
        return [pscustomobject]@{ Datos = $json; Error = $null }
    } catch {
        # No imprimir excepciones, URLs, headers ni cuerpos remotos.
        $causa = 'sin respuesta HTTP 200/JSON valido'
        # PowerShell 5.1 envuelve GetResponse() en MethodInvocationException.
        $ex = $_.Exception
        while ($ex.InnerException -and $ex -isnot [Net.WebException]) { $ex = $ex.InnerException }
        if ($ex -is [Net.WebException] -and $ex.Response) {
            $status = [int]$ex.Response.StatusCode
            $ex.Response.Close()
            $causa = 'HTTP ' + $status
            if ($EsMaster -and $status -eq 401 -and -not $script:conClave) {
                # Una sola solicitud; un rechazo posterior no vuelve a pedirla.
                $script:conClave = $true
                $script:Clave = Read-Host 'Clave de admin del master' -AsSecureString
                return LeerJson $Uri $EsMaster
            }
        }
        return [pscustomobject]@{ Datos = $null; Error = $causa }
    } finally {
        if ($reader) { $reader.Dispose() }
        if ($response) { $response.Close() }
    }
}

if (-not $Clave -and $env:CP_CLAVE) {
    $Clave = ConvertTo-SecureString $env:CP_CLAVE -AsPlainText -Force
}
$script:conClave = $null -ne $Clave
try {
    # Solo autoridades host[:puerto], sin credenciales, rutas o queries.
    $nodeUri = [uri]('http://' + $Nodo)
    $masterUri = [uri]('http://' + $Master)
    foreach ($uri in @($nodeUri, $masterUri)) {
        if (-not $uri.IsAbsoluteUri -or -not $uri.Host -or $uri.UserInfo -or
            $uri.AbsolutePath -ne '/' -or $uri.Query -or $uri.Fragment) { throw 'direccion' }
    }
    if ($nodeUri.Port -ne 80) { throw 'usar PuertoHttp' }
    $nodeBase = New-Object UriBuilder($nodeUri)
    $nodeBase.Port = $PuertoHttp
} catch {
    Resultado 'Parametros' $false 'direccion invalida (host o IP, sin URL)' 'usar -Nodo IP -Master IP:puerto; simulacion: -PuertoHttp puerto'
    exit 1
}

$ping = New-Object Net.NetworkInformation.Ping
$pingOk = $false
try {
    foreach ($ip in @(Direcciones $nodeUri.DnsSafeHost)) {
        if ($ping.Send($ip, $timeoutMs).Status -eq 'Success') { $pingOk = $true; break }
    }
} catch { } finally { $ping.Dispose() }
Resultado 'Ping' $pingOk $(if ($pingOk) { 'host responde ICMP' } else { 'sin respuesta ICMP; no prueba por si solo que el nodo este caido' }) 'revisar IP, alimentacion, red y firewall'

$tcpOk = TcpAbierto $nodeUri.DnsSafeHost $PuertoHttp
Resultado "TCP $PuertoHttp" $tcpOk $(if ($tcpOk) { 'puerto HTTP accesible' } else { 'puerto HTTP inaccesible' }) 'revisar web_server, IP y firewall'

$node = LeerJson ([uri]::new($nodeBase.Uri, '/cp/node'))
$contractOk = $node.Datos -and $node.Datos.mode -cin @('normal', 'respaldo', 'respaldo_sin_hora') -and
    (NumeroValido $node.Datos.outputs) -and
    $node.Datos.outputs -ge 0 -and $node.Datos.outputs -eq [math]::Truncate($node.Datos.outputs)
Resultado '/cp/node' ([bool]$contractOk) $(if ($contractOk) { 'contrato mode/outputs valido' } elseif ($node.Error) { $node.Error } else { 'contrato mode/outputs invalido' }) 'revisar receta cp_node y logs USB'

$devices = LeerJson ([uri]::new($masterUri, '/cp/api/devices')) $true
$nodeIps = @(Direcciones $nodeUri.DnsSafeHost | ForEach-Object { $_.ToString() })
$matches = @($devices.Datos.devices | Where-Object {
    if ($_.port -ne $PuertoHttp -or $_.driver -ne 'esphome') { return $false }
    if ($_.host -ieq $nodeUri.DnsSafeHost -or ($_.ip -and $_.ip -in $nodeIps)) { return $true }
    $ips = @(Direcciones $_.host | ForEach-Object { $_.ToString() })
    return @($ips | Where-Object { $_ -in $nodeIps }).Count -gt 0
})
$device = $null
if ($matches.Count -eq 1) { $device = $matches[0] }

$mdnsName = $null
$literalIp = $null
if (-not [Net.IPAddress]::TryParse($nodeUri.DnsSafeHost, [ref]$literalIp)) {
    $mdnsName = $nodeUri.DnsSafeHost
    if ($mdnsName -notmatch '\.') { $mdnsName += '.local' }
} elseif ($device -and $device.host -match '\.local\.?$') { $mdnsName = $device.host }
if ($mdnsName -and $mdnsName -match '\.local\.?$') {
    $mdnsIps = @(Direcciones $mdnsName | ForEach-Object { $_.ToString() })
    $mdnsOk = @($mdnsIps | Where-Object { $_ -in $nodeIps }).Count -gt 0
    Resultado 'mDNS' $mdnsOk $(if ($mdnsOk) { 'nombre .local resuelve a la IP del nodo' } else { 'nombre .local no resuelve a la IP del nodo' }) 'revisar mDNS, nombre ESPHome y multicast en la misma LAN'
} else {
    Resultado 'mDNS' $true 'no aplica a la direccion indicada; anuncio de servicios no verificado' 'para verificar resolucion usar -Nodo nombre.local'
}

$contactOk = $true
$contactCause = 'nodo confirmado'
$hasAge = $device -and $null -ne $device.PSObject.Properties['last_seen_age_s']
$hasAlive = $device -and $null -ne $device.PSObject.Properties['alive']
if ($hasAge) {
    $contactOk = (NumeroValido $device.last_seen_age_s) -and
        $device.last_seen_age_s -ge 0 -and $device.last_seen_age_s -le 60
    $contactCause = if ($contactOk) { 'nodo confirmado y visto hace <=60 s' } else { 'sin actividad del nodo en los ultimos 60 s' }
}
if ($hasAlive) {
    $aliveOk = $device.alive -is [bool] -and $device.alive
    $contactOk = $contactOk -and $aliveOk
    if (-not $aliveOk) { $contactCause = 'master no informa alive=true' }
    elseif (-not $hasAge) { $contactCause = 'nodo confirmado y alive=true' }
}
$masterOk = $device -and $device.status -eq 'confirmed' -and $contactOk
$masterCause = if ($devices.Error) { $devices.Error } elseif (-not $device) { 'nodo ausente o coincidencia ambigua' }
    elseif ($device.status -ne 'confirmed') { 'nodo Nuevo, falta alta' }
    else { $contactCause }
Resultado 'Master' ([bool]$masterOk) $masterCause 'revisar Equipos, Dar de alta y -Master; HTTP 401: comprobar la clave de admin'
if ($device -and -not $hasAge -and -not $hasAlive) {
    Write-Output 'INFO Master | API sin alive ni edad del ultimo contacto; frescura de contacto no verificable'
}

$state = LeerJson ([uri]::new($masterUri, '/cp/api/state')) $true
$sensorKeys = @($device.links | Where-Object { $_.entity -match '^(sensor|binary_sensor)/' } | ForEach-Object { $_.key })
$badReadings = 0
foreach ($key in $sensorKeys) {
    $readings = @($state.Datos.sensors | Where-Object { $_.key -ceq $key })
    if ($readings.Count -ne 1 -or -not (NumeroValido $readings[0].value) -or -not (NumeroValido $readings[0].age_s) -or
        $readings[0].age_s -lt 0 -or $readings[0].age_s -ge 180) { $badReadings++ }
}
$readingOk = $device -and -not $state.Error -and $badReadings -eq 0
$readingCause = if ($state.Error) { $state.Error } elseif (-not $device) { 'sin nodo identificado para obtener sus claves' }
    elseif ($sensorKeys.Count -eq 0) { 'no aplica: nodo sin sensores vinculados' }
    elseif ($badReadings) { "$badReadings de $($sensorKeys.Count) lecturas ausentes, nulas o vencidas (>=180 s)" }
    else { "$($sensorKeys.Count) lecturas con valor y edad <180 s" }
Resultado 'Lecturas' ([bool]$readingOk) $readingCause 'revisar vinculos en Equipos, sensores y SSE; esperar una actualizacion y repetir'

if ($SinOta) {
    Write-Output "INFO OTA $PuertoOta | omitido por -SinOta"
} else {
    $otaOk = TcpAbierto $nodeUri.DnsSafeHost $PuertoOta
    Resultado "OTA $PuertoOta" $otaOk $(if ($otaOk) { 'puerto TCP accesible; autenticacion y flash no probados' } else { 'puerto TCP inaccesible' }) 'revisar ota ESPHome, puerto y firewall'
}
Write-Output "bringup: $script:fallas fallas"
if ($script:fallas) { exit 1 }
exit 0
