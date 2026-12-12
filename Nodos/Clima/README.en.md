[Español](README.md) · **English**

# Climate sensor node

**What it lets you do:** see the temperature and humidity at plant height, with alerts on your phone; with the
Power node, control the humidity and the temperature; with a BH1750, let the master know whether the lights are on. A CO₂ measurement with an alarm is compiled.
Walkthroughs: [See the temperature and humidity](../../guias/recorrido-clima-y-avisos.en.md),
[Control the humidity](../../guias/recorrido-humedad.en.md) and [Control the temperature](../../guias/recorrido-temperatura.en.md).

**What you need:** an ESP32-WROOM-32 devkit, an SHT3x or SHT4x climate sensor, a 40 mm PVC tube with a 5 V fan, a
1000 µF capacitor and the 5 V power: the cable to the central power supply or, if it runs on its own, a 5 V phone
charger of 1 A or more over USB. Also, the master. The full list, in
[PINOUT › Materials](PINOUT.en.md#materials);
what to look for in each part, in [What to buy](../../guias/que-comprar.en.md).

ESP32 WROOM-32 (38- or 30-pin devkit, `esp32dev`) that measures the climate at plant height. One firmware for all three Climate sensor nodes: you connect sensors from the catalog, power on the node and it publishes each reading separately. SHT30 and DHT22 together give two temperatures and two humidities; with a BH1750, light as well. Empty ports create no entities. It has no relays and does not drive loads: it only measures (and, with a CO₂ sensor, alerts with a buzzer).

I built it inside a PVC tube that a fan draws air through, and everyone is free to come up with their own: sensor at the bottom, ESP32, fan and BH1750 at the top (see [PINOUT.md](PINOUT.en.md#aspirated-tube)).

Status: **firmware tested on a board with SHT31 (0x44), SHT30 (0x45) and BH1750 (0x5C):** it detects all three, publishes them and onboards itself on the master.

- **Node web page:** [web.html](web.html), interactive pinout, wiring, flashing and bench. It opens by itself, without internet.
- Recipe: [`clima.yaml`](clima.yaml) (this folder), the same for all three. Do not copy it per node.
- Compile: copy [`secrets.example.yaml`](secrets.example.yaml) as `secrets.yaml`, fill it in and run `esphome run clima.yaml` (ESPHome 2026.8.2). The common material it uses (components, packages and general docs) is in `comun/`.
- Pin-by-pin wiring, tube, power draw and cable: [PINOUT.md](PINOUT.en.md). Schematic:
  [diagramas/esquema.png](diagramas/esquema.png).
- PC tests and first bench check: [PRUEBAS.md](PRUEBAS.en.md).
- Why it is built this way: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.en.md) §2 and §3.

## What it measures

| Compatible sensor / family | Data | Connection | Address / port |
|---|---|---|---|
| SHT30/31/35 | temperature and humidity | I²C, 3V3 | 0x44 / 0x45 |
| SHT40/41/45 | temperature and humidity | I²C, 3V3 | 0x44 / 0x45 / 0x46 depending on variant |
| AHT10/20 | temperature and humidity | I²C, 3V3 | 0x38 |
| HTU21D/Si7021/SHT21 | temperature and humidity | I²C, 3V3 | 0x40 |
| BME280 / BMP280 | temperature, humidity and pressure (humidity only on BME280) | I²C, 3V3 | 0x76 / 0x77 |
| BH1750 | light in lux | I²C, 3V3 | 0x23 / 0x5C |
| DHT11/22 (AM2302) | temperature and humidity | 5 V + BSS138 | GPIO4, GPIO16, GPIO17 |
| SCD30 | CO₂, temperature and humidity | I²C, 3V3 | 0x61 |
| SCD40 / SCD41 | CO₂, temperature and humidity | I²C, 3V3 | 0x62 |
| MH-Z19B / MH-Z19C | CO₂ | UART 9600, 5 V | sensor TX → GPIO33 · sensor RX → GPIO32 |
| SenseAir S8 | CO₂ | UART 9600, 5 V | sensor TX → GPIO33 · sensor RX → GPIO32 |
| Active 3-pin buzzer | CO₂ alarm | I/O, 3 pins | GPIO18 |
| Rail divider (always) | `Riel 5V` (5 V rail), every 60 s | 10 kΩ / 10 kΩ from 5 V | GPIO35 |

All I²C sensors go to SDA = GPIO21 and SCL = GPIO22. Families can be mixed; each address supports only one device (for example SHT31 at 0x44 and SHT30 at 0x45). One DHT per port, with no obligation to fill all three. Without the divider, `Riel 5V` is not usable.

C3 pins: see [PINOUT › Other boards](PINOUT.en.md#other-boards).

Out of scope for this version: RS485, I²C multiplexers and analog sensors. A sensor outside the catalog must be added once to the common firmware. A commercial name does not prove that a clone is compatible.

Examples of keys on the master: `clima1/sht3x_45/temp`, `clima1/sht3x_45/rh`, `clima1/dht_1/temp`, `clima1/bh1750_23/lux`, `clima1/bme280_76/pressure`: model or family, address or port, and data.

## How it behaves

- **On startup** it probes the I²C catalog and enables whatever answers. An SHT is validated by its responses and CRC, not just because an address replies. The BH1750 has no identifier: a compatible transaction is checked. AHT and HTU21D are published as a family.
- **Publishes** each channel only after its first finite reading. It does not average or replace values between sensors.
- **Reads** the I²C every 2 s (the BMP280, every 10 s), the CO₂ sensors and the DHTs every 5 s; DHT11 or DHT22 is determined from the frame and its checksum.
- **I²C is detected only at startup:** to add or change a sensor, power off, connect and restart. There is no hot-plugging.
- **CO₂ and buzzer:** compiled. Each CO₂ sensor gives its entity («CO2 clima_scd4x_62», «CO2 clima_scd30_61», «CO2 clima_mhz19_uart» or «CO2 clima_s8_uart»; SCD4x and SCD30 can coexist) and «Alarma CO2» (ON at ≥5000 ppm on any, OFF with all <4000), which sounds the buzzer. «Calibrar CO2» and «Calibracion CO2» come with the CO₂ sensor. The entities appear only if a CO₂ sensor is detected.

## What happens on failures

- **A sensor stops responding:** it publishes `NA` after 15 s (I²C) or 30 s (DHT). It does not keep the last value as if it were current. If it comes back, it updates the same entity.
- **Sensor absent since startup:** the node does not create it again. The master keeps the historical link: the reading expires after 180 s and is left with no data. Remove it from Devices if it is gone for good.
- **Node without power or hung:** all its readings expire on the master after 180 s.
- **Fan stopped:** **there is no alert** (2 wires, no tachometer). The SHT starts measuring the ESP32's heat and it looks like "the room rose 1-2 °C". It is detected by comparing against the other Climate sensor nodes. A sleeve-bearing fan with a vertical shaft running 24/7 lasts 1-2 years.
- **Low rail voltage:** `Riel 5V` shows it, but no built-in alert watches it: you look at it on the node's web page. Below ~4.3 V the devkit regulator stops regulating (see [PINOUT.md](PINOUT.en.md#power-draw)).
- **Two sensors that disagree:** the node publishes both; the salt test (below) tells which one is right.

## Calibrating humidity: the salt test

Recommended when installing the sensors and when two disagree. Airtight jar with fine salt barely dampened (a paste, not water): it stabilizes at **75.3 % RH** between 20 and 25 °C. Sensors inside for 8-12 h; the difference from 75.3 is each one's error. For temperature, SHT sensors barely drift: if two agree within ±0.3 °C, trust them.

## Flashing

**From the browser, without compiling:** at [canopilot.com](https://canopilot.com), Climate sensor card, **Flash**,
with Chrome or Edge on a computer and the board alone over USB; at the end it asks for the WiFi. What
follows is for changing the recipe or flashing without a browser.

It requires the repo's `.venv` with **ESPHome 2026.8.2** ([how to install it](../../guias/instalar.en.md#no-browser-flashing-with-esphome)): the component uses an internal ESPHome interface, and changing the version means repeating the tests.

From the repo folder:

```powershell
# Validate without showing the keys:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 validar

# Compile once for all Climate sensors:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 compilar

# First flash over USB (replace COMn with the board's port):
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 flashear -Dispositivo COMn

# OTA update (node IP or name):
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 flashear -Dispositivo <IP del nodo>

# View the readings:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 logs -Dispositivo COMn
```

Over USB, with the 5 V supply disconnected and **BOOT held down** while connecting: many devkit boards do not enter download mode by themselves (`docs/HARDWARE.md` §1). The following ones, over OTA.

`flashear` loads the existing build: it does not change pins, name or catalog. The network name is `cp-clima-<MAC suffix>`, computed on the ESP32, so one binary serves all WROOM boards (the C3 has its own build). WiFi, OTA and the rescue AP come from `recipes/secrets.yaml` (the `secrets.yaml` in this folder is a generated link, with no copy of the keys). **The binaries carry the installation's credentials: do not publish them or upload them to Git.**

## Onboarding in Canopilot

1. Power on the node and wait for WiFi. In Devices it shows up as **Clima 1** (the second one, **Clima 2**): tap
   **Register the 2 ticked ones** (with more sensors, the number is different).
2. The master adds only the observed signals, including those of sensors added later. It does not assign functions or change control sources.
3. The room decides which signal each controller uses; the others remain as data.

The master needs Climate sensor support: flashing the node does not update the master. With an older master, the entities are linked by hand. If a link uses the names of earlier recipes, remove it and confirm the new signals.

## Pending

- Measure the inside of the tube before cutting: make sure the devkit with its Dupont connectors fits.
- Comparison between sensors: the master handles the primary/backup pair within the same tube (source «Principal con respaldo» («primary with backup»), alert if they differ by too much); between different Climate sensor nodes, by eye in Charts (no alert).
