[Español](README.md) · **English**

<img src="web/icono.svg" width="88" alt="">

# Canopilot

Indoor growing automation with ESP32 and ESPHome. Cheap nodes measure and switch loads; one master per room decides,
using phases, controllers and rules you build from your phone. Everything is local, with no cloud and no recompiling
to change anything.

Designed for indoor growing (cannabis first), and it works just as well for other crops, mushrooms and drying. It does
not sell hardware: each part is bought separately and each node comes with its own guide.

![The master's web page: room status](docs/img/estado.png)

> [!WARNING]
> Canopilot can drive 220 V and a CO₂ valve in a room where people come in. **It is not a safety device.** Before
> connecting anything, read [Safety](#safety).

## What it does

- **Climate:** humidistat, thermostat, VPD and CO₂, with a target and a day and night band for each phase (veg, flower,
  drying, or any you create).
- **Lights:** schedule per phase with dimming and ramp, or a light-sensor reading if a timer runs them.
- **When / If / Do rules**, from your phone. For example: *"60 min before the lights turn on → water zone 1"* or *"the dehumidifier has been at 95 % for 24 h → send an alert"*.
- **Irrigation:** schedule per zone, manual irrigation, queue, priming, drip flow rate, and pump and valve interlocks.
- **Shortcuts:** buttons such as *Estoy en el cuarto* ("I'm in the room"), which cuts CO₂ for 15 min, or *Fumigar* ("Fumigate").
- **Data:** one CSV per day, charts with the target and band, and the history of each action with its cause.
- **Alerts** via Telegram.
- **What you already have:** any ESPHome, Shelly or Tasmota device on the network. With the PC master, also Zigbee through Zigbee2MQTT.
- **If the master goes down:** each of your own nodes keeps repeating what it was doing in the last 48 h, and the CO₂ valve stays closed.

## How it is built

```text
phone ────▶ MASTER   an ESP32-S3 with ESPHome (experimental, not yet tested on a board), or a Windows PC or Raspberry Pi (experimental) kept on
              │      phases · controllers · rules · irrigation · data · Telegram · web
              ├──▶ Canopilot nodes (ESPHome + cp_node): Climate sensor · Power · Irrigation · Aire · Camera (PC master only)
              ├──▶ ESPHome, Shelly and Tasmota already on the network
              └──▶ Zigbee2MQTT (PC master only)
```

The logic (`components/cp_core`) is plain C++17, with no ESPHome dependencies: the same code runs on the ESP32, on the PC and in the tests.

| Node | What it does |
|---|---|
| [Climate sensor](Nodos/Clima/README.en.md) | temperature, humidity, pressure, light and CO₂; optional buzzer; detects only the sensors connected to it |
| [Power node](Nodos/Potencia/README.en.md) | 12 relays, light dimming via PWM and door sensor |
| [Irrigation](Nodos/Riego/README.en.md) | pump, zones and float switches in the solution tank |
| [Aire](Nodos/Aire/README.en.md) | Sends the setpoint to the air conditioner by IR (940 nm LED); no IR receiver |
| [Camera](Nodos/Camara/README.en.md) | ESP32-CAM: photos on request or on a schedule, no video; PC master only |

Each node comes with the recipe ready to flash, the pin-by-pin pinout, the electrical schematic and a bench web page (`web.html`) that opens without internet.

## Project status

- **Beta (0.9):** use it knowing the hardware is not fully verified yet. 1.0 comes out after 15 days of testing
  in a real room with induced faults.
- **Software:** tested on the PC and in CI with more than 900 C++ tests, web tests in a real browser, simulation of the recipes' safety barriers and validation of all recipes with ESPHome.
- **Hardware:** the first installation is being commissioned. The node pins are provisional until measured on the board, and each doc marks with *(unverified)* whatever has not been measured yet.
- **Pinned version:** ESPHome 2026.8.2.

## Try it without hardware

With bash and g++ (on Windows, Git Bash and MinGW-w64):

```bash
bash sim/build.sh
bash sim/vivo.sh
```

Open <http://127.0.0.1:8095/cp/>: it is a simulated room, with sensors, outputs and the climate moving on its own, at 60×.

Without installing anything: the project's landing page (GitHub Pages, built with `node tools/sitio.mjs`) has the same master web app running a simulated room in the browser, with charts that show each cause and its effect.

## Setting up an installation

The main path, to get started:

1. **The master:** an ESP32-S3 (experimental, not yet tested on a board) or an always-on Windows PC or Raspberry Pi (experimental) ([Assembling the master](guias/armar-el-master.en.md)).
2. **A Climate sensor and its readings in Status:** flash it, add it in Devices and check that its temperature and humidity
   show up in Status ([Assembling the Climate sensor](guias/armar-el-clima.en.md)).
3. **Then, an output and a target:** the Power node with one device, for example the dehumidifier
   ([Building the control panel](guias/armar-el-tablero.en.md)), and a climate in Control that drives it with its target
   ([13 · The master's web app](aprender/13-web-del-master.en.md)).

Each step has its walkthrough, with what to buy, how to try it in the simulator and how to check that it works:
[What do you want to achieve?](guias/README.en.md#what-do-you-want-to-achieve). The rest (the CO₂ valve, irrigation, camera) comes later. To flash the nodes from the repo and set up the full installation:

1. Read [HARDWARE.md](docs/HARDWARE.en.md), the reference installation node by node.
2. Copy `recipes/secrets.example.yaml` to `recipes/secrets.yaml` and fill in your WiFi and your keys.
3. Install ESPHome in a `.venv` at the root of the repo, with the version from `requirements.txt`:
   `py -m venv .venv`, then `.venv\Scripts\pip install -r requirements.txt`. On Windows, put the repo in a short path, such as `C:\canopilot`: if it is deep inside other folders, the ESPHome installation fails because of path length.
4. Flash each node with `tools/flash.ps1`; each node's README says how.
5. Choose the master: an [ESP32-S3](recipes/master/README.en.md) (experimental, not yet tested on a board) or
   [a Windows PC](recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc) or
   [a Raspberry Pi](recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi). With the PC or the Pi,
   the web also opens from outside home ([Getting in from outside](guias/entrar-desde-afuera.en.md)).
6. Follow [PUESTA-EN-MARCHA.md](docs/PUESTA-EN-MARCHA.en.md) in order. Each step says what you should see to consider it done.

## Safety

Canopilot is **not a safety device**: an ESP32 can hang, a relay can stick, a sensor can freeze.

- **CO₂:** with CO₂ injection and people entering the room, you need an **independent CO₂ alarm**, with its own sensor and wired in series with the valve, so that it cuts the flow without going through the software. How to wire it and how to test it before connecting the gas cylinder: [PUESTA-EN-MARCHA.md §1.8](docs/PUESTA-EN-MARCHA.en.md). Also: a manual shut-off valve on the cylinder and the hourly cap chosen with the flow shown by the regulator's flow meter.
- **What the software covers:** the master cuts the gas by itself, and reopens it by itself once the problem clears, if CO₂ exceeds the cap, if it rises with the valve closed (stuck valve or leak), if the sensor always repeats the same number, or if it gives readings that jump around senselessly ([SISTEMA §5.4](docs/SISTEMA.en.md)).
- **What it does not cover:** the software does not close a stuck valve; it only tells you to shut the manual valve. A sensor that reads low but still moves cannot be told apart from a healthy one. That is why the independent alarm is not optional.
- **220 V:** the relay terminals carry mains voltage. Wire them with the breakers switched off, in a closed box and with an RCD. Overcurrent is cut by the **breaker**, never by an ESP32.
- **Network:** the master's web page runs over HTTP (Basic auth, user `admin`). A new installation starts with password `canopilot`: change it in Settings. One that already had it disabled stays open. Use it only on your local network; to reach it from outside, use a VPN.

To report a security problem, follow [SECURITY.md](SECURITY.en.md).

## Documentation

| Doc | What it covers |
|---|---|
| [SISTEMA](docs/SISTEMA.en.md) | what Canopilot does and how it behaves |
| [ARQUITECTURA](docs/ARQUITECTURA.en.md) | how it is built and the verified ESPHome pitfalls |
| [API](docs/API.en.md) | the master's HTTP API |
| [ATAJOS](docs/ATAJOS.en.md) | the buttons that force outputs for a while |
| [HARDWARE](docs/HARDWARE.en.md) | the reference installation |
| [PUESTA-EN-MARCHA](docs/PUESTA-EN-MARCHA.en.md) | the commissioning checklist |
| [ZIGBEE](docs/ZIGBEE.en.md) | optional, with the PC master: dongle, Mosquitto, Zigbee2MQTT and onboarding |
| [PLANTILLAS-CICLO](docs/PLANTILLAS-CICLO.en.md) | export and import a grow plan to share it |
| [DESARROLLO](docs/DESARROLLO.en.md) | repo structure, tests, CI and how a version is released |
| [CHANGELOG](CHANGELOG.en.md) | what changed in each version |
| [Aprender](aprender/README.en.md) | all the electronics you need to build the nodes, from zero, with measurable exercises |
| [FAQ](FAQ.en.md) | programming, cost, internet, power cuts, 220 V and CO₂ |
| [Glossary](aprender/glosario.en.md) | every technical word, in one line |
| [Guías](guias/README.en.md) | tools, what to buy, where each sensor goes, mounting, CO₂ alarm and printable checklist |

## Development

```bash
bash tools/test.sh               # cp_core tests (bash and g++)
bash sim/web_test.sh             # web tests (Node 22 and Playwright)
bash sim/recipes/run.sh          # the recipes' safety barriers
bash tools/validar_recetas.sh    # recipes against ESPHome
```

How to propose changes: [CONTRIBUTING.md](CONTRIBUTING.en.md).

## License

Copyright © 2026 cogordium. Released under the [GPL-3.0](LICENSE): you may use, modify and redistribute it, and if you distribute a modified version (for example, one flashed onto a device you sell), you must publish its source under the same license. The tests and the simulator include ArduinoJson and cpp-httplib, under the MIT license ([third_party/](third_party/README.md)).

## In English

Canopilot is a local-first grow-room controller built on ESP32 and ESPHome. Cheap nodes measure and switch loads; a
master per room (an ESP32-S3, or an always-on Windows PC or Raspberry Pi) runs grow phases, climate and CO₂ controllers,
When/If/Do rules, irrigation, CSV logging and Telegram alerts, all configured from a phone without recompiling. It
also drives existing ESPHome, Shelly and Tasmota devices, and Zigbee through Zigbee2MQTT.

The master's web app comes in Spanish and English (Settings › Appearance › Language); every doc has its English version, linked at the top. Try it without hardware with `bash sim/build.sh` and `bash sim/vivo.sh`, then
open <http://127.0.0.1:8095/cp/>. **It is not a safety device:** CO₂ injection needs an independent CO₂ alarm wired in
series with the valve (see [Seguridad](#safety)).
