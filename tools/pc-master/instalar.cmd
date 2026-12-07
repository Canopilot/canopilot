@echo off
rem Doble clic: instala o actualiza el master de Canopilot en esta PC (instalar.ps1). La primera vez pide permiso
rem de administrador para el firewall y para la tarea que lo mantiene prendido.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0instalar.ps1" %*
pause
