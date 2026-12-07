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
| 1 | Power node: a Waveshare ESP32-S3-ETH-8DI-8RO, which carries the ESP32 and 8 relays: two lamps (CH2-CH3) and six free outputs (for example, the exhaust fan on Output 5 and the heater on Output 6) | [Boards](que-comprar.en.md#boards) |
| 1 | Heater whose current fits the relay; if it does not, a contactor | [Climate equipment](que-comprar.en.md#climate-equipment) |
| 1 | Exhaust fan, on a free output | [Climate equipment](que-comprar.en.md#climate-equipment) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply, for the Power node board | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 per node | 1000 µF capacitor and two-conductor copper cable, 0.5 mm² per conductor, up to 10 m | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuses | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician](que-pedirle-al-electricista.en.md) |

**Optional:** with more than six devices, a WROOM devkit with relay modules reaches 12 outputs ([Boards](que-comprar.en.md#boards)).



**You may already have:** the heater, the exhaust fan and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has a temperature climate without outputs: it only watches.

1. In Control → Climate, open **Edit** on the temperature one: the target comes from the phase, and the band is 1.5 °C.
2. In the **Simulator** panel, tap **T +1 °C** until it leaves the band. The climate goes to «out of band»: without
   outputs, it warns and turns nothing on.
3. Think about what it would do with a heater and an exhaust fan: with the temperature below the target minus the band
   the heater turns on; above the target plus the band, the exhaust fan.

## 4. Build it

- The Power node: [Building the control panel](armar-el-tablero.en.md). As a criterion, use NO for the heater so it switches off without 5 V, and its current has to fit
  the relay ([Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs)).
- The 220 V side: [What to ask the electrician](que-pedirle-al-electricista.en.md).

## 5. Set it up on the master

1. In More → Configure → Devices, on the Power node: assign **«Heater»** to a free output (for example, Output 6) and **«Exhaust fan»** to another free output (for example, Output 5).
   **Save device**.
2. In More → Configure → Phases, each phase's day and night temperature: it is the thermostat's target if the climate
   does not set its own.
3. In Control → Climate, **Add climate**: **Watches** Temperature, the **Band**, the **Measurement source** (the Climate sensor's
   point) and two outputs: «Heater» and «Exhaust fan». On the exhaust fan, the **Direction** is chosen because it depends
   on the outside air: if outside is cooler, it lowers.
4. At the bottom it says when each one turns on and when it stops. **Active** and save.

## 6. Check that it works

With the heater plugged in, in Control → Climate raise the climate's target until the current temperature is below the
target minus the band, and save. The heater turns on and in Status its output says ON. Leave the target empty again so
the phase's applies.

## 7. If it does not work

- **The heater is not among the climate's roles.** The climate offers only the roles that move what it watches: check
  that the output has the role in Devices ([13 · The master's web app](../aprender/13-web-del-master.en.md)).
- **The relay clicks and the heater does not turn on.** Check the wiring on the 220 V side with the electrician
  ([What to ask the electrician](que-pedirle-al-electricista.en.md)).

## Keep reading

- [Control the humidity](recorrido-humedad.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
