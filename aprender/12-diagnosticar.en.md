[Español](12-diagnosticar.md) · **English**

# 12 · Troubleshooting

This lesson brings the earlier ones together: almost every fault can be isolated with a multimeter ([04 · Multimeter](04-multimetro.en.md)) and a log ([10 · Flashing and reading logs](10-grabar-y-logs.en.md)).

## What it's for in Canopilot

- **Each node says how it fails.** Each README has «What happens on failures»: what you see and what the node does ([Climate sensor](../Nodos/Clima/README.en.md#what-happens-on-failures), [Power node](../Nodos/Potencia/README.en.md#what-happens-on-faults), [Irrigation](../Nodos/Riego/README.en.md#what-happens-on-faults)).
- **The master warns** when a device loses its signal, or when a sensor goes 10 minutes without a valid value ([SISTEMA §5.10](../docs/SISTEMA.en.md)).
- **Each node's web page** (`web.html`) has a «Problemas» (Problems) view.
- **`tools/bringup.ps1 -Nodo <IP>`** checks a node against the master after flashing it ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)).

## Core theory

Diagnosing means finding the cause without breaking something else along the way. The method:

1. **Describe the symptom with data.** What you expected to see, what you see, since when, and what changed before.
2. **Think of several causes,** not one. If only one comes to mind, you have not looked closely enough yet.
3. **Do the smallest test that separates them first.** Measure a voltage before taking things apart; read the log before flashing again.
4. **Write down what you expect to see before you look.** If you do not know what to expect, the measurement tells you nothing.
5. **Change one thing at a time.** If that was not it, undo it before trying something else.
6. **Note what you measured,** even if it turned out fine.

**An order that usually saves time:** first the power supply ([02 · Voltage, current and common GND](02-tension-corriente-gnd.en.md)), then the cables and solder joints ([05 · Soldering](05-soldar.en.md)), then the configuration and, last, the firmware.

**An example from the repo.** A Climate sensor reads 1-2 °C higher than the others. Possible causes:

- the cooler stopped (there is no warning, and the sensor starts measuring the ESP32's heat);
- the sensor is stuck to the board;
- the tube is getting light from the lamps;
- the sensor is out of calibration.

The smallest test is to check whether the cooler turns. Then, compare it with the other Climate sensors ([Climate sensor › What happens on failures](../Nodos/Clima/README.en.md#what-happens-on-failures), [Climate sensor PINOUT › Aspirated tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube)). For humidity there is the salt test ([Climate sensor](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test)).

## Practice: one deliberate fault, with a clock

**You need:** a Climate sensor running and added on the master (Devices → **Register the N ticked ones**, [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)), the master's web page open, and a clock.

**Do this:**

1. **Before touching anything,** write down what you expect to see and in how long, on the node and in the master.
2. Disconnect the sensor's I²C cable and start the clock.
3. Look at the node's web page, «Estado» (Status) in the master, and the warnings.
4. At 12 minutes, reconnect it.

**You should see** (compare it with what you wrote):

- **At ~15 s:** the node publishes `NA` for that sensor; the rest keeps running ([Climate sensor](../Nodos/Clima/README.en.md#what-happens-on-failures)).
- **At 180 s:** in the master, the reading goes stale: «—» and «Sin lectura» (No reading) ([PUESTA-EN-MARCHA §4](../docs/PUESTA-EN-MARCHA.en.md#4-first-checks)).
- **At 10 min:** the warning «Clima 1 · Temperatura sin lectura hace 10 min» (that sensor has had no reading for 10 min) arrives ([SISTEMA §5.10](../docs/SISTEMA.en.md)).
- **On reconnecting,** the reading comes back on the same place in the web page and the warning closes by itself ([Climate sensor](../Nodos/Clima/README.en.md#what-happens-on-failures), [SISTEMA §5.10](../docs/SISTEMA.en.md)).

![At 15 s the node publishes NA, at 180 s the master shows «—», at 10 min the warning arrives, and on plugging back everything returns and the warning closes](img/12-falla-sensor.en.svg)

If something did not match what you wrote, there is something to learn there: either about the system, or about your prediction.

## Common mistakes

- **Changing three things at once.** If it gets fixed, you do not know which one did it.
- **Flashing again «just in case».** It erases the evidence, and it is almost never the firmware.
- **Not checking the power supply.** A low rail causes strange, intermittent faults ([02 · Voltage, current and common GND](02-tension-corriente-gnd.en.md)).
- **Looking for a new sensor while the node is running.** I²C is only detected at boot.
- **Restarting before reading the log.** What happened is lost.
- **Trusting a single measurement.** Repeat it; if the fault is intermittent, measure when it shows up.
- **Fixing a safety fault «to keep going».** If it is the CO₂ valve or the 220 V: close the cylinder or switch off the breaker, and then diagnose ([00 · Safety](00-seguridad.en.md)).

## Where to go next

- [Alerts: what each one means and what to do](../guias/avisos.en.md).
- [Commissioning checklist (to print)](../guias/checklist-puesta-en-marcha.en.md).
- [All lessons](README.en.md).
