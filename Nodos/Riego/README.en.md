[Español](README.md) · **English**

# RIEGO (Irrigation node)

**What it lets you do:** irrigate: the pump and up to six zones, with the schedule on the master; with the float
switches, it does not irrigate with the tank empty. The master is enough: it does not need the Power node.
Walkthrough: [Irrigate](../../guias/recorrido-riego.en.md).

**What you need:** an ESP32-WROOM-32 devkit, a 4 or 8-channel relay module, a 1000 µF capacitor, 5 V cable to the
central power supply, an IP65 box, the pump and one valve per zone that closes on its own without power. If you have
never wired 220 V, a licensed electrician does that part
([What to ask the electrician](../../guias/que-pedirle-al-electricista.en.md)). The full list, in
[PINOUT › Materials](PINOUT.en.md#materials);
what to look for in each part, in [What to buy](../../guias/que-comprar.en.md).

ESP32 WROOM-32 (38- or 30-pin devkit, `esp32dev`) with a relay module (active low), 4 or 8 channels. It drives the irrigation pump and up to six zones
(one valve per zone, that closes by itself without power); each load can run on 220 V or on a
separate supply, and zones and floats are optional. It reads the two float switches in the nutrient solution tank: with the tank empty, irrigation locks itself
on the node, without going through WiFi; it works as long as the tank is a few meters from the node. Draining is not part of the system: a direct drain or your
own pump, separately.

The nutrient solution tank float switches come off from the factory: «Flotantes instalados» (Floats installed) stays
unticked until you install them.

- **Node web page:** [web.html](web.html), interactive pinout, wiring, flashing and bench. It opens on its own, no internet needed.
- Recipe: [`riego.yaml`](riego.yaml) (this folder).
- Build: copy [`secrets.example.yaml`](secrets.example.yaml) to `secrets.yaml`, fill it in, and run `esphome run riego.yaml` (ESPHome 2026.8.2). The shared parts it uses (components, packages and general docs) are in `comun/`.
- Pin-by-pin wiring: [PINOUT.md](PINOUT.en.md). Diagram: [diagramas/esquema.png](diagramas/esquema.png).
- Bench and commissioning: [`comun/docs/PUESTA-EN-MARCHA.md`](comun/docs/PUESTA-EN-MARCHA.en.md) §2 (irrigation) and §3 (alerts).
- Why each output is built this way: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.en.md) §2 (row "Riego" (Irrigation)) and §3 (power supply).

## What each output does

| Output | GPIO | Load | Contact | Without 5 V or during a reboot |
|---|---|---|---|---|
| Pump | 16 | irrigation pump | COM–NO (recommended) | released: off |
| Zone 1 | 17 | motorized ball valve | COM–NO (recommended) | released: the valve closes |
| Zone 2 | 18 | motorized ball valve | COM–NO (recommended) | released: the valve closes |
| Zone 3 | 21 | motorized ball valve | COM–NO (recommended) | released: the valve closes |
| Zone 4 | 22 | motorized ball valve | COM–NO (recommended) | released: the valve closes |
| Zone 5 | 23 | motorized ball valve | COM–NO (recommended) | released: the valve closes |
| Zone 6 | 13 | motorized ball valve | COM–NO (recommended) | released: the valve closes |

At boot, ESPHome sets all outputs to off; before that the pin floats and the module does not trigger. Without 5 V on JD-VCC no coil can pull in.

- **Irrigation pump:** fuse on the live or + wire; if it is DC, a diode in parallel, with the band on the + side (HARDWARE §3). It starts with a zone open, or with no zone if
  `bomba_sin_valvulas: "true"`. With a zone, the pump waits for "Bomba demora apertura" (Pump opening delay) (10 s by default) from the moment the zone is energized:
  that is the time to open the ball valve.
- **Zones:** "Zona min abierta" (Zone min open) has a factory default of 30 s (range 30-3600). Below that minimum the valve may be left
  open. "Zona max abierta" (Zone max open) set to 0 blocks new openings.
- **Valves:** the motorized ball valves with a return capacitor close by themselves when power is removed, but they need
  about 30 s powered to charge it; the node enforces this (HARDWARE §5). Check on the bench that with no power the valve stays
  closed, and check the voltage on the label before connecting it (HARDWARE §3). Watch the thread
  (NPT or BSP).
- **Zones:** all optional, zone 1 too. A zone with no relay wired does nothing, and in the master it has no function (Equipos).
- **What you use:** everything is optional: wire only what you use and assign the functions in the master (Equipos). The minimum is
  just the pump, with `bomba_sin_valvulas: "true"`; a demand pump, pressure switch or gravity feed = zones only. What is not
  used (zones, pump) is deleted along with its block and removed from `cp_node.outputs`.
