[Español](que-pedirle-al-electricista.md) · **English**

# What to ask the electrician for

If you have never wired 220 V, a licensed electrician does that part of the Power node and the Irrigation node ([Assembling the control panel](armar-el-tablero.en.md), [Assembling the Irrigation node](armar-el-riego.en.md)). This guide says what to ask for, what to show them, and what they must measure. Who can sign off, and under which license, depends on your municipality or province. If you are only adding a humidifier or a fan, you do not need an electrician: it goes on a WiFi plug ([WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md)).

**Before that:** [00 · Safety](../aprender/00-seguridad.en.md). The practice in that lesson already leaves the room's circuit breaker labeled and the residual-current device tested.

## 1. Before you call them

- **Low voltage, assembled and tested.** The Power node passes its bench test with no loads, stages 1 to 3 of [Assembling the control panel](armar-el-tablero.en.md#3-build-stages): with a Waveshare board, the bench in its §5; with the ESP32-WROOM-32 devkit, the one in its §6, with adding it and the maximum load from §6.4. The irrigation node, [Assembling the Irrigation node](armar-el-riego.en.md), stages 1 to 3. The electrician connects 220 V to something that already works.
- **What you don't ask for:** the DIM, the light leak rules and the check before the gas cylinder ([Assembling the control panel, stage 4](armar-el-tablero.en.md#stage-4--220-v-last-with-the-breakers-down)), nor adding the irrigation node and its first watering (irrigation stage 5). You do those.
- **A list of the loads.** For each one: the channel, the name it has in **Devices**, the contact (NO, normally open, marked NO on the board; or NC), whether it is 220 V or DC, and the power on its label. For example, «Output N · dehumidifier · NO · 220 V · 500 W».

## 2. What you ask for

**For the whole room:**

- **A circuit for the room,** coming from the house's electrical panel, with its double-pole circuit breaker and a 30 mA residual-current device ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). The cable and the breaker must handle everything together: with the DIM open, the lamps run at 100 %. Add up the current on your lamps' labels (in the reference installation, about 18 A for the 4), plus the dehumidifier and the air conditioner (HARDWARE §5).
- **Earth wired to each load,** and to every metal part of the boxes.

**In the Power node's box** ([Assembling the control panel, stage 4](armar-el-tablero.en.md#stage-4--220-v-last-with-the-breakers-down)):

- the breakers (double-pole), the input from the central supply (with a Waveshare board, also its 12 or 24 V supply's input), and the earth;
- each load on its relay: **the relay cuts the live wire**, with a fuse before it (recommended; no circuit breaker per output) ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite));
- the lamps, better through a contactor or an SSR switched by their relay; straight on the relay only if the inrush current of their drivers fits ([16 · Big loads](../aprender/16-cargas-grandes-contactor.en.md#core-theory));
- a device that comes with a plug, with one socket per output or with the plug cut off, as they prefer ([Assembling the control panel › 220 V side](armar-el-tablero.en.md#220-v-side)). Over 10 A, no 10 A plug or socket: a 20 A one, or the load wired straight to terminal blocks rated for that current;
- a load with a contactor, with the fuse on the contactor's branch, with its cable, for the load's current; and, recommended, a separate small one for the coil, the one the contactor's datasheet gives ([16 · The contactor](../aprender/16-cargas-grandes-contactor.en.md#what-to-ask-the-electrician-for));
- a motor with no thermal protection of its own, with a motor protection breaker or a thermal overload relay set to the current on its label;
- the box closed, with cable glands ([Mounting in a humid room](montaje-sala-humeda.en.md)).

**In the irrigation box** ([Assembling the Irrigation node, stage 4](armar-el-riego.en.md#stage-4--the-loads-last-with-the-breakers-off)):

- for each load, the live wire (or the +, if DC) to the COM of its relay, with a fuse before it (recommended), and the NO to the load;
- with 24 VAC valves, one of the wires of their transformer's secondary to the COM, instead of the live, and the other straight to the load, without a diode; the transformer stays powered all the time;
- the neutral (or −) and the earth, straight to the load. If DC, the diode in parallel, with the band on the + side ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).

**A written report** with what was measured, the values and the date.

## 3. What you show them

| What | Where |
|---|---|
| Which load goes on each channel, with which contact, and what it does without 5 V | [Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs) |
| Which wire goes to which terminal | [Power node PINOUT](../Nodos/Potencia/PINOUT.en.md) and [Irrigation node PINOUT](../Nodos/Riego/PINOUT.en.md) |
| Why each channel is set up the way it is | [HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map) |
| The 220 V traps that have already bitten | [HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite) |
| The CO₂ alarm contact, if you built it, in series with the valve | [The independent CO₂ alarm](alarma-co2.en.md) |
| Your list of loads | the one from section 1 |

**What is not changed,** even if it seems odd to them. These are design decisions:

- **The valve output with the CO₂ alarm contact in series, if there is an alarm.** With the alarm unpowered, the valve gets no voltage; without an alarm, that output feeds the valve directly. The alarm is recommended because it is the only thing that cuts the valve if the software fails or the relay sticks ([HARDWARE §4](../docs/HARDWARE.en.md#4-buzzer-and-independent-alarm)).
- **Low voltage, far from 220 V.** The DIM and the door reach terminal blocks next to the 220 V side: no loose strands ([Assembling the control panel](armar-el-tablero.en.md)).
- **Overcurrent is cut by the circuit breaker, never by an ESP32** ([00 · Safety](../aprender/00-seguridad.en.md#minimum-theory)).

## 4. What it has to measure

| What | When | What it must give | Where it comes from |
|---|---|---|---|
| That the right circuit breaker is off | before touching anything | no voltage, measured with the multimeter on AC, checked before and after on a live socket | [00 · Safety](../aprender/00-seguridad.en.md) |
| Where the live wire is | before wiring each load | the live wire goes to the relay's COM; with a contactor, the load's live goes to 1/L1 | [HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite) |
| Earth continuity | with everything off | continuity to each load and to each metal part | [Assembling the control panel, stage 4](armar-el-tablero.en.md#stage-4--220-v-last-with-the-breakers-down); also required by [Res. SRT 900/2015](https://argentina.gob.ar/sites/default/files/res_srt_900_15-guia-practica_0.pdf), which is for workplaces |
| The house's earthing value | once | the value the regulation asks for (AEA 90364); write it in the report | [Res. SRT 900/2015](https://argentina.gob.ar/sites/default/files/res_srt_900_15-guia-practica_0.pdf) |
| Insulation of the new circuit | before energizing | the value the regulation asks for (AEA 90364, part 6); write it in the report | [AEA 90364, part 6](https://editores-srl.com.ar/sites/default/files/aea_20240923_todo_sobre_instalaciones_electricas_todo_sobre_aea_90364.pdf) |
| The residual-current device | when energizing | it trips with its test button; if it has a meter, write down the trip | [00 · Safety](../aprender/00-seguridad.en.md) |
| A common lamp in place of the dehumidifier | before connecting the dehumidifier | it switches on and off with its channel | [HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up) |
| A channel with a contactor | when energizing, before connecting the load | with the channel OFF, multimeter on AC between 2/T1 and neutral: 0 V; ON, ~220 V. With the node without 5 V, the contactor releases if the channel is NO and stays closed if it is NC | [16 · Big loads: the contactor](../aprender/16-cargas-grandes-contactor.en.md) |
| The central supply | when energizing | 5.1-5.2 V at its terminals; if not, adjust it | [HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply) |

Then, each step of [PUESTA §1.7](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7) with the loads connected, one by one, checking that each gives what it marks as «Bien» (good).

## 5. Control photos

The photos from stage 4 of [Assembling the control panel](armar-el-tablero.en.md#4-check-photos) and from stage 4 of [Assembling the Irrigation node](armar-el-riego.en.md#4-control-photos): each terminal block labeled, the alarm contact, if there is one, in series with the valve output, the breakers with their rating visible, the earth, the cable glands, and the closed box. Add a photo of the signed report.

## Keep reading

- [Assembling the control panel](armar-el-tablero.en.md) and [Assembling the Irrigation node](armar-el-riego.en.md).
- [The independent CO₂ alarm](alarma-co2.en.md).
- PUESTA-EN-MARCHA [§1.7](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7) and [§1.8](../docs/PUESTA-EN-MARCHA.en.md#paso-1-8): the loads and the gas cylinder.
- [All guides](README.en.md).
