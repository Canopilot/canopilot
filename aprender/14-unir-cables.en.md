[Español](14-unir-cables.md) · **English**

# 14 · Joining wires

Before that, [05 · Soldering](05-soldar.en.md). It is short: just what you need to go from the bench to the box.

## What it's for in Canopilot

- **First you test everything with Dupont wires on a breadboard,** with the devkit over USB. If something is wrong, you change it in a second.
- **To install it, that becomes something that will not come loose:** soldered to a perfboard, or screwed into a screw-terminal shield for the devkit.
- **The power supply wires are joined with lever connectors, like Wago.** Each node gets +5 V and GND on the 5V/VIN pin; which cable and which capacitor to use: [What to buy › Power supplies](../guias/que-comprar.en.md#power-supplies).

## Core theory

**Breadboard.** Inside, each group of five holes in a line is connected, and so is each long rail along the sides. It is for testing: a Dupont wire pulls out with one tug.

**Dupont wires.** You buy them ready-made. They are for signals and for the bench. The power supply does not go on Dupont wires.

**Perfboard.** It is a breadboard, but soldered ([05](05-soldar.en.md)). The devkit plugs into two strips of soldered female pins, so you can take it out to change it. The power cable goes into a screw terminal soldered to the board, and the box takes the strain ([Mounting in a humid room](../guias/montaje-sala-humeda.en.md)).

**Screw-terminal shield.** A board where the devkit plugs in, with one screw terminal per pin. Nothing is soldered. It must be made for your devkit, because the pins and the spacing between the rows change. The CZH-Labs one, for example, only guarantees Espressif's DevKitC ([datasheet D-1356](https://www.czh-labs.com/tmp/madeimg/datasheet/d-1356.pdf)). In a screw terminal, stranded wire goes in twisted and not tinned: solder gives under the clamping pressure, and the joint loosens ([RepRap](https://reprap.org/wiki/Wire_termination_for_screw_terminals)).

**Lever connector** (Wago). You lift the lever, push the stripped wire all the way in, and lower the lever. Wago 221 connectors need 11 mm of stripped wire ([WAGO 221-415](https://www.wago.com/global/installation-terminal-blocks-and-connectors/splicing-connector-with-levers/p/221-415)). They take the 0.5 and 1 mm² power wires. A Dupont wire is thinner than their minimum.

![The breadboard on the inside, with each group of 5 holes joined and the long rails; the perfboard with separate pads, the devkit that plugs into two soldered female strips and the power screw terminal; and the Wago 221: strip 11 mm, lever up, wire all the way in, lever down, one for +5 V and one for GND](img/14-protoboard-wago.en.svg)

**Faston.** A flat terminal that pushes onto a switch's tab, with no soldering. The female faston is crimped onto the end of the wire with a crimping tool, and it has to be the width of the tab: measure it before buying. It is the door's on the Power node: if it comes off, the door reads open, on purpose, so the fault shows ([06](06-gpio-pull-ups.en.md)).

## What goes in each one

AWG converted to mm², with the [AWG table](https://en.wikipedia.org/wiki/American_wire_gauge).

| Where | For what | Cross-section | Source |
|---|---|---|---|
| Breadboard | testing on the bench, over USB | rigid cable, 20 to 29 AWG (≈ 0.5 to 0.06 mm²), and Dupont | [SparkFun](https://www.sparkfun.com/breadboard-full-size-bare.html) |
| Dupont | signals and the bench | 26 AWG (≈ 0.13 mm²) | [SparkFun](https://www.sparkfun.com/jumper-wires-premium-6-m-m-pack-of-10.html) |
| Perfboard | the final version, soldered | components and pin strips; the power supply, through a screw terminal | [05](05-soldar.en.md) |
| Screw-terminal shield | the final version, not soldered | whatever its terminal block says: each shield comes with its own | your shield's datasheet |
| WAGO 221 | joining the power supply wires | 0.2 to 4 mm² (0.14 to 4 if fine-stranded) | [WAGO](https://www.wago.com/global/installation-terminal-blocks-and-connectors/splicing-connector-with-levers/p/221-415) |

## Practice: test the joints with the multimeter

**You need:** the multimeter on continuity, a breadboard, two male-to-male Dupont wires, two Wago 221 connectors with three or more entries, six short pieces of 0.5 mm² copper cable, and a wire stripper. Nothing plugged in.

**You do:**

1. **Breadboard.** Put one end of a Dupont wire in one hole and the other end in another hole of the same group of five. Touch the free ends with the multimeter. Then move one Dupont wire to the next group and repeat.
2. **Wago.** Strip 11 mm from the ends. In one Wago, join three wires: one is the input and two are outputs, like the +5 V that goes to two nodes. In the other Wago, do the same with the other three, like the GND.
3. Multimeter between the input and each output of the same Wago. Then between one wire of one Wago and one of the other.
4. Pull each wire gently.

**You should see:**

- **Step 1:** it beeps in the same group; in different groups, it does not.
- **Step 3:** it beeps between the input and each output of the same Wago. Between the two Wagos, **it does not beep**. If it beeped with the supply, it would be a short between +5 V and GND.
- **Step 4:** no wire comes out, and through the Wago's little window you can see copper all the way in, with no copper outside.

## From the bench to the box

1. Everything works on the breadboard, with the devkit over USB.
2. You choose: perfboard, if you solder, or shield, if you screw.
3. You move each wire to the same pin, one at a time, with the node's diagram next to you.
4. The power supply: one Wago for +5 V and another for GND. From there to each node's terminal block, and the 1000 µF capacitor between 5V/VIN and GND at the node, respecting polarity.
5. Repeat the test from that node's guide, for example [Assembling the Climate sensor](../guias/armar-el-clima.en.md).

## If a test does not pass

Each stage of an assembly guide ends with a test you measure, and **if it does not pass, you do not move on to the next one.** Switch off and unplug, check the polarity and every wire against the node's diagram, try another USB cable and, if it still does not pass, open an issue with that stage's photo ([CONTRIBUTING](../CONTRIBUTING.en.md)).

## Photos to take

| What | What must be visible |
|---|---|
| The breadboard working, before taking it apart | each Dupont wire and the devkit pin it goes to |
| The perfboard | both sides: the components and the solder joints |
| The shield | each terminal with its wire and its label |
| Each Wago | the copper inside, through the window, and the +5 V or GND label |

## Common mistakes

- **Leaving the breadboard in the room.** A Dupont wire comes loose and the node sometimes fails, and sometimes doesn't.
- **Running the power supply through a breadboard or a Dupont wire.** They are for signals and the bench.
- **A Dupont wire in a Wago.** It is thinner than the connector's minimum.
- **Stripping too little or too much.** Too little, and the lever bites the insulation. Too much, and bare copper is left in the air.
- **+5 V and GND in the same Wago.** That is a short on the supply. One per pole, labeled.
- **Tinning the tip that goes under a screw.** It loosens over time.
- **A shield that is not for your devkit.** Measure your board before you buy.
- **Pulling on the solder joint or the terminal.** The box takes the strain, with a cable gland ([Mounting in a humid room](../guias/montaje-sala-humeda.en.md)).

## Where to go next

- [Mounting in a humid room](../guias/montaje-sala-humeda.en.md): boxes, cable glands and strain relief.
- [Minimal tools](../guias/herramientas.en.md).
- The assembly guide for each node, from [Guides](../guias/README.en.md).
- [All lessons](README.en.md).
