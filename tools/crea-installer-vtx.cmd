@echo off
rem Crea build\Ichnusa-Installer-VTX-<versione>.exe con IExpress di Windows.
rem Facoltativo: il firmware dell'unita' aria da mettere dentro l'exe.
rem   tools\crea-installer-vtx.cmd percorso\unit-air-ssc338q-AAAAMMGG.tgz
if "%~1"=="" (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0crea-installer-vtx.ps1"
) else (
  powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0crea-installer-vtx.ps1" -Firmware "%~1"
)
pause
