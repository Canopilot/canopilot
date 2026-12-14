[Español](armar-el-aire.md) · **English**

# Assembling the Air node

The Air node sends the setpoint to the air conditioner over IR, like a remote control. Inside go:

- an ESP32-WROOM-32 devkit;
- a 940 nm IR LED with an NPN transistor and three resistors;
- at the outlet grille, if you want to measure it, a DS18B20.

It does not open the unit or touch its board, and it has no 220 V and no relays. There is no bench web page
yet, and IR does not confirm whether the unit is on. The LED test is done with the multimeter.

**Before you start:** [02 · Voltage, current and common GND](../aprender/02-tension-corriente-gnd.en.md),
[03 · 5 V and 3.3 V](../aprender/03-5v-y-3v3.en.md), [04 · Multimeter](../aprender/04-multimetro.en.md) and
[05 · Soldering](../aprender/05-soldar.en.md). If the outlet sensor is fitted, [08 · Buses: I²C, DHT and UART](../aprender/08-buses.en.md). And the master running ([Installing Canopilot](instalar.en.md)): stage 1's test is checked there.

## 1. Parts list

- ESP32 devkit with a USB cable and a 5 V USB supply (the LED takes that 5 V from the devkit's **VIN** pin; some boards label it **5V**).
- 940 nm IR LED.
- NPN transistor, for example 2N2222.
- ¼ W resistors: 100 Ω, 1 kΩ and 10 kΩ.
- Wire and insulation.
- If you fit the outlet sensor: a DS18B20 and a 4.7 kΩ resistor (or a module that already has it).
- An ESP32-C3 SuperMini can replace the devkit, with the `aire-c3.yaml` recipe: it is flashed only
  [with ESPHome](instalar.en.md#no-browser-flashing-with-esphome) and the IR and the DS18B20 change pins
  ([PINOUT › ESP32-C3 SuperMini](../Nodos/Aire/PINOUT.en.md#esp32-c3-supermini)).

Details in the [Air README › Assembly](../Nodos/Aire/README.en.md#assembly). Tools, in [Minimal tools](herramientas.en.md).

## 2. Where to aim the LED (no tube)

The Air node has no tube: the LED goes outside the unit, aimed at its IR receiver.

- Start at **1-3 cm** from the receiver window, aim the LED at it and fix it without covering the vents.
- Insulate the LED and transistor connections. No cable goes into the split, inside or to its ground.
- Confirm the LED's orientation and the transistor's legs on the datasheet, not by shape:
  [Air PINOUT](../Nodos/Aire/PINOUT.en.md#ir-led-with-transistor-factory).

## 3. Assembly stages

Each stage ends with a measured test. **If it does not pass, you do not go on to the next one**
([what to do](../aprender/14-unir-cables.en.md#if-a-test-does-not-pass)). First build it with Dupont wires on the
breadboard; to make it permanent, use perfboard or a terminal shield
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)). The
devkit runs on USB, and the LED takes its 5 V from that same USB through the **VIN** (or **5V**) pin, never from 3V3 or a GPIO. Connect sensors with the node
off: the DS18B20 is detected only at boot.

![Air node schematic: VIN through 100 Ω to the IR LED and the LED to the collector of an NPN; GPIO25 through 1 kΩ to the base and 10 kΩ to ground; the optional DS18B20 on GPIO26 with 4.7 kΩ to 3V3](../Nodos/Aire/diagramas/esquema.en.png)

### Stage 1 · The devkit alone, flashed

- **What to do:** flash the Air node with the devkit alone, with no LED, no transistor and no sensor
  (as in [Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser), but on the **Air** card; without a browser, or to
  change the recipe, [with ESPHome](instalar.en.md#no-browser-flashing-with-esphome)).
- **Test:** on the master, **More → Devices** shows `cp-aire` as **New**, with its IP. Open `http://<IP>/` on your
  phone: the node's page shows up, with **Prender** (On), **Apagar** (Off) and **Buscar** (Search).

### Stage 2 · The LED and transistor

- **What to do:** with the node off, build the circuit in
  [PINOUT › IR LED with transistor](../Nodos/Aire/PINOUT.en.md#ir-led-with-transistor-factory): VIN (USB 5 V) → 100 Ω → LED
  anode; LED cathode → collector; emitter → GND; GPIO25 → 1 kΩ → base; 10 kΩ between base and emitter.
- **Test:** with the node on and at rest, with no setpoint being sent, measure DC with the multimeter across the two ends of
  the 100 Ω resistor. It should read close to **0 V**, because the transistor is not conducting. If it reads several
  volts, the transistor is conducting: switch off and check the transistor and its orientation.
- **Test that the LED emits:** aim the LED at your phone's camera, not at the air conditioner, and at `http://<IP>/`
  tap **Buscar** (Search). It sends one protocol every 8 s: every 8 s you see a purple or white flash (some rear
  cameras filter IR: try the front one). Two or three flashes are enough: tap **Cancelar** (Cancel); otherwise it runs
  for about 11 min. If you see nothing, switch off and check, in this order: the LED reversed, the
  transistor's pins and GPIO25.

### Stage 3 · The DS18B20 (optional)

- **What to do:** with the node off, VDD to 3.3 V, GND to GND, DATA to GPIO26 and a 4.7 kΩ resistor between DATA and
  3.3 V, or a module that already has it. Which pin is which, per your probe's datasheet: the wire colors are no
  guarantee. It goes in the grille ([README › Optional outlet sensor](../Nodos/Aire/README.en.md#optional-outlet-sensor)).
  Without it, the node works the same.
- **Test:** with the node running, at `http://<IP>/` the «Salida del aire» (air outlet) sensor shows the temperature
  and updates every 30 s. Unplug DATA and restart: it has no data.

## 4. Control photos

One folder per Air node, with photos named by stage (for example `E2-led-100ohm.jpg`). They help you review later what
the unit and the grille hide.

| Stage | What to photograph |
|---|---|
| 1 | The Air node's **New** card in More → Devices, where the IP is readable. |
| 2 | The LED with its legs identified, and the 100 Ω, 1 kΩ and 10 kΩ resistors, with their values readable. |
| 3 | The DS18B20 with pin 1 marked, and the DATA and 3.3 V connections, if fitted. |

## Keep reading

- [How do I control my room's air conditioner?](recorrido-aire.en.md): adding it to the master, the protocol and the modes.
- [What to buy: Air over IR](que-comprar.en.md#air-over-ir).
- [All guides](README.en.md).
