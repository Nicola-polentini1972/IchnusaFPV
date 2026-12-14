@echo off
rem Crea build\Ichnusa-OSD-<versione>.exe (installatore di Ichnusa OSD) con IExpress di Windows.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0crea-installatore-osd.ps1"
pause
