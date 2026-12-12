[Español](herramientas.md) · **English**

# Minimal tools

What you need to build and test the nodes, in the order you will use it. No prices or brands: for each case, what to
check when you buy.

## On the table (the first Climate sensor, no soldering)

| Tool | What it is for in Canopilot | What to look for |
|---|---|---|
| **USB data cable** | Flashing each node for the first time. | Some cables only charge and do not carry data: they are the most common reason the computer cannot see the board. If it has the same connector as your phone, test it with the phone: if the computer sees its photos, it carries data. |
| **Dupont cables** | Joining the sensor to the board without soldering ([Installing Canopilot §4](instalar.en.md#4-connect-the-sensor-and-add-it-on-the-master)). | A kit of the three kinds: male-to-male, male-to-female and female-to-female (they usually come 40 of each). The sensor goes straight to the board with female-to-female. |
| **Breadboard** | Adding the capacitor and the resistors of the [Climate sensor](armar-el-clima.en.md) without soldering. | A regular one: it does not stay in the room. |

Nothing else: to start on the table you don't need to solder or measure (the lessons that measure use the tester below).

## To take it to the room (5 V nodes)

What worked on the table gets soldered, or goes on a screw terminal shield or on Wago-type connectors
([14 · Joining wires](../aprender/14-unir-cables.en.md)). With a shield or Wagos you don't need a soldering iron.

| Tool | What it is for in Canopilot | What to look for |
|---|---|---|
| **Tester (multimeter)** | The only instrument you need: continuity, voltage, and resistance ([04 · Multimeter](../aprender/04-multimetro.en.md)). | **Continuity that beeps.** If you will measure 220 V, a category (CAT) and a voltage rating that match where you use it; the panel is CAT III. Healthy probes. |
| **Soldering iron with temperature control, and its stand** | Everything that goes in the node boxes ([05 · Soldering](../aprender/05-soldar.en.md)). | Check that you can lower its temperature: more heat means more flux smoke. A stand, so it always has a place to rest. Fine tip. |
| **Electronics solder, with flux** | Same as above. | Tin-lead solder melts at 183 °C; lead-free SAC305 melts at 217-220 °C ([05 · Soldering](../aprender/05-soldar.en.md)). Thin, 0.5 to 0.8 mm. |
| **Flush cutters** | Cutting the wires to the right length ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-supply)). | That it cuts flush. |
| **Wire strippers** | The cables for the power supply and the loads. | That it fits the wire gauge. |
| **Heat-shrink tubing** | Insulating splices ([14 · Joining wires](../aprender/14-unir-cables.en.md)). | Several diameters. |
| **Safety glasses** | When soldering and cutting wire: solder spatters. | — |
| **Masking tape and marker** | Labeling each node and its connectors ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)), and marking the room's circuit breaker. | — |

## For what carries 220 V (Power node and Irrigation)

First, [00 · Safety](../aprender/00-seguridad.en.md). If you have never wired 220 V, have an electrician do it
([What to ask the electrician for](que-pedirle-al-electricista.en.md)).

| Tool | What it is for | What to look for |
|---|---|---|
| **Small screwdrivers** | The terminal blocks on the relay modules and the power supply. | For the 220 V box, better insulated to IEC 60900: they carry the double triangle with "1000 V". You still work **with the circuit breakers off** ([00 · Safety](../aprender/00-seguridad.en.md)). |
| **Phase tester** | Finding the live wire: Argentine plugs do not fix which pin is live ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). | The buscapolo is a screwdriver with a little light: it lights up when the tip touches the phase. |
| **Jumper wires** | Jumper from an IN to GND on the relay module ([PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads)). | With alligator clips or Dupont connectors. |
| **Table lamp** | Testing the 220 V box before connecting the dehumidifier ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)), and finding the room's circuit breaker. | — |

## Useful extras

| Tool | What it is for |
|---|---|
| **Jar with an airtight lid and fine salt** | The [salt test](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test), to correct the Climate sensor's humidity. You don't need it to start. |
| **Desoldering wick** | Removing excess solder (the bridge between pads in [lesson 5](../aprender/05-soldar.en.md)). |
| **Third hand or magnifier** | Holding the perfboard and checking the solder joints. |
| **Faston crimping tool** | The female fastons on the door switch ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)). |
| **Solder fume extractor** | Removing flux fumes at the source. If you do not have one, ventilate and keep your face out of the fumes. |
| **Drill and bit** | Opening the cable gland hole: a bit the diameter of the cable gland, or a stepped one. |

## Continue in

- [Learn](../aprender/README.en.md): how to use each tool.
- [Commissioning checklist](checklist-puesta-en-marcha.en.md).
- [What to buy and what to avoid](que-comprar.en.md).
- [All guides](README.en.md).
