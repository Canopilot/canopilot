[Español](01-leer-un-esquema.md) · **English**

# 01 · Reading a schematic

Before that, [00 · Safety](00-seguridad.en.md). This lesson is on paper: nothing needs to be plugged in.

## What it's for in Canopilot

- **Each node comes with its schematic,** the drawing of what is connected to what:
  [Climate sensor](../Nodos/Clima/diagramas/esquema.en.png),
  [Irrigation](../Nodos/Riego/diagramas/esquema.en.png) and the Power node, in two parts
  ([relays](../Nodos/Potencia/diagramas/esquema-reles.en.png) and
  [dim and door](../Nodos/Potencia/diagramas/esquema-dim-puerta.en.png)).
- **The PINOUT says the same thing as a list:** every ESP32 pin and what it connects to. For example, the
  [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md).
- **The lessons that follow** draw with these same symbols.

## Minimum theory

A schematic is a **map of connections**: it says what is joined to what. It does not say where each thing goes
in the box, nor how long the wire is, nor what the module looks like.

Five rules are enough to read all of our schematics:

1. **A line is a wire.** Long or short, straight or bent: it does not matter.
2. **A dot is a junction.** Two lines that cross **without a dot do not touch.**
3. **A repeated label is the same wire.** All the `3V3` (3.3 V) labels are joined to each other, and so are all the `GND` ones,
   even if no line is drawn. That way the drawing does not fill up with wires.
4. **A rectangle is a board or a module,** with the name of each pin inside it: the devkit (the ESP32 board with its USB and its pins), each sensor.
5. **Color is not electrical.** It only helps you follow a wire with your eye.

![Symbols: junction with a dot, crossing without a dot, GND, label, resistor, capacitor with + and a board or module with its pins](img/01-simbolos.en.svg)

**The symbols that already appear:**

- **GND:** three lines that get shorter. It is the common negative; what it is and why it matters, in
  [02](02-tension-corriente-gnd.en.md).
- **Resistor:** the zigzag, with its value next to it (10 kΩ: ten thousand ohms; what an ohm is, in [02](02-tension-corriente-gnd.en.md)).
- **Capacitor:** two parallel lines. If it has a **+**, it has polarity: the + on the drawing goes to the + leg of the
  capacitor. The capacitor marks the other one, the −, with a stripe.

The others (relay, transistor, switch) are explained by the lesson that uses them.

**The name of a pin.** The schematic and the PINOUT say `GPIO21`, the chip's name for the pin. On the board, that pin
may be printed as `21`, `D21`, `G21` or `IO21`, and some carry another name: on the 30-pin devkit, the
GPIO17 is labeled `TX2` ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md)). **The pin order changes between boards:
look for the printed name (the silkscreen), don't count pins.**

## Practice: trace the Climate sensor wires

**You need:** the [Climate sensor schematic](../Nodos/Clima/diagramas/esquema.en.png) open, and paper.
If you already have the devkit, too.

**You do:** answer each question looking only at the schematic, and write down the answer.

1. Which ESP32 pin does the **SDA** of the SHT31 go to?
2. Following the **SCL** of the SHT31 downward, it crosses the SDA line. Do they touch?
3. What powers the **VCC** of the sensors at the top?
4. And the **VCC** of the DHTs, on the right?
5. What is on **GPIO35**?
6. If you have the devkit: find the pin from item 1 by its printed name.

**You should see:**

- **1:** `GPIO21`. The SDA of the three sensors reaches the same blue line: the first two join it with a dot; the
  BH1750's arrives at a corner, where the bent line ends, and has no dot.
- **2:** No: they cross without a dot.
- **3:** `3V3`, the orange label next to each VCC.
- **4:** `+5 V`, the red label.
- **5:** Two 10 kΩ resistors: one to +5 V and the other to GND. It is the voltage divider that measures the 5 V rail (the line that carries the 5 V to the board);
  you will measure it in [02](02-tension-corriente-gnd.en.md).
- **6:** A pin labeled `21`, `D21`, `G21` or `IO21`. Compare it with the drawing in the
  [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md): if your board does not look like the drawing, go by what is printed.

If the first five match, you can already read any Canopilot schematic.

## Common mistakes

- **Joining two wires that cross without a dot.** They do not touch.
- **Tracing the GND wire all the way to the board.** Matching labels are already joined.
- **Counting pins instead of reading the name.** The order changes between 30- and 38-pin boards, and between clones.
- **Reading `TX2` or `RX2` and not finding GPIO17 or 16.** They are the same pins under another name.
- **Putting a capacitor with a + in backwards.** Reversed, it heats up and can burst.
- **Taking the schematic for the drawing of the box.** It says what goes with what, not where or with how much wire:
  that is in the build guide of each node.

## Keep reading

- [02 · Voltage, current and common GND](02-tension-corriente-gnd.en.md).
- [Nodes](../Nodos/README.en.md): the README and the PINOUT of each one.
- [All lessons](README.en.md).
