[Español](recorrido-riego.md) · **English**

# How do I irrigate a zone?

The irrigation node with a pump and one valve per zone, driven from the master's Irrigation screen. The example
numbers are for learning how to use it, not a growing recommendation.

## 1. What you will achieve

The master irrigates a zone when you ask it to or on a program, and stops on its own.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | Irrigation node: a Waveshare ESP32-S3-Relay-6CH board, which carries the ESP32 and 6 relays ([Assembling the Irrigation node §5](armar-el-riego.en.md#5-with-a-waveshare-board)); or an ESP32-WROOM-32 devkit with a 4 or 8-channel relay module, the same type as the Power node's | [Boards](que-comprar.en.md#boards) |
| 1 | With the Waveshare board: 12 or 24 V, 1 A or more power supply, into its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Pump | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |
| 1 per zone | Valve that closes on its own without power: normally closed solenoid or motorized with return | [Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door) |

The rest of the node's materials is in its [PINOUT › Materials](../Nodos/Riego/PINOUT.en.md#materials).

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | With the devkit: central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | With the devkit: two-conductor copper cable of 1 mm² up to the central 5 V power supply | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | With the devkit: 1000 µF capacitor at the node's input | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 per load | Recommended: a fuse before its relay's COM. With a DC load, a diode in parallel with the load, with the band (the cathode) on the + side | [PINOUT › Materials](../Nodos/Riego/PINOUT.en.md#materials) |
| 1 | If the valves or the pump are DC: a power supply at the voltage on their label, separate from the node's 5 V one and with current to spare for what runs at the same time | The valve's or pump's label |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the node, with the 220 V parts the electrician asks for | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician for](que-pedirle-al-electricista.en.md) |

**Optional:** two reed float switches in the nutrient tank, so it does not irrigate with the tank empty; with the devkit or the Relay-6CH, each one takes
a 10 kΩ resistor, a 1 kΩ resistor and a 100 nF capacitor; with the 8DI-8RO, no extra parts.

**You may already have:** the pump, the hoses and the drippers, and the multimeter.

## 3. Try it before buying

In the [site simulator](../web/index.html):

1. In Irrigation, pick the zone, «seconds» and an amount, and tap **Irrigate**. Watch the sequence: it opens the zone,
   turns the pump on, irrigates and stops on its own.
2. On the zone's card, **Edit program**: a block says how many irrigations, from how many hours after lights on and
   every how many hours. Above it says how many irrigations per day that makes.
3. Irrigate again and, midway, tap **Stop irrigation**: it cuts the zone and the pump before it ends.

## 4. Build it

- The node: [Assembling the Irrigation node](armar-el-riego.en.md). The 220 V side: [What to ask the electrician for](que-pedirle-al-electricista.en.md).
- Flash the Irrigation node from its card on the website. Try
  it on the bench with Dupont cables; for the room, solder, or use a screw-terminal shield or Wago type connectors
  ([Installing §6](instalar.en.md#6-take-it-to-the-room)).

## 5. Set it up on the master

1. In More → Devices, the irrigation node shows up as **Riego 1** (the second one, **Riego 2**), marked **New**. Onboard it with
   [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego): the pump with **Function** «Pump» and each wired zone with its own, from «Zone 1» onwards.
2. If you fitted the float switches: in the node's **Edit device** › **Advanced** tick «Flotantes instalados» (Floats installed), and in
   **Edit device** the three signals that come from the two float switches («Tanque de riego bajo», «Riego trabado por tanque vacío» and «Flotantes incoherentes») go with **Function** «Fault»; tap **Save device**.
3. In More → Irrigation, **Installation** tab, set the node's «Zona max abierta» a bit longer than the longest irrigation you program, priming
   included (for example, 120 s if you irrigate 1 min). In the node's **Edit device** › **Advanced** that line is read-only, with a **Change maximum** link to the field. At 0, the factory value, no zone opens: the Irrigation screen
   warns about it with «raising the maximum, it is 0 s» and the **Change maximum** link
   ([Irrigation › Protections](../Nodos/Riego/README.en.md#protections-factory-defaults)).
4. In More → Irrigation, **Installation** tab, under **Calibration and priming**, each zone:
   - **Priming (s)**, 0 from the factory: the time from when the zone opens and the pump turns on until water comes out
     of the drippers. It is added to each irrigation. Enter it first.
   - **Flow rate (ml/min per dripper)**: put a measuring cup under a dripper, tap **Irrigate 1 min** and write down the
     ml. Repeat 2 or 3 times and enter the average.
5. If another zone irrigates the same way, do not enter it again: in its program pick the source zone and tap **Copy program
   from…**. It copies the schedule as a draft, sent when you save; priming and flow rate belong to each zone and are not copied.

## 6. Check that it works

With water in the tank, in Irrigation pick the zone and one minute, and tap **Irrigate**. It irrigates the right zone,
the sequence shows on the screen and it stops on its own.

## 7. If it does not work

- **No zone opens.** «Zona max abierta» is still at 0 ([Irrigation › Protections](../Nodos/Riego/README.en.md#protections-factory-defaults)).
- **With the float switches fitted it will not irrigate.** The nutrient tank is empty or a float switch is upside down:
  test it with the multimeter ([Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door)).

## Keep reading

- [How do I add CO₂ to my room?](recorrido-co2.en.md).
- [Where each sensor goes › Irrigation](donde-va-cada-sensor.en.md#irrigation): the float switch heights.
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