- **Free:** GPIO4, 14, 19, 25, 26 and 33 are not used ([PINOUT](PINOUT.en.md#free-pins)).

## Inputs

| GPIO | Input | Reading |
|---|---|---|
| 27 | BAJO (low) float switch in the nutrient solution tank | contact to GND; wet = closed = level 0; filter of 5 readings |
| 32 | CORTE (cut-off) float switch in the nutrient solution tank | same |

## Nutrient solution tank float switches

- **What they are:** two reed contact float switches. BAJO (GPIO27) raises the "Tanque de riego bajo" (Irrigation tank low) alert and stops nothing. CORTE
  (GPIO32) interlocks: with CORTE dry the irrigation pump does not start and, if it is running, it stops. The interlock lives on the node, without the master.
- **Buying and mounting:** reed switch with M16 thread (16 mm hole), 0.5 A max. They are inverted by turning the float over on its stem: mount them so they close to GND (in water, contact closed = level 0). **Test them with a multimeter before installing.**
- **Fail-safe:** a cut cable, an unplugged float switch or a reed switch stuck while dry all read as DRY: interlock and alert, never irrigation
  with the tank empty.
- **Heights:** CORTE 3-5 cm above the irrigation pump intake. BAJO: Δh [dm] = daily use [L] × days of margin /
  tank area [dm²]; the recipe's example is 20 L/day × 2 days / 20 dm² = 2 dm above CORTE.
- **Filter:** a change in BAJO or CORTE only counts once it holds for 5 consecutive readings (1 s each), because of sloshing when filling or when the pump starts. The first 5 readings after startup pass through as is. Until the first reading, CORTE
  is assumed dry: no irrigation.
- **Inconsistency:** BAJO wet with CORTE dry (float switch stuck or cable cut) is treated as empty and flags "Flotantes
  incoherentes" (Inconsistent float switches).
- **Never** wire the pump to a float switch: the float switch only informs the node, which decides.
- **Enabling:** with "Flotantes instalados" unticked, the factory setting, there is no interlock or alert (the binary_sensors report OFF).
  Tick it on the master's web page, in Equipos › the irrigation device › Avanzado, only once the float switches are
  installed. It is stored on the node and survives a reboot.
- **Alerts:** three sensors feed into Alerts with the function «Falla» (Fault): "Tanque de riego
  bajo", "Riego trabado por tanque vacío" (Irrigation locked by empty tank) and "Flotantes incoherentes".

## Protections (factory defaults)

They live on the node, not on the master: they keep running if the master or the WiFi goes down.

| Setting | Factory default | Range | What it does |
|---|---|---|---|
| Bomba demora apertura | 10 s | 0-120 | waits from when a zone is energized, before starting the pump |
| Bomba max (pump run limit) | 600 s | 1-3600 | limit on one pump run: when reached, the pump stops and does not accumulate run time without a "Bomba descanso" (pump rest) |
| Bomba descanso | 1440 s | 0-7200 | pump rest period after the limit (24 min) |
| Zona min abierta | 30 s | 30-3600 | minimum open time for a zone; below it, the valve may be left open |
| Zona max abierta | 0 | 0-604800 | limit on how long a zone can stay open; **0 blocks** opening |
| Flotantes instalados | unticked | — | when ticked, the float switches lock irrigation and raise alerts |

## What happens on faults

- **Nutrient solution tank interlock:** with CORTE dry (already filtered) and "Flotantes instalados" ticked, the irrigation pump does not
  start and, if running, it stops.
- **Pump limit:** when "Bomba max" is reached, the pump stops and rests for "Bomba descanso" before starting again.
- **Reboot or OTA:** before starting, the OTA turns off the pump and the zone 1 to 6 relays, without waiting for the valves' minimum time ("Corte de emergencia" (emergency stop)). Zones do not recover their state after a reboot
  (`restore_mode: DISABLED`). `zona_bloqueada` and `bomba_en_tope` do persist (`restore_value: true`).
- **Node without 5 V or hung at boot:** the relays release; with the loads on NO, everything is off and the valves are closed.

## Flashing

**From the browser, without compiling:** at [canopilot.com](https://canopilot.com), Irrigation card, **Flash**,
with Chrome or Edge on a computer and the board alone over USB; at the end it asks for the WiFi. The node announces itself as `cp-riego-` plus six letters and numbers from its board, and in Devices it shows up as **Riego 1** (the second one, **Riego 2**); your own recipe is named `cp-riego`, a fixed name, and keeps it. That binary expects a low-trigger relay module, the common kind: if yours triggers high (PUESTA-EN-MARCHA 1.0b), flash it with ESPHome and `reles_invertidos: "false"`. What
follows is for changing the recipe or flashing without a browser.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Riego/riego.yaml COMn
```

Replace `COMn` with the board's port; then, over OTA using the node's IP. Over USB, with the 5 V supply
disconnected from the node. Before the first flash, check the relay module's polarity (PUESTA-EN-MARCHA §1.0b): it is the same type as the Power node's module (HARDWARE §2).

Many devkit boards do not enter download mode on their own: **hold BOOT pressed** while esptool connects
(HARDWARE §1).

⚡ Pump or valves can run on 220 V: those take the live through COM–NO, a fuse upstream and the earth
wired directly to the load, not through the module.

## Before connecting it

- The bench for PUESTA-EN-MARCHA §2 (irrigation).
- Valve: check on the bench that it stays closed without power (HARDWARE §5).
- Float switches: measure both reed switches with a multimeter before installing; then tick "Flotantes instalados".
- Check on the bench that each relay releases with the node off and during a reboot.
- Flow sensor: PUESTA-EN-MARCHA §3 lists it as "si está instalado" (if installed); this recipe does not have one.
