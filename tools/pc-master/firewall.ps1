# Deja entrar al master en la PC sólo desde la red local (y la web también por Tailscale). Necesita
# administrador; instalar.ps1 lo lanza con el pedido de permiso de Windows si faltan las reglas.
# Tiene que correr antes del primer arranque: si Windows pregunta y se cierra el cartel, crea una regla de
# bloqueo para el exe, y el bloqueo le gana a cualquier permiso.
param([int]$Puerto = 8080, [string]$Destino = (Join-Path $env:USERPROFILE 'canopilot-master'))
$ErrorActionPreference = 'Stop'
$exe = Join-Path $Destino 'cp_master_host.exe'
Remove-NetFirewallRule -Group 'canopilot' -ErrorAction SilentlyContinue
# Web y API: red local y Tailscale (100.64.0.0/10, la red de la tailnet), para verla desde afuera.
New-NetFirewallRule -Group 'canopilot' -DisplayName 'Canopilot master: web' -Direction Inbound -Action Allow `
  -Program $exe -Protocol TCP -LocalPort $Puerto -RemoteAddress LocalSubnet, 100.64.0.0/10 -Profile Any | Out-Null
# UDP: la hora de los nodos (123) y las respuestas de mDNS, que llegan a un puerto efímero.
New-NetFirewallRule -Group 'canopilot' -DisplayName 'Canopilot master: hora y descubrimiento' -Direction Inbound `
  -Action Allow -Program $exe -Protocol UDP -RemoteAddress LocalSubnet -Profile Any | Out-Null
# Sin listar al final: Get-NetFirewallRule recorre todas las reglas y puede tardar medio minuto con la
# ventana abierta. instalar.ps1 comprueba con netsh.
