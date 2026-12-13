[Español](alarma-co2.md) · **English**

# The independent CO₂ alarm

With CO₂ injection and people going into the room, **it is recommended, not mandatory**: it is the only thing that cuts the valve if the software fails or the relay sticks, and it sounds on its own sensor if the valve sticks open ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads)).

**Before you start:** [00 · Safety](../aprender/00-seguridad.en.md) and [04 · Multimeter](../aprender/04-multimetro.en.md).

## Why Canopilot alone is not enough

- **The CO₂ valve can get stuck open.** It is normally closed, but the software cannot close it: it only warns you to close the cylinder tap ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **The valve relay can weld shut** and leave the valve energized ([07 · Relays](../aprender/07-reles.en.md)).
- **A sensor that reads low but still changes** cannot be told apart from a healthy one ([README](../README.en.md#safety)).
- **The Climate sensor's CO₂ sensor does not count.** It is the same one that doses, and its buzzer is driven by that same sensor ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads)).

## What it must meet

| # | Requirement | Where it comes from |
|---|---|---|
| 1 | **Its own sensor**, not the Climate sensor's. | [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads) |
| 2 | **It sounds on its own**, even if the master, the Power node, and the Climate sensor are down. It runs on its own power supply, not on Canopilot's 5 V. | [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads) |
| 3 | **A contact that closes only with the alarm powered and not tripped.** Without power or when tripped, it opens. It is called a **fail-safe** relay, or normally energized. | [HARDWARE §4](../docs/HARDWARE.en.md#4-buzzer-and-independent-alarm) |
| 4 | **That contact withstands your valve's voltage and current.** Check the alarm's datasheet and the valve's. | Your valve's: a 220 V one is advisable if the contact handles it; with a 30 V DC contact, a 12 V DC one, with its supply, diode and fuse, within the contact's current ([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)) |
| 5 | **The sensor goes low,** because CO₂ is heavier than air (relative density 1.53). Manufacturers ask for about 30 to 45 cm above the floor. | [NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html), [Analox, Ax60+ manual §1](https://www.keison.co.uk/products/analox/AX60+Manual.pdf), [CO2Meter, RAD-0102-6 manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf) |
| 6 | **It can be seen and heard from outside the room,** before you enter. | Manufacturer practice: CO2Meter puts the display outside the monitored space, at eye level ([RAD-0102-6 manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). This is a recommendation of this guide. |

Watch out for item 3: most alarms have a relay that **activates when it trips** and sits loose at rest. With one of those, if it loses power, the contact stays at rest and the valve keeps getting power. That **does not meet** the requirement.

**Threshold.** The Climate sensor's buzzer sounds at 5000 ppm
([Climate sensor](armar-el-clima.en.md)); the independent alarm, at that value or
lower. For reference, NIOSH sets the limit at 5000 ppm average over 8 h and 30,000 ppm as a 15 min
limit ([NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html)). The alarms below come factory-set at
5000 ppm and 3%.

## Models

None has been tested with Canopilot, and not all of them are sold in Argentina: they are examples of what complies.

**No model is confirmed today.** The Ax60+ qualifies only if Analox confirms in writing that its relay is fail-safe
(normally energized); the RAD-0102-6 does not qualify; the Aerosphere is a different system.

| Model | Contact | Meets item 3? | Things to keep in mind |
|---|---|---|---|
| **Analox Ax60+** ([product](https://analoxgroup.com/product/ax60/)) | 2 SPDT relays in the main unit. The user manual says **30 V DC, 1 A**; the datasheet, **250 V AC / 30 V DC, 3 A** ([manual P0159-800](https://www.keison.co.uk/products/analox/AX60+Manual.pdf), [datasheet](https://www.rockallsafety.co.uk/wp-content/uploads/2018/08/Ax60Datasheet.pdf)). They do not match: use the lower one, 30 V DC and 1 A. | **Only if the relay is fail-safe.** Confirm it with the [service manual](https://www.safelincs.co.uk/templates_safelincs/files/datasheets/5421_Ax60+%20Service%20Manual.pdf) or with Analox before you buy, and test it as described below. | The manual requires that what is connected to the relays has double or reinforced insulation from mains. With 30 V DC and 1 A, a 220 V valve does not connect directly: you need a low-voltage valve. Up to 80 m³ per sensor, at 30.5-45.7 cm above the floor ([manual](https://www.keison.co.uk/products/analox/AX60+Manual.pdf)). |
| **CO2Meter RAD-0102-6-HS2** ([product](https://www.co2meter.com/products/co2-storage-safety-alarm)) | 3 dry-contact SPDT relays, < 2 A at 30 V DC or 250 V AC ([product](https://www.co2meter.com/products/co2-storage-safety-alarm)) | **No.** The relays activate when CO₂ passes the level ([manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). Unplugged, the contact sits at rest. | It does not cut the valve: it does not work here. Factory levels: 5000 ppm average, 5000 ppm, and 3%. It latches when it passes the high level, and it must be reset. The sensor goes 12" (30 cm) above the floor ([manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). |
| **Aerosphere** (monitor with its shut-off valve) ([valve](https://aerospheremonitoring.com/products/aerosphere-supply-line-shut-off-solenoid)) | It does not give a contact: it drives its own normally closed valve, which goes on the regulator outlet. | **Meets it another way.** The valve is open only with the monitor powered and no alarm ([instructions](https://cdn.shopify.com/s/files/1/0918/6462/9543/files/Aerosphere_CO2_Supply_Line_Shut_Off_Solenoid_Install_Instructions.pdf)). | It is a **second valve** on the gas line, not a contact in series with CH7. It also covers the Canopilot valve if it gets stuck open. It must be paired with a monitor of the same brand: confirm which one with the seller. |

**The contact has to withstand the valve's voltage:** with a 30 V DC one, the valve is low-voltage.

## How to wire it

Without an alarm, CH7 goes straight to the valve. With one, its contact goes **between CH7 and the valve**
([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md), [HARDWARE §4](../docs/HARDWARE.en.md#4-buzzer-and-independent-alarm)).
CH7 is the valve's default output; on the Relay-6CH, **CH6** (it has no CH7). If you put it on another output, where
this guide says CH7, read that one:

```
alimentación de la válvula ──► CH7 COM ──► CH7 NA ──► contacto de la alarma ──► válvula ──► vuelta
```

This way the valve gets power only if both things are true: Canopilot sends ON **and** the alarm is powered and not tripped.

![The valve in series with CH7 and with the alarm contact](img/alarma-serie.en.svg)

**Which pair of terminals to use.** On a fail-safe relay, the contact that is closed with the alarm quiet is the one the relay closes **when energized**. Measure it; do not work it out from the drawing:

1. With the alarm unplugged and the tester on continuity, find the pair that does **not** beep.
2. Plug it in and wait for it to finish booting: that same pair now **beeps**.
3. Trip it with its test button: it stops beeping.

If you cannot find a pair that does all three things, the relay is not fail-safe: it does not work that way.

⚡ If the valve is 220 V, all this wiring is done with the circuit breakers off, in a closed box
([00 · Safety](../aprender/00-seguridad.en.md)).

## How to test it

Before the gas cylinder, with the valve wired and **no gas**. In each test, send ON to the valve and check whether it
opens:

- **ON, even without the master:** on the Power node's web page, `http://<IP>/`, turn on **Valvula CO2**: the node
  cuts it off after 30 s. Once the valve is assigned, the ON in Status also works.
- **Whether it opens:** you hear the solenoid click. If the valve is 220 V and its terminals need measuring, the
  electrician takes that measurement.

1. **Alarm powered and not tripped:** the valve opens. If it does not open, the other two are void.
2. **Alarm tripped,** with its test button: it does not open.
3. **Alarm unplugged:** it does not open.
4. At the end, repeat 1: it opens again.

If any one fails, the gas cylinder stays disconnected. The tests are repeated every time you touch that wiring.
Maintenance, calibration, and how often to test: whatever your alarm's manufacturer requires.

## Continue in

- [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads): what must be met before connecting the gas cylinder.
- [HARDWARE §4 and §6](../docs/HARDWARE.en.md).
- [00 · Safety](../aprender/00-seguridad.en.md) and [07 · Relays](../aprender/07-reles.en.md).
- [Where each sensor goes](donde-va-cada-sensor.en.md) and [What to buy and what to avoid](que-comprar.en.md).
- [All guides](README.en.md).
