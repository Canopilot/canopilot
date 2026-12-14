[Español](recorrido-clima-y-avisos.md) · **English**

# How do I see the temperature and humidity, and get alerts?

The first walkthrough, the shortest one: the master, a Climate sensor and Telegram. It is the main path to get started; an
output and a target come next.

If you already did [Installing Canopilot](instalar.en.md) up to step 4, pick up at step 2 of
[5. Set it up on the master](#5-set-it-up-on-the-master): Telegram.

## 1. What you will achieve

See the room's temperature and humidity on your phone, and have Telegram alert you if something fails.

## 2. What you need

**On the bench** — stages 1, 3 and 7 of [Assembling the Climate sensor](armar-el-clima.en.md#stage-1--the-devkit-alone-flashed), the minimum path.

| Qty | What | Approx. price | Where to choose it |
|---|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | PC or Pi you already have: US$ 0; ESP32-S3: US$ 12-16 | [Boards](que-comprar.en.md#boards) |
| 1 | ESP32-WROOM-32 devkit | US$ 6-12 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an SHT30 or SHT31 module | US$ 5 | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | 400-point breadboard, optional: to test this and the other nodes on the bench without soldering; it never stays in the room | US$ 2 | — |
| 1 | Strip of 40 Dupont wires: female-to-female for the sensor straight to the devkit; male-to-female if you use the breadboard | US$ 1.50 | — |
| 1 | USB data cable; you may already have one | US$ 2 | — |
| | **Climate sensor total, with breadboard, without USB and with your PC as the master** | **US$ 15-20** | |

**For the room** — stages 2, 5 and 6 of [Assembling the Climate sensor](armar-el-clima.en.md#stage-2--the-capacitor-and-the-rail-divider). Add these to the bench parts.

| Qty | What | Approx. price | Where to choose it |
|---|---|---|---|
| 1 | 1000 µF capacitor, 10 V or more, at the Climate sensor's input | US$ 0.17-0.35 | [Power supplies](que-comprar.en.md#power-supplies) |
| 2 | 10 kΩ resistors for the rail voltage divider | US$ 0.26 per pack of 10 | — |
| 1 | 5 V fan, 30×30×10 mm, preferably ball bearing | US$ 3-5, estimated from similar fans | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 m | 40 mm PVC tube: the Climate sensor's box | US$ 3-4 | [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | 5 V, 2-3 A power supply, adjustable to 5.1-5.2 V (the central one for the whole installation, with the Power node, is 5 A) | US$ 7-11 | [Power supplies](que-comprar.en.md#power-supplies) |
| 3 m | 2×0.5 mm² copper cable, up to 10 m; not CCA | US$ 0.50/m | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Screw-terminal shield for the devkit, or solder the connections | US$ 3.50-7 | — |
| — | Wago 221 type lever connectors, only if the supply feeds several nodes | — | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Or, if the Climate sensor runs on its own: a 5 V phone charger, 1 A or more, with its USB cable, instead of the supply, the cable and the Wagos | — | [Power supplies](que-comprar.en.md#power-supplies) |
| | **Additional total with 3 m of cable and a shield, without Wago** | **US$ 18-29** | |

Prices from Buenos Aires electronics stores, October 2026, at the official exchange rate (US$ 1 = ARS 1560); prices are usually lower outside Argentina; check the store before buying.

**Optional:** a second climate sensor in the same Climate sensor, as a backup; a BH1750 light sensor, so the master knows
whether the lights are on ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the PC, the WiFi router, the phone with Telegram and the multimeter.

## 3. Try it before buying

In the [site simulator](../web/index.html):

1. In Status, look at the point's temperature, humidity and VPD, with a few seconds «ago».
2. In the **Simulator** panel, tap **T +1 °C** twice and watch the reading change in Status.
3. In Charts, see how the change shows on the curve.

Telegram is not tried in the simulator: it needs your bot.

## 4. Build it

- The master: [Assembling the master](armar-el-master.en.md).
- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md) and [Where each sensor goes](donde-va-cada-sensor.en.md).
- Flash the Climate sensor ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).

## 5. Set it up on the master

1. In More → Devices, the Climate sensor shows up as **New**, as **Clima 1** and with its signals already named, for
   example `clima1/sht3x_44/temp` and `clima1/sht3x_44/rh`. Tap **Register the 2 ticked ones** (with more sensors,
   the number is different).
2. In Telegram, open @BotFather, send `/newbot` and copy the token it gives you. In More → System → Settings →
   Alerts, paste it in **Bot token**, send your bot any message and tap **Find the chat**: pick yours and a test alert
   goes out. If it says nobody has written to it, send it `/start` and tap **Search again**.
3. In the same place, if you want temperature alerts: «High temperature, alert from (°C)» and «Low temperature, alert
   below (°C)» come at 0, which means no alert.

## 6. Check that it works

- **Save and test** says «Test: it arrived.» and the message shows up on the phone.
- Unplug the Climate sensor: after 5 minutes «Clima 1 sin señal» arrives (in the web app, «Clima 1 has no signal») (factory default,
  [Alerts](avisos.en.md#2-what-is-on-by-default)). The sensor-without-reading alert (10 minutes) only
  arrives if the device stays connected and the sensor does not read. Plug it back in and the readings return to Status.

## 7. If it does not work

- **The Climate sensor does not show up in Devices.** It has to be on the same network as the master. Tap **Refresh list** or
  add it by IP in «Add device» ([Installing › 4](instalar.en.md#4-connect-the-sensor-and-add-it-on-the-master)).
- **The Telegram message does not arrive.** Check the token and the chat, and that you wrote to the bot before looking
  up the chat ([Alerts](avisos.en.md#10-if-it-does-not-arrive-or-arrives-too-much)).

## Keep reading

- [Control the humidity](recorrido-humedad.en.md): the first output and the first target.
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
