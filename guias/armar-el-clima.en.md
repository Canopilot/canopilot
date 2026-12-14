[Español](armar-el-clima.md) · **English**

# Assembling the Climate sensor

The Climate sensor measures the climate at plant height. Inside go:

- an ESP32-WROOM-32 devkit, or an ESP32-C3 SuperMini (its pins are marked «C3» in each stage; in the reference installation it was ruled out because of its antenna: −62 dBm against −33 dBm for a PCB antenna in the same spot);
- the sensors you get, from the catalog: there is no minimum combination;
- the 5 V rail divider;
- in the reference build, a tube pulled by a cooler.

It has no relays and no 220 V: it only measures. The three Climate sensors run the same firmware, so this guide repeats identically for each one. The bench test is already in [PRUEBAS › First test with a board](../Nodos/Clima/PRUEBAS.en.md): here the work is put in order and the test is sent there.

**Before you start:** [02 · Voltage, current and common GND](../aprender/02-tension-corriente-gnd.en.md),
[03 · 5 V and 3.3 V](../aprender/03-5v-y-3v3.en.md), [05 · Soldering](../aprender/05-soldar.en.md),
[04 · Multimeter](../aprender/04-multimetro.en.md) and [08 · Buses: I²C, DHT and UART](../aprender/08-buses.en.md).

**Minimum path:** one Climate sensor with an SHT3x on the bench, on USB: Stage 1, Stage 3 (only VCC, GND, SDA and
SCL) and Stage 7. Stages 2, 5 and 6 are for when you take it to the room, with a phone charger or with the central supply; 4 and 8,
only if you have DHTs or CO₂.

## 1. Parts list

They are in the [PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials), which travels with the node's folder. The tools are in [Minimal tools](herramientas.en.md).

## 2. The tube

![The aspirated tube: SHT at the bottom, SCD, ESP32, cooler inside the top opening and BH1750 outside](img/clima-tubo.en.svg)

This is the build of the reference installation: each one is free to design their own, as long as the sensor stays
first in the air path and the ESP32's heat comes after. The order, the measurements and the reasoning: [PINOUT › Aspirated tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube). **Before cutting:** 34-36 mm are left inside.
Lay everything out in a row on the bench, in the order of the drawing and with the SHT hanging 3-5 cm below the board,
and measure the total length and the width of the devkit with its wires. Secure the devkit so the cooler's vibration
doesn't move it, for example with a cable tie to a piece of perfboard that fits snugly. Where the tube goes in the room: [Where each sensor goes](donde-va-cada-sensor.en.md#climate-sensor).

## 3. Assembly stages

