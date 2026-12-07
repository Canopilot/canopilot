[Español](armar-el-clima.md) · **English**

# Assembling the Climate sensor

The Climate sensor measures the climate at plant height. Inside go:

- an ESP32 WROOM-32 devkit;
- the sensors you get, from the catalog: there is no minimum combination;
- the 5 V rail divider;
- in the reference build, a tube pulled by a cooler.

It has no relays and no 220 V: it only measures. The three Climate sensors run the same firmware, so this guide repeats identically for each one. The bench test is already in [PRUEBAS › First test with a board](../Nodos/Clima/PRUEBAS.en.md): here the work is put in order and the test is sent there.

**Before you start:** [02 · Voltage, current and GND](../aprender/02-tension-corriente-gnd.en.md),
[03 · 5 V and 3.3 V](../aprender/03-5v-y-3v3.en.md), [05 · Soldering](../aprender/05-soldar.en.md) and
[08 · Buses](../aprender/08-buses.en.md).

## 1. Parts list

They are in the [PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials), which travels with the node's folder. The tools are in [Tools](herramientas.en.md).

## 2. The tube

![The suction tube: SHT at the bottom, ESP32, cooler on top as a cap and BH1750 outside](img/clima-tubo.svg)

This is the build of the reference installation: each one is free to design their own, as long as the sensor stays
first in the air path and the ESP32's heat comes after. The order, the measurements and the reasoning: [PINOUT › Suction tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube). **Measure the devkit before cutting:** with Dupont connectors it fits just barely. Where the tube goes in the room: [Where each sensor goes](donde-va-cada-sensor.en.md#climate-climate-sensor).

## 3. Assembly stages

