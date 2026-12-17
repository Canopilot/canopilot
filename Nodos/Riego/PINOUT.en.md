[Español](PINOUT.md) · **English**

# Irrigation node — pinout and connections

Board: ESP32-WROOM-32 devkit with 38 or 30 pins; the drawing is the 30-pin one (DOIT DevKit V1 type). **Pin order changes between clones:
follow the silkscreen on your board, not the drawing.**

```text
                      antenna
                ┌──────────────────┐
             EN ┤                  ├── D23 → zone 5
        VP (36) ┤                  ├── D22 → zone 4
        VN (39) ┤                  ├── TX0
            D34 ┤                  ├── RX0
            D35 ┤                  ├── D21 → zone 3
SOL CORTE ← D32 ┤                  ├── D19 (free)
     D33 (free) ┤                  ├── D18  → IN3  zone 2
     D25 (free) ┤                  ├── D5
     D26 (free) ┤                  ├── TX2 (17) → IN2  zone 1
 SOL BAJO ← D27 ┤                  ├── RX2 (16) → IN1  irrigation pump
     D14 (free) ┤                  ├── D4 (free)
            D12 ┤                  ├── D2
   D13 (zone 6) ┤                  ├── D15
            GND ┤                  ├── GND  → module GND, float switches
      5 V → VIN ┤                  ├── 3V3  → VCC of the relay module, float pull-ups
                └───────┬──┬───────┘
                         USB
```

