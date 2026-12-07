[Español](herramientas.md) · **English**

# Minimal tools

What you need to build and test the nodes. No prices or brands: for each case, what to check when you buy.

## Essentials

| Tool | What it is for in Canopilot | What to look for |
|---|---|---|
| **Multimeter** | The bench for each node: continuity, voltage, and resistance ([04 · Multimeter](../aprender/04-multimetro.en.md)). | **Continuity that beeps.** If you will measure 220 V, a category (CAT) and a voltage rating that match where you use it; the panel is CAT III ([Fluke](https://www.fluke.com/en-us/learn/blog/safety/multimeter-guide)). Healthy probes. |
| **Soldering iron with temperature control, and its stand** | Everything that goes in the node boxes ([05 · Soldering](../aprender/05-soldar.en.md)). | Check that you can lower its temperature: more heat means more flux smoke ([HSE](https://www.hse.gov.uk/PUBNS/indg249.pdf)). A stand, so it always has a place to rest ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)). Fine tip. |
| **Electronics solder, with flux** | Same as above. | Tin-lead solder melts at 183 °C; lead-free SAC305 melts at 217-220 °C ([05 · Soldering](../aprender/05-soldar.en.md)). Thin, 0.5 to 0.8 mm. |
| **Flush cutters** | Cutting the UTP wires to the right length ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-supply)). | That it cuts flush. |
| **Wire strippers** | The cables for the loads and the power supply. UTP wires do not need stripping. | That it fits the wire gauge. |
| **Small screwdrivers** | The terminal blocks on the relay modules and the power supply. | For the 220 V box, better insulated to IEC 60900: they carry the double triangle with "1000 V" ([Boddingtons](https://www.boddingtons-electrical.com/understanding-insulating-tools-to-iec-en-60900-standard.html)). You still work **with the circuit breakers off** ([00 · Safety](../aprender/00-seguridad.en.md)). |
| **Phase tester** | Finding the live wire: Argentine plugs do not fix which pin is live ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). | The buscapolo is a screwdriver with a little light: it lights up when the tip touches the phase. |
| **USB data cable** | Flashing each node for the first time. | Some cables only charge and do not carry data. They are the most common reason the PC cannot see the board ([Adafruit](https://learn.adafruit.com/adafruit-metro-m0-express/metro-m0-help)). Use one you know carries data. |
| **Heat-shrink tubing** | Insulating splices ([14 · Joining wires](../aprender/14-unir-cables.en.md)). | Several diameters. |
| **Safety glasses** | When soldering and cutting wire: solder spatters ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)). | — |
| **Masking tape and marker** | Marking the room's circuit breaker ([00 · Safety](../aprender/00-seguridad.en.md)) and labeling each node and its connectors ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)). | — |

## For the Power node bench

| Tool | What it is for | What to look for |
|---|---|---|
| **Jumper wires** | Jumper from IN to GND (§1.0b) and from GPIO26 to GND (§1.5). | With alligator clips or Dupont connectors. |
| **Table lamp** | Testing the 220 V box before connecting the dehumidifier ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)), and finding the room's circuit breaker. | — |
| **Breadboard** | Assembling test circuits without soldering. | — |
| **Male-to-male Dupont cables** | The wires for the build of the [Climate sensor](armar-el-clima.en.md). | — |

## Useful extras

| Tool | What it is for |
|---|---|
| **Desoldering wick** | Removing excess solder (the bridge between pads in [lesson 5](../aprender/05-soldar.en.md)). |
| **Third hand or magnifier** | Holding the perfboard and checking the solder joints. |
| **Faston crimping tool** | The female fastons on the door switch ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)). |
| **Solder fume extractor** | Removing flux fumes at the source ([HSE](https://www.hse.gov.uk/PUBNS/indg249.pdf)). If you do not have one, ventilate and keep your face out of the fumes. |
| **Drill and bit** | Opening the cable gland hole: a bit the diameter of the cable gland, or a stepped one. |

## Continue in

- [Learn](../aprender/README.en.md): how to use each tool.
- [Commissioning checklist](checklist-puesta-en-marcha.en.md).
- [What to buy and what to avoid](que-comprar.en.md).
- [All guides](README.en.md).
