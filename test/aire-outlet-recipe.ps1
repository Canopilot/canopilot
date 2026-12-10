# Optional outlet sensor contract. Run from any directory with PowerShell.
$ErrorActionPreference = 'Stop'
$recipe = Get-Content -Raw -Encoding UTF8 (Join-Path $PSScriptRoot '../Nodos/Aire/aire.yaml')
function Require([bool]$Condition, [string]$Message) {
  if (-not $Condition) { throw $Message }
}
$sensor = [regex]::Match($recipe, '(?ms)^sensor:\r?\n(?<body>(?:[ \t]+[^\r\n]*\r?\n|\r?\n)+)')
Require $sensor.Success 'Aire must publish sensor/Salida del aire'
$body = $sensor.Groups['body'].Value
Require ($body -match '(?m)^  - platform: dallas_temp\r?$') 'Outlet must use native dallas_temp discovery'
Require ($body -match '(?m)^    name: Salida del aire\r?$') 'Public sensor name must be Salida del aire'
Require ($body -notmatch '(?m)^    (address|index|filters|internal|on_value):') 'No fixed address, setup gate or fabricated fallback reading'
$busId = [regex]::Match($body, '(?m)^    one_wire_id: (\w+)\r?$').Groups[1].Value
Require ($busId.Length -gt 0) 'Outlet must select its one_wire bus'
$wire = [regex]::Match($recipe, '(?ms)^one_wire:\r?\n(?<body>(?:[ \t]+[^\r\n]*\r?\n|\r?\n)+)').Groups['body'].Value
Require ($wire -match ('(?m)^    id: ' + [regex]::Escape($busId) + '\r?$')) 'Outlet bus must exist'
Require ($wire -match '(?m)^  - platform: gpio\r?$') 'Bus must use gpio'
Require ($wire -match '(?m)^    pin: GPIO\$\{pin_ds\}\r?$') 'Outlet bus must take its pin from pin_ds'
Require ($recipe -match '(?m)^  pin_ds: "26"\r?$') 'Outlet bus default must be free GPIO26, leaving GPIO25 for IR and GPIO27 reserved'
Require ($recipe -match '(?m)^  pin_ir: "25"\r?$') 'IR must stay on GPIO25'
Write-Output 'PASS: outlet recipe contract (boot discovery, public sensor, no fabricated fallback, independent GPIO)'
