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
| 1 to 4 | Lamps, better each with a contactor or an SSR, switched by its relay; straight on the relay only if the inrush current of their drivers fits | [Lights and DIM](que-comprar.en.md#lights-and-dim), [16 · Big loads](../aprender/16-cargas-grandes-contactor.en.md#core-theory) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | 12 or 24 V, 1 A or more power supply for the Power node (it accepts 7 to 36 V): separate, on its terminal block | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | Optional, with the 8DI-8RO: network cable from the Power node to the router; without it, it goes by WiFi, with its antenna | [Boards](que-comprar.en.md#boards) |
| — | Wago 221 type lever connectors to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | IP65 box with cable glands, with its RCD and breaker: with the DIM open, the 4 lamps draw ~18 A | [Boxes](que-comprar.en.md#boxes), [What to ask the electrician for](que-pedirle-al-electricista.en.md) |

**Optional:** the DIM, to set the brightness: a 2N2222 with a 1 kΩ and a 10 kΩ resistor, or a dual MOSFET module, up to
the drivers that accept PWM on their DIM input ([Lights and DIM](que-comprar.en.md#lights-and-dim)). A BH1750 light sensor
in a Climate sensor: with the DIM, the lamps stay on at night with the brightness at zero and a rule cuts them if the
dimming fails; without it, the master cuts them at night with the relay ([Climate sensors](que-comprar.en.md#climate-sensors)).

**You may already have:** the lamps and the multimeter.

## 3. Try it before buying

In the [site simulator](../web/index.html):

1. In Status, the 24-hour cycle bar says when the lights turn on and when they turn off.
2. In More → Crop → Phases, change **Lights on at** and **Hours of light** of the active phase and save. Go back to
   Status: the bar follows the new schedule.
3. Think about what happens with **Continuous light (24 hours)**: they do not turn off, and the rules that look at the
   start of the day use the daily reference.

## 4. Build it

- The Power node and the DIM: [Assembling the control panel](armar-el-tablero.en.md). The lamps, or the contactor or SSR
  that switches them, go on the NO contact (normally open; the board says NO). The 220 V side: [What to ask the electrician for](que-pedirle-al-electricista.en.md).
- Flash the Power node as in [Assembling the control panel](armar-el-tablero.en.md): §5 with the Waveshare, §6.2 with the devkit.

## 5. Set it up on the master

1. In More → Crop → Phases, **Lights on at** and **Hours of light** of each phase.
2. In More → Crop → Lights, under **Mode**, have the lights go «By schedule» (the master drives them) or with a light
   sensor.
3. In More → Devices, the Power node shows up as **New**: onboard it with
   [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego). In **Configure outputs**, in the **Light** block, the **Lamps** section brings CH1-CH4 on the devkit and CH1 and CH2 on the Waveshare;
   to add CH3 or CH4, **Add lamp**.
4. «Espera entre lámparas» (wait between lamps), in More → Crop → Lights, «Power and dimmer»: on the 8DI-8RO, 2 s from
   the factory (from 0.5 to 30 s); on the Power node with an ESP32-WROOM-32 devkit and on the Relay-6CH, 60 s (from 0.5 to 120 s).
   Without a BH1750 or without DIM, **Power** stays on **Automatic** (it comes that way): the master uses the Lámparas
   group, turns them on with the schedule and at night cuts them with the relay when the ramp ends. With both, the rule
   of step 6 drives them.
5. With DIM: in **Configure outputs**, leave **Dimmable** ticked on the light (it comes ticked), and in More → Crop →
   Lights, «Rampa luces» (lights ramp, from 5 to 3600 s, 60 s from the factory).
6. With DIM and a BH1750, in Control → Rules, turn on both factory rules, which come **paused** (tick their checkbox: it goes from
   «Paused» to «Active»; [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)): «Lámparas antes del día»
   (lamps before daytime), which turns the lamps on 5 min before the light and turns them back on the next day after a
   light-leak cut, and «Fuga de luz» (light leak: if the dim fails at night, the lamps go to 100 %, and the rule turns
   them off). With «Lámparas antes del día» enabled, **Power** on Automatic does not drive them: the rule does. «Fuga de luz» appears once the Power node
   and the Climate sensor with its BH1750 `bh1750_23` exist; if your BH1750 is another one, it does not appear and you
   build it with **Add rule**.

## 6. Adding lamps, NO or NC, and what happens on a restart

**Adding lamps.** The «Lámparas» group goes up to four, CH1-CH4. The devkit comes with all four; the
Waveshare with CH1 and CH2, and CH3 and CH4 are added with **Add lamp** (§5, step 3), which ticks **Salida 3 en
Lámparas** or **Salida 4 en Lámparas** on the node. They can also be ticked from the node's web page.

- A channel in the group belongs to «Lámparas» only: it takes no individual commands and no other Function. To use it
  for something else, **Remove from Lamps** and choose its Function; when it leaves the group it stays off.
- To keep a lamp off for a while without unwiring it: in More → Crop → Lights, **Lamps one by one**, untick it and
  save. It comes back when you tick it.

**NO or NC.** The contact says what the load does when the relay has no power: on NO it is disconnected; on NC it
stays connected. If the Power node's supply is cut and the 220 V stays, a lamp on NC stays on, day or night, and
Canopilot cannot turn it off; on NO it turns off. That is why lamps go on NO, and the web does not let you add a
channel on NC: it says «Set CH3 to NO before adding it». It is changed in **Configure outputs**, on the channel's row,
**Configure CH3**: untick **Normally closed (NC)**. The tick must match the terminal where the wire is, COM–NO or
COM–NC.

**On a restart:**

- **The Power node** starts with the lamps off, never on. If it is light time, the master turns them back on one at a
  time, with the wait between lamps.
- **The master** keeps them on the schedule all the time: if it restarts in the middle of the day, it turns them back
  on.
- **The Power node without the master** finishes the current period and keeps the schedule on its own. If it also
  restarts, they stay off until the master is back with a valid time. More in
  [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md).

## 7. Check that it works

In Phases, set **Lights on at** two minutes after the master's time and save. At that time they turn on one at a time,
with the wait between lamps, and in Status the cycle bar marks the lights on. Put your schedule back.

## 8. If it does not work

- **It says «Clock not set».** If the schedule already turned the lights on, the master lets them finish the
  current period and then turns them off. After a restart without valid time, the lights stay off. Continuous
  lighting also stays off if there is no scheduled end. Check the time stage in [Assembling the master](armar-el-master.en.md).
- **They turn on but the brightness does not change.** The **Dimmable** tick is missing, or the DIM does not reach the
  drivers: check the wiring in [Assembling the control panel](armar-el-tablero.en.md).

## Keep reading

- [How do I irrigate a zone?](recorrido-riego.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
