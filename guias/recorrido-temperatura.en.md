[Español](recorrido-temperatura.md) · **English**

# How do I control the temperature?

A thermostat on the master: a heater that raises the temperature and an exhaust fan that lowers it with outside air.
The example numbers are for learning how to use it, not a growing recommendation.

## 1. What you will achieve

The heater and the exhaust fan keep the room's temperature at the phase's number, on their own.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and a climate sensor (SHT3x or SHT4x), in its PVC tube with the 5 V fan | [Boards](que-comprar.en.md#boards), [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | The Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one: it carries the ESP32 and 8 relays, two for lamps (CH1-CH2) and six free outputs | [Boards](que-comprar.en.md#boards) |
| 1 | Heater whose current fits the relay; if it does not, a contactor | [Climate equipment](que-comprar.en.md#climate-equipment) |
| 1 | Exhaust fan, on a free output | [Climate equipment](que-comprar.en.md#climate-equipment) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply for the Power node (it accepts 7 to 36 V): separate, on its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Optional, with the 8DI-8RO: network cable from the Power node to the router; without it, it goes by WiFi, with its antenna | [Boards](que-comprar.en.md#boards) |
| 1 per node | 1000 µF capacitor and two-conductor copper cable, 0.5 mm² per conductor, up to 10 m | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuses | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician for](que-pedirle-al-electricista.en.md) |

**Optional:** with more than six devices, a WROOM devkit with relay modules reaches 12 outputs ([Boards](que-comprar.en.md#boards)).



**You may already have:** the heater, the exhaust fan and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has a temperature climate without outputs: it only watches.

1. In Control → Climate, open **Edit** on the temperature one: the target comes from the phase, and the **Total band**
   is 2 °C, the minimum.
2. In the **Simulator** panel, tap **T +1 °C** until it leaves the band. The climate goes to «out of band»: without
   outputs, it warns and turns nothing on.
3. Think about what it would do with a heater and an exhaust fan: the band is split half above and half below the
   target. With target 25 °C and total band 2 °C, the heater starts at 24 °C and stops at 26 °C; the exhaust fan
   starts at 26 °C and stops at 24 °C.

## 4. Build it

- The master: [Assembling the master](armar-el-master.en.md).
- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md) and [Where each sensor goes](donde-va-cada-sensor.en.md).
- The Power node: [Assembling the control panel](armar-el-tablero.en.md). As a criterion, use NO (normally open; the board says NO) for the heater so it switches off without 5 V, and its current has to fit
  the relay ([Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs)).
- The 220 V side: [What to ask the electrician for](que-pedirle-al-electricista.en.md).
- Flash the Climate sensor ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)) and the Power node from its card on the website.

## 5. Set it up on the master

1. In More → Devices, the nodes show up as **New**:
   - On the Climate sensor, with its signals already named (for example `clima1/sht3x_44/temp`), tap **Register the 2 ticked ones** (with more sensors, the number is different).
   - On the Power node's card, onboard it with [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego): on a free output choose «Heater» in **Function**, and on another one, «Exhaust fan». In **Review and save** appears «I confirm the heater is connected to …»: tick it, because without that tick **Save outputs** stays disabled.
2. In More → Crop → Phases, each phase's day and night temperature: it is the thermostat's target if the climate
   does not set its own.
3. In Control → Climate, **Add climate**: **Watches** Temperature, the **Total band**, the **Measurement source** (the
   Climate sensor's point) and two outputs with **Add output**: **Function** «Heater» and **Function** «Exhaust fan». On
   the exhaust fan, the **Direction** is chosen because it depends on the outside air: if outside is cooler, it lowers.
4. At the bottom it says when each one starts and when it stops. Leave the card's switch on (**Enable climate**) and
   tap **Save changes**.

## 6. Check that it works

With the heater plugged in, in Control → Climate raise the climate's target until the current temperature is below the
value where the heater starts (the editor's sentence says it), and tap **Save changes**. The heater turns on and in Status its output says ON. Leave the target empty again so
the phase's applies.

## 7. If it does not work

- **The heater is not among the climate's functions.** The climate offers only the functions that move what it
  watches: check that the output has the **Function** in Devices, in **Configure outputs** ([13 · The master's web app, first steps](../aprender/13-web-del-master.en.md)).
- **The relay clicks and the heater does not turn on.** Check the wiring on the 220 V side with the electrician
  ([What to ask the electrician for](que-pedirle-al-electricista.en.md)).

## Keep reading

- [Control the air conditioner](recorrido-aire.en.md), if the room has one.
- [How do I run the lights?](recorrido-luces.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
