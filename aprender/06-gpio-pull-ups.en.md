[Español](06-gpio-pull-ups.md) · **English**

# 06 · GPIO, pull-up and pull-down

Before that, [03 · 5 V and 3.3 V](03-5v-y-3v3.en.md).

## What it is for in Canopilot

- **Power node door, on GPIO35:** it takes a **1 kΩ pull-up to 3.3 V, required**, because that pin has no pull-up of its own ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).
- **Irrigation tank floats:** 10 kΩ to 3V3 in addition to the internal one, 100 nF to GND and 1 kΩ in series ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md)).
- **Climate sensor I²C:** 4.7 kΩ pull-ups to 3V3 if the modules do not have them ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
- **Pins you do not use:** the strapping pins (0, 2, 5, 12 and 15) and the flash pins (6 to 11). GPIO12 high at boot leaves the board unable to boot ([HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions)).

## Minimum theory

A **GPIO** is a pin that the program uses as an output or as an input.

- **As an output** it sets it high (3.3 V) or low (0 V).
- **As an input** it reads whether it is high or low ([03](03-5v-y-3v3.en.md)).

**A floating input drifts.** An input left hanging reads anything, depending on the noise or on what you touch. That is why you put a resistor on it to hold it when nobody is driving it:

- a **pull-up** goes to 3.3 V: the input reads high, and the contact, when it closes, takes it to GND;
- a **pull-down** goes to GND: it reads low, and the contact takes it to 3.3 V.

![Pull-up on the door (1 kΩ to 3V3, GPIO35) and a generic pull-down](img/06-pull-up-pull-down.svg)

**The internal ones.** The ESP32 has pull-ups and pull-downs of about **45 kΩ** that you switch on in software. But **GPIO34 to 39 are input-only and have none** ([ESP32 datasheet, table 5-3 and table 6-1 notes](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)). That is why the door on GPIO35 needs the 1 kΩ from outside.

**The value.** The smaller, the more current and the less sensitive to noise. With 1 kΩ, 3.3 mA flows, which also keeps the switch's silver contact clean and handles a long cable. With a reed switch (a switch that closes with a magnet) and a long cable, the reference is 4.7 kΩ ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

**Make the fault visible.** The pull-up is chosen so that a cut cable reads on the safe side:

- the door, cut, reads **open**;
- a cut float reads **dry** ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.en.md)).

**Strapping pins** are read at boot, and they decide how the chip starts. That is why they have their own factory pulls ([ESP32 datasheet, table 3-1](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)). If you connect something to them, it can change the boot.

## Practice: read the door with the multimeter

**You need:** the Power node on the bench, with the door wired and the 1 kΩ in place ([PUESTA-EN-MARCHA §1.5b](../docs/PUESTA-EN-MARCHA.en.md)), and the multimeter on DC voltage.

**Without the Power node** (if you start with a Climate sensor): the devkit over USB, a breadboard, a 10 kΩ resistor from 3V3 to a free row and a Dupont from that row that you can touch to GND. It is the same door: the loose Dupont is «open», and on GND it is «closed». Measure on the row instead of GPIO35; step 4 does not apply.

**Do this:**

1. Measure between **3V3 and GND** on the devkit. Note it down.
2. With the door **open**, measure between **GPIO35 and GND**.
3. With the door **closed**, repeat the measurement.
4. On the node's web page, look at «Puerta» in each case.

**You should see:**

- **Step 2:** the same as in step 1. The pull-up takes the pin to 3.3 V.
- **Step 3:** almost 0 V, always below 0.8 V, which is the maximum the ESP32 reads as low ([03](03-5v-y-3v3.en.md)).
- **Step 4:** «open» and «closed», as on the door. If it reads the other way round, the switch is NC: follow [PUESTA-EN-MARCHA §1.5b](../docs/PUESTA-EN-MARCHA.en.md).

## Common mistakes

- **Using GPIO34 to 39 without an outside pull-up.** They have no internal one: the input floats.
- **Taking the pull-up to 5 V.** It goes to 3.3 V ([03](03-5v-y-3v3.en.md)).
- **Connecting something to a strapping pin.** It can change how the board boots. GPIO12 high does not let it boot.
- **Inverting the logic without thinking about the fault.** With «Invertir puerta», a cut cable reads «closed» ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).
- **Using a pin that moves at boot for a relay.** GPIO14 oscillates, and GPIO4 has a weak pull-down during reset ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md), [Power node](../Nodos/Potencia/README.en.md#configurable-outputs)).
- **A long cable next to 220 V without a filter.** For the door, an optional 100 nF from GPIO35 to GND; the floats already have one.
- **Using GPIO16 and 17 on a WROVER** (another version of the module, with extra memory that takes up those pins). There they belong to the PSRAM ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md)).

## Keep reading

- [Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch): why NO, why 1 kΩ.
- [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md): floats.
- [Climate sensor PINOUT › I²C](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3): the bus pull-ups.
- [HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions): GPIO12 and boot.
- [07 · Relays](07-reles.en.md).
- [08 · Buses](08-buses.en.md).
- [All lessons](README.en.md).
