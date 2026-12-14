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
| 1 | The Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one: it carries the ESP32 and 8 relays, two for lamps (CH1-CH2) and six free outputs | [Boards](que-comprar.en.md#boards) |
| 1 | A dehumidifier that starts again on its own when power comes back | [Climate equipment](que-comprar.en.md#climate-equipment) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply for the Power node (it accepts 7 to 36 V): separate, on its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Optional, with the 8DI-8RO: network cable from the Power node to the router; without it, it goes by WiFi, with its antenna | [Boards](que-comprar.en.md#boards) |
| 1 per node | 1000 µF capacitor, 10 V or more, at each node's input | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 per node | Two-conductor copper cable, 0.5 mm² per conductor, up to 10 m | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands for the Power node, with its RCD, breaker and fuse: the electrician asks for them | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician for](que-pedirle-al-electricista.en.md) |

**Optional:** a humidifier on a free output, so humidity also goes up when it drops
([Climate equipment](que-comprar.en.md#climate-equipment)), or on a WiFi plug, without using an output
([WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md)); a second Climate sensor, to average two points of the room or use
one as backup ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the PC, the WiFi router, the phone, the multimeter and the dehumidifier.

## 3. Try it before buying

The [site simulator](../web/index.html) already has a humidity climate set up, with the dehumidifier.

1. **Enter your numbers.** In Control → Climate, open **Edit** on the humidity climate, type **Target** 60 and
   **Total band** 5, and tap **Save changes**. The sentence at the bottom says «the dehumidifier starts at 62.5 % and
   stops at 57.5 %»: the band is split half above and half below the target.

   ![The dehumidifier turns on at 62.5 % and off at 57.5 %; inside the band it stays as it was](img/banda-humedad.en.svg)
2. **Change the simulated humidity.** In the **Simulator** panel, tap **RH +5 %** until it goes past 62.5 %. In Status,
   check that the dehumidifier turns on; wait for the humidity to drop to 57.5 % and check that it stops.
3. **See who is in charge.** In More → Devices, on the Power node, turn the dehumidifier on by hand. In
   Control, «Who drives each output now» says the manual drives it: manual wins over the climate. Tap **AUTO** and the
   climate is back in charge.

## 4. Build it

- The master: [Assembling the master](armar-el-master.en.md).
- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md) and [Where each sensor goes](donde-va-cada-sensor.en.md).
- The Power node: [Assembling the control panel](armar-el-tablero.en.md). The 220 V side: [What to ask the electrician for](que-pedirle-al-electricista.en.md).
- Flash the Climate sensor ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)) and the Power node from its card on the website.
- Once the Climate sensor is running, the salt test corrects its humidity reading, in 8 to 12 hours ([Assembling the Climate sensor › Stage 7](armar-el-clima.en.md#stage-7--onboarding-in-canopilot)).

## 5. Set it up on the master

1. In More → Devices, the nodes show up as **New**:
   - On the Climate sensor, with its signals already named (for example `clima1/sht3x_44/rh`), tap **Register the 2
     ticked ones**.
   - On the Power node's card, onboard it with [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego): on a free output choose «Dehumidifier» in **Function**.
2. In Control → Climate, **Add climate**:
   - **Watches:** Humidity.
   - **Target** and **Total band:** for example 60 and 5. With the target empty it follows the phase, only if the phase
     sets the humidity in %; if the phase goes by VPD, the climate says «the phase controls by VPD» and does not regulate.
   - **Measurement source:** the Climate sensor's point. With two or more points, «How the points are combined» opens up
     (average, a single one, main with backup…).
   - **Outputs:** one with **Function** «Dehumidifier»; if it is not there, **Add output**.
   - At the bottom it says when it starts and when it stops, and it changes while you edit.
3. Leave the card's switch on (**Enable climate**) and tap **Save changes**.

## 6. Check that it works

With the dehumidifier connected to its output on the Power node, in Control → Climate lower the target until the current humidity is
above the value where it starts (the editor's sentence says it), and tap **Save changes**. The dehumidifier turns on and in Status its output says ON. If it was
turned off a moment ago, it waits for its minimum off time before turning on ([Dehumidifier](que-comprar.en.md#dehumidifier)).
Put your target back.

## 7. If it does not work

- **The climate says «No sensor reading: not regulating».** The Climate sensor is not reaching the master: check in Status that
  its humidity shows a few seconds «ago» ([13 · The master's web app, first steps](../aprender/13-web-del-master.en.md)).
- **The output says ON and the dehumidifier does not start.** It may not start again on its own, or it may be in its own
  off mode ([Dehumidifier](que-comprar.en.md#dehumidifier)).

## Keep reading

- [How do I build the crop plan by phases?](recorrido-fases.en.md): the light schedule and the targets the next walkthroughs take.
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
