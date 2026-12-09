@echo off
rem Avvia build-sim.ps1 senza cambiare la politica di esecuzione di Windows.
rem Uso:  tools\build-sim.cmd          compila e avvia
rem       tools\build-sim.cmd -NoRun   compila soltanto
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-sim.ps1" %*
