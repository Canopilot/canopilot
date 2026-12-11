[Español](recorrido-co2.md) · **English**

# How do I add CO₂ to my room?

The Climate sensor measures the CO₂ and the Power node opens the solenoid valve in pulses. An independent alarm is
recommended: it is the only thing that cuts the valve if the software fails or the relay sticks, and it sounds on its
own sensor if the valve sticks open. Before connecting the cylinder: [00 · Safety](../aprender/00-seguridad.en.md) and
[The independent CO₂ alarm](alarma-co2.en.md). The example numbers are for learning how to use it, not a growing
recommendation.

## 1. What you will achieve

The master adds CO₂ in pulses with the lights on, up to the target, and never goes past 2000 ppm.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | The Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one: it carries the ESP32 and 8 relays; the valve goes on CH7 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and an SHT3x, SHT4x or DHT22 climate sensor | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | CO₂ sensor in the Climate sensor: SCD41, SCD40 or SCD30 over I²C, or MH-Z19 or Senseair S8 over UART, and a 3-pin active buzzer with its own transistor | [CO₂ sensor](que-comprar.en.md#co₂-sensor) |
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
| 1 | 12 or 24 V, 1 A or more power supply for the Power node (it accepts 7 to 36 V): separate, on its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Network cable from the Power node to the router: the Waveshare goes by cable, not by WiFi | [Boards](que-comprar.en.md#boards) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuses | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician](que-pedirle-al-electricista.en.md) |

**Optional:** the independent CO₂ alarm, recommended, with a fail-safe contact in series with the valve
([Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door)); and a BH1750 light sensor in the Climate
sensor, so the CO₂ follows the measured lights ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the cylinder and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has a CO₂ climate set up, with target 1200 ppm and band 100 ppm.

1. **Predict.** With those numbers, it opens a pulse when the CO₂ drops below 1150 ppm (the target minus half the band)
   and then waits for it to mix before measuring again.
2. In Status, look at the CO₂: it says «Injecting» or «Waiting for it to mix» while it doses.
3. Tap the «Estoy en la sala» shortcut in Status and then **Start**: the CO₂ is held back while it lasts.

## 4. Build it

- The Climate sensor: [Building the Climate sensor](armar-el-clima.en.md).
- The alarm, if you have one: [The independent CO₂ alarm](alarma-co2.en.md).
- The valve on the Power node: [Building the control panel](armar-el-tablero.en.md).
- The cylinder, the regulator and the hourly cap: [15 · Cylinder, regulator and flow](../aprender/15-garrafa-regulador-caudal.en.md).
- The gas, in this order: cylinder › regulator › valve › hose to the room. How the NPT-thread valve joins the hose:
  [15 › Core theory](../aprender/15-garrafa-regulador-caudal.en.md#core-theory).
- Flash the Climate sensor and the Power node from canopilot.com ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser));
  without a browser, [with ESPHome](instalar.en.md#no-browser-flashing-with-esphome). Try the Climate sensor on the
  bench with Dupont cables; for the room, solder, or use a screw-terminal shield or Wago type connectors ([Installing Canopilot §6](instalar.en.md#6-take-it-to-the-room)).

## 5. Set it up on the master

1. **The sensor first.** In More → Devices, the Climate sensor shows up as **New**, with its CO₂ as one more signal,
   for example `clima1/scd4x_62/co2`. Tap **Register the 3 ticked ones** (temperature, humidity and CO₂). Without a
   CO₂ sensor in the room, the master will not let you assign the valve.
2. On the Power node, tap **Add**. Then, on its card, **Configure outputs**: on Output 7 (CH7) choose «CO₂ valve» in
   **Function**, tap **Review and save** and then **Save outputs**.
3. In Control → Climate, **Add climate**: **Watches** CO₂, the **Target** (CO₂ uses only the day one), the **Total
   band**, the **Measurement source** (the sensor's point) and one output with **Function** «CO₂ valve». In
   **Advanced**: Minimum pulse s, Maximum pulse s and Mixing wait s
   ([SISTEMA §5.4](../docs/SISTEMA.en.md#54-climate-and-co₂-controllers)). Leave the card's switch on
   (**Enable climate**) and tap **Save changes**.
4. In More → Devices, in the Power node's card › **Edit device** › **Advanced**, «CO2 tope por hora»: the dose ceiling that does not depend on the sensor; factory default 120 s, adjustable from 1 to 3600 s
   ([15](../aprender/15-garrafa-regulador-caudal.en.md)).

## 6. Check that it works

Before the cylinder, with the valve wired and **without gas**: in Status, turn the valve on by hand (ON: it asks how many seconds, leave 60 and tap **OK**; the node cuts it off by itself after 30 s) and measure with the
multimeter at the valve's terminals (if it is 220 V, the electrician takes that measurement and you listen for the solenoid's click). Without
an alarm, with ON there is voltage and the valve opens. If you have an alarm, the three tests
([PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md)):

- Alarm plugged in and quiet: there is voltage and the valve opens. If it does not open, the test is not valid.
- Alarm triggered, with its test button: no voltage, it does not open.
- Alarm unplugged: no voltage, it does not open.

If any of them does not give what it says, the cylinder stays disconnected. Only then connect the cylinder, open its
valve and watch a cycle: pulse, mixing wait and the reading going up.

## 7. If it does not work

- **The valve's ON shows disabled.** It says why: no CO₂ sensor, no reading or at the cap. Check in Status that the CO₂
  has a reading ([Building the Climate sensor](armar-el-clima.en.md)).
- **It does not inject and Status says «extractor prendido, sin CO₂» (exhaust fan on, no CO₂).** With an exhaust fan assigned, the CO₂ does not inject while
  it runs, and the fan has to show as off and up to date on the master. With no exhaust fan assigned, none is needed.
- **It warns that the CO₂ does not rise with the pulses.** Empty cylinder, closed valve, undersized regulator or a leaky
  room ([15](../aprender/15-garrafa-regulador-caudal.en.md)).

## Keep reading

- [The independent CO₂ alarm](alarma-co2.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
