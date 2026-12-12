[Español](README.md) · **English**

# Camera node

**What it lets you do:** see the plant with a photo on demand or on a schedule, from the master's web app. Guide:
[Building the Camera](../../guias/armar-la-camara.en.md).

**What you need:** one of the boards under [Board](#board) (with the AI-Thinker, also the ESP32-CAM-MB base to
flash it), a 1000 µF capacitor, the 5 V cable and a box with the lens clear. Also, a master that supports it
([which](#which-master-supports-it)); what to look for in each part, in [What to buy](../../guias/que-comprar.en.md).

ESP32 board with a camera to watch the plant. It only delivers one JPEG photo per request: there is no video, timelapse or memory card, and **it does not talk to the master** (no `cp_node`): the master is the one that asks it for photos, on request or on a schedule (up to 48 a day, `components/cp_core/camera.h`). The camera pins are fixed by each board: there is no wiring beyond power.

Status: **not flashed yet.** `camara.yaml` validates with `esphome config` with each of the models; it has not been compiled for any board nor tested with a real camera.

- **Node web page:** [web.html](web.html), interactive pinout, wiring, flashing and bench. It opens by itself, without internet.
- Recipe: [`camara.yaml`](camara.yaml) (this folder).
- Compile: copy [`secrets.example.yaml`](secrets.example.yaml) as `secrets.yaml`, fill it in and run `esphome run camara.yaml` (ESPHome 2026.8.2).

## Board

It is chosen by the `modelo` substitution in `camara.yaml`, which points to a file in [`modelos/`](modelos/) with the board, the PSRAM and the camera pins:

| `modelo` | Board |
|---|---|
| `modelos/ai-thinker.yaml` (default) | AI-Thinker ESP32-CAM and its clones |
| `modelos/wrover-kit.yaml` | ESP-WROVER-KIT and the boards with its camera pinout |
| `modelos/m5stack-timer-x.yaml` | M5Stack Timer Camera X or F |
| `modelos/esp-eye.yaml` | Espressif ESP-EYE |
| `modelos/xiao-esp32s3-sense.yaml` | Seeed Studio XIAO ESP32S3 Sense |

The pins come from the examples in the ESPHome documentation (`esp32_camera` component). Another board: copy one of those files, set its pins and point `modelo` to the copy.

The boards come with an OV2640 or OV3660 sensor (the Timer Camera X and the newer XIAOs, OV3660). The recipe does not name the sensor: the component detects it.

## Which master supports it

The master on a **Windows PC** or a **Raspberry Pi** (Linux): it is the same program
([Building the master](../../guias/armar-el-master.en.md)); the Pi hasn't been tested yet. The **ESP32-S3** master doesn't
support cameras and doesn't show the Camera entry.

## What it does

The master takes the captures and runs their schedule. When you add a camera it tests the JPEG before saving it: on a
format error or timeout you correct and retry, without leaving a card behind. The transport is HTTP at `/`, without
HTTPS, RTSP or custom paths.

`GET http://<node-ip>:8080/` returns a JPEG (UXGA, 1600×1200, quality 10). Outside a request, the camera takes no photos (`idle_framerate: 0`).

Coverage with an A° diagonal lens and a 4:3 frame: at a distance `h` from the lens, the frame covers 2·tan(A/2) × 0.8 × h wide by × 0.6 × h high. With the usual 66° lens: ≈ 1.04 × h by 0.78 × h. The node web page works it out for another angle.

## Connections

| From | To | Note |
|---|---|---|
| +5 V and GND of the power supply | 5V and GND pins of the board | the board regulates to 3.3 V |

A board with USB can also be powered through it, with a 5 V charger.

Power as on the other nodes, with 1000 µF between 5V and GND on the board: cable and supply in
[What to buy › Power supplies](../../guias/que-comprar.en.md#power-supplies).

Flash and LEDs: the recipe does not use them.

Internal pins of the AI-Thinker (in `modelos/ai-thinker.yaml`): clock GPIO0, SCCB 26/27, data 5/18/19/21/36/39/34/35, VSYNC 25, HREF 23, PCLK 22, PWDN 32. Those of the other boards, in their file.

## What happens on failure

- **No WiFi:** it starts its own rescue AP, using the password from `fallback_password`.
- **Node down:** there is no photo; nothing else in the system depends on it.

## Flashing

Over USB, with ESPHome: what to install first, in [Installing › No browser](../../guias/instalar.en.md#no-browser-flashing-with-esphome). The AI-Thinker has no USB: it is fitted into the **ESP32-CAM-MB** base, and in the room it goes without the base. The other boards have USB.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Camara/camara.yaml COMn
```

Afterwards, via OTA, replacing `COMn` with the node's IP.

## Purchase

- One of the boards in the table above.
- With the AI-Thinker, the ESP32-CAM-MB programming base (USB).

Prices and availability: pending, not verified.

## Pending

- Mounting height and location according to the coverage above: *(depends on each installation)*.
