[Español](ZIGBEE.md) · **English**

# Zigbee (optional)

You don't need it for commissioning: it comes after you finish
([PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.en.md)). Anything marked *(unverified)* could not be checked yet.

Only with the PC master (the ESP32 has no MQTT). Nothing related to people's safety or to critical irrigation goes
over Zigbee: those devices have no backup, and if the PC or the broker goes down, they stay as they were.

- [ ] **1. Dongle.** Sonoff Zigbee 3.0 USB Plus, plugged into the PC with a USB extension cable, away from the
  USB 3 ports. Check the label to see whether it is version **P** or **E**: it changes the `adapter` in step 3.
  Note its COM port the same way as in [Commissioning §0](PUESTA-EN-MARCHA.en.md). If it doesn't show up, the USB-serial driver is missing *(unverified)*.
- [ ] **2. Mosquitto.** Install it from mosquitto.org (Windows installer) and leave the service running:
  `Start-Service mosquitto; Set-Service mosquitto -StartupType Automatic` (PowerShell as administrator).
  Pass: `Get-NetTCPConnection -State Listen -LocalPort 1883` shows `127.0.0.1`. Z2M connects without a user: in
  Mosquitto 2.x `allow_anonymous` is false if the config defines any `listener` (mosquitto-conf(5)). *(unverified)*
  If Z2M gives «not authorised», set `allow_anonymous true` next to
  `listener 1883 127.0.0.1`, or a user and password in Z2M.
- [ ] **3. Zigbee2MQTT.** Zigbee2MQTT 2.14.2 requires in the `engines` of its `package.json` `"node": "^22.2.0 || ^24 || <=26.2"` (source: `https://raw.githubusercontent.com/Koenkk/zigbee2mqtt/2.14.2/package.json`): Node from 22.2 to 26.2 works (skip 23); Node 20 is out. Check with `node --version`.
  `corepack enable` (if it gives EPERM, in a PowerShell as administrator), then
  `git clone --depth 1 https://github.com/Koenkk/zigbee2mqtt/` and, inside it, `pnpm install --frozen-lockfile`.
  **Before the first start** create `data\configuration.yaml`. If it doesn't exist, Z2M opens its initial setup
  on port 8080, which the master already uses:
  ```yaml
  mqtt:
    base_topic: zigbee2mqtt
    server: mqtt://127.0.0.1:1883
  serial:
    port: COMn          # the dongle's
  adapter: zstack       # P version; the E uses ember
  advanced:
    network_key: GENERATE
    pan_id: GENERATE
    ext_pan_id: GENERATE
  frontend:
    enabled: true
    port: 8081          # 8080 is the master's
  homeassistant:
    enabled: false
  ```
  `pnpm start`. Pass: it opens `http://127.0.0.1:8081` and the log shows no adapter errors. For now
  it runs as long as that window stays open; running it 24/7 is still pending.
- [ ] **4. Load the broker into the master.** The web UI has More → Configure → Settings → Integrations → Zigbee2MQTT;
  this step goes through the API (`POST /cp/api/settings`):
  `Invoke-RestMethod -Method Post -Uri http://<master-ip>:8080/cp/api/settings -ContentType 'application/json' -Body '{"mqtt_host":"127.0.0.1","mqtt_port":1883,"mqtt_base_topic":"zigbee2mqtt"}'`
  If you turned on the web UI password in More → Configure → Settings → Access, add `-Headers @{Authorization = 'Basic ' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes('admin:TU_CLAVE'))}`.
  Pass: `(Invoke-RestMethod http://<master-ip>:8080/cp/api/settings).mqtt` shows `connected : True`.
- [ ] **5. Pair.** In `http://127.0.0.1:8081`, "Permit join" and the device in pairing mode
  (per its manual). Pass: it shows in the Z2M list. Give it a clear name there; changing it later does not
  break the onboarding.
- [ ] **6. Onboard.** More → Configure → Devices, in the master's web UI. Pass: the device shows as **New**, with its
  outputs (on/off) and sensors (numeric). Onboard it as in [Commissioning §3](PUESTA-EN-MARCHA.en.md), with name and role.