Each stage ends with a measured test. **If it doesn't pass, you don't move on to the next one.** Up to stage 6, the
devkit runs from USB, without the central supply: USB and the supply are never on at the same time
([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). The sensors are always connected with the node off: I²C is only
detected at startup.

### Stage 1 · The devkit alone, flashed

- **What to do:** flash `clima.yaml` over USB, with **BOOT held down** while it connects
  ([README › Flashing](../Nodos/Clima/README.en.md#flashing)). With nothing connected.
- **Test:** the node's web page responds and shows no temperature, humidity or light sensors that don't exist
  ([PRUEBAS](../Nodos/Clima/PRUEBAS.en.md), step 2).

### Stage 2 · The capacitor and the rail divider

- **What to do** ([PINOUT › Power](../Nodos/Clima/PINOUT.en.md#power-supply)):
  - the 1000 µF capacitor between VIN and GND, respecting polarity;
  - one 10 kΩ from VIN to GPIO35 and another from GPIO35 to GND. Never GPIO35 directly to the rail.
- **Test:** with the node on USB, `Riel 5V` (5 V rail) on the node's web page gives a value close to the multimeter
  reading between VIN and GND.
  Close, not equal: the reading that counts is the multimeter's ([02](../aprender/02-tension-corriente-gnd.en.md)).

### Stage 3 · The I²C sensors

- **What to do** ([PINOUT › I²C](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3),
  [08 · Buses](../aprender/08-buses.en.md)):
  - VCC to 3V3, even if the module says it accepts 5 V; GND to GND;
  - SDA to GPIO21 and SCL to GPIO22, all in parallel;
  - a different address per sensor: two SHT3x, one with ADDR to GND (0x44) and the other with ADDR to 3V3 (0x45);
  - 4.7 kΩ pull-ups, only if no module includes them.
- **Test:** on power-up each sensor appears, with its address and its own values
  ([PRUEBAS](../Nodos/Clima/PRUEBAS.en.md), step 5). Cover the BH1750: low light or zero is a reading, not a missing
  sensor.

### Stage 4 · The DHTs through the BSS138 (if you fit them)

- **What to do** ([PINOUT › DHT](../Nodos/Clima/PINOUT.en.md#dht--5-v-with-bss138)):
  - the BSS138 with LV to 3V3, HV to 5 V and its GNDs to GND;
  - LV1, LV2 and LV3 to GPIO4, GPIO16 and GPIO17; HV1, HV2 and HV3 to the DATA of each DHT;
  - VCC of each DHT to 5 V. A four-pin DHT, with the grille facing you and the pins down: 1 VCC, 2 DATA, 3 NC,
    4 GND. A three-pin one, following its silkscreen.
- **Test:** each DHT appears as its own pair of temperature and humidity. On the DATA line at the ESP32 side, the
  multimeter reads a high of 3.3 V, **never 5 V** ([PRUEBAS](../Nodos/Clima/PRUEBAS.en.md), step 3). This part has not yet
  been tested on the bench: if it doesn't pass, open an issue in the repo ([CONTRIBUTING](../CONTRIBUTING.en.md)).

### Stage 5 · The tube and the cooler

- **What to do:** mount everything in the tube, as in the [PINOUT › Suction tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube). The cooler, red to 5 V and black to GND. Labeled connectors and strain relief ([PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **Test:** with the node powered, the cooler spins and air enters from below: a paper strip held at the bottom opening
  gets pulled inward (this guide's criterion). The SHT hangs without touching the board. The cooler has no alert if it stops:
  today it shows up as a Climate sensor that reads 1-2 °C higher than the others ([README](../Nodos/Clima/README.en.md#what-happens-on-failures)).

### Stage 6 · The central supply

- **What to do:** unplug the USB. The supply cable to VIN (+5 V) and GND, 0.5 mm² per pole
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- **Test:** with WiFi active and the cooler running, measure between VIN and GND **at the node**. With the supply at
  5.1-5.2 V it must read 4.8 V or more (the criterion in [Assembling the panel](armar-el-tablero.en.md)). Then step 9 of
  [PRUEBAS](../Nodos/Clima/PRUEBAS.en.md): WiFi reconnection, rescue AP and an OTA.

### Stage 7 · Onboarding in Canopilot

- **What to do:** in Devices, confirm `cp-clima-...` and give it a room and a short name, for example `clima1`. The master
  adds the signals on its own; the primary source is chosen in Control › Climate
  ([README › Onboarding](../Nodos/Clima/README.en.md#onboarding-in-canopilot), [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md)).
- **Test:**
  - Unplug one sensor's cable: the reading changes to «—» with «Sin lectura» (No reading), and the alert arrives
    ([PUESTA §4](../docs/PUESTA-EN-MARCHA.en.md)).
  - Before trusting the humidity, the salt test
    ([README](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test)).

### Stage 8 · CO2 and buzzer (if you fit them)

- **What to do** ([PINOUT](../Nodos/Clima/PINOUT.en.md)); several can go at once (only one over UART), and the recommended one is the SCD41:
  - SCD30, SCD40 or SCD41 over I²C, on the same bus as the others (SDA to GPIO21, SCL to GPIO22; 0x61 for the SCD30, 0x62 for the SCD4x). It goes in the tube, after the SHT: if the tube is already closed, open it;
  - MH-Z19B/C or SenseAir S8 over UART at 9600: powered at 5 V from VIN, the sensor's TX to GPIO33 and the sensor's RX to GPIO32. Measure the TX with the multimeter before connecting it: never 5 V on a GPIO;
  - the 3-pin active buzzer: VCC per the module's datasheet, GND to GND, I/O to GPIO18. The module has its own transistor;
  - if the devkit is an ESP32-C3: I²C on 6 and 7, TX to GPIO1, RX to GPIO0 and buzzer on GPIO20.
- **The valve:** it is not on this node. It is the CH7 relay of the [Power node](../Nodos/Potencia/README.en.md), with an hourly cap of 120 s by default (adjustable from 1 to 3600 s). It goes in [Building the control panel](armar-el-tablero.en.md) and in [CO₂ walkthrough](recorrido-co2.en.md).
- **Test:**
  - On Canopilot, «CO2 clima_scd4x_62» appears (or `scd30_61`, `mhz19_uart` or `s8_uart`, depending on the sensor), with the value in ppm.
  - «Calibrar CO2» at open air, with the sensor still and the node running ([README](../Nodos/Clima/README.en.md)).
  - «Alarma CO2» sounds from 5000 ppm and stops below 4000 ppm ([CO₂ alarm](alarma-co2.en.md)).

## 4. Control photos

One folder per Climate sensor, with the photos named by stage (for example `E3-sht-addr.jpg`). They are for reviewing later
what the closed tube no longer lets you see.

| Stage | What to photograph |
|---|---|
| 1 | The screen with the flashing log, where the IP can be read. |
| 2 | The capacitor, showing its polarity. The two divider resistors and GPIO35. |
| 3 | Each sensor, on the silkscreen side: VCC, SDA, SCL and how ADDR ended up. |
| 4 | The BSS138 with LV and HV in view. Each DHT with its pin 1 marked. |
| 5 | The tube open before closing it: the SHT hanging, the ESP32 and the cooler. The BH1750 outside. The labeled connectors. |
| 6 | The multimeter on VIN with WiFi active, with the number readable. |

## Keep reading

- [PRUEBAS of Climate sensor](../Nodos/Clima/PRUEBAS.en.md): the full bench test.
- [PINOUT of Climate sensor](../Nodos/Clima/PINOUT.en.md) and [README of Climate sensor](../Nodos/Clima/README.en.md).
- [Where each sensor goes](donde-va-cada-sensor.en.md).
- [Mounting in a humid room](montaje-cuarto-humedo.en.md).
- [All guides](README.en.md).
