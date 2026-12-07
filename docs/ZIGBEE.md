**Español** · [English](ZIGBEE.en.md)

# Zigbee (opcional)

No hace falta para la puesta en marcha: va después de terminarla
([PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.md)). Lo marcado *(sin verificar)* no se pudo comprobar todavía.

Sólo con el master de PC (el ESP32 no tiene MQTT). Nada de seguridad de personas ni de riego crítico va
por Zigbee: esos equipos no tienen respaldo, y si la PC o el broker se caen, quedan como estaban.

- [ ] **1. Dongle.** Sonoff Zigbee 3.0 USB Plus, enchufado en la PC con un alargue USB, lejos de los
  puertos USB 3. Fijate en la etiqueta si es la versión **P** o la **E**: cambia el `adapter` del paso 3.
  Anotá su COM igual que en [PUESTA §0](PUESTA-EN-MARCHA.md). Si no aparece, falta el driver USB-serie *(sin verificar)*.
- [ ] **2. Mosquitto.** Instalalo desde mosquitto.org (instalador de Windows) y dejá el servicio andando:
  `Start-Service mosquitto; Set-Service mosquitto -StartupType Automatic` (PowerShell como administrador).
  Bien: `Get-NetTCPConnection -State Listen -LocalPort 1883` muestra `127.0.0.1`. Z2M se conecta sin usuario: en
  Mosquitto 2.x `allow_anonymous` queda en false si el conf define algún `listener` (mosquitto-conf(5)). *(sin
  verificar)* Si Z2M da «not authorised», poné `allow_anonymous true` junto
  a `listener 1883 127.0.0.1`, o usuario y clave en Z2M.
- [ ] **3. Zigbee2MQTT.** Zigbee2MQTT 2.14.2 pide en `engines` del `package.json` `"node": "^22.2.0 || ^24 || <=26.2"` (fuente: `https://raw.githubusercontent.com/Koenkk/zigbee2mqtt/2.14.2/package.json`): sirven Node desde 22.2 hasta 26.2 (saltea 23); Node 20 queda fuera. Verificar con `node --version`.
  `corepack enable` (si da EPERM, en una PowerShell como administrador), después
  `git clone --depth 1 https://github.com/Koenkk/zigbee2mqtt/` y, adentro, `pnpm install --frozen-lockfile`.
  **Antes del primer arranque** creá `data\configuration.yaml`. Si no existe, Z2M abre su configuración
  inicial en el puerto 8080, que ya usa el master:
  ```yaml
  mqtt:
    base_topic: zigbee2mqtt
    server: mqtt://127.0.0.1:1883
  serial:
    port: COMn          # el del dongle
  adapter: zstack       # versión P; la E usa ember
  advanced:
    network_key: GENERATE
    pan_id: GENERATE
    ext_pan_id: GENERATE
  frontend:
    enabled: true
    port: 8081          # el 8080 es del master
  homeassistant:
    enabled: false
  ```
  `pnpm start`. Bien: abre `http://127.0.0.1:8081` y el log no muestra errores del adaptador. Por ahora
  corre mientras esté abierta esa ventana; dejarlo 24/7 está pendiente.
- [ ] **4. Cargar el broker en el master.** La web tiene Más → Configurar → Ajustes → Integraciones → Zigbee2MQTT;
  este paso va por la API (`POST /cp/api/settings`):
  `Invoke-RestMethod -Method Post -Uri http://<ip-del-master>:8080/cp/api/settings -ContentType 'application/json' -Body '{"mqtt_host":"127.0.0.1","mqtt_port":1883,"mqtt_base_topic":"zigbee2mqtt"}'`
  Si activaste la contraseña de la web en Más → Configurar → Ajustes → Acceso, agregá `-Headers @{Authorization = 'Basic ' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes('admin:TU_CLAVE'))}`.
  Bien: `(Invoke-RestMethod http://<ip-del-master>:8080/cp/api/settings).mqtt` muestra `connected : True`.
- [ ] **5. Emparejar.** En `http://127.0.0.1:8081`, "Permit join" y el equipo en modo emparejamiento
  (según su manual). Bien: aparece en la lista de Z2M. Ponele un nombre claro ahí; cambiarlo después no
  rompe el alta.
- [ ] **6. Dar de alta.** Más → Configurar → Equipos, en la web del master. Bien: el equipo aparece como **Nuevo**, con sus
  salidas (prender/apagar) y sensores (numéricos). Se da de alta como en [PUESTA §3](PUESTA-EN-MARCHA.md), con nombre y rol.
