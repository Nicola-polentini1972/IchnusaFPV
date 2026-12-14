@echo off
rem Ichnusa OSD: finestra per creare l'OSD trasparente (.osd.mov) dei voli.
rem Doppio clic, oppure trascina su questo file la cartella con i file del VRX.
rem Non cambia la politica di esecuzione degli script di Windows.
start "" powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File "%~dp0ichnusa-osd.ps1" "%~1"
