[Español](PINOUT.md) · **English**

# POTENCIA — pinout and connections

**Lámparas** is four on WROOM (CH1–CH4) and two on the Waveshare boards (CH1 and CH2; CH3 and CH4 are added in the settings). Before using a channel individually, disable **Salida N en Lámparas**; CO₂ automatically removes its channel from the group. Other roles in the drawing are configurable examples. On S3, CH1–CH8 map to PCA9554 bits 0–7, default NO except CH8 NC. Startup restores contact settings before enabling pins and preloads logical OFF; **Lámparas** stays off until the master asks for it, then comes back staggered. Firmware cannot hold a pin during reset; NC loads connect when relay power is lost. See [README](README.en.md#configurable-outputs).


Board: ESP32 WROOM-32 devkit with 38 or 30 pins; the drawing is the 30-pin one (DOIT DevKit V1 type). **Pin order changes between clones:
follow the silkscreen on your board, not the drawing.**

```
                      antena
                ┌──────────────────┐
             EN ┤                  ├── D23  → CH7 (válvula CO₂ de fábrica)
        VP (36) ┤                  ├── D22  → CH6
        VN (39) ┤                  ├── TX0
            D34 ┤                  ├── RX0
   puerta → D35 ┤                  ├── D21  → CH5
  dim PWM ← D32 ┤                  ├── D19  → IN4  lámpara 4 (CH4)
     CH10 ← D33 ┤                  ├── D18  → IN3  lámpara 3 (CH3)
      CH8 ← D25 ┤     ESP32        ├── D5
                ┤    WROOM-32      ├── TX2 (17) → IN2  lámpara 2 (CH2)
     CH12 ← D27 ┤                  ├── RX2 (16) → IN1  lámpara 1 (CH1)
            D14 ┤                  ├── D4   → CH11
            D12 ┤                  ├── D2
      CH9 ← D13 ┤                  ├── D15
            GND ┤                  ├── GND
      5 V → VIN ┤                  ├── 3V3  → VCC de los módulos de relés, pull-up de la puerta
                └───────┬──┬───────┘
                         USB
```

![Potencia schematic: 12 GPIOs to the 8- and 4-relay modules; VCC to 3V3 and JD-VCC to +5 V](diagramas/esquema-reles.en.png)

![Dimming and door schematic: GPIO32 drives a 2N2222 that pulls DIM to ground; GPIO35 with 1 kΩ to 3V3 and the microwave switch to GND](diagramas/esquema-dim-puerta.en.png)

With the 4- and the 8-relay modules together, the 4 carries CH1–CH4 and the 8 carries CH5–CH12 (tables below; the drawing marks the IN only for the lamps, which is IN1 to IN4 in every case); all channels have a configurable Function. Clear of strapping pins (0, 2, 5, 12,
15) and flash pins (6-11). GPIO16/17 are usable on WROOM-32; on a WROVER they belong to the PSRAM. GPIO14 is left free (it
toggles at boot: not suitable for a relay), and so are the input-only pins 34, 36 and 39. The door goes on GPIO35, which is
input-only and has no internal pull-up: the 1 kΩ to 3V3 is mandatory.

## Power supply

| From | To | Note |
|---|---|---|
| +5 V and GND from the supply | VIN and GND | the Power node drives the coils: ~1 A with all 12 relays on |
| — | VIN–GND | 1000 µF on the node |

To flash over USB, disconnect the 5 V supply from the node.

**Tip:** for jumpers and short connections (sensors and such), the loose wires of a UTP cable work: they are stiff and solder easily. Cut them to exact length and, when you bring the soldering iron with solder close to them, the insulation pulls back
by itself: no need to strip them. Use only the wires you need: two are enough to bring 5 V and GND to a sensor.

## 8-relay module (active low)

The channel (CH) fixes the GPIO; what changes is which module and which IN you connect it to. **With both modules (8 + 4):** the 4-relay module carries the lamps (CH1–CH4) and the 8-relay one carries CH5–CH12; so the CO₂ valve (CH7) sits on IN3 of the 8 and CH8 (COM–NC) on its IN4. **With a single module:** the 8-relay one goes on CH1–CH8 and the 4-relay one alone on CH1–CH4. If you start with an 8-relay module and add the 4 later, the 8's wires shift to CH5–CH12.

| 8-relay module | With the 4 (CH5–CH12) | Alone (CH1–CH8) |
|---|---|---|
| IN1 | GPIO21 (CH5) | GPIO16 (CH1) |
| IN2 | GPIO22 (CH6) | GPIO17 (CH2) |
| IN3 | GPIO23 (CH7, CO₂ valve) | GPIO18 (CH3) |
| IN4 | GPIO25 (CH8, NC) | GPIO19 (CH4) |
| IN5 | GPIO13 (CH9) | GPIO21 (CH5) |
| IN6 | GPIO33 (CH10) | GPIO22 (CH6) |
| IN7 | GPIO4 (CH11) | GPIO23 (CH7, CO₂ valve) |
| IN8 | GPIO27 (CH12) | GPIO25 (CH8, NC) |

| Module | ESP32 / supply |
|---|---|
| VCC (IN pin row) | 3V3 |
| GND (IN pin row) | GND |
| JD-VCC | +5 V from the supply (**JD-VCC jumper removed**) |
| GND next to JD-VCC | GND from the supply |

Without the jumper, the 3.3 V high really releases the relay. If the module triggers on high (PUESTA-EN-MARCHA 1.0b),
set `reles_invertidos: "false"` in the recipe.

Load terminals (220 V, breakers off): the channel-to-GPIO map is fixed; the load's Function is configurable. Match **Salida N NC** to COM–NO (OFF) or COM–NC (ON). CH8 defaults to NC and every other channel to NO. **Puerto de la válvula CO2** defaults to CH7 and accepts any channel. If you have the independent CO₂ alarm (recommended), keep its contact in series with the valve on whichever port you choose; without one, the port goes straight to the valve.

## 4-relay module (active low)

Same type and same wiring as the 8-relay one, and always on CH1–CH4 (the lamps): IN1 to GPIO16, IN2 to GPIO17, IN3 to GPIO18, IN4 to GPIO19, VCC to 3V3, JD-VCC to
the +5 V of the supply with the jumper removed. It goes alone or next to the 8 (which then shifts to CH5–CH12). Default terminals: CH1–CH4 COM–NO; each contact can be changed together with its Salida N NC setting. With all 12 relays on, the coils add up to ~1 A: the supply has to deliver them with margin.

## Dimming by PWM (2N2222)

Alternative: double MOSFET module "15A 400W" (2× D4184), which does the same and is useful if you come across one: the MOSO
drivers absorb at most 6.4 mA with all 16 drivers and open at up to 10.3 V, plenty for a small NPN.

| 2N2222 | Goes to |
|---|---|
| base | 1 kΩ → GPIO32; 10 kΩ from base to emitter (off while the ESP32 boots) |
| collector | `DIM+` of the MOSO drivers |
| emitter | `DIM−` of the MOSO drivers and GND of the ESP32 |

Saturated transistor = DIM to ground = lights at minimum; the polarity is the same as with the module, so the recipe does not
change. Saturated with ~2.6 mA at the base it drops ~0.1 V (MOSO reads "low" below 0.3 V). DIM is low voltage, but at the
terminal strip it sits next to 220 V: no loose strands. *(Untested on the bench: PUESTA-EN-MARCHA 1.7b.)*

## Door (microwave switch)

| Switch | Goes to |
|---|---|
| COM | GND of the ESP32 |
| NO (closes with the plunger pressed) | GPIO35 |
| — | 1 kΩ from GPIO35 to 3V3, in the node box: **mandatory** (GPIO35 has no internal pull-up) |
| — | optional: 100 nF from GPIO35 to GND |

Why NO, why 1 kΩ, and how to mount it: [README.md](README.en.md#the-door-microwave-switch).

## Other boards

- **38-pin DevKitC:** the same firmware and the same recipe (`potencia.yaml`); only the location of each pin on the board changes.
- **ESP32-C3 SuperMini:** does not fit. It uses 14 GPIOs, and the C3 is left with only 10 that are neither strapping nor USB. For a newer board,
  use the Waveshare boards below.

## Waveshare boards

They come with relays (COM/NO/NC, 10 A) and a 7 to 36 V supply input on screw terminals: no relay module and no 5 V panel supply.
The dim uses the same transistor as on the WROOM ([schematic](diagramas/esquema-dim-puerta.en.png)); only the GPIO changes.

| | ESP32-S3-ETH-8DI-8RO (or POE-ETH) | ESP32-S3-Relay-6CH |
|---|---|---|
| Recipe | `potencia-s3.yaml` | `potencia-s3-6ch.yaml` |
| Network | wired network (W5500), no WiFi | WiFi |
| Relays | CH1–CH8 | CH1–CH6 |
| Lamps | CH1 and CH2 (CH3 and CH4 are added in the settings) | CH1 and CH2 (CH3 and CH4 are added in the settings) |
| Door (NO switch) | between **DI1** and its GND, no resistor | between **GPIO4** on header H1 and GND; internal pull-up (1 kΩ to 3V3 if the cable is long) |
| Dim (transistor base) | **GPIO1**, pin 23 of the 2x14 header | **GPIO5** on header H1 |
| Dim GND | GND on the 2x14 header | GND on header H1 |

- 8DI-8RO: inputs DI1–DI8 are optocoupler-isolated and accept a dry contact or 5–36 V; the board reads
  **closed** with the contact closed. Before leaving it, test it: with the door closed,
  the **Puerta** state on the node's web page must read closed, and open when opened.
- 8DI-8RO: GPIO2 and GPIO21 stay free on the header for another dim; 45, 47 and 48 belong to the TF card.
- Relay-6CH: do not use GPIO21 (buzzer) or GPIO38 (LED).
