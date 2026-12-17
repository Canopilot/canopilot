[Español](README.md) · **English**

# Learn

All the electronics you need to build the nodes, from zero, in seventeen short lessons. Each one has five parts:

1. what it's for in Canopilot;
2. the theory you need;
3. a practice with a result you can measure;
4. the common mistakes;
5. where to go next.

**Lesson 0 comes first if you will touch 220 V or CO₂.** After that, the first time through, follow them in order: each one builds on the ones before.
What you need for the practices is in [Minimal tools](../guias/herramientas.en.md).
The practices in lessons 02, 06, 08 and 12 look at a node's web page or the master's: do them after flashing a node ([10](10-grabar-y-logs.en.md)) and adding it ([13](13-web-del-master.en.md)).

| # | Lesson | What you learn | Used for |
|---|---|---|---|
| 00 | [Safety](00-seguridad.en.md) | 220 V, breaker and RCD, earthing (PE), CO₂ | working with 220 V mains or CO₂, before you start |
| 01 | [Reading a schematic](01-leer-un-esquema.en.md) | lines, junctions, labels, symbols, the name of each pin | following each node's schematic and PINOUT |
| 02 | [Voltage, current and common GND](02-tension-corriente-gnd.en.md) | Ohm's law, power, voltage drop in the cable, common ground | powering the nodes |
| 03 | [5 V and 3.3 V](03-5v-y-3v3.en.md) | what the ESP32 can withstand, the regulator, how to go from 5 to 3.3 V | connecting sensors without breaking anything |
| 04 | [Multimeter](04-multimetro.en.md) | voltage, continuity, resistance, categories | each node's bench test |
| 05 | [Soldering](05-soldar.en.md) | solder, flux, cold joints, fumes and lead | building the enclosures |
| 06 | [GPIO, pull-up and pull-down](06-gpio-pull-ups.en.md) | inputs and outputs, an LED with its resistor, making a failure visible, strapping pins | the door and the float switches |
| 07 | [Relays](07-reles.en.md) | coil and contact, NO and NC, the module, JD-VCC, the transistor, limits | the Power node and Irrigation |
| 08 | [Buses: I²C, DHT and UART](08-buses.en.md) | addresses, bus pull-ups, 1-Wire, crossed TX and RX | the Climate sensor and the air conditioner's outlet sensor |
| 09 | [Home networks](09-redes-en-casa.en.md) | the home network, 2.4 GHz, IP, DHCP, MAC, reserving an IP | making the master and the nodes find each other |
| 10 | [Flashing and reading logs](10-grabar-y-logs.en.md) | serial port, download mode, OTA, log levels | flashing each node |
| 11 | [Sensors: what they really measure](11-sensores.en.md) | what each one really measures, heat, decimals, lux, CO₂ without self-calibration | trusting the readings |
| 12 | [Troubleshooting](12-diagnosticar.en.md) | the method: several causes, the smallest test, predicting before looking | when something does not work |
| 13 | [The master's web app, first steps](13-web-del-master.en.md) | where it is, Devices, adding a node, each output's Function, the simulated room | adding each node |
| 14 | [Joining wires](14-unir-cables.en.md) | Dupont and breadboard, perfboard, terminal shield, Wago, faston | going from the bench to the enclosure |
| 15 | [Gas cylinder, regulator and flow rate](15-garrafa-regulador-caudal.en.md) | the gas chain, the flow, the hourly cap, cylinder safety | connecting the cylinder |
| 16 | [Big loads: the contactor](16-cargas-grandes-contactor.en.md) | from watts to amperes, when the relay is not enough, the contactor and its coil | a heater, a motor or a lamp that does not fit the relay |

## By node

If you are building just one node, these are the lessons you need. "To start" is the same list as "Before you start" in the node's guide. Lessons 09, 12 and 13 are useful for every node.

| Node | To start | Then |
|---|---|---|
| Climate sensor | 02, 03, 04, 05, 08 | 00, 01, 06, 10, 11, 14, 15 |
| Power node | 00, 04, 07 | 01, 02, 03, 05, 06, 10, 14, 15, 16 |
| Irrigation | 00, 04, 06, 07 | 01, 02, 03, 05, 10, 14, 16 |
| Air conditioner | 02, 03, 04, 05 (and 08 with the DS18B20) | 00, 01, 10, 14 |
| Camera | 02, 04, 14 | 00, 01, 03, 05, 10 |
| ESP32-S3 master | 03, 14 | 01, 10 |

## Where to go next

- [Glossary](glosario.en.md): every technical word, in one line.
- [Frequently asked questions](../FAQ.en.md): programming, cost, internet, power cuts, 220 V and CO₂.
- [Practical guides](../guias/README.en.md): what to buy, where each sensor goes, assembly and the CO₂ alarm.
- [Commissioning](../docs/PUESTA-EN-MARCHA.en.md): the bench and commissioning, step by step.
