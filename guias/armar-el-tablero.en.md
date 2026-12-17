[Español](armar-el-tablero.md) · **English**

# Assembling the control panel

The control panel is the box of the **Power** node. The board goes in one of these two ways:

- **A Waveshare board, with the ESP32 and the relays together.** The recommended one is the ESP32-S3-ETH-8DI-8RO: it
  runs over WiFi, with its antenna (mandatory), or over a network cable if you prefer, and its inputs are isolated. The ESP32-S3-Relay-6CH runs over WiFi only, with 6 relays. Its
  bench: [§5](#5-with-a-waveshare-board).
- **An ESP32-WROOM-32 devkit with relay modules:** one 8-relay (CH1-CH8) and, if you need more outputs, one 4-relay for
  the lamps (CH1-CH4), and then the 8 moves to CH5-CH12. Its bench: [§6](#6-with-a-wroom-devkit-and-relay-modules).

With either one, the box also holds the central 5 V supply for the nodes, the PWM dimmer, the door, the terminal blocks
and the protections. The box (§2) and the stages (§3) are the same: only stage 2, the board's bench, changes.

It is the largest part of the build and the one with the most 220 V (the irrigation node can carry it too). The
devkit's bench steps are already in [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads): this guide points to them,
it does not repeat them.

**Before you start:** [00 · Safety](../aprender/00-seguridad.en.md), [04 · Multimeter](../aprender/04-multimetro.en.md) and
[07 · Relays](../aprender/07-reles.en.md). If you have never wired 220 V, the 220 V part of stage 4 must be done by a
licensed electrician.

## 1. Bill of materials

From [HARDWARE](../docs/HARDWARE.en.md) and the [PINOUT](../Nodos/Potencia/PINOUT.en.md) of the Power node, and the list on its web page.

### Electronics (low voltage)

| Qty | What | What for | Where from |
|---|---|---|---|
| 1 (+1 spare) | The board: Waveshare ESP32-S3-ETH-8DI-8RO (the recommended one) or ESP32-S3-Relay-6CH; or an ESP32-WROOM-32 devkit, 38-pin or 30-pin | the node | §5; HARDWARE §1 |
| With the devkit, as needed for outputs in use | 4- or 8-relay modules, active-low trigger, with JD-VCC jumper; contacts rated 10 A at 250 V (check the housing) | one relay per channel GPIO; CH1-CH4 are lamps (with 8 + 4, they go on the 4-relay module) | PINOUT, web |
| 1, with the devkit | Electrolytic capacitor, 1000 µF, 10 V or more: the rail is 5 V, as in Climate sensor | between VIN and GND on the node | HARDWARE §3 |
| 1 | 2N2222 transistor (TO-92), with a 1 kΩ (base) and a 10 kΩ (base-emitter) resistor | the PWM dimmer (GPIO32 on the devkit; on the Waveshare, §5) | PINOUT › PWM dimmer |
| 1 | Microwave door switch, NO (normally open; marked NO on the switch), 16 A | the room door | README › The door |
| — | 2-wire cable with female faston terminals as wide as the switch's tabs (measure them) | from the switch to the node | README › The door |
| 1, with the devkit | 1 kΩ resistor, from GPIO35 to 3V3, **required** with the devkit (the 8DI-8RO does not take it; the Relay-6CH, only with a long cable) | door pull-up | README › The door |
| 1 (optional, with the devkit) | 100 nF capacitor, from GPIO35 to GND | if the door cable runs next to the 220 V cables | README › The door |
| — | Perfboard for the 2N2222 and the resistors | | PINOUT; size up to you |
| — | Loose UTP cable wires | jumpers and short connections | PINOUT |
| — | PCB screw terminal block, soldered to the perfboard: with the devkit, door, GND, DIM− and DIM+; with a Waveshare, DIM− and DIM+ | | one position per cable ([14 · Joining wires](../aprender/14-unir-cables.en.md)) |
| — | PCB-mount female RJ45 jack for the DIM: pins 3 (`DIM+`) and 5 (`DIM−`) | | PUESTA §1.7 |

### Power supply

| Qty | What | What for | Where from |
|---|---|---|---|
| 1, with the Waveshare | 12 or 24 V supply, 1 A or more, to the board's terminal block (it accepts 7 to 36 V) | the board | [What to buy](que-comprar.en.md#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes) |
| 1 | Central 5 V, 5 A supply, adjustable to 5.1-5.2 V. For runs longer than 10 m, 12 V and 3 A, plus a buck at each node (the Power node's goes in this box) | all nodes; with the devkit, this box also carries the coils, ~1 A with all 12 relays on | HARDWARE §3, PINOUT; with 5 V, in this box |
| — | 5 V outputs to the nodes: a two-pole cable to each, 0.5 mm² per pole (1 mm² to the irrigation node). With the supply in this box, the Power node is fed inside with a short cable | | HARDWARE §3; joined with Wago connectors ([14 · Joining wires](../aprender/14-unir-cables.en.md)) |
| 1 (for the bench, with the devkit) | Closed 5 V supply, 2 A or more | stages 2 and 3, without the central supply | a criterion of this guide |

### 220 V side

| Qty | What | What for | Where from |
|---|---|---|---|
| 1 | IP65 box, with cable glands | everything | HARDWARE §5, web |
| 1 or 2 | DIN rail, the breaker kind: one length for the protections and, with the Waveshare, another for the board, which comes in a rail-mount case | the protections and, with the Waveshare, the board | a criterion of this guide; the board, Waveshare wiki |
| 1 | 30 mA RCD, at the panel's input | people | HARDWARE §5, web |
| — | Double-pole circuit breaker (two rail modules) | cables and loads: with the DIM open, the lamps run at 100 % ([how much it adds up to](que-pedirle-al-electricista.en.md#2-what-you-ask-for)) | PUESTA §1.7; rating and gauge set by whoever installs it ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)) |
| — | Ceramic fuses, in DIN-rail fuse holders, before each load: recommended | | HARDWARE §5, web; rating depends on each load (HARDWARE §6) |
| — | 220 V terminal blocks, for live, neutral and earth of each load | | one per cable; the type is chosen by whoever installs it (HARDWARE §6) |
| — | For a device that comes with a plug (dehumidifier, heater): one socket per output, wired to its terminal blocks, or the plug is cut off and its three wires go to the terminal blocks | the live goes through the relay (COM–NO or COM–NC); neutral and earth go straight. Plugs do not fix which pin is live: find it with a voltage tester screwdriver. In the outlet, seen from the front with earth down, the live goes to the right-hand slot. Over 10 A, no 10 A plug or socket: a 20 A one, or the load wired straight to terminal blocks rated for that current | which of the two is decided by whoever installs it (HARDWARE §6) |
| — | 220 V cable | | cross-section depends on each load's current (HARDWARE §6) |
| 1 per output (if needed) | Contactor or SSR | a heavy load or one with a power supply, like the lamp drivers: the channel's relay only switches it on. Straight on the relay, only what fits: a heater, up to 80 % of the relay (on a 10 A one, up to ~1500 W); a lamp, if the inrush current of its drivers fits. **Mind the input voltage:** the contactor coil takes the one printed on it (with 220 V, the live from the COM); the SSR input, the one on its label, almost always DC (the + of the board's supply): 220 V there destroys it | README › What each output does; [16 · Big loads: the contactor](../aprender/16-cargas-grandes-contactor.en.md) |
| 1 (recommended) | Independent CO₂ alarm, with contact | in series with the valve, on its output; without an alarm, the output goes straight to the valve | [The CO₂ alarm](alarma-co2.en.md) |
| — | CO₂ valve: normally closed, spring-return solenoid, NPT thread (not BSP). One with a closing capacitor will not work | the output you pick in Devices | 220 V or DC ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)); the DC one takes its own supply, diode and fuse ([What to buy](que-comprar.en.md#co₂-solenoid-valve)); the current, from its datasheet |

## 2. Layout inside the box

**Two zones that do not mix:**

- **Low voltage:** the perfboard (2N2222 and resistors), the supply's 5 V side, the low-voltage terminal block and,
  with the devkit, the ESP32, the capacitor and the IN strip of the modules.
- **220 V:** the supply input, the protections, the relay contact terminals (COM, NO and NC) and the load terminal blocks.

![The Power node panel with the 8DI-8RO: the board on its rail straddling the separation, with the network, the door and the 12 or 24 V supply on top and the relays at the bottom; the dim perfboard and the Wago connectors on top; the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals at the bottom, one with an outlet; apart, which wire goes to each outlet terminal](img/tablero-8di-8ro.en.svg)

With the other boards: [The panel with the ESP32-S3-Relay-6CH](img/tablero-relay-6ch.en.svg) and [The panel with the devkit and relay modules](img/tablero-devkit.en.svg).

Between the two zones, a physical separation: a partition, a cable channel or, at minimum, a gap that no cable
crosses. This is a criterion of this guide; the distance is set by whoever installs it
([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).

**On each relay module,** the coils and the contacts are already on different sides: the INs on one side, the load
terminals on the other. The 5 V cables leave from the IN side, and the 220 V cables from the terminal side. None of
them crosses over the module.

**The DIM and the door** are low voltage next to 220 V terminals: no loose strands
([why](que-pedirle-al-electricista.en.md#3-what-you-show-them)). With the devkit, if the door cable runs next to the
220 V cables, add the 100 nF ([README › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

**Where the cables enter:** each cable through its own cable gland
([Mounting in a humid room](montaje-sala-humeda.en.md)). Low-voltage cables (5 V to the nodes, DIM and door) on
one side, and 220 V cables on the other: a criterion of this guide, so they do not cross when the box is opened.

**Access without disassembly** to the USB and to the board's buttons (BOOT and EN on the devkit)
([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials): same criterion).

**How to label it:**

- **Each output, at its terminal block:** channel, assigned equipment in Devices, and contact (NA or NC; on NC, equipment that should keep running without 5 V). The names and Functions, as in
  [PUESTA §1.4b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-4b).
- **Each cable, at both ends,** with the same.
- **The protections:** which circuit each breaker protects and which load each fuse feeds. The breakers are double-pole: they cut live and neutral (AEA 90364-7-770 §770.16.5).
- **The low-voltage terminal block:** with the devkit, door, GND, DIM−, DIM+; with a Waveshare, DIM−, DIM+.
- **CH1 and CH2 are Lámparas (Lamps) out of the box** (on the devkit, CH1-CH4): once set up as in [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices), the master turns them all on, one after another, on the
  schedule. Before wiring anything that isn't a lamp to one of them, untick **Salida N en Lámparas** on the node's web
  page (for example, **Salida 3 en Lámparas**).
- **On the lid:** the node's name in Canopilot, the date, and which outputs are in use.

## 3. Build stages

Each stage ends with a measured test. **If it fails, you do not move to the next one.** Up to stage 4, everything runs
**without 220 V**: the Waveshare, from its 12 or 24 V supply; the devkit, over USB or from a separate 5 V supply that
feeds the coils (~1 A with the 12 relays) plus the ESP32. A closed 5 V, 2 A or larger supply will do; the central unit, with its 220 V terminals exposed,
does not go on the bench. With a separate supply, common GND; and the devkit, by USB or by VIN, never both at once
([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

**Bench and final build:** on the bench, the module INs and the perfboard are tested with Dupont wires. For the box,
the 2N2222 and its resistors are soldered on the perfboard, with the screw terminal block soldered on. Move it over
pin by pin, one at a time, with the diagram beside you, and repeat the stage's test
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)).

**If a test doesn't pass,** you don't move on to the next one: [14 · Joining wires › If a test does not pass](../aprender/14-unir-cables.en.md#if-a-test-does-not-pass).

![The four build stages of the panel with the ESP32-S3-ETH-8DI-8RO: 1, everything mounted, no wires; 2, the board and its bench; 3, the 5 V output to the nodes; 4, the 220 V](img/tablero-etapas-8di-8ro.en.svg)

With the other boards: [The Relay-6CH panel, stage by stage](img/tablero-etapas-relay-6ch.en.svg) and [The devkit panel, stage by stage](img/tablero-etapas-devkit.en.svg).

### Stage 1 · The box, no electronics

- **What to do:** mount in place, following §2, the DIN rail, the board (the Waveshare on its rail; or the devkit and the modules), the perfboard and the supplies. Holes and cable glands. The protections and the 220 V terminals go in stage 4.
- **Test:** with nothing connected, the devkit goes in with the USB cable plugged in, or the Waveshare with the USB
  plugged in and, if it goes over WiFi, the antenna screwed on; and the lid closes without
  pinching any cables.

### Stage 2 · The board and its bench, no loads

- **With the Waveshare:** the bench in [§5.1](#51-esp32-s3-eth-8di-8ro) (8DI-8RO) or [§5.2](#52-esp32-s3-relay-6ch)
  (Relay-6CH), in full: flashing, outputs, valve, door, adding it and Lámparas.
- **With the devkit:** [§6.1 to §6.3](#6-with-a-wroom-devkit-and-relay-modules): the modules wired, flashing with the
  relay bench, and the DIM and door board.

### Stage 3 · The 5 V output to the nodes

- **What to do:** the central supply's 5 V and GND outputs to the nodes, with one Wago for the +5 V and another for
  the GND, with strain relief and labels.
- **Test:** with no power and no nodes connected, the multimeter in continuity **does not beep** between +5 V and GND
  on any output, and beeps between the +5 V of each output and the supply's +.

![Central 5 V, 5 A supply in the Power node box, a +5 V Wago and a GND Wago, and one cable to each node with 1000 µF; beyond 10 m, a 12 V supply and an LM2596 buck per node](img/alimentacion-5v.en.svg)

### Stage 4 · 220 V (last, with the breakers down)

If you have never wired 220 V, a licensed electrician does the 220 V part
([What to ask the electrician for](que-pedirle-al-electricista.en.md)). You do the rest.

**Before the electrician (you):**

1. [§1.4](../docs/PUESTA-EN-MARCHA.en.md#paso-1-4): the dehumidifier, **before** wiring it.
2. With the devkit, also [§6.4](#64-before-the-electrician-with-the-devkit): adding it, the reboot, the staggering and
   the maximum load. With the Waveshare they are already in its bench.

**220 V (the electrician):**

1. The protections, the supply input and earth, with what they measure before powering up
   ([What to ask the electrician for](que-pedirle-al-electricista.en.md#4-what-it-has-to-measure)).
2. [§1.7](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7): the loads (with the Waveshare, on the channels in [§5.1](#51-esp32-s3-eth-8di-8ro)).
   The valve, with the alarm contact in series if you have one. The lamps, better through a contactor or an SSR
   switched by their channel; straight on the relay only if the inrush current of their drivers fits
   ([16](../aprender/16-cargas-grandes-contactor.en.md#core-theory)).

**Afterwards (you):**

1. [§1.7b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7b): the DIM, with a single driver first.
2. [§1.8](../docs/PUESTA-EN-MARCHA.en.md#paso-1-8): before connecting the gas cylinder.
3. [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices): the Lamps on the master and, with the light sensor and the DIM, their two rules.

**Measured checks:**

- With everything off, earth has continuity to every load and every metal part.
- On power-up, the central supply reads 5.1-5.2 V at its terminals. If not, adjust it
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- Whatever "Bien" says at each step of PUESTA.

## 4. Check photos

One folder per panel, with the photos named by stage (for example `E2-in-modulo8.jpg`). They are for reviewing later
what the closed box no longer shows.

| Stage | What to photograph |
|---|---|
| 1 | The box with everything fixed, before wiring. The two zones marked. |
| 2 | The Power node's card in More → Devices, where the IP can be read. The perfboard from both sides, components and solder joints: the 2N2222 and the resistors legible. With the Waveshare, the board from the front, where the channels can be read. With the devkit, also: each module from the front, with the silkscreen and the relay housing where the current can be read; the JD-VCC jumper **removed**; the IN strip of each module, with the cables and their GPIO; VCC and JD-VCC; the capacitor, where the polarity shows; the devkit pins, on the silkscreen side. |
| 3 | The 5 V outputs labeled, with their strain relief. |
| 4 | With the devkit, the multimeter on VIN with the 12 relays on, before the electrician. Each load terminal block, with its label. The alarm contact in series with the valve output, if you have one. The protections, with the rating visible. The earth. The cable glands. The closed box. |
| Each test | The multimeter on the measured point, with the number legible: VIN, the supply's 5.1-5.2 V, the DIM. |

## 5. With a Waveshare board

They have the ESP32 and the relays (COM, NO and NC, 10 A) on one board: no devkit, relay modules, capacitor or the
panel's 5 V supply ([PINOUT › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)). The box (§2), the
5 V output to the other nodes (stage 3) and the 220 V side (stage 4) are the same. Each board's bench is its stage 2
and replaces PUESTA §1.0 to §1.3b, §1.4b, §1.5 and §1.6, which are for the devkit. Everything goes without 220 V and without
loads, with the multimeter in continuity between COM and NO of the channel named.

### 5.1 ESP32-S3-ETH-8DI-8RO

The recommended one: it goes over WiFi or, if you prefer, over a network cable, and its 8 inputs are isolated. Over WiFi, the antenna is mandatory: it screws onto its SMA connector.

- **Materials:** the board; a 12 or 24 V supply, 1 A or more, into the board's terminal block (it accepts 7 to
  36 V; [What to buy › Waveshare Power and Irrigation nodes supply](que-comprar.en.md#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes));
  the antenna (over WiFi) or a network cable to the router (over cable); the 2N2222 with its two resistors and the door switch, as in §1. The door takes no
  resistor. A DC CO₂ valve of that supply's voltage is powered from it, with no other supply.
- **Factory channels:** CH1 and CH2, «Lámparas» (CH3 and CH4 are added by ticking **Salida N en Lámparas** on the
  node's web page); the rest, free.

![Power node schematic on the 8DI-8RO: lamps on CH1 and CH2, dimming from GPIO1 with a 2N2222 and the door switch between DI1 and DGND](../Nodos/Potencia/diagramas/esquema-s3w.en.png)

**Bench:**

1. **Flash.** Screw the antenna on and leave the network cable unplugged ([why](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)). On
   [canopilot.com](https://canopilot.com), Power node card, **Flash**, board «Waveshare
   ESP32-S3-ETH-8DI-8RO (or ESP32-S3-POE-ETH-8DI-8RO)». Plug the board in over USB, tap **Connect**, pick its port and **Install**.
   Load the WiFi or, if you go by cable, skip it. Then the network cable to the router (if you go by
   cable) and the supply into the terminal block. Check: in
   **More → Devices**, `cp-potencia` shows up as **New**, with its IP: write it down.
2. **Cold start.** Cut the board's supply, wait 10 s and restore it. Good:
   - all with COM–NO open, except the channels on NC: the recipe starts with every output off and «Lámparas» does not turn on by itself.
3. **Outputs.** At `http://<IP>/`, turn **Salida 3**, **Salida 4**, **Salida 5**, **Salida 6** and **Salida 8** on and off: the
   channel beeps when on and stops beeping when off.
4. **Valve.** Turn on **Valvula CO2**: the channel shown by «Puerto de la válvula CO2» (on the node's web page) closes COM–NO and, without touching anything, **opens by itself after
   30 s**.
5. **Door.** Before wiring it, the switch with the multimeter, as in [PUESTA §1.3b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-3b). It
   goes between DI1 and DGND, no resistor. Good: on the node's web page, «Puerta» (Door) reads closed with the
   door closed, open when you open it 1-2 cm and open with a spade connector loose. If it reads backwards, tick
   **Invertir puerta** (Invert door) on the node's web page; inverted, a loose spade connector reads closed. How an input is read: [06 · GPIO, pull-up and pull-down](../aprender/06-gpio-pull-ups.en.md).
6. **Adding and Lámparas.** Add it as in [PUESTA §1.4b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-4b), with the channels in the table
   below. Before it is added, «Lámparas» does not turn on from the node's web page: the master only gives
   permission to an added device. Then, at `http://<IP>/`, turn **Lámparas** off: CH1 and CH2 open together. Turn it
   on: CH1 closes and, 2 s later, CH2 («Espera entre lámparas»: 2 s from the factory on this board). **Escalonar
   lámparas** comes ticked: leave it that way.
7. **Reboot.** With «Lámparas» on and the multimeter on COM–NO of CH1, tap **Reiniciar** (Restart) on the node's web
   page. Good: when the recipe comes back, the channels stay open and «Lámparas» stays off until you or the master turn
   it on. Then turn on **Valvula CO2** and reboot the same way: the valve port stays open and does not close again by itself;
   since the pulse was cut short, **Valvula CO2** does not open again until 15 min later. *(What the recipe does;
   not measured on the bench.)*

**Dim:** the 2N2222 as with the devkit, with the base (through its 1 kΩ) to GPIO1, pin 23 of the 2×14 header, and the
emitter to that header's GND. It is tested in stage 4, in [PUESTA §1.7b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7b), with GPIO1
instead of GPIO32.

**Channels:** when adding it (step 6) and when wiring (stage 4, PUESTA §1.7) these go, which repeat the devkit ones
where they can; the Function is changed in Devices:

| Channel | Load | Contact |
|---|---|---|
| CH1 and CH2 | lamps 1 and 2 | COM–NO |
| CH3 and CH4 | lamps 3 and 4 (ticking **Salida 3 en Lámparas** and **Salida 4 en Lámparas**), or the Function you pick for them | COM–NO |
| CH5-CH8 | the Function you pick for them | COM–NO or COM–NC, as you choose in the master |

The CO₂ valve, if you have an alarm, takes its contact in series.

### 5.2 ESP32-S3-Relay-6CH

It goes over WiFi, with 6 relays and no inputs of its own: the door and the dim go to its H1 expansion header. For a
Power node that must not go down, the 8DI-8RO is the better choice: it can go over a cable and its inputs are isolated.

- **Materials:** the board; the same 12 or 24 V supply as the 8DI-8RO, into its terminal block (it accepts 7 to
  36 V); the 2N2222 with its two resistors and the door switch, as in §1; a 1 kΩ resistor, only if the door cable is
  long.
- **Factory channels:** CH1 and CH2, «Lámparas» (CH3 and CH4 are added by ticking **Salida N en Lámparas**); the rest, free. For a device on NC, wire it on COM–NC
  and choose NC on the master (Devices › Configure CHN › Contact).
- **Do not use** GPIO21 (it is the buzzer) or GPIO38 (the LED).

![Power node schematic on the Relay-6CH: lamps on CH1 and CH2, dimming from IO5 on the H1 header with a 2N2222 and the door switch between IO4 and GND](../Nodos/Potencia/diagramas/esquema-s3w6.en.png)

![The Power node panel with the Relay-6CH: the board on its rail straddling the separation, with the door, the dim and the 12 or 24 V supply on top and the relays at the bottom; the dim perfboard and the Wago connectors on top; the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals at the bottom, one with an outlet; apart, which wire goes to each outlet terminal](img/tablero-relay-6ch.en.svg)

![The four build stages of the panel with the ESP32-S3-Relay-6CH: 1, everything mounted, no wires; 2, the board and its bench; 3, the 5 V output to the nodes; 4, the 220 V](img/tablero-etapas-relay-6ch.en.svg)

**Bench:** the same steps as on the 8DI-8RO, with these differences:

1. **Flash:** board «Waveshare ESP32-S3-Relay-6CH». At the end you give it the WiFi
   ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)). Check: in **More →
   Devices**, `cp-potencia` shows up as **New**, with its IP: write it down.
2. **Cold start:** all with COM–NO open, except the channels on NC.
3. **Outputs:** **Salida 3**, **Salida 4** and **Salida 5**.
4. **Valve:** as on the 8DI-8RO, with the port between CH1 and CH6.
5. **Door:** the switch between GPIO4 of the H1 header and GND of H1. It uses the ESP32-S3's internal resistor; with a
   long cable, add the 1 kΩ between GPIO4 and 3V3. What you check is the same.
6. **Adding and Lámparas:** CH2 closes 60 s after CH1 (the factory wait on this board).
7. **Reboot:** the same.

**Dim:** the 2N2222 base (through its 1 kΩ) to GPIO5 of the H1 header, and the emitter to GND of H1.

**Channels:** CH1 and CH2, lamps; CH3 and CH4, lamps 3 and 4 or two devices; CH5 and CH6, the Function you pick for them.
The CO₂ valve, if you have an alarm, takes its contact in series.

## 6. With a WROOM devkit and relay modules

The ESP32 on a devkit, with an 8-relay module (CH1-CH8) and, if you need more outputs, a 4-relay one for the lamps
(CH1-CH4); with both, the 8 moves to CH5-CH12. It is
stage 2 with the devkit, plus what goes before the electrician; each bench step is in
[PUESTA §1](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads).

![The Power node panel with the devkit and relay modules: the ESP32 and the dim perfboard on top, the central supply and the 8-relay and 4-relay modules straddling the separation; the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals at the bottom, one with an outlet; apart, which wire goes to each outlet terminal](img/tablero-devkit.en.svg)

![The four build stages of the panel with the devkit: 1, everything mounted, no wires; 2, the board and its bench; 3, the 5 V output to the nodes; 4, the 220 V](img/tablero-etapas-devkit.en.svg)

### 6.1 The ESP32 and the modules, wired

- **What to do** ([PUESTA §1.0](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0),
  [PINOUT › Modules](../Nodos/Potencia/PINOUT.en.md#8-relay-module-active-low)):
  - remove the JD-VCC jumpers;
  - the INs to the GPIO of each channel. **With a single module:** the 8 on CH1-CH8 (IN1-IN8 to GPIO16, 17, 18, 19,
    21, 22, 23 and 25) and the 4 alone on CH1-CH4 (IN1-IN4 to GPIO16, 17, 18 and 19). **With 8 + 4:** the 4 to CH1-CH4
    (the lamps, GPIO16 to 19) and the 8 to CH5-CH12 (IN1-IN8 to GPIO21, 22, 23, 25, 13, 33, 4 and 27). If you start with a single 8-relay module and add the 4
    later, the 8's wires shift to CH5-CH12;
  - VCC to 3V3 and JD-VCC to 5 V;
  - the 1000 µF capacitor between VIN and GND, respecting the polarity.
- **Test:** [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0b) on each module, before flashing. Note "active-low" or
  "active-high", and the current printed on the relay housing.
- **If it is active-high:** flashing from the browser won't do. Change `reles_invertidos` to `"false"` (the `reles_invertidos:` line of
  `Nodos/Potencia/potencia.yaml`) and flash with ESPHome
  ([Installing › No browser](instalar.en.md#no-browser-flashing-with-esphome)). Active-low, the usual case: carry on with the browser.

### 6.2 Flashing and the relay bench

- **What to do:** flash the recipe and run the relay bench, still with no loads.
- **Test:**
  1. Flash: on [canopilot.com](https://canopilot.com), Power node card, **Flash**, board «ESP32 devkit, 38 or 30
     pins». Plug in the devkit over USB, tap **Connect**, pick its port and **Install**; at the end you give it
     the WiFi ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)). Check: in
     **More → Devices**, `cp-potencia` shows up as **New**, and its card shows the IP: write it down.
  2. Then, [§1.2](../docs/PUESTA-EN-MARCHA.en.md#paso-1-2) (cold start). What turns **Lámparas** on (§1.5, §1.6 and the
     measurement with everything on) goes in §6.4, after adding it: before that, the master gives Lámparas no
     permission.

### 6.3 The low-voltage board: DIM and door

- **What to do** ([Power PINOUT](../Nodos/Potencia/PINOUT.en.md)):
  - the 2N2222 with its two resistors. Its pinout varies by manufacturer: follow the datasheet of the one you have;
  - the 1 kΩ door pull-up, and the 100 nF if they go in.
- **Test:**
  - [§1.3](../docs/PUESTA-EN-MARCHA.en.md#paso-1-3), the valve, with «Valvula CO2» ON from the node web (it cuts off by itself after 30 s).
  - [§1.3b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-3b), the door.
  - The DIM cannot be tested without a lamp driver: that waits for stage 4.

### 6.4 Before the electrician, with the devkit

1. [§1.4b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-4b): adding the Power node in **More → Devices**.
2. [§1.5](../docs/PUESTA-EN-MARCHA.en.md#paso-1-5) (reboot) and [§1.6](../docs/PUESTA-EN-MARCHA.en.md#paso-1-6) (staggered).
3. The maximum load, still without 220 V: with the devkit powered by VIN, without USB, and the coils from the same
   supply. On the node's web page, `http://<IP>/`: untick **Escalonar lámparas** (Stagger lamps) and turn on **Lámparas**.
   **Salida 5, 6, 8, 9, 10, 11 and 12**, from the master's Status → Outputs with **ON** (from the node's web page, the
   master turns off within seconds the ones with a Function: they are left on with no owner; a compressor can take up
   to 5 min, its minimum off time); the ones that do not show up there, from the node's web page. Outputs on NC, off (with the output off, its coil is energized; if the master turns it on, **OFF** in Status). Finally turn on
   **Valvula CO2** on the node's web page, which switches itself off after 30 s. Within those 30 s, measure between
   VIN and GND on the devkit. With the supply at 5.1-5.2 V it must read 4.8 V or more (a criterion of this guide):
   less means a cable or a terminal is not delivering. The regulator needs ~4.3 V
   ([02](../aprender/02-tension-corriente-gnd.en.md)); the rest is margin. Afterwards, **AUTO** on the ones you drove
   from Status and tick **Escalonar lámparas** again.

## Keep reading

- [Commissioning checklist (to print)](checklist-puesta-en-marcha.en.md): tick each step.
- [Power PINOUT](../Nodos/Potencia/PINOUT.en.md) and [Power README](../Nodos/Potencia/README.en.md).
- [All guides](README.en.md).
