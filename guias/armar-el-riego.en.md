[Español](armar-el-riego.md) · **English**

# Assembling the Irrigation node

The irrigation node drives, with a 4- or 8-channel relay module (or a Waveshare board that already has them: [§5](#5-with-a-waveshare-board)):

- the irrigation pump;
- up to six zones, one valve per zone (on an ESP32-C3 SuperMini, up to two; on the Waveshare Relay-6CH, up to five).

It also reads the two float switches of the solution tank: with the tank empty, irrigation locks out on its own at the node, without going through
WiFi. **Everything is optional:** wire only what you use. The minimum is the pump, with `bomba_sin_valvulas: "true"` in the recipe (that is flashed with ESPHome: the browser binary has `"false"` and it does not change without recompiling); with a demand or gravity pump, zones only ([README](../Nodos/Riego/README.en.md#what-each-output-does)).

Draining is up to you: a direct drain or your own pump, separate from the system.

The pump or valves can be 220 V: that part goes last, with the breakers off
([stage 4](#stage-4--the-loads-last-with-the-breakers-off)).

**Before you start:** [00 · Safety](../aprender/00-seguridad.en.md), [04 · Multimeter](../aprender/04-multimetro.en.md),
[06 · GPIO, pull-up and pull-down](../aprender/06-gpio-pull-ups.en.md) and [07 · Relays](../aprender/07-reles.en.md).

## 1. Parts list

They are in the [PINOUT › Materials](../Nodos/Riego/PINOUT.en.md#materials), which travels with the node's folder. The tools are in [Minimal tools](herramientas.en.md).

## 2. Layout

- **The solution tank**, a few meters from the node: the float switches are read by cable. Their heights: [README › Float switches](../Nodos/Riego/README.en.md#nutrient-solution-tank-float-switches).
- **The relay module:** loads on **NO** (normally open; marked NO on the board), between COM and NO. Without 5 V or during a reboot, the relay
  drops out and everything stays off, with the valves closed. With the node hung, the pin stays as it was until the
  watchdog restarts the board. If one load is 220 V and the rest is low voltage, leave one
  channel free between them
  ([PINOUT › Relay module](../Nodos/Riego/PINOUT.en.md#relay-module-4-or-8-channels)).
- **With 220 V**, the box with two zones, like the panel: low voltage on one side, 220 V on the other, and the module
  straddling both (this guide's criterion, as in [Assembling the control panel](armar-el-tablero.en.md)).

### Hydraulics

The node switches the pump on and opens the valves; the rest of the water is your installation. It is built before the
loads and tested with water at the first irrigation ([Irrigate › 6](recorrido-riego.en.md#6-check-that-it-works)).

![Cutaway solution tank with the pump intake, the CORTE float switch 3-5 cm above the intake and BAJO 2 dm higher in the example; the pump, the shared pipe, the mesh filter and one valve per zone down to the drippers](img/riego-tanque.en.svg)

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

Each stage ends with a measured test. **If it doesn't pass, you don't move on to the next one**
([what to do](../aprender/14-unir-cables.en.md#if-a-test-does-not-pass)). First on the bench, with Dupont wires on the
breadboard; for the box, on perfboard or on a terminal shield
([14 · Joining wires › From the bench to the box](../aprender/14-unir-cables.en.md#from-the-bench-to-the-box)). Up to
stage 3, with no loads connected and no 220 V. In stages 1 and 2, the devkit over USB, with JD-VCC from the devkit's 5V/VIN pin; if the coils need more, a separate 5 V supply only to JD-VCC, with common GND; on the 5V/VIN, never USB and the supply at the same time ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

### Stage 1 · The relay module and flashing

- **What to do** ([PINOUT › Relay module](../Nodos/Riego/PINOUT.en.md#relay-module-4-or-8-channels)):
  - remove the JD-VCC jumper;
  - VCC to 3V3, JD-VCC to +5 V and GND to GND;
  - the 1000 µF capacitor between VIN and GND, respecting polarity;
  - after test 1, IN1 to GPIO16 (pump), IN2 to GPIO17 (zone 1), IN3 to GPIO18 (zone 2) and the rest per the PINOUT table. On the
    C3 SuperMini: pump to GPIO4, zone 1 to GPIO5 and zone 2 to GPIO6, and there are no more zones.
- **Test:**
  1. Before flashing, [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0b) on the module: note whether it triggers low or high.
     **If it triggers high, or if you go with the pump alone,** flashing from the browser won't do: change `reles_invertidos` to `"false"` or `bomba_sin_valvulas` to `"true"` (the lines with those names, among the substitutions) of
     `Nodos/Riego/riego.yaml` and flash with ESPHome
     ([Installing › No browser](instalar.en.md#no-browser-flashing-with-esphome)). If not, go on to step 2.
  2. Flash the Irrigation node ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).
     Check: in **More → Devices**, **Riego 1** (the second one, **Riego 2**) shows up as **New**, and its card shows the IP.
  3. From the node's web page, `http://<IP>/`, set «Zona max abierta» (Zone max open) to 60 for now: at 0, the factory
     value, no zone opens (the real value goes in the [walkthrough](recorrido-riego.en.md)). Each zone you use clicks
     when switched on **and when switched off**; the pump, with a zone on and 10 s later («Bomba demora apertura»), or
     on its own if you set `bomba_sin_valvulas: "true"`
     ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). With the node off and during
     a reboot, no relay stays on.

### Stage 2 · The solution tank float switches

- **What to do** ([PINOUT › Float switches](../Nodos/Riego/PINOUT.en.md#nutrient-solution-tank-float-switches)):
  - test both reed switches with the multimeter before installing them. They have an M16 thread (16 mm hole) and are
    reversed by flipping the float on its stem: mount them so the contact **closes when in water** and opens when dry, each
    one at its height (CORTE, 3-5 cm above the irrigation pump's intake);
  - for each one, on the node's board: 10 kΩ from the GPIO to 3V3, 100 nF from the GPIO to GND and 1 kΩ in series toward the cable;
  - BAJO to GPIO27 and CORTE to GPIO32 (C3: GPIO10 and GPIO20); the other wire of each float switch, to GND;
  - on the master's web page, **More → Devices** › the irrigation card, still **New** › the **Add** drop-down › **Advanced** › «Others», tick «Flotantes instalados» (Floats
    installed) and tap the **Save** of that group (not the **Add** button at the bottom: the onboarding is [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego)). It stays stored on the node; after adding it, the same setting is under **Edit device** › **Advanced**.
- **Test** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes), row «Riego (tanque de solución)»):
  - wetting and drying each one, the sensor in Devices and the node's log follow the change;
  - with CORTE dry the pump does not start, and the log says «bomba: trabada por tanque de solución vacío» (pump: locked by empty solution tank) just once;
  - with BAJO dry, «Tanque de riego bajo» (Irrigation tank low) turns on and irrigation runs;
  - a cut wire reads as dry: that is the fail-safe.

### Stage 3 · The central supply

- **What to do:** unplug the USB. A wire from the supply to the node's terminal block, which goes to VIN (+5 V) and GND,
  and JD-VCC on those same 5 V ([which cable and which supply](que-comprar.en.md#power-supplies)).
- **Test:** with WiFi active and all the relays you use on, measure between VIN and GND **at the node**. With the
  supply at 5.1-5.2 V it must read 4.8 V or more (the criterion in [Assembling the control panel](armar-el-tablero.en.md)).

### Stage 4 · The loads (last, with the breakers off)

If you've never wired 220 V, a licensed electrician does this stage
([What to ask the electrician for](que-pedirle-al-electricista.en.md)).

**What to do, in order** ([PINOUT › Power](../Nodos/Riego/PINOUT.en.md#power-supply)):

1. Each valve, on the bench before installing it: powered for about 30 s at the voltage on its label and then without
   power, it must end up **closed** ([README](../Nodos/Riego/README.en.md#what-each-output-does)): blow through it or
   run water through it, and nothing gets through. If it is 220 V, the electrician does this test too.
2. For each load, one wire from its supply (the live if it is 220 V, the + if DC) to the COM of its relay, with
   a fuse before it (recommended); the NO goes to the load. A DC load has its own supply, at the voltage on its label, separate
   from the node's 5 V one. With a 24 VAC valve, one of the two wires of its transformer's secondary (the 24 V side)
   goes to COM, and the transformer stays powered all the time. A load that does not fit the relay goes with a contactor: [16 · Big loads: the contactor](../aprender/16-cargas-grandes-contactor.en.md).
3. The other wire (neutral or −), direct to the load. With 220 V, the earth wire also goes direct; if DC, the diode
   in parallel with the load, with the band (the cathode) on the + side. A 24 VAC valve is AC: it goes without a
   diode, with its transformer.
4. Before energizing: box closed, cable glands and earth continuity
   ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).

![The live (or the +) goes through the fuse to COM and from NO to the load; neutral, earth and − go direct; on DC, a diode on the load terminals with its band on the + side; on AC, no diode](img/carga-en-rele.en.svg)

**Test:** each output switches on the load named after it, and when it is switched off the load stops and the valve closes.

## 4. Control photos

One folder per node, with the photos named by stage (for example `E2-flotantes.jpg`).

| Stage | What to photograph |
|---|---|
| 1 | The module from the front, with the JD-VCC jumper **removed** and the current rating printed on a relay. The IN strip with its GPIO. The irrigation node's **New** card in More → Devices, where the IP can be read. |
| 2 | Each float switch mounted, and its three components on the board. |
| 3 | The multimeter on VIN with the relays on, with the number readable. |
| 4 | Each load terminal block labeled. The fuses. The earth. The diodes on the DC loads. The box closed. |

## 5. With a Waveshare board

They have the ESP32 and the relays (COM, NO and NC, 10 A) on one board and are powered through their terminal block, with a
7 to 36 V supply
([What to buy › Waveshare Power and Irrigation nodes supply](que-comprar.en.md#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes)): no relay
module, JD-VCC jumper, 1000 µF capacitor or 5 V cable to the central supply. So there is no stage 3, and in stage 1 there
is no module to wire and no polarity to note: the test, before flashing and with the board unpowered, is the multimeter
in continuity on each relay you use. COM–NC beeps and COM–NO does not; if COM–NO beeps, that relay is stuck. The layout (§2) and the loads (stage 4) are the same: pump and valves, on
COM and NO of their relay ([PINOUT › Waveshare boards](../Nodos/Riego/PINOUT.en.md#waveshare-boards)). In stage 4, a
DC pump or valve of that supply's voltage does not take another one: its + and − come from the same supply, with the
fuse before the COM (recommended), if that supply also delivers its current.

If you go with the pump alone, flash with ESPHome and change `bomba_sin_valvulas` to `"true"` on the `bomba_sin_valvulas:`
line of `Nodos/Riego/riego.yaml`, which both Waveshare recipes include.

### 5.1 ESP32-S3-ETH-8DI-8RO

It goes over WiFi or, if you prefer, over a network cable, and its inputs are isolated. Over WiFi, the antenna is mandatory: it screws onto its SMA connector. Recipe `riego-s3.yaml`: the pump
on CH1 and zones 1 to 6 on CH2-CH7; CH8 stays free.

![Irrigation diagram on the 8DI-8RO: the pump and zones on their relays, and the float switches between DI1, DI2 and DGND](../Nodos/Riego/diagramas/esquema-s3w.en.png)

- **Stage 1:** the §5 test instead of step 1, and steps 2 and 3. Screw the antenna on and leave the network cable unplugged ([why](../Nodos/Riego/PINOUT.en.md#waveshare-boards)).
  When flashing, board «Waveshare ESP32-S3-ETH-8DI-8RO (or ESP32-S3-POE-ETH-8DI-8RO)»: load the WiFi or, if you
  go by cable, skip it. Then the network cable to the router (if you go by cable) and the supply on the terminal block.
- **Stage 2:** BAJO between **DI1** and **DGND**, and CORTE between **DI2** and **DGND**, with no resistors or capacitor:
  the inputs are isolated by an optocoupler. The rest is the same: test them with the multimeter, mount them so they close
  in water and tick «Flotantes instalados». In water the board reads wet; open or with a cut wire it reads dry and locks
  the pump.

### 5.2 ESP32-S3-Relay-6CH

The recommended one: it runs over WiFi, with 6 relays. Recipe `riego-s3-6ch.yaml`: the pump on CH1 and zones 1 to 5 on CH2-CH6; there is no
zone 6. For an irrigation that does not depend on WiFi, the 8DI-8RO is the better choice.

![Irrigation diagram on the Relay-6CH: the pump and zones on their relays, and the float switches on IO4 and IO5 with their resistors](../Nodos/Riego/diagramas/esquema-s3w6.en.png)

- **Stage 1:** the §5 test instead of step 1, and steps 2 and 3. When flashing, board «Waveshare ESP32-S3-Relay-6CH»; at the end you give it the WiFi
  ([Installing › 3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).
- **Stage 2:** BAJO to **IO4** (GPIO4) and CORTE to **IO5** (GPIO5) of the H1 header, and the other wire of each float
  switch to GND of H1. For each one, the same parts as on the devkit: 10 kΩ from the GPIO to 3V3, 100 nF from the GPIO to
  GND and 1 kΩ in series toward the cable. Do not use GPIO21 (it is the buzzer) or GPIO38 (the LED).

## Keep reading

- [How do I irrigate a zone?](recorrido-riego.en.md): adding it to the master, priming and the first irrigation.
- [Where each sensor goes](donde-va-cada-sensor.en.md#irrigation).
- [Mounting in a humid room](montaje-sala-humeda.en.md).
- [All guides](README.en.md).