Each stage ends with a measured test. **If it doesn't pass, you don't move on to the next one**
([what to do](../aprender/14-unir-cables.en.md#if-a-test-does-not-pass)). First on the bench, with Dupont wires on the
breadboard; for the room, on perfboard or on a terminal shield
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)). Up to
stage 6, the devkit runs from USB, without the central supply: USB and the supply are never on at the same time
([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). To add or change a sensor, power the node off: I²C is only
detected at startup.

### Stage 1 · The devkit alone, flashed

- **What to do:** flash the Climate sensor with the board alone, with no sensors. Steps and what to do if it doesn't
  connect: [Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser). Without a browser,
  or to change the recipe: [with ESPHome](instalar.en.md#no-browser-flashing-with-esphome). What the port, BOOT and
  the log are: [10 · Flashing and reading logs](../aprender/10-grabar-y-logs.en.md).
- **Test:** it ends with «Device connected to the network!» and, on the master, **More → Devices** shows
  `cp-clima-…` as **New**.

### Stage 2 · The capacitor and the rail divider

- **What to do** ([PINOUT › Power](../Nodos/Clima/PINOUT.en.md#power-supply)):
  - the 1000 µF capacitor between VIN and GND, respecting polarity;
  - one 10 kΩ from VIN to GPIO35 and another from GPIO35 to GND. Never GPIO35 directly to the rail;
  - C3: the pin is GPIO3 and the divider changes, one 15 kΩ from VIN to GPIO3 and one 10 kΩ from GPIO3 to GND (at 5 V
    the pin sits at 2.0 V: the C3's ADC saturates near 2.5 V).
- **Test:** with the node on USB, `Riel 5V` (5 V rail) on the node's web page gives a value close to the multimeter
  reading between VIN and GND.
  Close, not equal: the reading that counts is the multimeter's ([02](../aprender/02-tension-corriente-gnd.en.md)).

### Stage 3 · The I²C sensors

- **What to do** ([PINOUT › I²C](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3),
  [08 · Buses: I²C, DHT and UART](../aprender/08-buses.en.md)):
  - VCC to 3V3, even if the module says it accepts 5 V; GND to GND;
  - SDA to GPIO21 and SCL to GPIO22 (C3: SDA to GPIO6 and SCL to GPIO7), all in parallel;
  - a different address per sensor: two SHT3x, one with ADDR to GND (0x44) and the other with ADDR to 3V3 (0x45);
  - 4.7 kΩ pull-ups, only if no module includes them.
- **Test:** on power-up each sensor appears, with its address and its own values
  ([PRUEBAS](../Nodos/Clima/PRUEBAS.en.md), step 5). Cover the BH1750: low light or zero is a reading, not a missing
  sensor.

### Stage 4 · The DHTs through the BSS138 (if you fit them)

- **What to do** ([PINOUT › DHT](../Nodos/Clima/PINOUT.en.md#dht--5-v-with-bss138)):
  - the BSS138 with LV to 3V3, HV to 5 V and its GNDs to GND;
  - LV1, LV2 and LV3 to GPIO4, GPIO16 and GPIO17 (C3: GPIO4, GPIO5 and GPIO10); HV1, HV2 and HV3 to the DATA of each DHT;
  - VCC of each DHT to 5 V. A four-pin DHT, with the grille facing you and the pins down: 1 VCC, 2 DATA, 3 NC,
    4 GND. A three-pin one, following its silkscreen.
- **Test:** each DHT appears as its own pair of temperature and humidity. On the DATA line at the ESP32 side, the
  multimeter reads a high of 3.3 V, **never 5 V** ([PRUEBAS](../Nodos/Clima/PRUEBAS.en.md), step 3).

### Stage 5 · The tube and the cooler

- **What to do:** mount everything in the tube, as in the [PINOUT › Aspirated tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube). The cooler, red to 5 V and black to GND. Labeled connectors and strain relief ([PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)). If an SCD goes in, the tube stays open until Stage 8: it goes after the SHT.
- **Test:** with the node powered, the cooler spins and air enters from below: a paper strip held at the bottom opening
  gets pulled inward (this guide's criterion). The SHT hangs without touching the board. The cooler has no alert if it stops:
  today it shows up as a Climate sensor that reads 1-2 °C higher than the others ([README](../Nodos/Clima/README.en.md#what-happens-on-failures)).

### Stage 6 · Power in the room

Two ways, one per node: **USB and the central supply are never on at the same time**
([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

- **What to do:**
  - **with a phone charger,** if the Climate sensor runs on its own: one of 5 V and 1 A or more, with its USB cable to
    the devkit, no wire to VIN;
  - **with the central supply:** unplug the USB. A wire from the supply to the node's terminal block
    ([which cable](que-comprar.en.md#power-supplies)), which goes to VIN (+5 V) and GND.
- **Test:** with WiFi active and the cooler running, measure between VIN and GND **at the node**.
  - With the central supply at 5.1-5.2 V it must read 4.8 V or more (the criterion in
    [Assembling the control panel](armar-el-tablero.en.md)).
  - With the charger, it must stay comfortably above 4.3 V, where the devkit's regulator stops regulating.
  - `Riel 5V` on the node's web page measures what is on VIN. On USB it can read a little under 5 V; how much is
    normal has not been measured. No built-in alert watches it: if you change the charger or the cable, look at it again.

### Stage 7 · Onboarding in Canopilot

- **What to do:** in **More → Devices**, tap **Clima 1** (the second Climate sensor, **Clima 2**) and
  **Register the 2 ticked ones** (with more sensors, the number is different). The master
  adds the signals on its own; the primary source is chosen in Control › Climate
  ([README › Onboarding](../Nodos/Clima/README.en.md#onboarding-in-canopilot), [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).
- **Test:**
  - Power the node off, unplug one sensor's cable and power it on again: the reading changes to «—» with «Sin lectura» (No reading) and, after 10 minutes, the
    alert «Clima 1 · Temperatura sin lectura hace 10 min» arrives on Telegram (set it up in [Installing › 4](instalar.en.md#4-connect-the-sensor-and-add-it-on-the-master)). Reconnect it with the node off.
  - The salt test ([README](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test)) takes 8 to 12 h and isn't
    needed to get started. The sensor goes in the jar: if the tube is closed, open it. If it reads 78.6 % and the
    reference is 75.3 %, in **More → Devices**, Climate card › **Edit device**, enter −3.3 (75.3 − 78.6) in **Correction** for the
    humidity and **Save device**.

### Stage 8 · CO₂ and buzzer (if you fit them)

CO₂ and the buzzer are in the firmware, but haven't been tested on the bench yet.

- **What to do** ([PINOUT](../Nodos/Clima/PINOUT.en.md)); several can go at once (only one over UART), and the recommended one is the SCD41:
  - SCD30, SCD40 or SCD41 over I²C, on the same bus as the others (SDA to GPIO21, SCL to GPIO22, on the C3 GPIO6 and GPIO7; 0x61 for the SCD30, 0x62 for the SCD4x). It goes in the tube, after the SHT: if the tube is already closed, open it;
  - MH-Z19B/C or SenseAir S8 over UART at 9600: powered at 5 V from VIN, the sensor's TX to GPIO33 and the sensor's RX to GPIO32. Measure the TX with the multimeter before connecting it: never 5 V on a GPIO;
  - the 3-pin active buzzer, high-trigger (sounds with the I/O high): VCC per the module's datasheet, GND to GND, I/O to GPIO18 (C3: GPIO20). The module has its own transistor;
  - if the board is an ESP32-C3, the CO₂ sensor's TX goes to GPIO1 and its RX to GPIO0.
- **Test:**
  - On Canopilot, «CO2 clima_scd4x_62» appears (or `scd30_61`, `mhz19_uart` or `s8_uart`, depending on the sensor), with the value in ppm.
  - Calibrate: take the Climate sensor outside (or air the room out thoroughly) and wait for the reading to stay steady
    for 3 minutes (20 with an MH-Z19). In **More → Devices**, Climate card › **Edit device** › **Advanced**, tap **Calibrar CO2** and answer
    **Yes**. After 90 s the reading sits at ~400 ppm and «Calibracion CO2» gives the verdict; if not, the node rejected it: the reading has to be between 350 and
    550 ppm.
  - Alarm: breathe out 3 or 4 times over the sensor. When the reading reaches 5000 ppm, «Alarma CO2» turns on and the
    buzzer sounds; once you step away and it drops below 4000 ppm, it goes quiet ([CO₂ alarm](alarma-co2.en.md)).

## 4. Control photos

One folder per Climate sensor, with the photos named by stage (for example `E3-sht-addr.jpg`). They are for reviewing later
what the closed tube no longer lets you see.

| Stage | What to photograph |
|---|---|
| 1 | The Climate sensor's **New** card in More → Devices. |
| 2 | The capacitor, showing its polarity. The two divider resistors and GPIO35. |
| 3 | Each sensor, on the silkscreen side: VCC, SDA, SCL and how ADDR ended up. |
| 4 | The BSS138 with LV and HV in view. Each DHT with its pin 1 marked. |
| 5 | The tube open before closing it: the SHT hanging, the ESP32 and the cooler. The BH1750 outside. The labeled connectors. |
| 6 | The multimeter on VIN with WiFi active, with the number readable. |

## Keep reading

- [How do I see the temperature and humidity, and get alerts?](recorrido-clima-y-avisos.en.md): the master and Telegram.
- [Mounting in a humid room](montaje-sala-humeda.en.md).
- [All guides](README.en.md).
