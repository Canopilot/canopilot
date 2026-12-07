[Español](armar-el-tablero.md) · **English**

# Building the control panel

The control panel is the box of the **Power** node. Inside it go:

- the ESP32 WROOM;
- relay modules for the outputs in use: one 4-relay module can cover two lamps (CH1-CH2) and two free outputs; add modules only if you need more outputs;
- the central 5 V supply;
- the PWM dimmer;
- the terminal blocks and the protections.

**With the Waveshare ESP32-S3-ETH-8DI-8RO** (the recommended board): no devkit, relay modules, capacitor or door
pull-up, and the board is powered by its own 12 or 24 V supply. The door goes to DI1 and the dim to GPIO1
([PINOUT › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)). This guide is written for the devkit:
skip stage 2 and, in stage 4, build only the dim transistor. The box layout and the 220 V side are the same.

It is the largest part of the build and the only one with 220 V. This guide sets out the work in stages. The bench
steps are already in [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.en.md): this guide points to them, it does not repeat
them.

**Before you start:** [00 · Safety](../aprender/00-seguridad.en.md) and [07 · Relays](../aprender/07-reles.en.md). If you have
never wired 220 V, stage 6 must be done by a licensed electrician.

## 1. Bill of materials

From [HARDWARE](../docs/HARDWARE.en.md), the [PINOUT](../Nodos/Potencia/PINOUT.en.md) and the
[README](../Nodos/Potencia/README.en.md) of the Power node, and the list on its web page.

### Electronics (low voltage)

| Qty | What | What for | Where from |
|---|---|---|---|
| 1 (+1 spare) | ESP32-WROOM-32 devkit, 38-pin or 30-pin | the node | HARDWARE §1 |
| As needed for outputs in use | 4- or 8-relay modules, active-low trigger, with JD-VCC jumper; contacts rated 10 A at 250 V (check the housing) | one relay per channel GPIO; CH1-CH4 are lamps | PINOUT, web |
| 1 | Electrolytic capacitor, 1000 µF, 10 V or more: the rail is 5 V, as in Climate sensor | between VIN and GND on the node | HARDWARE §3 |
| 1 | 2N2222 transistor (TO-92), with a 1 kΩ (base) and a 10 kΩ (base-emitter) resistor | the PWM dimmer, on GPIO32 | PINOUT › PWM dimmer |
| — | or a dual MOSFET module "15A 400W" (2× D4184) instead of the 2N2222 | same | PINOUT |
| 1 | 1 kΩ resistor, from GPIO35 to 3V3, **required** | door pull-up | README › The door |
| 1 (optional) | 100 nF capacitor, from GPIO35 to GND | if the door cable runs next to the 220 V cables | README › The door |
| — | Perfboard for the 2N2222 and the resistors | | PINOUT; size up to you |
| — | Loose UTP cable wires | jumpers and short connections | PINOUT |
| — | Low-voltage terminal block: 5 V, door, DIM | | one position per cable; type up to you |
| — | Connector for the DIM: commissioning uses pins 3 (`DIM+`) and 5 (`DIM−`) of an RJ45 | | PUESTA §1.7b; connector up to you |

### Power supply

| Qty | What | What for | Where from |
|---|---|---|---|
| 1 | Central 5 V, 5 A supply, adjustable to 5.1-5.2 V. For runs longer than 10 m, 12 V and 3 A, plus a buck at each node (the Power node's goes in this box) | all nodes; this box carries the coils, ~1 A with all 12 relays on | HARDWARE §3, PINOUT; with 5 V, in this box |
| — | 5 V outputs to the nodes: a two-pole cable to each, 0.5 mm² per pole (1 mm² to the irrigation node). With the supply in this box, the Power node is fed inside with a short cable | | HARDWARE §3; the terminal block or output connector, up to you |

### 220 V side

| Qty | What | What for | Where from |
|---|---|---|---|
| 1 | IP65 box, with cable glands | everything | HARDWARE §5, web |
| 1 | 30 mA RCD, at the top of the panel | people | HARDWARE §5, web |
| — | Circuit breaker | cables and loads: with the DIM open, the 4 lamps draw ~18 A, plus the dehumidifier and the air conditioner | PUESTA §1.7; rating and gauge set by whoever installs it ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)) |
| — | Ceramic fuses, before each load | | HARDWARE §5, web; rating depends on each load (HARDWARE §6) |
| — | 220 V terminal blocks, for live, neutral and earth of each load | | one per cable; type up to you |
| — | 220 V cable | | cross-section depends on each load's current (HARDWARE §6) |
| 1 (if needed) | Contactor | a load that does not fit the relay: 2000 W at 220 V is ~9 A, at the limit of a 10 A relay | README › What each output does |
| 1 | Independent CO₂ alarm, with contact | in series with the valve, on CH7 | [The CO₂ alarm](alarma-co2.en.md) |
| — | CO₂ valve: normally closed, spring-return solenoid. One with a closing capacitor will not work | CH7 | preferably 220 V ([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)); the current, from its datasheet |

