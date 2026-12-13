[Español](recorrido-luces.md) · **English**

# How do I run the lights?

The Power node turns the lamps on with the phase's schedule and, with the DIM, lowers and raises their brightness with a
ramp. The example numbers are for learning how to use it, not a growing recommendation.

## 1. What you will achieve

The lights turn on and off on their own at the phase's time, one at a time, and the brightness goes up and down with a
ramp.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | The Waveshare Power node (ESP32-S3-ETH-8DI-8RO), the recommended one: it carries the ESP32 and 8 relays; one lamp per channel, CH1 and CH2, or up to CH4 with four | [Boards](que-comprar.en.md#boards) |
| 1 to 4 | Lamps, each with a current that fits its relay; if it does not, a contactor | [Lights and DIM](que-comprar.en.md#lights-and-dim) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply for the Power node (it accepts 7 to 36 V): separate, on its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Network cable from the Power node to the router: the Waveshare goes by cable, not by WiFi | [Boards](que-comprar.en.md#boards) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands, with its RCD and breaker: with the DIM open, the 4 lamps draw ~18 A | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician](que-pedirle-al-electricista.en.md) |

**Optional:** the DIM, to set the brightness: a 2N2222 with a 1 kΩ and a 10 kΩ resistor, or a dual MOSFET module, up to
the drivers that accept PWM on their DIM input ([Lights and DIM](que-comprar.en.md#lights-and-dim)). A BH1750 light sensor
in a Climate sensor: without it, the master does not let you set up the **Lámparas** group, and each lamp goes on a free
output with **Function** «Light», which follows the phase's schedule all the same ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the lamps and the multimeter.

## 3. Try it before buying

In the [site simulator](../web/index.html):

1. In Status, the 24-hour cycle bar says when the lights turn on and when they turn off.
2. In More → Crop → Phases, change **Lights on at** and **Hours of light** of the active phase and save. Go back to
   Status: the bar follows the new schedule.
3. Think about what happens with **Continuous light (24 hours)**: they do not turn off, and the rules that look at the
   start of the day use the daily reference.

## 4. Build it

- The Power node and the DIM: [Building the control panel](armar-el-tablero.en.md). The lamps go on the NO contact
  (normally open; the board says NO). The 220 V side: [What to ask the electrician](que-pedirle-al-electricista.en.md).
- Flash the Power node as in [Building the control panel](armar-el-tablero.en.md): §5 with the Waveshare, §6.2 with the devkit.

## 5. Set it up on the master

1. In More → Crop → Phases, **Lights on at** and **Hours of light** of each phase.
2. In More → Crop → Lights, under **Mode**, have the lights go «By schedule» (the master drives them) or with a light
   sensor.
3. In More → Devices, the Power node shows up as **New**: on its card, tap **Configure outputs** (**Save outputs** adds
   it): in the **Light** block, the **Lamps** section brings CH1 to CH4 on the devkit and CH1 and CH2 on the Waveshare;
   to add CH3 or CH4, **Add lamp**. If it says «There is no light sensor in the room», add the Climate sensor with its
   BH1750 or, until you have one, remove each lamp from the list and choose the Function «Light» on its CH: the
   schedule turns it on and off with the relay. Without DIM, the same: Function «Light» on each CH (at night nobody would
   turn the group off). Tap **Review and save** and then **Save outputs**.
4. «Espera entre lámparas» (wait between lamps), in More → Crop → Lights, «Power and dimmer»: on the Waveshare, 2 s from
   the factory (from 0.5 to 30 s); on the Power node with a WROOM devkit and on the Relay-6CH, 60 s (from 0.5 to 120 s).
   **Power** stays empty (step 6).
5. With DIM: in **Configure outputs**, leave **Dimmable** ticked on the light (it comes ticked), and in More → Crop →
   Lights, «Rampa luces» (lights ramp, from 5 to 3600 s, 60 s from the factory).
6. With DIM, in Control → Rules, turn on both factory rules, which come **paused** (tick their checkbox: it goes from
   «Paused» to «Active»; [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)): «Lámparas antes del día»
   (lamps before daytime), which turns the lamps on 5 min before the light and turns them back on the next day after a
   light-leak cut, and «Fuga de luz» (light leak: if the dim fails at night, the lamps go to 100 %, and the rule turns
   them off). With «Lámparas antes del día» enabled, **Power** is not saved. «Fuga de luz» appears once the Power node
   and the Climate sensor with its BH1750 `bh1750_23` exist; if your BH1750 is another one, it does not appear and you
   build it with **Add rule**.

## 6. Check that it works

In Phases, set **Lights on at** two minutes after the master's time and save. At that time they turn on one at a time,
with the wait between lamps, and in Status the cycle bar marks the lights on. Put your schedule back.

## 7. If it does not work

- **It says «Clock not set».** If the schedule already turned the lights on, the master lets them finish the
  current period and then turns them off. After a restart without valid time, the lights stay off. Continuous
  lighting also stays off if there is no scheduled end. Check the time stage in [Assembling the master](armar-el-master.en.md).
- **They turn on but the brightness does not change.** The **Dimmable** tick is missing, or the DIM does not reach the
  drivers: check the wiring in [Building the control panel](armar-el-tablero.en.md).

## Keep reading

- [See the room with a camera](recorrido-camara.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
