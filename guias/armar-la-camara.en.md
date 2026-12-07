[Español](armar-la-camara.md) · **English**

# Assembling the Camera

The Camera takes a JPEG photo of the plant when the master asks for one, on demand or on a schedule. There is no video. It is an ESP32 board with the camera included: its pins are fixed, and there is nothing to wire except the power ([Camera](../Nodos/Camara/README.en.md)). It is the simplest node. If it goes down, nothing else in the system depends on it.

**This recipe has not yet been flashed onto a real board** ([Camera › Pending](../Nodos/Camara/README.en.md#pending)): if something does not work, let us know.

**Before you start:** [02 · Voltage, current and GND](../aprender/02-tension-corriente-gnd.en.md), [14 · Joining wires](../aprender/14-unir-cables.en.md) and [13 · The master's web app](../aprender/13-web-del-master.en.md).

## 1. Parts list

- One of the boards in the table in [Camera › Board](../Nodos/Camara/README.en.md#board). The factory one is the AI-Thinker ESP32-CAM.
- With the AI-Thinker, the ESP32-CAM-MB base to flash it: the board has no USB ([What to buy](que-comprar.en.md#camera)).
- For the power: 0.5 mm² copper cable per pole, and a 1000 µF capacitor ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). Female Dupont wires for the bench, and for the box, whatever you choose in [14 · Joining wires](../aprender/14-unir-cables.en.md).
- A box for the room, with the lens clear ([Mounting in a humid room](montaje-cuarto-humedo.en.md#the-nodes-in-the-room)).

The tools are in [Tools](herramientas.en.md).

## 2. Build stages

Each stage ends with a test that you measure. **If it does not pass, you do not move on to the next one.** USB and the power supply are never on at the same time ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

### Stage 1 · The board, flashed

- **What to do:**
  - If your board is not the AI-Thinker, `modelo` (model) in the recipe must point to yours ([Camera › Board](../Nodos/Camara/README.en.md#board)).
  - Flash it over USB with the **Flash** button on the Camera card on the home page. The AI-Thinker, plugged into the ESP32-CAM-MB base.
- **Test:** from your phone, `http://<node-ip>:8080/` shows a photo ([Camera › What it does](../Nodos/Camara/README.en.md#what-it-does)).

### Stage 2 · The central power supply

- **What to do:**
  - Take the board out of its base, or unplug the USB.
  - +5 V and GND from the supply to the 5V pin and the GND pin of the board, with 0.5 mm² cable per pole up to 10 m ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
  - The 1000 µF capacitor between 5V and GND, respecting the polarity.
  - On the bench, with female Dupont wires. For the box, soldered on a perfboard or with a terminal block ([14 · Joining wires](../aprender/14-unir-cables.en.md)).
- **Test:** with WiFi on, request several photos in a row, and measure between 5V and GND **at the board**. With the supply at 5.1-5.2 V it must read 4.8 V or more (the criterion in [Building the control panel](armar-el-tablero.en.md)). How much the camera draws has not been measured yet ([Camera › Pending](../Nodos/Camara/README.en.md#pending)).

### Stage 3 · The place and the height

- **What to do:** choose the height from the lens angle. With the common 66° lens, at a distance *h* the frame covers ≈ 1.04 × *h* wide by 0.78 × *h* tall ([Where each sensor goes](donde-va-cada-sensor.en.md#camera)). Mount it in its box, with the lens clear.
- **Test:** the photo from stage 1, requested again, shows everything you want to see of the plants.

### Stage 4 · Onboarding on the master

- **What to do:** in the master's web app, go to **More** → **Operate** → **Camera** → **Add camera**. Enter a name, the node's IP and port
8080. This requires the **PC master**; the ESP32 Camera route explains that captures are unavailable. **Add camera** first checks that `GET http://<IP>:8080/` returns a JPEG. On a format error or timeout, correct it and retry without creating a card. HTTPS, RTSP, video and custom paths are not supported. There you also choose how many photos a day it takes on its own: up to 48 ([Camera](../Nodos/Camara/README.en.md)).
- **Test:**
  - **Take photo** shows the photo on the web.
  - Unplug the camera: the web says it is offline, and the rest of the room keeps going ([Camera › What happens on failure](../Nodos/Camara/README.en.md#what-happens-on-failure)).

## 3. Control photos

A folder for the camera, with the photos named by stage (for example `E2-capacitor.jpg`).

| Stage | What to photograph |
|---|---|
| 1 | The board, from the side where the model can be read. The screen with the node's IP. |
| 2 | The capacitor, where the polarity shows. The wires on 5V and GND. The multimeter on 5V, with the number readable. |
| 3 | The camera mounted, and the first full photo. |
| 4 | The camera's card on the master's web app. |

## Keep reading

- [Camera](../Nodos/Camara/README.en.md): boards, pins and what is pending.
- [Where each sensor goes](donde-va-cada-sensor.en.md#camera).
- [Mounting in a humid room](montaje-cuarto-humedo.en.md).
- [All guides](README.en.md).