## 2. Layout inside the box

**Two zones that do not mix:**

- **Low voltage:** the ESP32, the perfboard (2N2222 and resistors), the capacitor, the supply's 5 V side, the IN
  strip of the modules and the low-voltage terminal block.
- **220 V:** the supply input, the protections, the relay contact terminals (COM, NO and NC) and the load terminal blocks.

![The two zones of the panel: low voltage and 220 V, with the modules straddling them and the inputs kept apart](img/tablero-zonas.svg)

Between the two zones, a physical separation: a partition, a cable channel or, at minimum, a gap that no cable
crosses. This is a criterion of this guide; the distance is set by whoever installs it
([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).

**On each relay module,** the coils and the contacts are already on different sides: the INs on one side, the load
terminals on the other. The 5 V cables leave from the IN side, and the 220 V cables from the terminal side. None of
them crosses over the module.

**The DIM and the door** are low voltage, but at the terminal block they sit next to 220 V terminals: no loose
strands ([PUESTA §1.7](../docs/PUESTA-EN-MARCHA.en.md)). If the door cable runs next to the 220 V cables, add the 100 nF
([README › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

**220 V and low voltage on neighboring channels.** HARDWARE calls for an unwired channel between the two
([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)). Today all Power loads are 220 V, except perhaps the
CO₂ valve on CH7, which sits between CH6 and CH8: a 220 V valve is preferable. With a low-voltage one, CH7 does not
meet that rule.

**Where the cables enter:** each cable through its own cable gland
([Mounting in a humid room](montaje-cuarto-humedo.en.md)). Low-voltage cables (5 V to the nodes, DIM and door) on
one side, and 220 V cables on the other: a criterion of this guide, so they do not cross when the box is opened.

**Access without disassembly** to the USB and to the BOOT and EN buttons of the devkit
([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials): same criterion).

**How to label it:**

- **Each output, at its terminal block:** channel, assigned equipment in Devices, and contact. For example, «CH6 · Salida 6 ·
  deshumidificador · NA» or «CH8 · Salida 8 · assigned equipment · **NC**» (CH8 has an NC contact; choose equipment that should keep running without 5 V). The names and roles, as in
  [PUESTA §1.6b](../docs/PUESTA-EN-MARCHA.en.md).
- **Each cable, at both ends,** with the same.
- **The protections:** which load each circuit breaker or fuse feeds.
- **The low-voltage terminal block:** 5 V, GND, DIM+, DIM−, door.
- **On the lid:** the node's name in Canopilot, the date, and which outputs are in use.

## 3. Build stages

Each stage ends with a measured test. **If it fails, you do not move to the next one.** Up to stage 6, everything runs
**without 220 V**: the ESP32 is powered over USB, or from a separate 5 V supply that feeds the coils (~1 A with the 12
relays) plus the ESP32. A closed 5 V, 2 A or larger supply will do; the central unit, with its 220 V terminals exposed,
does not go on the bench. With a separate supply, common GND; and the devkit, by USB or by VIN, never both at once
([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

### Stage 1 · The box, no electronics

- **What to do:** fix the modules, the devkit, the perfboard and the supply in place according to §2. Holes and cable
  glands.
- **Test:** with nothing connected, the devkit goes in with the USB cable plugged in, and the lid closes without
  pinching any cables.

### Stage 2 · The ESP32 and the modules, wired

- **What to do** ([PUESTA §1.0](../docs/PUESTA-EN-MARCHA.en.md),
  [PINOUT › Modules](../Nodos/Potencia/PINOUT.en.md#8-relay-module-active-low)):
  - remove the JD-VCC jumpers;
  - the INs to the GPIO of each channel;
  - VCC to 3V3 and JD-VCC to 5 V;
  - the 1000 µF capacitor between VIN and GND, respecting the polarity.
- **Test:** [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.en.md) on each module, before flashing. Note "active-low" or
  "active-high", and the current printed on the relay housing.

### Stage 3 · Flashing and the relay bench

- **What to do:** flash the recipe and run the relay bench, still with no loads.
- **Test:**
  1. Flash: [§1.1](../docs/PUESTA-EN-MARCHA.en.md). The log has to show the IP.
  2. Then, [§1.2](../docs/PUESTA-EN-MARCHA.en.md) (cold start), [§1.3](../docs/PUESTA-EN-MARCHA.en.md) (reboot)
     and [§1.4](../docs/PUESTA-EN-MARCHA.en.md) (staggered).
  3. With the devkit powered by VIN and the coils from the same supply, without USB, switch on all 12 relays from the
     node's web page and measure between VIN and GND on the devkit. With the supply at 5.1-5.2 V it must read 4.8 V or
     more (a criterion of this guide): less means a cable or a terminal is not delivering. The regulator needs ~4.3 V
     ([02](../aprender/02-tension-corriente-gnd.en.md)); the rest is margin.

### Stage 4 · The low-voltage board: DIM and door

- **What to do** ([Power PINOUT](../Nodos/Potencia/PINOUT.en.md)):
  - the 2N2222 with its two resistors;
  - the 1 kΩ door pull-up, and the 100 nF if they go in.
- **Test:**
  - [§1.5](../docs/PUESTA-EN-MARCHA.en.md), the valve, with «Valvula CO2» ON.
  - [§1.5b](../docs/PUESTA-EN-MARCHA.en.md), the door.
  - The DIM cannot be tested without a lamp driver: that waits for stage 6.

### Stage 5 · The 5 V output to the nodes

- **What to do:** the central supply's 5 V and GND outputs to the nodes, with strain relief and labels.
- **Test:** with no power and no nodes connected, the multimeter in continuity **does not beep** between +5 V and GND
  on any output, and beeps between the +5 V of each output and the supply's +.

### Stage 6 · 220 V (last, with the breakers down)

If you have never wired 220 V, a licensed electrician does this stage
([what to ask for](que-pedirle-al-electricista.en.md)).

**What to do, in order:**

1. [§1.6](../docs/PUESTA-EN-MARCHA.en.md): the dehumidifier, **before** wiring it.
2. [§1.6b](../docs/PUESTA-EN-MARCHA.en.md): adding the Power node in Devices.
3. The protections, the supply input and earth. Before powering up: box closed, cable glands, earth continuity, fuses,
   and a test with an ordinary lamp in place of the dehumidifier
   ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).
4. [§1.7](../docs/PUESTA-EN-MARCHA.en.md): the loads. CH8 on **COM–NC**, and CH7 with the alarm contact in series.
5. [§1.7b](../docs/PUESTA-EN-MARCHA.en.md): the DIM, with a single driver first.
6. [§1.7c](../docs/PUESTA-EN-MARCHA.en.md): the light leak rules.
7. [§1.8](../docs/PUESTA-EN-MARCHA.en.md): before connecting the gas cylinder.

**Measured checks:**

- With everything off, earth has continuity to every load and every metal part.
- On power-up, the central supply reads 5.1-5.2 V at its terminals. If not, adjust it
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- Whatever "Bien" says at each step of PUESTA.

## 4. Check photos

One folder per panel, with the photos named by stage (for example `E3-in-modulo8.jpg`). They are for reviewing later
what the closed box no longer shows.

| Stage | What to photograph |
|---|---|
| 1 | The box with everything fixed, before wiring. The two zones marked. |
| 2 | Each module from the front: the silkscreen and the relay housing, where the current can be read. The JD-VCC jumper **removed**. The IN strip of each module, with the cables and their GPIO. VCC and JD-VCC. The capacitor, where the polarity shows. The devkit pins, on the silkscreen side. |
| 3 | The screen with the flash log, where the IP can be read. The multimeter on VIN with the 12 relays on. |
| 4 | The perfboard from both sides, components and solder joints. The 2N2222 and the resistors legible. |
| 5 | The 5 V outputs labeled, with their strain relief. |
| 6 | Each load terminal block, with its label. CH8 on NC. The alarm contact in series with CH7. The protections, with the rating visible. The earth. The cable glands. The closed box. |
| Each test | The multimeter on the measured point, with the number legible: VIN, the supply's 5.1-5.2 V, the DIM. |

## Keep reading

- [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.en.md): each bench step.
- [Power PINOUT](../Nodos/Potencia/PINOUT.en.md) and [Power README](../Nodos/Potencia/README.en.md).
- [Mounting in a humid room](montaje-cuarto-humedo.en.md).
- [The independent CO₂ alarm](alarma-co2.en.md).
- [Commissioning checklist](checklist-puesta-en-marcha.en.md).
- [All guides](README.en.md).
