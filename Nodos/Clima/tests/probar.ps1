# g++ de MinGW: -Cxx <ruta>, o la variable CXX, o el del PATH.
param([string]$Cxx=$(if ($env:CXX) { $env:CXX } else { 'g++' }))
$Cxx=(Get-Command $Cxx -ErrorAction Stop).Source
$ErrorActionPreference='Stop'
$repoRoot=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$outDir=Join-Path $repoRoot '.build\clima'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$exe=Join-Path $outDir 'probe_tests.exe'
& $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'probe_test.cpp') -o $exe
if ($LASTEXITCODE -ne 0) { throw 'No compilaron las pruebas Clima.' }
$co2Exes=@()
foreach ($t in 'co2_probe_test','co2_calib_test','co2_alarm_test') {
  $co2Exe=Join-Path $outDir "$t.exe"
  & $Cxx -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot "$t.cpp") -o $co2Exe
  if ($LASTEXITCODE -ne 0) { throw "No compiló $t." }
  $co2Exes+=$co2Exe
}
$savedPath=$env:PATH
try {
  $env:PATH=(Split-Path -Parent $Cxx)+';'+$savedPath
  & $exe
  if ($LASTEXITCODE -ne 0) { throw 'Fallaron las pruebas de protocolo/presencia.' }
  foreach ($co2Exe in $co2Exes) {
    & $co2Exe
    if ($LASTEXITCODE -ne 0) { throw "Falló $co2Exe." }
  }
  & (Join-Path $repoRoot '.venv\Scripts\python.exe') (Join-Path $PSScriptRoot 'check_riel5v.py')
  if ($LASTEXITCODE -ne 0) { throw 'Falló la comprobación del riel de 5 V.' }
  & (Join-Path $repoRoot '.venv\Scripts\python.exe') (Join-Path $PSScriptRoot 'check_codegen.py')
  if ($LASTEXITCODE -ne 0) { throw 'Falló la comprobación del código generado. Compilar Clima primero.' }
} finally { $env:PATH=$savedPath }
