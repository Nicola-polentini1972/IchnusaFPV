# Compila e avvia il simulatore usando MSYS2 UCRT64 (C:\msys64).
# Uso:  .\tools\build-sim.ps1            compila e avvia
#       .\tools\build-sim.ps1 -NoRun     compila soltanto
param([switch]$NoRun)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$env:MSYSTEM = 'UCRT64'
$env:CHERE_INVOKING = '1'
$bash = 'C:\msys64\usr\bin\bash.exe'

Push-Location $root
try {
    & $bash -lc 'cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build'
    if ($LASTEXITCODE -ne 0) { throw 'Compilazione fallita' }
    if (-not $NoRun) { & "$root\build\ichnusa-sim.exe" }
}
finally {
    Pop-Location
}
