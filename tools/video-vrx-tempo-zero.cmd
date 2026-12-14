@echo off
rem Avvia video-vrx-tempo-zero.ps1 senza cambiare la politica di esecuzione di Windows.
rem Uso:  trascina su questo file la cartella con i video del VRX, oppure
rem       tools\video-vrx-tempo-zero.cmd D:\Video
rem       doppio clic: chiede la cartella.
setlocal
set "CARTELLA=%~1"
if "%CARTELLA%"=="" set /p "CARTELLA=Cartella con i video del VRX (puoi trascinarla qui): "
set "CARTELLA=%CARTELLA:"=%"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0video-vrx-tempo-zero.ps1" "%CARTELLA%"
echo.
pause
