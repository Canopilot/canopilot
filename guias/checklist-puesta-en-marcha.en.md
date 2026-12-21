[Español](checklist-puesta-en-marcha.md) · **English**

# Commissioning checklist (to print)

Installation: ______________________ Date: ____ / ____ / ______ By: ______________________

Summary of [PUESTA-EN-MARCHA.md](../docs/PUESTA-EN-MARCHA.en.md): the how-to is there, step by step. **If a step does not give what its "Pass if" column says, stop there** and go on to [12 · Diagnose](../aprender/12-diagnosticar.en.md). ⚡ Step 1 runs **without 220 V** through 1.7. The gas cylinder stays disconnected until 1.8.

**Which sheets apply to you:**

- **Climate sensor only** (with or without Telegram): 0, 2, 3 and 4. Skip 1.
- **Waveshare Power node:** 1W (ESP32-S3-ETH-8DI-8RO, the recommended one) or 1R (ESP32-S3-Relay-6CH); from sheet 1,
  only 1.4, 1.7, 1.7b and 1.8, with the channels in
  [Assembling the control panel §5](armar-el-tablero.en.md#5-with-a-waveshare-board). The others, all of them.
- **Power node with an ESP32-WROOM-32 devkit and relay modules:** all of them except 1W and 1R.
- **Irrigation node on a Waveshare board:** it has no bench sheet of its own: its steps are in
  [Assembling the Irrigation node §5](armar-el-riego.en.md#5-with-a-waveshare-board), and then the Irrigation row of sheet 2.
- The `secrets.yaml`, COM port and `bringup.ps1` rows are only for those who flash with ESPHome
  ([No browser](instalar.en.md#no-browser-flashing-with-esphome)).

## 0. Before you start

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Master web page | opens `http://<master-ip>:8080/cp/` (ESP32-S3: without `:8080`) from the PC and from the phone |
| ☐ | The PC's fixed IP reserved in the router | IP: ____________________ |
| ☐ | ESPHome only: `recipes/secrets.yaml` complete (2.4 GHz WiFi) | `flash.ps1` does not print «sigue con un valor de ejemplo» (still has an example value) |
| ☐ | ESPHome only: COM port noted for each board | COM: ______ ______ ______ ______ |

## 1W. Waveshare 8DI-8RO bench, no loads

The steps, in [Assembling the control panel §5.1](armar-el-tablero.en.md#51-esp32-s3-eth-8di-8ro).

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Flash from the browser | `cp-potencia` shows up in **New**. IP: ____________________ |
| ☐ | Cold start | all channels open (COM–NO), except those on NC |
| ☐ | Salida 3, 4, 5, 6 and 8 | each channel beeps when on and stops beeping when off |
| ☐ | Valve | «Valvula CO2» ON: its channel (the one in «Puerto de la válvula CO2») closes and **opens by itself at 30 s** |
| ☐ | Door, on DI1 | closed = «closed»; open 1-2 cm = «open»; loose spade connector = «open» |
| ☐ | Adding in Devices (1.4b) and Lámparas | CH1 and, 2 s later, CH2; off, they open together; «Escalonar» stays **ticked** |
| ☐ | Reboot with Lámparas on | on return, Lámparas off |
| ☐ | Reboot with the valve on | its channel stays open and does not close again by itself |

Then, from sheet 1, 1.4, 1.7, 1.7b and 1.8: the rest is already in this sheet.

## 1R. Waveshare Relay-6CH bench, no loads

The steps, in [Assembling the control panel §5.2](armar-el-tablero.en.md#52-esp32-s3-relay-6ch).

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Flash from the browser, with the WiFi | `cp-potencia` shows up in **New**. IP: ____________________ |
| ☐ | Cold start | CH1-CH6 open |
| ☐ | Salida 3, 4 and 5 | each channel beeps when on and stops beeping when off |
| ☐ | Valve | «Valvula CO2» ON: its channel (the one in «Puerto de la válvula CO2») closes and **opens by itself at 30 s** |
| ☐ | Door, on GPIO4 of H1 | closed = «closed»; open 1-2 cm = «open»; loose spade connector = «open» |
| ☐ | Adding in Devices (1.4b) and Lámparas | CH1 and, 60 s later, CH2; off, they open together; «Escalonar» stays **ticked** |
| ☐ | Reboot with Lámparas on | on return, CH1-CH6 open and Lámparas off |
| ☐ | Reboot with the valve on | its channel stays open and does not close again by itself |

Then, from sheet 1, 1.4, 1.7, 1.7b and 1.8: the rest is already in this sheet.

## 1. Power node bench, no loads

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | 1.0 Modules assembled, ESP32 without power | JD-VCC jumper **removed**, VCC at 3.3 V, JD-VCC at 5 V |
| ☐ | 1.0b Polarity (IN to GND) | the channel closes COM–NA (NA: normally open; the board says NO). Trigger: ☐ low ☐ high (`reles_invertidos: "false"`) |
| ☐ | 1.1 Flash | the log shows the IP: ____________________ |
| ☐ | 1.2 Cold start | the channels open (COM–NO), except those on NC; before adding it, Lámparas does not turn on |
| ☐ | 1.3 Valve | «Valvula CO2» ON: its channel (the one in «Puerto de la válvula CO2») closes and **opens by itself at 30 s** |
| ☐ | 1.3 Reboot with the valve on | its channel stays open and does not close by itself again |
| ☐ | 1.3 Valve without power, at the regulator | no gas flows |
| ☐ | 1.3b Door | closed = «cerrada» (closed); open 1-2 cm = «abierta» (open); loose faston = «abierta» (open) |
| ☐ | 1.4 Dehumidifier, without the board | unplug it while running, plug it back in: it starts by itself |
| ☐ | 1.4b Adding the Power node in Devices | Status → Outputs lists the outputs with their Function |
| ☐ | 1.5 Reboot («Reiniciar»), once added and with Lámparas on | the CH1 beep stops and does not come back: Lámparas stays off |
| ☐ | 1.6 Staggered start, once added | Lámparas turns on one at a time and off together; «Escalonar» (stagger) stays **ticked** |
| ☐ | 1.7 Wire up, **breakers off** | each lamp, through a contactor or an SSR, or straight if the inrush current of its drivers fits its relay ([16](../aprender/16-cargas-grandes-contactor.en.md#core-theory)); on power-up, the lamps do not light |
| ☐ | 1.7b Dimming (Lámparas on, «Luces dim» from Status) | they connect without lighting; ON lights them in 5 s, the Level dims them, OFF switches them fully off |

### 1.8 Before connecting the gas cylinder: the tap and the flow, or the cylinder stays disconnected

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Manual tap on the gas cylinder | closes by hand and is within reach |
| ☐ | Flow, on the regulator's flow meter, and cap chosen with [the calculation in lesson 15](../aprender/15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap), entered in «CO2 tope por hora» (CO2 hourly cap) (Devices, "Advanced" on the Power node) | flow: ________ · cap: ________ s |
| ☐ | If you have an alarm: powered and not tripped | the valve **receives voltage** (if not, the test is not valid) |
| ☐ | If you have an alarm: tripped (test button) | the valve **does not receive voltage** |
| ☐ | If you have an alarm: unplugged | the valve **does not receive voltage** |

## 2. The other nodes

| ☐ | Node | IP | Pass if |
|---|---|---|---|
| ☐ | If a Climate sensor has two SHT3x: the second with ADDR high | | responds at `0x45` (the first one at `0x44`) |
| ☐ | Climate sensor 1 | ____________ | each connected sensor shows its own reading, the CO₂ one in ppm; none simulated |
| ☐ | Climate sensor 2 | ____________ | same |
| ☐ | Climate sensor 3 | ____________ | same |
| ☐ | Irrigation | ____________ | Pump and the zones you wired (on the Waveshare, the pump on CH1 and the zones from CH2: up to 6 on the 8DI-8RO and up to 5 on the Relay-6CH); «Zona max abierta» (zone maximum open time) above 0 (it is 0 by default and does not open); with floats, «Flotantes instalados» (Floats installed) ticked in Devices |
| ☐ | Air | ____________ | `cp-aire` in **New**; onboarded with the «Aire» Function and the protocol ([air walkthrough](recorrido-aire.en.md#5-add-it-to-the-master)) |
| ☐ | Camera | ____________ | in **New**; **Sacar foto** (take photo) shows the room ([camera walkthrough](recorrido-camara.en.md)) |
| ☐ | ESPHome only: `bringup.ps1 -Nodo <IP>` on each one | | none left in «New» |

## 3. Adding in Devices

| ☐ | Step | Pass if |
|---|---|---|
| ☐ | Each node added, with Name and Function | no card in **Nuevo** |
| ☐ | Lamps: the Power node's **Save outputs**; with the light sensor and the DIM, the «Lámparas antes del día» (lamps before daytime) and «Fuga de luz» (light leak) rules active; without one of them, nothing else: **Power** on **Automatic** uses the group (More → Crop → Lights) | the section says «Lamps · N outputs»; both rules, active under Control › Rules, or **Power** reads «Automatic:» with the group |
| ☐ | CO₂ valve on its CH, after the sensor | the output shows the reading and the confirmed channel |
| ☐ | Heater on its CH, once wired | Status → Outputs lists it |
| ☐ | «Luces dim» with the «Dimmable» tick | it comes ticked: confirm it |

## 4. First checks, from the phone

| ☐ | Case | Pass if |
|---|---|---|
| ☐ | Factory password changed (More → System → Settings → Access) | the web asks for the new password |
| ☐ | Telegram (if you use it) | the test alert reached the phone |
| ☐ | Phases: the light schedule is yours (More → Crop → Phases) | not the example one: the factory values are examples |
| ☐ | «Zona max abierta» (zone maximum open time) set in Irrigation › Installation before the first irrigation run | it is no longer 0 |
| ☐ | Each goal you built: the «Check that it works» of its walkthrough ([see temperature and humidity](recorrido-clima-y-avisos.en.md#6-check-that-it-works), [humidity](recorrido-humedad.en.md#6-check-that-it-works), [temperature](recorrido-temperatura.en.md#6-check-that-it-works), [irrigation](recorrido-riego.en.md#6-check-that-it-works), [CO₂](recorrido-co2.en.md#6-check-that-it-works) and [lights](recorrido-luces.en.md#7-check-that-it-works)) | what each walkthrough says |
| ☐ | Manual command to an output with a Function (ON, OFF and AUTO) | it turns on, off and back to automatic; you can see who sent it |
| ☐ | Power node reboot, with loads | the lamps come back staggered and in the dark |
| ☐ | I am in the room + master reboot | the valve stays inhibited |
| ☐ | Reboot the PC | automation comes back by itself |
| ☐ | Download the backup | downloads the JSON. **It has credentials: keep it private** |

Zigbee (optional, only with the PC master): [Zigbee](../docs/ZIGBEE.en.md).

Notes: ______________________________________________________________________________________________

______________________________________________________________________________________________________
