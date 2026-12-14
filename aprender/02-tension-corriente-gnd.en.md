[Español](02-tension-corriente-gnd.md) · **English**

# 02 · Voltage, current and common GND

Before that, [01 · Reading a schematic](01-leer-un-esquema.en.md). Everything in this lesson is low voltage: the 5 V on the nodes.

## What it is for in Canopilot

- Each node receives **+5 V and GND** at VIN (the pin where the 5 V enter the board) and GND. Which supply, which wire
  and which capacitor: [What to buy › Power supplies](../guias/que-comprar.en.md#power-supplies).
- The devkit steps those 5 V down to 3.3 V with an AMS1117 regulator, which needs **~4.3 V** at its input. A Climate sensor publishes `Riel 5V` so you can see how much reaches it ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#measuring-the-5-v-rail)).
- A Climate sensor draws ~0.25 A on average and ~0.6 A at WiFi peaks (typical, not measured). The Power node's relay coils add up to ~1 A ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-draw), [Power node PINOUT](../Nodos/Potencia/PINOUT.en.md)).
- On one node, everything shares the same ground, and with the central supply, all the nodes' grounds are tied together through the supply cables.
- The **Waveshare** boards (Power node and Irrigation) are powered with 7 to 36 V on a terminal block, without the 5 V of the central supply ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards), [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#waveshare-boards)). VIN, the regulator and this lesson's practice are for the nodes with a devkit.

## Minimum theory

**Voltage** (volts, V): it is a difference between two points. «5 V» means 5 V measured against GND. That is why the multimeter always measures between two probes.

**Current** (amperes, A): what flows through the wire. The load draws it; the supply provides it up to its limit.

**Resistance** (ohms, Ω) and **Ohm's law**: V = I × R. Two examples from the repo:

- The rail divider on a Climate sensor is two 10 kΩ resistors in series, from 5 V to GND. 5 V ÷ 20 kΩ = 0.25 mA flows, and in the middle (GPIO35) you get half: 2.5 V ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#measuring-the-5-v-rail)).
- The Power node's door has a 1 kΩ pull-up: with the door closed, 3.3 V ÷ 1 kΩ = 3.3 mA flows ([Power node](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

![Rail divider: 10 kΩ and 10 kΩ from VIN to GND, 2.5 V at GPIO35 and 0.25 mA](img/02-divisor.en.svg)

**Power** (watts, W): P = V × I. A Climate sensor drawing 0.25 A at 5 V uses ~1.3 W.

**Voltage drop in the cable.** The cable also has resistance, so less voltage reaches the far end than leaves the supply, and the drop grows with the current. During WiFi peaks, a long or thin cable can pull the regulator below ~4.3 V. The 1000 µF capacitor covers those millisecond peaks ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-draw)).

![Cable voltage drop: the supply gives 5.1-5.2 V and VIN gets 4.8 V or more, through the +5 V wire and the GND wire, with the 1000 µF capacitor](img/02-caida-cable.en.svg)

**If the cable is long, send a higher voltage.** For runs longer than 10 m, the central supply is 12 V and a **buck converter**, a small regulator at each node, steps it down to 5 V. Set it with its trimmer before connecting ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). As long as it gets a few volts more than it needs, the buck puts out a steady 5 V: the cable drop stops mattering ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

**Common GND.** For a signal to mean anything, both boards have to measure against the same ground. That is why the Power node's GND is joined to the `DIM−` (the dim wire, with its negative) of the lamps ([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)). When grounds cannot be joined, the signal crosses with light, through an optocoupler.

## Practice: how much reaches your node

**You need:** a node built and running (a Climate sensor is best, since it has the rail divider) and a multimeter set to DC voltage ([04 · Multimeter](04-multimetro.en.md)).

**Do this:**

1. With the node running and connected to WiFi, measure between the **+5 V and GND terminals of the supply**.
2. Measure between **VIN and GND on the node**.
3. On a Climate sensor, measure between **GPIO35 and GND**, and look at `Riel 5V` on the node's web page (the page that opens at its IP; see [10](10-grabar-y-logs.en.md)).

**You should see:**

- **Step 1:** whatever you set on the supply. In the reference installation, 5.1-5.2 V.
- **Step 2:** a little less than in step 1. The difference is the cable drop, and what is left has to sit comfortably above 4.3 V. The guides ask for 4.8 V or more with the supply at 5.1-5.2 V ([Build the board](../guias/armar-el-tablero.en.md)).
- **With a 12 V supply and a buck:** step 1 reads about 12 V, and step 2 whatever you set on the buck (5.1-5.2 V), even with a long cable.
- **Step 3:** GPIO35 reads almost exactly half of VIN (for example, 2.55 V with 5.10 V). `Riel 5V` gives something close to VIN, not the same: the ESP32's ADC (the part that measures voltages on a pin) is good for seeing the trend, and the reading that counts is the multimeter's.

## Common mistakes

- **Measuring «at one point».** Voltage is always between two points: the black probe goes to GND.
- **Measuring at the supply and thinking that reaches the node.** Measure at the node, with WiFi running ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-draw)).
- **A long or thin cable for the 5 V.** The drop shows up at peaks, not at rest. Up to 10 m, at least 0.5 mm² of copper per pole, and 1 mm² for Irrigation because of the coils ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)); further, 12 V and a buck.
- **Connecting the buck without setting it.** It can come putting out the full 12 V: measure its output before connecting the node.
- **Forgetting the 1000 µF capacitor, or fitting it backwards.** It is electrolytic, rated 10 V or more, and has polarity ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-supply)).

## Keep reading

- [HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply): the power supply of the reference installation.
- [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md): power, rail measurement and consumption.
- [Climate sensor › What happens on faults](../Nodos/Clima/README.en.md#what-happens-on-failures): low rail.
- [03 · 5 V and 3.3 V](03-5v-y-3v3.en.md).
- [04 · Multimeter](04-multimetro.en.md): how to measure.
- [12 · Diagnose](12-diagnosticar.en.md): a low rail causes strange faults.
- [All lessons](README.en.md).