None of the irrigation GPIOs is a strapping pin (0, 2, 5, 12, 15) or a flash pin (6-11). The free ones are in [Free pins](#free-pins).

![Irrigation node schematic: pump and six zones on an 8-relay module; BAJO float switch on GPIO27 and CORTE on GPIO32](diagramas/esquema.en.png)

## Power supply

| From | To | Note |
|---|---|---|
| +5 V and GND from the supply | VIN and GND | |
| — | VIN–GND | 1000 µF on the node |
| One wire of each load's power: the live if it is 220 V, the + if it is DC, one wire of the transformer's secondary if it is a 24 VAC valve | COM of its relay; the NO, to the load | fuse upstream, recommended |
| The other wire: neutral, − or the other of the secondary | the load, direct | with 220 V, the earth also direct; if it is DC, a diode in parallel with the load, with the band (the cathode) on the + side; a 24 VAC one goes without a diode |

To flash over USB, disconnect the 5 V supply from the node.

**Tip:** for jumpers and short connections (sensors and such), the loose wires of a UTP cable work: they are stiff and solder easily. Cut them to exact length and, when you bring the soldering iron with solder close to them, the insulation pulls back
by itself: no need to strip them. Use only the wires you need: two are enough to bring 5 V and GND to a sensor.

## Relay module (4 or 8 channels)

Any channel works: each function has its own GPIO. This is how they sit in the guide and the schematic. A 4-channel one fits the pump
and zones 1 to 3.

| Module | ESP32 / supply |
|---|---|
| IN1 | GPIO16 (irrigation pump) |
| IN2 | GPIO17 (zone 1) |
| IN3 | GPIO18 (zone 2) |
| IN4 | GPIO21 (zone 3) |
| IN5 | GPIO22 (zone 4) |
| IN6 | GPIO23 (zone 5) |
| IN7 | GPIO13 (zone 6) |
| IN8 | free |
| VCC | 3V3 |
| GND | GND |
| JD-VCC | +5 V from the supply, **with the JD-VCC jumper removed** |

Same module as the Power node: it triggers on low (`reles_invertidos: "true"`). If yours triggers on high, use `"false"`.
With the wrong value the relay stays on from startup and the node does not know it: test on the bench that each channel
releases (PUESTA-EN-MARCHA §1.0b).

The loads are wired to **NO** (COM–NO, the recommended way): without 5 V,
during a reboot or with the node hung at startup, the relay releases and everything stays off; the valve closes by itself
with its capacitor.

If one load is 220 V and the rest low voltage, it is advisable to leave one channel free between them on the module.

## Nutrient solution tank float switches

Mounted so that **in water they close to GND**. Purchase, mounting and heights: [README › Float switches](README.en.md#nutrient-solution-tank-float-switches).

| Float switch | Goes to | What it does |
|---|---|---|
| BAJO (low) | GPIO27 | alert "Tanque de riego bajo" (Irrigation tank low); does not stop |
| CORTE | GPIO32 | interlock: with CORTE dry the irrigation pump does not start |

For each float switch, on the node board (in case the cable runs near 220 V):

- 10 kΩ from the GPIO to 3V3 (in addition to the internal pull-up);
- 100 nF from the GPIO to GND;
- 1 kΩ in series between the GPIO and the float switch cable;
- the other float switch wire, to GND.

With "Flotantes instalados" (Floats installed) unticked (the factory setting) there is no interlock or alert: tick it on the master's web page, in Equipos ›
the irrigation device › Avanzado, once they are installed.

## Free pins

| Board | Free |
|---|---|
| Devkit (38 or 30) | GPIO4, 14, 19, 25, 26 and 33 |
| C3 SuperMini | GPIO0, 1, 3 and 7 |

The recipe does not use them: they are left for whatever you add.

## Materials

With a Waveshare board the board, the relays and the supply change: [Waveshare boards](#waveshare-boards).

- ESP32-WROOM-32 devkit, 38 or 30 pins.
- 4- or 8-channel relay module, low trigger, with JD-VCC jumper: the same type as the one on the Power node.
- Electrolytic capacitor, 1000 µF, 10 V or more, between VIN and GND.
- Per zone, a normally closed solenoid valve or a motorized ball valve with a return capacitor, that closes on its own without power. Check the voltage on the label and the thread: NPT or BSP.
- The irrigation pump.
- Per load, a fuse before the COM of its relay, recommended. Per DC load, also a diode in parallel with the load, with the band (the cathode) on the + side, and its supply ([`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.en.md) §3).
- 2 reed float switches with M16 thread, 0.5 A max., and for each one a 10 kΩ resistor, a 1 kΩ resistor and a 100 nF capacitor.
- 5 V and GND cable to the central supply, thicker than on the other nodes because of the coils
  ([What to buy › Power supplies](https://canopilot.com/guias/que-comprar.en.html#power-supplies)).

## Other boards

- **38-pin DevKitC:** the same firmware and the same recipe (`riego.yaml`); only the location of each pin on the board changes.
- **ESP32-C3 SuperMini:** `riego-c3.yaml`, the same firmware with other pins. Pin order changes between
  manufacturers: follow the silkscreen. Left unused: 2, 8 and 9 (strapping) and 18 and 19 (USB).
- **Waveshare ESP32-S3-ETH-8DI-8RO and ESP32-S3-Relay-6CH:** relays on board; [Waveshare boards](#waveshare-boards).

| Function | Devkit (38 or 30) | C3 SuperMini |
|---|---|---|
| Irrigation pump | 16 | 4 |
| Zone 1 and 2 | 17 and 18 | 5 and 6 |
| Zones 3 to 6 | 21, 22, 23 and 13 | the C3 recipe does not have them |
| Float switches BAJO / CORTE | 27 / 32 | 10 / 20 |

On the C3, check on the bench that no relay clicks when plugged in or when rebooting: its pins are left floating
until ESPHome starts.

## Waveshare boards

They come with relays (COM/NO/NC, 10 A) and a 7 to 36 V supply input on screw terminals: no relay module, no 1000 µF
capacitor and no 5 V cable. Same firmware; the recipe changes.

| | ESP32-S3-ETH-8DI-8RO (or ESP32-S3-POE-ETH-8DI-8RO) | ESP32-S3-Relay-6CH |
|---|---|---|
| Recipe | `riego-s3.yaml` | `riego-s3-6ch.yaml` |
| Network | WiFi, with its antenna, or wired network (W5500) | WiFi, with its antenna |
| Irrigation pump | CH1 | CH1 |
| Zones | 1 to 6 on CH2-CH7 | 1 to 5 on CH2-CH6 |
| BAJO float switch | between **DI1** and **DGND**, no resistors | between **GPIO4** on header H1 and GND |
| CORTE float switch | between **DI2** and **DGND**, no resistors | between **GPIO5** on header H1 and GND |

- 8DI-8RO, network: it goes over WiFi or, if you prefer, over a network cable. Over WiFi, the antenna is mandatory: screw it onto the SMA connector before powering it on; the ESP32-S3-WROOM-1U module has no antenna of its own. With the cable plugged in the WiFi turns off, so you load it with the network cable unplugged. Over WiFi the signal does not show in Devices.
- Relay-6CH, network: screw the antenna onto the SMA connector before powering it on: the ESP32-S3-WROOM-1U module has no antenna of its own.
- Pump and valves on COM and NO of their relay: without power they stay off.
- 8DI-8RO: inputs are optocoupler-isolated. In water the float switch closes and the board reads wet; open or with
  a cut cable it reads dry and locks the pump. Left free: CH8, DI3-DI8 and GPIO1, 2 and 21 on the 2×14 header.
- Relay-6CH: for each float switch, the same parts as on the devkit (10 kΩ to 3V3, 100 nF to GND and 1 kΩ in series,
  [Float switches](#nutrient-solution-tank-float-switches)). Do not use GPIO21 (buzzer) or GPIO38 (LED).
- Before leaving it: with "Flotantes instalados" (Floats installed) ticked and the tank full, "Riego trabado por
  tanque vacío" (Irrigation locked by empty tank) is off; unplugging the CORTE cable turns it on within a few seconds.

![Irrigation node schematic on the 8DI-8RO: the pump on CH1, zones 1 to 6 on CH2-CH7 and the BAJO and CORTE float switches between DI1, DI2 and DGND](diagramas/esquema-s3w.en.png)

![Irrigation node schematic on the Relay-6CH: the pump on CH1, zones 1 to 5 on CH2-CH6 and the BAJO and CORTE float switches on IO4 and IO5 of the H1 header, with their resistors](diagramas/esquema-s3w6.en.png)
