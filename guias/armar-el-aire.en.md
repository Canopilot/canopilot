[Español](armar-el-aire.md) · **English**

# Assembling the Aire node

The Aire node sends the setpoint to the air conditioner over IR, like a remote control. Inside go:

- an ESP32 WROOM-32 devkit;
- a 940 nm IR LED with an NPN transistor and three resistors;
- at the outlet grille, if you want to measure it, a DS18B20.

It does not open the unit or touch its board, and it has no 220 V and no relays. There is no bench web page
or diagrams yet, and IR does not confirm whether the unit is on. The LED test is done with the tester.

**Before you start:** [02 · Voltage, current and GND](../aprender/02-tension-corriente-gnd.en.md),
[03 · 5 V and 3.3 V](../aprender/03-5v-y-3v3.en.md), [04 · Multimeter](../aprender/04-multimetro.en.md) and
[05 · Soldering](../aprender/05-soldar.en.md).

## 1. Parts list

- ESP32 devkit with a USB cable and a 5 V USB supply (the LED takes its 5 V from there).
- 940 nm IR LED.
- NPN transistor, for example 2N2222.
- ¼ W resistors: 100 Ω, 1 kΩ and 10 kΩ.
- Wire and insulation.
- If you fit the outlet sensor: a DS18B20 and a 4.7 kΩ resistor (or a module that already has it).

Details in the [Aire README › Assembly](../Nodos/Aire/README.en.md#assembly). Tools, in [Tools](herramientas.en.md).

## 2. Where to aim the LED (no tube)

The Aire node has no tube: the LED goes outside the unit, aimed at its IR receiver.

- Start at **1–3 cm** from the receiver window, aim the LED at it and fix it without covering the vents.
- Insulate the LED and transistor connections. No cable goes into the split, inside or to its ground.
- Confirm the LED's orientation and the transistor's legs on the datasheet, not by shape:
  [Aire PINOUT](../Nodos/Aire/PINOUT.en.md#ir-led-with-transistor-factory).

## 3. Assembly stages

Each stage ends with a measured test. **If it does not pass, you do not go on to the next one.** The devkit runs on USB,
and the LED takes its 5 V from that same USB 5 V, never from a GPIO. Connect sensors with the node off: the DS18B20 is
detected only at boot.

**Bench and final build:** first build the LED, the transistor and the resistors with Dupont wires on the breadboard,
and pass the tests. To make it permanent, solder it on perfboard or use a terminal shield. Move it over pin by pin,
one at a time, with the diagram beside you, and repeat the stage's test
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)).

**If a test doesn't pass:** switch off and unplug, check the polarity and every wire against the PINOUT, try another
USB cable and, if it still doesn't pass, open an issue with that stage's photo ([CONTRIBUTING](../CONTRIBUTING.en.md)).

### Stage 1 · The devkit alone, flashed

- **What to do:** on [canopilot.com](https://canopilot.com), Aire card, **Flash**. Plug in the devkit alone, with no
  LED, no transistor and no sensor, tap **Connect**, pick its port and **Install**; at the end you give it the Wi-Fi
  ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)). Without a browser, or to
  change the recipe: [with ESPHome](instalar.en.md#no-browser-flashing-with-esphome).
- **Test:** on the master, **More → Devices** shows `cp-aire` as **New**, with its IP. Open `http://<IP>/` on your
  phone: the node's page shows up, with **Prender** (On), **Apagar** (Off) and **Buscar** (Search).

### Stage 2 · The LED and transistor

- **What to do:** with the node off, build the circuit in
  [PINOUT › IR LED with transistor](../Nodos/Aire/PINOUT.en.md#ir-led-with-transistor-factory): 5 V USB → 100 Ω → LED
  anode; LED cathode → collector; emitter → GND; GPIO25 → 1 kΩ → base; 10 kΩ between base and emitter.
- **Test:** with the node on and at rest, with no setpoint being sent, measure DC with the tester across the two ends of
  the 100 Ω resistor. It should read close to **0 V**, because the transistor is not conducting. If it reads several
  volts, the transistor is conducting: switch off and check the transistor and its orientation.
- **Test that the LED emits:** at `http://<IP>/` tap **Buscar** while you look at the LED through your phone's camera:
  on most phones you see a purple or white light flickering (some rear cameras filter IR: try the front one). Then
  tap **Cancelar** (Cancel). If you see nothing, switch off and check, in this order: the LED reversed, the
  transistor's pins and GPIO25.

### Stage 3 · The DS18B20 (optional)

- **What to do:** with the node off, VDD to 3.3 V, GND to GND, DATA to GPIO26 and a 4.7 kΩ resistor between DATA and
  3.3 V, or a module that already has it. Which pin is which, per your probe's datasheet: the wire colors are no
  guarantee. It goes in the grille ([README › Optional outlet sensor](../Nodos/Aire/README.en.md#optional-outlet-sensor)).
  Without it, the node works the same.
- **Test:** with the node running, at `http://<IP>/` the **Salida del aire** (air outlet) sensor shows the temperature
  and updates every 30 s. Unplug DATA and restart: it has no data.

### Stage 4 · Onboarding in Canopilot and protocol

- **What to do:** follow [README › Add it to Canopilot](../Nodos/Aire/README.en.md#add-it-to-canopilot) to confirm the
  node, assign the Aire role and choose the unit type (cooling, or cooling and heating). Then
  [README › Protocol](../Nodos/Aire/README.en.md#protocol), in **More → Crop → Air conditioner**: under **I know it**, pick the
  protocol if you know it; if not, under **Search**, with the LED aimed, tap **Start the search** and **That one!**
  when the unit responds. Tick **The air conditioner responded to the test** only once you have seen it respond, and
  **Save**.
- **Test:** the unit switches on and off with the master's test actions, and you confirm it on its display and by the
  temperature, not by a beep. Respect the compressor pauses the manufacturer specifies.

## 4. Control photos

One folder per Aire node, with photos named by stage (for example `E2-led-100ohm.jpg`). They help you review later what
the unit and the grille hide.

| Stage | What to photograph |
|---|---|
| 1 | The Aire node's **New** card in More → Devices, where the IP is readable. |
| 2 | The LED with its legs identified, and the 100 Ω, 1 kΩ and 10 kΩ resistors, with their values readable. |
| 3 | The DS18B20 with pin 1 marked, and the DATA and 3.3 V connections, if fitted. |
| 4 | The master's Aire page, with the confirmed unit and the chosen type. |

## Keep reading

- [Aire node README](../Nodos/Aire/README.en.md) and [Aire PINOUT](../Nodos/Aire/PINOUT.en.md).
- [What to buy: Aire over IR](que-comprar.en.md#aire-over-ir).
- [Tools](herramientas.en.md).
- [All guides](README.en.md).
