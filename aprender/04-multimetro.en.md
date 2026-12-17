[Español](04-multimetro.md) · **English**

# 04 · Multimeter

Before that, [00 · Safety](00-seguridad.en.md). This practice runs on 5 V, never on 220 V.

## What it is for in Canopilot

Each node's bench (the tests on the table, before installing) is done with the multimeter:

- **Continuity:** the polarity of the relay module and the Power node's cold start, the door switch and the Irrigation tank floats, before you install them ([PUESTA-EN-MARCHA §1.0b, §1.2 and §1.3b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0b), [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#nutrient-solution-tank-float-switches)).
- **Voltage:** the lights' dimming signal (9.7 V or more at 100 %, less than 0.3 V when off; the step is in [PUESTA-EN-MARCHA §1.7b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7b), and the figures in [DESARROLLO › Author's bench](../docs/DESARROLLO.en.md#authors-bench)) and, if you have a CO₂ alarm, its three tests at the valve terminals ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#paso-1-8)).
- **Resistance:** the 10 kΩ 1 % resistors of the rail divider, before you solder them ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#measuring-the-5-v-rail)).
- **With a Waveshare** there is no relay module: the relays come on the board. The door switch and the floats go between an input and its ground, and are tested with continuity before you install them ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards), [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#waveshare-boards)).

## Minimum theory

You will use three modes. The black probe always goes to **COM**. The mode is chosen with the dial. If your multimeter is not auto-ranging, set the range just above what you expect.

- **DC voltage** (V with a straight line, or «DC»): red probe in the **V** terminal. The probes go **in parallel**: one at each point you want to compare. If you swap them, it shows the same number with a minus sign.
- **Continuity** (the speaker symbol): beeps when there is a path of very low resistance between the probes. It is the quick way to know whether a contact is closed or whether two points are joined.
- **Resistance** (Ω): measures how much something opposes the flow of current.

Continuity and resistance always go **with no voltage in the circuit**: the multimeter uses its own battery to measure.

**Current, almost never.** To measure current, the multimeter goes **in series**, with the red probe in another terminal (A or mA). If you put it in parallel in that mode, you short the circuit and blow the multimeter's fuse ([Randolph College](https://physics.randolphcollege.edu/psheldon/classes/p3331/multimeter.html)). After measuring current, move the red probe back to V.

![The multimeter in parallel to measure voltage and in series to measure current](img/04-multimetro.en.svg)

**Category (CAT).** To measure 220 V, the multimeter has to be rated for it. Fluke places plugged-in loads at CAT II and what comes out of the panel at CAT III, and recommends a multimeter of the highest category where you will use it, with a voltage equal to or higher. The category is printed near the terminals ([Fluke](https://www.fluke.com/en-us/learn/blog/safety/multimeter-guide)). Before using it, check that the probes are not damaged (Fluke).

## Practice: the three modes

**You need:** the multimeter, an enclosed 5 V power supply, like the one on the bench ([Assembling the control panel](../guias/armar-el-tablero.en.md#3-build-stages)), one of the 10 kΩ 1 % resistors from the divider and two loose wires.

**Do this:**

1. **Resistance.** Measure the loose resistor, without touching the probes with your fingers.
2. **Continuity.** Touch probe to probe. Then the two ends of the same wire. Last, one end of each wire.
3. **Voltage.** Measure between +5 V and GND of the supply. Then, with the probes swapped.

**You should see:**

- **Step 1:** between 9.90 and 10.10 kΩ, which is the 1 % of the resistor, plus your multimeter's error.
- **Step 2:** it beeps probe to probe and on the same wire. Between two different wires, it does not beep.
- **Step 3:** about 5 V; if your supply is adjustable, what you set (5.1-5.2 V in the reference installation, [HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). With the probes swapped, the same number, negative.

## Common mistakes

- **Measuring continuity or resistance with the circuit powered.** The measurement is not valid.
- **Leaving the red probe on A or mA** and then measuring voltage. It is a short.
- **Holding the resistor with your fingers while you measure it.** Your body ends up in parallel and the reading drops.
- **Measuring voltage in AC mode** (V with a wave symbol) on a DC circuit, or the other way round.
- **Measuring 220 V with a multimeter that has no category, or with bare probes.**
- **Measuring resistors soldered on the board.** Whatever is in parallel changes the reading: measure them before you solder.
- **A low battery.** Many multimeters show any number without warning. If yours does not show the low-battery sign, change the battery first when a reading looks wrong.

## Keep reading

- [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads): the Power node bench, almost all with the multimeter.
- [Irrigation PINOUT › Floats](../Nodos/Riego/PINOUT.en.md#nutrient-solution-tank-float-switches): test them before you install them.
- [02 · Voltage, current and common GND](02-tension-corriente-gnd.en.md) and [Minimal tools](../guias/herramientas.en.md).
- [12 · Diagnose](12-diagnosticar.en.md).
- [All lessons](README.en.md).
