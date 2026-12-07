[Español](recorrido-humedad.md) · **English**

# How do I control the humidity of my room?

A walkthrough from start to finish: what you need, trying it before buying, building it, setting it up on the master
and checking that it works. The example numbers are for learning how to use it, not a growing recommendation.

## 1. What you will achieve

The dehumidifier keeps the room's humidity at the number you choose, on its own.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and a climate sensor (SHT3x or SHT4x), in its PVC tube with the 5 V fan | [Boards](que-comprar.en.md#boards), [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | Power node: a Waveshare ESP32-S3-ETH-8DI-8RO, which carries the ESP32 and 8 relays: two lamps (CH2-CH3) and six free outputs | [Boards](que-comprar.en.md#boards) |
| 1 | A dehumidifier that starts again on its own when power comes back | [Climate equipment](que-comprar.en.md#climate-equipment) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply, for the Power node board | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 per node | 1000 µF capacitor, 10 V or more, at each node's input | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 per node | Two-conductor copper cable, 0.5 mm² per conductor, up to 10 m | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuse: the electrician asks for them | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician](que-pedirle-al-electricista.en.md) |

**Optional:** a humidifier on a free output, for example Output 5, so humidity also goes up when it drops
([Climate equipment](que-comprar.en.md#climate-equipment)); a second Climate sensor, to average two points of the room or use
one as backup ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the PC, the WiFi router, the phone, the multimeter and the dehumidifier.

## 3. Try it before buying

The [site simulator](../web/index.html) already has a humidity climate set up, with target 60 % and band 5 %.

1. **Predict.** With those numbers, the band is centered on the target: the dehumidifier turns on at 62.5 % and stops at
   57.5 %. In Control → Climate, open **Edit** on the humidity climate: at the bottom it says «Turns on from 62.5 %; stops at
   57.5 %».
2. **Change the simulated humidity.** In the **Simulator** panel, tap **RH +5 %** until it goes past 62.5 %. In Status,
   check that the dehumidifier turns on; wait for the humidity to drop to 57.5 % and check that it stops.
3. **See who is in charge.** In More → Configure → Devices, on the Power node, turn the dehumidifier on by hand. In
   Control, «Who drives each output now» says the manual drives it: manual wins over the climate. Tap **AUTO** and the
   climate is back in charge.

## 4. Build it

- The master: [Assembling the master](armar-el-master.en.md).
- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md) and [Where each sensor goes](donde-va-cada-sensor.en.md).
- The Power node: [Building the control panel](armar-el-tablero.en.md). The 220 V side: [What to ask the electrician](que-pedirle-al-electricista.en.md).

## 5. Set it up on the master

1. In More → Configure → Devices, the nodes show up on their own. On the Climate sensor, name the point's temperature and
   humidity, for example `clima/temp` and `clima/rh`. On the Power node, assign the dehumidifier to a free output (for example, Output 6) and give it the
   **Role** «Dehumidifier». Tap **Save device** on each one.
2. In Control → Climate, **Add climate**:
   - **Watches:** Humidity.
   - **Target** and **Band:** the current phase's target sits next to the band and says whether it comes from the phase or
     is its own. Empty, the phase's applies.
   - **Measurement source:** the Climate sensor's point. With two or more points, «How the points are combined» opens up
     (average, a single one, main with backup…).
   - **Add output:** the **Role** «Dehumidifier».
   - At the bottom it says when it turns on and when it stops, and it changes while you edit.
3. Leave **Active** ticked and save.

## 6. Check that it works

With the dehumidifier plugged into the Power node, in Control → Climate lower the target until the current humidity is
above the target plus the band, and save. The dehumidifier turns on and in Status its output says ON. From the factory
it waits 5 min off before turning on ([Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs)).
Put your target back.

## 7. If it does not work

- **The climate says «No sensor reading: not regulating».** The Climate sensor is not reaching the master: check in Status that
  its humidity shows a few seconds «ago» ([13 · The master's web app](../aprender/13-web-del-master.en.md)).
- **The output says ON and the dehumidifier does not start.** It may not start again on its own, or it may be in its own
  off mode ([Gas, irrigation and door](que-comprar.en.md#gas-irrigation-and-door)).

## Keep reading

- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
- [13 · The master's web app](../aprender/13-web-del-master.en.md).
