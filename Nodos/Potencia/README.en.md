[Español](README.md) · **English**

# POTENCIA (Power node)

**What it lets you do:** let the master switch the room's devices on and off: the dehumidifier, the heater, the
exhaust fan, the lights with their DIM and the CO₂ valve. It is the node for controlling the humidity, the
temperature, the lights and the CO₂. Walkthroughs: [Control the humidity](../../guias/recorrido-humedad.en.md),
[Control the temperature](../../guias/recorrido-temperatura.en.md), [Run the lights](../../guias/recorrido-luces.en.md) and
[Add CO₂](../../guias/recorrido-co2.en.md).

**What you need:** a Waveshare board with the ESP32 and the relays together (the recommended one,
ESP32-S3-ETH-8DI-8RO, runs over a network cable; the ESP32-S3-Relay-6CH, over Wi-Fi) and its 12 or 24 V supply; or an
ESP32-WROOM-32 devkit with an 8-relay low-trigger module with the JD-VCC jumper (and a 4-relay one for outputs 9 to 12)
and a 1000 µF capacitor. With either one, an IP65 box with cable glands. If you have never wired 220 V, a
licensed electrician does that part ([What to ask the electrician](../../guias/que-pedirle-al-electricista.en.md)).
The full list, in [Building the control panel › Bill of materials](../../guias/armar-el-tablero.en.md#1-bill-of-materials);
what to look for in each part, in [What to buy](../../guias/que-comprar.en.md).

ESP32 WROOM-32 (38- or 30-pin devkit, `esp32dev`) with an 8-relay module and a 4-relay one (12 outputs). It drives the loads of the room: the lamps (CH1-CH4), light dimming and eight more outputs, each with the Function you pick in the master (exhaust, dehumidifier, ventilation, the CO₂ valve, heating, humidification or «Otro»). It also reads one input: the room door.

- **Node web page:** [web.html](web.html), interactive pinout, wiring, flashing and bench. It opens on its own, without internet.
- Recipe: [`potencia.yaml`](potencia.yaml) (this folder). Its `!include` lines point to `comun/packages/`.
- Build: copy [`secrets.example.yaml`](secrets.example.yaml) to `secrets.yaml`, fill it in, and run `esphome run potencia.yaml` (ESPHome 2026.8.2). The shared parts it uses (components, packages and general docs) are in `comun/`.
- Pin-by-pin wiring: [PINOUT.md](PINOUT.en.md). Diagrams: [relays](diagramas/esquema-reles.png) and
  [dimming and door](diagramas/esquema-dim-puerta.png).
- Bench and commissioning, step by step: [`comun/docs/PUESTA-EN-MARCHA.md`](comun/docs/PUESTA-EN-MARCHA.en.md) §1; with a Waveshare board, the bench is the one in [Building the control panel §5](../../guias/armar-el-tablero.en.md#5-with-a-waveshare-board).
- Why each channel is built this way: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.en.md) §2.1.
- Waveshare boards with the relays built in, same firmware: ESP32-S3-ETH-8DI-8RO or POE-ETH-8DI-8RO in `potencia-s3.yaml` (8 relays, wired network) and ESP32-S3-Relay-6CH in `potencia-s3-6ch.yaml` (6 relays, WiFi). Wiring: [PINOUT.md](PINOUT.en.md#waveshare-boards).

## Configurable outputs

Every relay has **Salida N**: CH1–CH12 on WROOM, CH1–CH8 on the 8DI-8RO and CH1–CH6 on the Relay-6CH. The master assigns the Function and its protection profile. **Lámparas** (`id: lamparas`, entity `cp-potencia/lamparas`) remains the master's power supply group, with `lampara1..4`, **Escalonar lámparas** and **Espera entre lámparas**. From the factory there are four on WROOM (CH1–CH4) and two on the 8DI-8RO and the Relay-6CH (CH1 and CH2); on those two, CH3 and CH4 can be added (the others are added from the node's web page). The default gap is 60 s (0.5–120 s) on WROOM and Relay-6CH and 2 s (0.5–30 s) on the 8DI-8RO. The CO₂ valve starts on CH7, except on the Relay-6CH, where it starts on CH6. All three boards have the PWM **Luces dim**, brightness 10–100 % and configurable ramp, and the door.

**One owner per channel.** Group channels default to **Lámparas** ownership: their **Salida N** reports OFF and rejects individual and fallback commands. Before assigning another function, disable **Salida N en Lámparas** on the node's web page; this forces OFF and saves the release. Group ON and OFF then leave that channel alone. Rejoining also forces OFF: turn **Lámparas** on to start its sequence. CO₂ takes priority: selecting a group channel removes it from the group persistently; moving CO₂ elsewhere does not automatically rejoin it.

**Lámparas** never restores an ON: every boot (a restart or an OTA) turns them off on purpose (`lamparas.turn_off()`) and they turn on, staggered, when the master asks for them. `lamparas_guardada` keeps the last intent, but it never enables an ON after a restart. OFF cancels the sequence and turns off its channels; repeated ON does not restart an active sequence. On S3, failed I²C writes retry and hold the next stage until ON is confirmed; OFF also retries.

- **Salida N NC** is a persistent configuration switch for each channel. CH8 defaults to NC; all others default to NO. Match it to the wired COM–NC or COM–NO contact. On the master it is set in Devices › Configure CHN › Contact. This contact choice is independent of the relay module's active-low setting `reles_invertidos`.
- At firmware startup, the saved contact is loaded and OFF is preloaded before enabling the pin. Neither individual ON commands nor **Lámparas** are restored: the lamps start off and come back, staggered, when the master asks for them. Changing NC first forces that output OFF, bypassing minimum running time, then changes polarity and saves it.
- NC OFF energizes the coil; NO OFF releases it. Loss of relay power connects an NC load. Firmware cannot control contacts while the ESP32 is held in reset: measure that interval on the bench.
- Compressor minimum on/off, running limit and rest are persistent profile settings, with no channel-specific protection. Factory profiles are free outputs; choose their Function before use.

**Puerto de la válvula CO2** is a persistent select on the node web UI, default **CH7**. Any channel can be selected. First the valve closes, then the new channel is forced OFF and reserved. If an I²C write fails, the port remains unchanged. The reserved **Salida N** stays visible for compatibility, reports OFF and rejects ordinary commands, including backup commands; only **Valvula CO2** drives that relay. Moving the valve clears pending ordinary requests on both ports.

**Protections follow the Function.** In the master web UI, once the room's CO₂ sensor is added (without it the master refuses), give the **Salida N** where the valve is wired the "CO₂ valve" role; the master asks the node for port CHN and, once the node confirms it, drives and reads the valve through **Valvula CO2**. Until then it does not open: the master rejects any ON, manual or from control, and closing goes through **Valvula CO2**. A separate role-less **Valvula CO2** link is the same valve and is not saved.

**Valvula CO2** keeps its pulse cap («CO2 pulso máximo», 30 s by default, adjustable 1–600 s), hourly dose cap (120 s by default, adjustable 1–3600 s), flash reservation before opening and 15 min restart wait after an unfinished pulse. Changing ports does not reset the dose. All three boards have the door and **Puerta corta CO2**: on the 8DI-8RO the door goes on DI1, and on the Relay-6CH, on GPIO4 of the H1 header ([PINOUT › Waveshare boards](PINOUT.en.md#waveshare-boards)). Failed S3 writes never confirm an opening or closure; a failed closure retries every second, and OTA makes three immediate attempts.

| WROOM channel | GPIO | Default contact |
|---|---|---|
| CH1–CH4 | 16, 17, 18, 19 | NO |
| CH5–CH7 | 21, 22, 23 | NO |
| CH8 | 25 | NC |
| CH9–CH12 | 13, 33, 4, 27 | NO |
| PWM | 32 | Luces dim (not a relay) |

On S3, CH1–CH8 are PCA9554 bits 0–7. **Lámparas** are two, CH1 and CH2. If you want more, CH3 and CH4 are added by ticking **Salida N en Lámparas**; each one leaves the group through the same setting. GPIO4 on WROOM still needs its startup level checked on the bench.

## Inputs

| GPIO | Input | Reading |
|---|---|---|
| 35 | room door: microwave door switch (1 kΩ to 3.3 V mandatory) | see [The door](#the-door-microwave-switch) |

## The door: microwave switch

The microwave switch is the door sensor: it does the same as the NO reed switch (contact
closed with the door closed).

**Which contact to use.** Microwave door switches are 16 A / 250 V microswitches; some have COM, NO
and NC terminals, others only two. With the tester on continuity:

- Plunger **pressed** (as with the door closed): it has to beep between the two terminals you use.
- Plunger **released**: it must not beep.

That is COM–NO. If your switch has only two terminals and beeps with the plunger released, it is NC (in the microwave they use it as a
"monitor"). A NO one is better: microwaves come with both types. If you ended up with an NC one, or a reed the wrong way round, tick
**Invertir puerta** (Invert door; the node's Advanced, no recompiling). Inverted, a cut cable or a loose faston reads
"closed": the fault no longer shows.

**How to read it.**

| Situation | Contact | GPIO35 | "Puerta" (Door) |
|---|---|---|---|
| door closed, plunger pressed | closed | low | closed |
| door open | open | high (1 kΩ pull-up) | open |
| cable cut, switch released or unplugged | open | high | open |

A fault always shows as door open, never as closed, as long as the 1 kΩ below is fitted and the door is not
inverted.

**External 1 kΩ pull-up, from GPIO35 to 3.3 V, in the node box: mandatory.** GPIO35 is input-only and has no internal
pull-up. Without the resistor, with the door open the input is left floating and can read "closed": a rule, or the
CO₂ cut if you ticked it, would act on a misread door. Also, these switches usually have silver contacts meant for amps: with the ~70 µA
of an internal pull-up, the silver can form a film that gives intermittent readings. With 1 kΩ, 3.3 mA flows (11 mW, only while the door is
closed), which helps keep the contact clean and also makes the long cable less sensitive to noise.
*(General rule for silver contacts; there is no datasheet for your switch. If it has a printed model, its minimum load can be
looked up.)* With a reed switch and a long cable, the reference is 4.7 kΩ.

**Optional:** 100 nF from GPIO35 to GND, on the board, if the cable runs next to the 220 V ones. The 200 ms filter
in the recipe already absorbs the contact bounce.

**Mounting.**

- Switch fixed to the frame; the door leaf presses the plunger when it closes. With the door closed it must push it in **before** its end stop,
  not against the stop: if it crushes it, it breaks; if the door has play, put a cam or a block on the leaf.
- Cable: 2-wire (a pair from a UTP cable works), with female faston connectors the width of the terminals (measure them). Both
  wires go to GPIO35 and GND on the node. Low voltage only: the switch is not wired to anything at 220 V.
- Test (PUESTA-EN-MARCHA 1.3b): on the node web page, "Puerta" reads closed with the door closed, open once you open it **1-2 cm**, and open if you unplug a faston.

**The door does nothing on its own.** What it does is your choice, and everything comes off from the factory:

- **Puerta corta CO2** (Door cuts CO₂; the node's Advanced): opening it closes the CO₂ valve and keeps it from opening until it is closed.
  The node does it, even with the master down. Without the tick, whoever walks in is protected by the independent CO₂ alarm, if you have one.
- **Door-open alert** (Settings → Alerts, on the master): warns if it stays open N minutes; at 0 it does not warn.
- **A rule** (Rules, on the master's web page): *"When the door opens → …"*. For example, turn CO₂ off for
  30 min, turn the exhaust on for 15 min or send a Telegram alert.

## What happens on faults

- **Reboot or OTA:** startup preloads OFF according to saved contacts, then leaves **Lámparas** off until the master asks for it, when it comes back staggered; OTA closes the valve before starting. Relay power loss connects NC loads.
- **Master down:** CO₂ closes within its pulse cap; backup can operate ordinary outputs, never the reserved valve port.
- **Dim transistor or its wire open at night:** lamps at 100 %. The master's light-leak rule catches it
  (PUESTA-EN-MARCHA 1.7c).

## Flashing

**From the browser, without compiling:** at [canopilot.com](https://canopilot.com), Power node card, **Flash**,
with Chrome or Edge on a computer and the board alone over USB; at the end it asks for the WiFi (not the 8DI-8RO: it goes over a network cable). On the WROOM devkit, that binary expects a low-trigger relay module, the common kind: if yours triggers high (PUESTA-EN-MARCHA 1.0b), flash it with ESPHome and `reles_invertidos: "false"`. What
follows is for changing the recipe or flashing without a browser.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml COMn
```

Over USB, with the 5 V supply disconnected from the node. Then over OTA, replacing `COMn` with the IP. Before the first flash,
check the relay module's polarity (PUESTA-EN-MARCHA 1.0b).

Many devkit boards do not enter download mode on their own: **hold BOOT pressed** while esptool connects
(see [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.en.md) §1).

⚡ The relay terminals carry 220 V: all wiring on the load side, with the breakers switched off.

## Pending

- What the author measures, not the user: the level of the relay pins before setup and the dimming with a real driver
  ([DESARROLLO › Author's bench](../../docs/DESARROLLO.en.md#authors-bench)).
- Heater power vs. relay current: *(no data)*.
- Door switch: confirm that it is NO and the reading with 1 kΩ, on the bench.
