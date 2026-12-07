[Español](recorrido-co2.md) · **English**

# How do I add CO₂ to my room?

The Climate sensor measures the CO₂, the Power node opens the solenoid valve in pulses and an independent alarm cuts the gas even if
everything else fails. Before connecting the cylinder: [00 · Safety](../aprender/00-seguridad.en.md) and
[The independent CO₂ alarm](alarma-co2.en.md). The example numbers are for learning how to use it, not a growing
recommendation.

## 1. What you will achieve

The master adds CO₂ in pulses with the lights on, up to the target, and never goes past 2000 ppm.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | Power node: a Waveshare ESP32-S3-ETH-8DI-8RO, which carries the ESP32 and 8 relays: the valve goes on CH7 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and an SHT3x, SHT4x or DHT22 climate sensor | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | CO₂ sensor in the Climate sensor: SCD41, SCD40 or SCD30 over I²C, or MH-Z19 or Senseair S8 over UART, and a 3-pin active buzzer with its own transistor | [CO₂ sensor](que-comprar.en.md#co₂-sensor) |
| 1 | Independent CO₂ alarm, with a fail-safe contact, in series with the valve | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |
| 1 | Normally closed spring-return solenoid valve, NPT thread, without a closing capacitor, on output CH7 | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |
| 1 | CO₂ cylinder with a regulator with a flow meter (L/min) | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |

The rest of the Climate sensor's materials is in its [PINOUT](../Nodos/Clima/PINOUT.en.md).

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | 40 mm PVC tube and 5 V fan, 30×30×10 mm: the tube is the Climate sensor's box | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | 1000 µF capacitor and two-conductor copper cable, 0.5 mm² per conductor, up to the central power supply | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Hose and clamps from the regulator to the valve, and from the valve to the room | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply, for the Power node board | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuses | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician](que-pedirle-al-electricista.en.md) |

**Optional:** a BH1750 light sensor in the Climate sensor, so the CO₂ follows the measured lights
([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the cylinder and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has a CO₂ climate set up, with target 1200 ppm and band 100 ppm.

1. **Predict.** With those numbers, it opens a pulse when the CO₂ drops below 1100 ppm and then waits for it to mix
   before measuring again.
2. In Status, look at the CO₂: it says «Injecting» or «Waiting for it to mix» while it doses.
3. Turn on the «Estoy en el cuarto» shortcut in Status: the CO₂ is held back while it lasts.

## 4. Build it

- The Climate sensor: [Building the Climate sensor](armar-el-clima.en.md).
- The alarm: [The independent CO₂ alarm](alarma-co2.en.md).
- The valve on the Power node: [Building the control panel](armar-el-tablero.en.md).
- The cylinder, the regulator and the hourly cap: [15 · Cylinder, regulator and flow](../aprender/15-garrafa-regulador-caudal.en.md).

## 5. Set it up on the master

1. **The sensor first.** In More → Configure → Devices, confirm the Climate sensor: its CO₂ shows up as one more
   point, for example `clima1/scd4x_62/co2`. Tap **Save device**. Without a CO₂ sensor in the room, the master will not let you assign the valve.
2. On the Power node, the **Valvula CO2** entity (it drives CH7; change it with «Puerto de la válvula CO2») with **Role** «CO₂ valve». **Save device**.
3. In Control → Climate, **Add climate**: **Watches** CO₂, the **Target** (CO₂ uses only the day one), the **Band**, the
   **Measurement source** (the sensor's point) and one output with **Role** «CO₂ valve». In **Advanced**: Minimum pulse s,
   Maximum pulse s and Mixing wait s ([SISTEMA §5.4](../docs/SISTEMA.en.md#54-climate-and-co₂-controllers)).
4. On the Power node, in **Advanced**, «CO2 tope por hora»: the dose ceiling that does not depend on the sensor; factory default 120 s, adjustable from 1 to 3600 s
   ([15](../aprender/15-garrafa-regulador-caudal.en.md)).

## 6. Check that it works

With the cylinder valve **closed**, follow the alarm tests of the commissioning: with the alarm triggered or unplugged
the valve does not open, and with the alarm healthy, it does
([PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md)). Only then open the cylinder valve and watch a cycle: pulse, mixing
wait and the reading going up.

## 7. If it does not work

- **The valve's ON shows disabled.** It says why: no CO₂ sensor, no reading or at the cap. Check in Status that the CO₂
  has a reading ([Building the Climate sensor](armar-el-clima.en.md)).
- **It warns that the CO₂ does not rise with the pulses.** Empty cylinder, closed valve, undersized regulator or a leaky
  room ([15](../aprender/15-garrafa-regulador-caudal.en.md)).

## Keep reading

- [The independent CO₂ alarm](alarma-co2.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
