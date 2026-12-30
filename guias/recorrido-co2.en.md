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
| 1 | The Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one: it carries the ESP32 and 8 relays; the valve goes on one of its outputs | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and an SHT3x, SHT4x or DHT22 climate sensor | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | CO₂ sensor in the Climate sensor: SCD41, SCD40 or SCD30 over I²C, or MH-Z19 or Senseair S8 over UART, and a 3-pin active buzzer with its own transistor | [CO₂ sensor](que-comprar.en.md#co₂-sensor) |
| 1 | Normally closed spring-return solenoid valve, NPT thread, without a closing capacitor, on a free output of the Power node | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |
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
| 1 | Optional, with the 8DI-8RO: network cable from the Power node to the router; without it, it goes by WiFi, with its antenna | [Boards](que-comprar.en.md#boards) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuses | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician for](que-pedirle-al-electricista.en.md) |

**Optional:** the independent CO₂ alarm, recommended, with a fail-safe contact in series with the valve
([Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door)); and a BH1750 light sensor in the Climate
sensor, so the CO₂ follows the measured lights ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the cylinder and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has a CO₂ climate set up, with target 1200 ppm and band 100 ppm.

1. **Predict.** With those numbers, it opens a pulse when the CO₂ drops below 1150 ppm (the target minus half the band)
   and then waits for it to mix before measuring again.
2. In Status, look at the CO₂: it says «Injecting» or «Mixing» while it doses.
3. Tap the «Estoy en la sala» shortcut in Status and then **Start**: the CO₂ is held back while it lasts.

## 4. Build it

- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md).
- The alarm, if you have one: [The independent CO₂ alarm](alarma-co2.en.md).
- The valve on the Power node: [Assembling the control panel](armar-el-tablero.en.md).
- The cylinder, the regulator and the hourly cap: [15 · Gas cylinder, regulator and flow rate](../aprender/15-garrafa-regulador-caudal.en.md).
- The gas, in this order: cylinder › regulator › valve › hose to the room. How the NPT-thread valve joins the hose:
  [15 › Core theory](../aprender/15-garrafa-regulador-caudal.en.md#core-theory).
- Flash the Climate sensor ([Installing §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)) and the Power node from its card on the website.

## 5. Set it up on the master

1. **The sensor first.** In More → Devices, the Climate sensor shows up as **New**, with its CO₂ as one more signal,
   for example `clima1/scd4x_62/co2`. Tap **Register the 3 ticked ones** (with one SHT and one SCD: temperature, humidity and CO₂; with more sensors, the number is different). Without a
   CO₂ sensor in the room, the master will not let you assign the valve.
2. On the Power node's card, **Configure outputs** (if it was **New**, it is onboarded with [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego)): on the output where you wired the valve choose «CO₂ valve» in
   **Function**. In **Review and save** appears «I confirm the CO₂ valve is connected to …»: tick it, because without that tick **Save outputs** stays disabled. The valve
   goes on the port you choose in «Puerto de la válvula CO2»: the master asks the node for it.
3. In Control → Climate, **Add climate**: **Watches** CO₂, the **Target** (CO₂ uses only the day one), the **Total
   band**, the **Measurement source** (the sensor's point) and one output with **Function** «CO₂ valve». In
   **Advanced**: Minimum pulse s, Maximum pulse s and Mixing wait s
   ([SISTEMA §5.4](../docs/SISTEMA.en.md#54-climate-and-co₂-controllers)). Leave the card's switch on
   (**Automatic**) and tap **Save changes**.
4. In More → Devices, in the Power node's card › **Edit device** › **Advanced**, «CO2 tope por hora»: the dose ceiling that does not depend on the sensor, worked out from your flow rate
   ([15 › Practice](../aprender/15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap)).
5. **Let the door cut the gas** (optional, with a door sensor on the Power node): in More → Devices, in the Power node's card ›
   **Edit device**, on the Door signal, tick «Cut the CO₂ while the door is open». It comes off. With it ticked, the node closes the
   valve as soon as the door opens.
6. **How much gas is left** (optional): in More → Settings, under Alerts, enter «CO₂ regulator flow (L/min)». Then, in Control, open **CO₂
   gas**, enter the tube's content in kg and tap **Log new tube**. It shows what was used today, what was spent since you fitted it and
   how many days are left at that rate. Without the flow it only shows valve time. It only counts: it does not move any equipment.

## 6. Check that it works

Before the cylinder, with the valve wired and **without gas**: in Status, turn the valve on by hand (ON: it asks how
many seconds, leave 60 and tap **OK**; the node cuts it off by itself after 30 s). Without an alarm, the valve opens:
you hear the solenoid click. With an alarm, its three tests, in
[The CO₂ alarm › How to test it](alarma-co2.en.md#how-to-test-it). If any one fails, the cylinder stays disconnected.
Only then connect the cylinder, open its
valve and watch a cycle: pulse, mixing wait and the reading going up.

## 7. If it does not work

- **The valve's ON shows disabled.** It says why: no CO₂ sensor, no reading or at the cap. Check in Status that the CO₂
  has a reading ([Assembling the Climate sensor](armar-el-clima.en.md)).
- **It does not inject and Status says «extractor prendido, sin CO₂» (exhaust fan on, no CO₂).** With an exhaust fan assigned, the CO₂ does not inject while
  it runs, and the fan has to show as off and up to date on the master. With no exhaust fan assigned, none is needed.
- **It warns that the CO₂ does not rise with the pulses.** Empty cylinder, closed valve, undersized regulator or a leaky
  room ([15](../aprender/15-garrafa-regulador-caudal.en.md)).

## Keep reading

- [How do I see the room with a camera?](recorrido-camara.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
