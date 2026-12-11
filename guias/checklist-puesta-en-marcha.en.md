[Español](checklist-puesta-en-marcha.md) · **English**

# Commissioning checklist (to print)

Installation: ______________________ Date: ____ / ____ / ______ By: ______________________

Summary of [PUESTA-EN-MARCHA.md](../docs/PUESTA-EN-MARCHA.en.md): the how-to is there, step by step. **If a step does not give what its "Pass if" column says, stop there** and go on to [12 · Diagnose](../aprender/12-diagnosticar.en.md). ⚡ Step 1 runs **without 220 V** through 1.7. The gas cylinder stays disconnected until 1.8.

**Which sheets apply to you:**

- **Climate sensor only** (with or without Telegram): 0, 2, 3 and 4. Skip 1.
- **Power node with a WROOM devkit and relay modules:** all of them.
- **Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one:** sheet 1 is written for the WROOM. Skip 1.0,
  1.0b and 1.1 (it has no modules and is flashed from the browser) and, in the rest, its channels are different: the
  ones in [PINOUT › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards). 1.8 applies the same.
- The `secrets.yaml`, COM port and `bringup.ps1` rows are only for those who flash with ESPHome
  ([No browser](instalar.en.md#no-browser-flashing-with-esphome)).

## 0. Before you start

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Master web page | opens `http://<master-ip>:8080` from the PC and from the phone |
| ☐ | The PC's fixed IP reserved in the router | IP: ____________________ |
| ☐ | ESPHome only: `recipes/secrets.yaml` complete (2.4 GHz WiFi) | `flash.ps1` does not print «sigue con un valor de ejemplo» (still has an example value) |
| ☐ | ESPHome only: COM port noted for each board | COM: ______ ______ ______ ______ |

## 1. Power node bench, no loads

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | 1.0 Modules assembled, ESP32 without power | JD-VCC jumper **removed**, VCC at 3.3 V, JD-VCC at 5 V |
| ☐ | 1.0b Polarity (IN to GND) | the channel closes COM–NA (NA: normally open; the board says NO). Trigger: ☐ low ☐ high (`reles_invertidos: "false"`) |
| ☐ | 1.1 Flash | the log shows the IP: ____________________ |
| ☐ | 1.2 Cold start | CH1-CH4 come back one at a time; CH5-CH7 and CH9-CH12 open; CH8 COM–NC opens at boot |
| ☐ | 1.3 Reboot by OTA | the CH1 beep stops and CH1-CH4 come back one at a time |
| ☐ | 1.4 Staggered start | Lamps open together and come back one at a time; «Escalonar» (stagger) stays **ticked** |
| ☐ | 1.5 Valve | «Valvula CO2» ON: CH7 closes and **opens by itself at 30 s** |
| ☐ | 1.5 Reboot with the valve on | CH7 stays open and does not close by itself again |
| ☐ | 1.5 Valve without power, at the regulator | no gas flows |
| ☐ | 1.5b Door | closed = «cerrada» (closed); open 1-2 cm = «abierta» (open); loose faston = «abierta» (open) |
| ☐ | 1.6 Dehumidifier, without the board | unplug it while running, plug it back in: it starts by itself |
| ☐ | 1.6b Adding the Power node in Devices | Status → Outputs lists the outputs with a role |
| ☐ | 1.7 Wire up, **breakers off** | the lamps connect without lighting; «Luces dim» (dimmer lights) turns on in 5 s and turns fully off |
| ☐ | 1.7b Dimming | the lights dim with DIM; with «Luces dim» off, dark |
| ☐ | 1.7c «Fuga de luz» (light leak) and «Lámparas antes del día» (lamps before daylight) rules | both active under Control › Rules |

### 1.8 Before connecting the gas cylinder: all three, or the cylinder stays disconnected

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Manual tap on the gas cylinder | closes by hand and is within reach |
| ☐ | Flow, on the regulator's flow meter, and cap chosen with [the calculation in lesson 15](../aprender/15-garrafa-regulador-caudal.en.md#core-theory), entered in «CO2 tope por hora» (CO2 hourly cap) (Devices, "Advanced" on the Power node; 120 s by default) | flow: ________ · cap: ________ s |
| ☐ | Alarm powered and not tripped | the valve **receives voltage** (if not, the test is not valid) |
| ☐ | Alarm tripped (test button) | the valve **does not receive voltage** |
| ☐ | Alarm unplugged | the valve **does not receive voltage** |

## 2. The other nodes

| ☐ | Node | IP | Pass if |
|---|---|---|---|
| ☐ | If a Climate sensor has two SHT3x: the second with ADDR high | | responds at `0x45` (the first one at `0x44`) |
| ☐ | Climate sensor 1 | ____________ | each connected sensor shows its own reading; none simulated |
| ☐ | Climate sensor 2 | ____________ | same |
| ☐ | Climate sensor 3 | ____________ | same |
| ☐ | Irrigation | ____________ | Pump and the zones you wired; with floats, «Flotantes instalados» (Floats installed) ticked in Devices |
| ☐ | CO₂ | ____________ | CO₂ in ppm; the value shows on the Climate sensor |
| ☐ | ESPHome only: `bringup.ps1 -Nodo <IP>` on each one | | none left in «New» |

## 3. Adding in Devices

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Each node added, with name and role | no card in **Nuevo** |
| ☐ | Each CH with a lamp in the **Lamps** section (Devices → Power node → Configure outputs → Light), **before the first reboot** with lamps | after Save, the section says «Lamps · N outputs» and lists them |
| ☐ | «Luces dim» with the «Dimmable» tick | it comes ticked: confirm it |

## 4. First checks, from the phone

| ☐ | Case | Pass if |
|---|---|---|
| ☐ | Factory password changed (More → System → Settings → Access) | the web asks for the new password |
| ☐ | Telegram (if you use it) | the test alert reached the phone |
| ☐ | Phases: the light schedule is yours (More → Crop → Phases) | not the example one: the factory values are examples |
| ☐ | «Zona max abierta» (max zone open) set before the first irrigation run | it is no longer 0 |
| ☐ | Each goal you built: the «Check that it works» of its walkthrough ([see temperature and humidity](recorrido-clima-y-avisos.en.md#6-check-that-it-works), [humidity](recorrido-humedad.en.md#6-check-that-it-works), [temperature](recorrido-temperatura.en.md#6-check-that-it-works), [irrigation](recorrido-riego.en.md#6-check-that-it-works), [CO₂](recorrido-co2.en.md#6-check-that-it-works) and [lights](recorrido-luces.en.md#6-check-that-it-works)) | what each walkthrough says |
| ☐ | Manual command to Lamps | turns on and off; you can see who sent it and when it expires |
| ☐ | Power node reboot, with loads | the lamps come back staggered and in the dark |
| ☐ | I am in the room + master reboot | the valve stays inhibited |
| ☐ | Reboot the PC | automation comes back by itself |
| ☐ | Download the backup | downloads the JSON. **It has credentials: keep it private** |

Zigbee (optional, only with the PC master): [Zigbee](../docs/ZIGBEE.en.md).

Notes: ______________________________________________________________________________________________

______________________________________________________________________________________________________
