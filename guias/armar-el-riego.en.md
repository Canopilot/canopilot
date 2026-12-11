[Español](armar-el-riego.md) · **English**

# Assembling the irrigation node

The irrigation node drives, with a 4- or 8-channel relay module:

- the irrigation pump;
- up to six zones, one valve per zone (on an ESP32-C3 SuperMini, up to two).

It also reads the two float switches of the solution tank: with the tank empty, irrigation locks out on its own at the node, without going through
WiFi. **Everything is optional:** wire only what you use. The minimum is the pump; with a demand or gravity pump, zones only ([README](../Nodos/Riego/README.en.md#what-each-output-does)).

Draining is up to you: a direct drain or your own pump, separate from the system.

The pump or valves can be 220 V. That part goes last, with the breakers off, and if you've never wired 220 V, a licensed electrician does it.

**Before you start:** [00 · Safety](../aprender/00-seguridad.en.md), [04 · Multimeter](../aprender/04-multimetro.en.md),
[06 · GPIO and pull-ups](../aprender/06-gpio-pull-ups.en.md) and [07 · Relays](../aprender/07-reles.en.md).

## 1. Parts list

They are in the [PINOUT › Materials](../Nodos/Riego/PINOUT.en.md#materials), which travels with the node's folder. The tools are in [Tools](herramientas.en.md).

## 2. Layout

- **The solution tank**, a few meters from the node: the float switches are read by cable. Their heights: [README › Float switches](../Nodos/Riego/README.en.md#nutrient-solution-tank-float-switches).
- **The relay module:** loads on **NO** (normally open; marked NO on the board), between COM and NO. Without 5 V or during a reboot, the relay
  drops out and everything stays off, with the valves closed. With the node hung, the pin stays as it was until the
  watchdog restarts the board. If one load is 220 V and the rest is low voltage, leave one
  channel free between them
  ([PINOUT › Relay module](../Nodos/Riego/PINOUT.en.md#relay-module-4-or-8-channels)).
- **With 220 V**, the box with two zones, like the panel: low voltage on one side, 220 V on the other, and the module
  straddling both (this guide's criterion, as in [Assembling the panel](armar-el-tablero.en.md)).

### Hydraulics

The node switches the pump on and opens the valves; the rest of the water is your installation. It is built before the
loads and tested with water in stage 5.

- **Tank and pump:** the pump intake always under water: a pump that sucks air runs dry, and that is what CORTE is for,
  3-5 cm above the intake (stage 2). The pump does not start against all the valves closed: it waits for
  «Bomba demora apertura» (pump opening delay, 10 s from the factory) after a zone opens. It cuts out after «Bomba max»
  of running (600 s from the factory) and rests «Bomba descanso» (24 min)
  ([README › Protections](../Nodos/Riego/README.en.md#protections-factory-defaults)).
- **Valves per zone:** one per zone, all connected to the same pipe that leaves the pump, each with its own branch. The motorized
  ones need about 30 s open to charge the capacitor that closes them: the node keeps them open at least
  «Zona min abierta» (minimum open time, 30 s from the factory)
  ([README › What each output does](../Nodos/Riego/README.en.md#what-each-output-does)).
- **Hoses and connections:** the pipe between the pump and the valves should not narrow in the middle, because the
  narrowest stretch sets the flow. Each joint, with its clamp (hose) or with PTFE tape (thread). NPT and BSP look alike
  but are not the same thread: a mixed joint leaks, so check the thread of each part and use the adapter. If the
  solution carries sediment, a mesh filter before the valves keeps the drippers from clogging.
- **Priming:** when a zone opens there is air in the hose until water comes out of the drippers. That time is measured
  per zone and entered in «Priming (s)» ([Irrigate › 5](recorrido-riego.en.md#5-set-it-up-on-the-master)). A zone that
  is farther or higher takes longer.
- **Losses:**
  - Pressure: the longer the zone and the more drippers it has, the less comes out of each one. With the measuring cup,
    measure the first dripper and the last for 1 minute ([Irrigate › 5](recorrido-riego.en.md#5-set-it-up-on-the-master));
    if the last one gives quite a lot less, split the zone in two, each with its own valve, before adding drippers.
  - Water: with the pump running and the zone open, run a dry hand over every joint. One that drips is tightened with
    the pump stopped.

## 3. Assembly stages

Each stage ends with a measured test. **If it doesn't pass, you don't move on to the next one.** Up to stage 3, with no loads
connected and no 220 V: the devkit over USB, or with a separate 5 V supply that powers the coils, with common GND. USB and
the supply are never on at the same time ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

**Bench and final build:** on the bench, everything with Dupont wires on the breadboard, on USB. For the box,
soldered on perfboard (the supply comes in through a screw terminal soldered to it) or on a terminal shield. Move it
over pin by pin, one at a time, with the diagram beside you, and repeat the stage's test
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)).

**If a test doesn't pass:** switch off and unplug, check the polarity and every wire against the PINOUT, try another
USB cable and, if it still doesn't pass, open an issue with that stage's photo ([CONTRIBUTING](../CONTRIBUTING.en.md)).

### Stage 1 · The relay module and flashing

- **What to do** ([PINOUT › Relay module](../Nodos/Riego/PINOUT.en.md#relay-module-4-or-8-channels)):
  - remove the JD-VCC jumper;
  - IN1 to GPIO16 (pump), IN2 to GPIO17 (zone 1), IN3 to GPIO18 (zone 2) and the rest per the PINOUT table. On the
    C3 SuperMini: pump to GPIO4, zone 1 to GPIO5 and zone 2 to GPIO6, and there are no more zones;
  - VCC to 3V3, JD-VCC to +5 V and GND to GND;
  - the 1000 µF capacitor between VIN and GND, respecting polarity.
- **Test:**
  1. Before flashing, [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.en.md) on the module: note whether it triggers low or high.
     **If it triggers high,** flashing from the browser won't do: change `reles_invertidos` to `"false"` (line 38 of
     `Nodos/Riego/riego.yaml`) and flash with ESPHome
     ([Installing › No browser](instalar.en.md#no-browser-flashing-with-esphome)). Low, the usual case: go on to step 2.
  2. Flash: on [canopilot.com](https://canopilot.com), Irrigation card, **Flash**. Pick your board, plug it in over
     USB, tap **Connect**, pick its port and **Install**; at the end you give it the Wi-Fi
     ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)). Check: in
     **More → Devices**, **Riego 1** (the second one, **Riego 2**) shows up as **New**, and its card shows the IP.
  3. From the node's web page, `http://<IP>/`, each channel you use clicks when switched on **and when switched off**
     ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). With the node off and during a
     reboot, no relay stays on.

### Stage 2 · The solution tank float switches

- **What to do** ([PINOUT › Float switches](../Nodos/Riego/PINOUT.en.md#nutrient-solution-tank-float-switches)):
  - test both reed switches with the tester before installing them. They have an M16 thread (16 mm hole) and are
    reversed by flipping the float on its stem: mount them so the contact **closes when in water** and opens when dry, each
    one at its height (CORTE, 3-5 cm above the irrigation pump's intake);
  - for each one, on the node's board: 10 kΩ from the GPIO to 3V3, 100 nF from the GPIO to GND and 1 kΩ in series toward the cable;
  - BAJO to GPIO27 and CORTE to GPIO32 (C3: GPIO10 and GPIO20); the other wire of each float switch, to GND;
  - on the master's web page, **More → Devices** › the irrigation device › **Edit device** › **Advanced**, tick «Flotantes instalados» (Floats installed) and Save. It stays
    stored on the node.
- **Test** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.en.md), row «Riego (tanque de solución)»):
  - wetting and drying each one, the sensor in Devices and the node's log follow the change;
  - with CORTE dry the pump does not start, and the log says «bomba: trabada por tanque de solución vacío» (pump: locked by empty solution tank) just once;
  - with BAJO dry, «Tanque de riego bajo» (Irrigation tank low) turns on and irrigation runs;
  - a cut wire reads as dry: that is the fail-safe.

### Stage 3 · The central supply

- **What to do:** unplug the USB. A 1 mm² wire per pole from the supply to the node's terminal block, which goes to
  VIN (+5 V) and GND, and JD-VCC on those same 5 V
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- **Test:** with WiFi active and all the relays you use on, measure between VIN and GND **at the node**. With the
  supply at 5.1-5.2 V it must read 4.8 V or more (the criterion in [Assembling the panel](armar-el-tablero.en.md)).

### Stage 4 · The loads (last, with the breakers off)

If you've never wired 220 V, a licensed electrician does this stage
([what to ask for](que-pedirle-al-electricista.en.md)).

**What to do, in order** ([PINOUT › Power](../Nodos/Riego/PINOUT.en.md#power-supply)):

1. Each valve, on the bench before installing it: powered for about 30 s at the voltage on its label and then without
   power, it must end up **closed** ([README](../Nodos/Riego/README.en.md#what-each-output-does)): blow through it or
   run water through it, and nothing gets through. If it is 220 V, the electrician does this test too.
2. For each load, one wire from its supply (the live if it is 220 V, the + if DC) to the COM of its relay, with
   the fuse before it; the NO goes to the load. A DC load has its own supply, at the voltage on its label, separate
   from the node's 5 V one.
3. The other wire (neutral or −), direct to the load. With 220 V, the earth wire also goes direct; if DC, the diode
   in parallel with the load, with the band (the cathode) on the + side.
4. Before energizing: box closed, cable glands and earth continuity
   ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).

**Test:** each output switches on the load named after it, and when it is switched off the load stops and the valve closes.

### Stage 5 · Onboarding in Canopilot and the first irrigation

- **What to do:** in **More → Devices**, the irrigation pump with role **Pump** and each wired zone with its role, from **Zone 1** to **Zone 6** (on the C3, up to **Zone 2**). The three signals that come from the two float switches («Tanque de riego bajo», «Riego trabado por tanque vacío» and «Flotantes incoherentes»), with role **Fault** ([PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md)). On the same card, **Edit device** › **Advanced**, set «Zona max abierta» (max zone open) longer than the longest watering you will give (for the 1-minute test, 120 s) and **Save**: at 0, the factory value, no zone opens ([README › Protections](../Nodos/Riego/README.en.md#protections-factory-defaults)).
- **Test:** with water in the tank, **More → Operate → Irrigation**: pick a zone, 1 minute, and tap **Irrigate**. It waters the right zone, the sequence is visible, and it stops by itself ([PUESTA §4](../docs/PUESTA-EN-MARCHA.en.md)).

## 4. Control photos

One folder per node, with the photos named by stage (for example `E2-flotantes.jpg`).

| Stage | What to photograph |
|---|---|
| 1 | The module from the front, with the JD-VCC jumper **removed** and the current rating printed on a relay. The IN strip with its GPIO. The irrigation node's **New** card in More → Devices, where the IP can be read. |
| 2 | Each float switch mounted, and its three components on the board. |
| 3 | The multimeter on VIN with the relays on, with the number readable. |
| 4 | Each load terminal block labeled. The fuses. The earth. The diodes on the DC loads. The box closed. |

## Keep reading

- [PINOUT of the irrigation node](../Nodos/Riego/PINOUT.en.md) and its [README](../Nodos/Riego/README.en.md).
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md): §2, §3 and §4.
- [Where each sensor goes](donde-va-cada-sensor.en.md#irrigation).
- [Mounting in a humid room](montaje-sala-humeda.en.md).
- [All guides](README.en.md).
