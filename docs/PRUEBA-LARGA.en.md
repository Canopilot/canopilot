[Español](PRUEBA-LARGA.md) · **English**

# Long test: 15 days

Before you publish, the assembled system runs for 15 days in a row in a real installation. The question is not only
"did it crash?" but "does it work?":

- Does it keep the room where it has to be?
- Does it notice when something fails, and warn you?
- Does it come back by itself?

This test uses the master on a Windows PC. In the product, the master can also be an ESP32-S3: what is measured here
on the master is valid for the PC one.

Items marked **[decision]** are set by the owner before day 1. Items marked **[verify]** must be confirmed in the
software or in the installation.

## 0. Before day 1

Without this, the test does not start.

- [ ] **The full commissioning:** [Commissioning](PUESTA-EN-MARCHA.en.md), with all devices added and none still in
  **New**.
- [ ] **With CO₂:** §1.8 met (manual valve and hourly cap) and, if you have an independent alarm, its three tests
  passed. If not, the gas cylinder stays disconnected and CO₂ is left out of the test ([The CO₂ alarm](../guias/alarma-co2.en.md)).
- [ ] **One version only:** the one that `master,arranque` logs on day 1. The nodes and the master are not updated
  during the test (see §5).
- [ ] **The PC does not restart or suspend by itself:** Windows updates paused or outside working hours, and no sleep.
  In Windows Update, the pause must cover the 15 days; in the power options, sleep set to "Never" with the PC plugged
  in.
- [ ] **The PC turns on by itself when power returns:** a BIOS option to power on when AC comes back. It is usually
  called "Restore on AC power loss", under *Power On*. [verify on the motherboard] Without it, failure F8 leaves the
  master off.
- [ ] **Windows does not stop at "Automatic Repair":** if the power drops twice in a row while Windows is starting,
  it opens that screen and waits for someone to press Enter: the master does not come back. In PowerShell as
  administrator, `bcdedit /set "{current}" recoveryenabled No` and `bcdedit /set "{current}" bootstatuspolicy
  IgnoreAllFailures`, then restart once so it is saved. To undo it: `recoveryenabled Yes`.
- [ ] **The master relaunches by itself:** the `Canopilot master` task in Task Scheduler is enabled
  ([master on PC](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)). It starts the supervisor
  (`correr.ps1`) when the PC turns on, without waiting for a session, and relaunches it every 1 min if it died. The
  supervisor relaunches the master about 6 s after it falls. If it stops answering for 1 min, it kills it and
  relaunches it.
- [ ] **The outside alert:** `latido.txt` in `%USERPROFILE%\canopilot-master\`, with the URL of a healthchecks.io check
  that alerts through Telegram ([master on PC](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)).
  The supervisor calls it once a minute while the master answers. Without it, nobody is told that the master, the PC,
  the power or the network went down (F7, F8): when it comes back, the master sends nothing.
- [ ] **Telegram works:** the test alert or the one from the unplugged Climate sensor ([Check that it works](../guias/recorrido-clima-y-avisos.en.md#6-check-that-it-works))
  arrived.
- [ ] **The default alerts,** noted in the logbook: no signal at 5 min ([ARQUITECTURA](ARQUITECTURA.en.md)), no reading at
  10 min ([SISTEMA §5.10](SISTEMA.en.md)), and the temperature limits you set.
- [ ] **The configuration backup downloaded** and kept in private ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.en.md#4-first-checks)).
- [ ] **The test folder set up** (§4), and `tools/informe_prueba.py` run once on the CSV files there are, without
  errors.
- [ ] **In the logbook, the installation:**
  - the devices and the keys of their sensors;
  - each controller, with its source and its targets per phase;
  - the lights schedule and the irrigation program.

  With that, the failure times are chosen.

## 1. What to look at

**The report.** `python tools/informe_prueba.py <folder>` reads the master's CSV files and summarizes:

- the **starts** of the master, and how long it was down before each one;
- the **silences** of more than 5 min with sensors still arriving;
- the **coverage** per minute and the **gaps** of each sensor;
- the **on/off orders** that, after 60 s, did not have the requested state;
- the **interventions:** manual orders and configuration changes from the web;
- the **alerts**.

**The CSV.** The master writes one file per day: `ts,room,kind,id,value,cause,min,max,n`.

- Sensors leave one row per minute.
- If a sensor stops arriving or sends NaN, the event `sensor:<clave>,gap` is logged, with cause `expired`, `nan` or
  `unavailable`.
- Binary inputs, such as the door, publish only when they change. They leave a row in the minutes with changes, with
  cause `binary`, and they do not expire. The report gives their changes instead of the coverage.
- When the sensor comes back, `recovered` is logged.
- Each master start logs `master,arranque` with the version.

**What the report does not measure:**

- **The day's % in band for each controller.** The master's web shows it ([SISTEMA §5.4](SISTEMA.en.md)). The master counts
  it in memory and it does not go to the CSV: write it down by hand.
- **That the lights switch on and off on schedule, and that scheduled irrigations run.** The CSV has each order
  (`action`) and each seen state of the outputs (`state`), but the report does not compare them with the schedule.
  Check that in the web's history.
- **The physical side:** plants, loads, gas cylinder, tanks (see §2.2).

**The web's alert history lives in RAM:** it is lost when the master restarts ([API › Alerts](API.en.md#alerts)). What
counts is the CSV.

## 2. Failures to cause

**Rules for all of them:**

- **One failure at a time.** The next one only after the report shows everything recovered.
- **Outside sensitive schedules:** never less than 1 h before the lights switch on or off, and never during a scheduled
  irrigation.
- **Before causing it,** write the prediction in the logbook: what must happen and in how long, using the columns of
  the table.
- **Write down the exact time** of the start and the end, using the master PC's clock.
- **If something comes out differently, do not fix it on the spot:** note it. The exception is safety: if needed, close
  the gas cylinder or cut the breaker, and note it.
- **No 220 V.** Failures are caused on the 5 V side, on the network, or on the PC. None of them requires opening the
  Power node's box.

### 2.1 The list

| # | Failure | How, without risk | Duration |
|---|---|---|---|
| F1 | A Climate sensor without power | unplug its 5 V | 15 min |
| F2 | The Power node without power | unplug its 5 V, **at night** | 10 min |
| F3 | An I²C sensor unplugged | unplug the I²C plug of a sensor that is not the only source of a controller | 15 min |
| F4 | The CO₂ sensor of the Climate sensor off | unplug its power, with the lights on | 10 min |
| F5a | Router off, short | turn off the router | 2 min |
| F5b | Router off, long | turn off the router | 15 min |
| F6 | The master process dead | Task Manager → End task (or `Stop-Process`) | as long as it takes to come back |
| F7 | The master PC restarted | Start → Restart | as long as it takes to come back |
| F8 | The master PC without power | unplug it. With a UPS: unplug it from the UPS | 2 min |
| F9 | No internet, with the network up (optional) | disconnect from the router the cable that goes to the internet | 30 min |
| F10 | Solution tank empty (optional, with floats) | take the CORTE float out of the water | 5 min |
| F11 | Gas cylinder closed (optional, with CO₂) | close the cylinder's valve with the lights on | 90 min |

#### F1 · A Climate sensor without power

- **What it must do:**
  - The readings from that node expire on the master after 180 s ([Climate sensor › What happens on failure](../Nodos/Clima/README.en.md#what-happens-on-failures)).
  - At 5 min, the alert «⚠️ … sin señal» ([API › Alerts](API.en.md#alerts), [ARQUITECTURA](ARQUITECTURA.en.md)).
  - The no-reading alert for its sensors does not appear: the no-signal one covers it ([SISTEMA §5.10](SISTEMA.en.md)).
  - The controllers keep going with the other sensors, if the source is an average, which is the factory setting
    ([SISTEMA §5.4](SISTEMA.en.md)).
- **In the report:** a `gap` for each sensor of the node, with cause `expired`; the no-signal alert; the `recovered`
  entries when it returns; coverage gaps as long as the cut plus the start-up. No starts or failed orders.
- **Recovery:** from when power returns to the first `recovered`. [note the measured time]

#### F2 · The Power node without power (at night)

- **What it must do** ([Power › What happens on failure](../Nodos/Potencia/README.en.md#what-happens-on-faults)):
  - **While it lasts:**
    - the relays drop out: lamps, exhaust, dehumidifier, heating and humidifying, all off;
    - the CO₂ valve, closed;
    - ventilation (if on NC), running;
    - at 5 min, the no-signal alert.
  - **When it returns:**
    - the node starts;
    - the lamps that were on come back one at a time, 60 s apart (~3 min), and stay dark until the day order
      ([PUESTA-EN-MARCHA §1.2](PUESTA-EN-MARCHA.en.md#paso-1-2) and [§1.5](PUESTA-EN-MARCHA.en.md#paso-1-5));
    - the master reasserts its own.
- **Why at night:** in the dark, the dim is already at 0, and the failure does not cut light to the plants.
- **In the report:** the no-signal alert. If in that time the master sent an order to some output, it shows up as an
  order without the requested state, and it is right that it shows up. The numeric sensors of the node leave a `gap`
  `expired`; the door does not: it is binary, publishes only on change and does not expire.
- **Recovery:** until all outputs return to the state the master asks for. [note the measured time]

#### F3 · An I²C sensor unplugged

- **What it must do:**
  - After 15 s, the node publishes `NA` for that sensor, and the rest keeps going
    ([Climate sensor › What happens on failure](../Nodos/Clima/README.en.md#what-happens-on-failures)).
  - On the master, the reading expires: "—" and «Sin lectura».
  - At 10 min, the alert «⚠️ … sin lectura hace 10 min» ([SISTEMA §5.10](SISTEMA.en.md)).
  - When it is reconnected, it comes back on the same entity and the alert closes by itself.
- **Watch the source:** if it is the only one of a controller, that controller is left with no data and
  `sin-dato:<controlador>` fires ([API › Alerts](API.en.md#alerts)). For this test, pick one that is in an average.
- **In the report:** a `gap` for that key with cause `nan` (the `NA` the node publishes), the no-reading alert, and the
  `recovered`. Nothing else.
- **Recovery:** from reconnection to the `recovered`. [note the measured time]

#### F4 · The CO₂ sensor of the Climate sensor off (with the lights on)

- **What it must do** ([SISTEMA §5.4](SISTEMA.en.md) · [Climate sensor node](../Nodos/Clima/README.en.md)):
  - **While it lasts:**
    - without a CO₂ reading there is no gas: the valve does not open, neither in automatic nor in manual;
    - at 5 min, the no-signal alert of the Climate sensor; if CO₂ has no other source, also the `sin-dato` of its controller;
    - the Climate sensor's other sensors keep publishing;
    - the room's CO₂ drops, with no injection.
  - **When it returns:** CO₂ stays without a reading until the first valid one, and the valve only opens again with a current reading.
- **In the report:**
  - the CO₂ `gap` and the no-signal alert;
  - no gas order passes without a current reading (the master cuts it, [ARQUITECTURA](ARQUITECTURA.en.md));
  - the `recovered`.
- **Recovery:** two times.
  1. Until the first valid CO₂ reading after coming back. [note the measured time]
  2. Until CO₂ returns to its band. [note the measured time]

#### F5 · Router off

- **What it must do:**
  - No node reaches the master.
  - After 180 s without a heartbeat, and with valid time, each node enters **backup**: it repeats what each output did
    over the last 2 days or, from the third one, on the last recorded one, slot by slot ([ARQUITECTURA §5.2](ARQUITECTURA.en.md), [SISTEMA §5.8](SISTEMA.en.md)).
  - The dim, IR and numbers are not repeated.
  - The CO₂ valve is not repeated: it stays closed.
  - At 5 min, the no-signal alerts. Telegram does not go out: the master retries at 30, 60, 120 and 300 s (about 8 min
    and a half) and then drops it. In F5b the alerts are lost before the router comes back: they stay in the web.
- **F5a, 2 min:** it stays below 180 s. There should be no backup, no `gap`, and no alerts. It is the proof that a
  short cut does not raise false alarms. Coverage does drop: the minute without receptions leaves no row (about 2 per
  sensor).
- **F5b, 15 min:**
  - It passes all the thresholds.
  - After 10 min without WiFi, each node raises its own rescue network (AP) ([PUESTA-EN-MARCHA §2](PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)). The 8DI-8RO over WiFi, the same; the one over a cable, if the cable keeps network, keeps its WiFi off and raises no rescue network. Note, for each 8DI-8RO with a cable, whether the cable dropped during the outage.
  - When the router comes back, the AP should turn off and the node should reconnect. According to the code, that is
    not verified on hardware: this test verifies it.
  - If the AP already came up once in that boot, a later cut does not raise it again.
- **In the report (F5b):** a `gap` with cause `expired` for each numeric sensor, no-signal alerts for all devices, and
  the `recovered` entries when it returns. The orders the master sent during the cut, without the requested state.
- **Recovery:** per node, from when the router has network to its first `recovered`. Note the slowest. If any node does
  not come back by itself, it is a finding.

#### F6 · The master process dead

- **What it must do:**
  - The supervisor relaunches it about 6 s later. If it got stuck, it kills it after 1 min without an answer and
    relaunches it (§0).
  - If it returns within 180 s, the nodes do not enter backup.
  - If it falls with the valve open, the Power node closes it anyway at 30 s ([SISTEMA §5.8](SISTEMA.en.md)).
- **In the report:** a `master,arranque`, with the time it was down before. If the fall goes over 5 min, a silence.
- **Recovery:** the downtime the report gives. [decision: how much is accepted]

#### F7 · The master PC restarted

- **What it must do:**
  - While the PC is down, the nodes enter backup at 180 s, and the valve stays closed.
  - When the PC starts, the master comes back by itself ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.en.md#4-first-checks)).
  - The nodes leave backup, and the master reasserts its own.
- **The one that alerts is the outside check** (`latido.txt`, §0): when the master comes back, it sends nothing through
  Telegram.
- **In the report:** a `master,arranque` with the downtime, and in that stretch the coverage of all sensors drops, with
  no `gap`: the master was not there to log it. A silence, if it goes over 5 min.
- **Recovery:** from when the restart is requested to the first data in the CSV.

#### F8 · The master PC without power

- **What it must do:** the same as F7. Also:
  - the PC turns on by itself when power returns (§0);
  - the day's CSV stays readable: at most, the last row is lost.
- **In the report:** the same as F7, and the report runs without errors on the cut CSV: it discards the cut row and
  counts it in the header (`N descartadas`).
- **If the PC does not turn on by itself,** it is a finding: note it. Turning it on by hand is counted under §5.

#### F9 · No internet, with the network up (optional)

- **What it must do:** keep controlling as usual. The nodes' time comes from the master ([PUESTA-EN-MARCHA §0](PUESTA-EN-MARCHA.en.md#0-once-before-you-start)),
  so nothing is lost. Only Telegram loses its way out: the master goes to the internet only for that
  ([SISTEMA §5.10](SISTEMA.en.md)).
- **In the report:** no `gap` and no starts. The alerts that did not go out are retried for about 8 min and a half, and
  then dropped (F5): they stay in the web and in the CSV.

#### F10 · Solution tank empty (optional)

- **What it must do:**
  - With CORTE dry, the irrigation pump does not start.
  - At 60 s, the alert «Riego trabado por tanque vacío» ([PUESTA-EN-MARCHA §3](PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).
  - When the float returns to the water, it unlocks by itself ([Irrigation › Floats](../Nodos/Riego/README.en.md#nutrient-solution-tank-float-switches)).
- **When:** away from a scheduled irrigation.
- **In the report:** the alert, and its close when it returns.

#### F11 · Gas cylinder closed (optional)

- **What it must do:**
  - The pulses do not raise CO₂.
  - The master alerts, but does not block, because it is a fault on the safe side ([SISTEMA §5.4](SISTEMA.en.md)).
- **When:** with the lights on and the exhaust still, for more than 1 h. The alert goes out after 1 h asking for CO₂,
  with at least 3 pulses, without rising 20 ppm. It is hard-coded (`co2_guard.h`), and cutting the demand restarts
  the clock.
- **In the report:** the alert. When the valve is opened, CO₂ returns to its band.

### 2.2 What the system cannot see

No Canopilot sensor detects these failures. The daily physical round (§4) covers them and, in some cases, a rule.

| Failure | Why it cannot see it | How it shows | What can cover it |
|---|---|---|---|
| A load unplugged, burnt out or switched off at its panel | The relay switches anyway. Only a device that measures consumption warns if it turned on without drawing power ([SISTEMA §5.7](SISTEMA.en.md)) | The effect does not arrive: humidity does not drop even though the dehumidifier "is on" | A duty rule, such as "the dehumidifier is at 95 % for 24 h → alert" ([README](../README.en.md)) |
| A welded relay | The order changes, but the contact does not | By the effect | Only for CO₂: the guard sees it rise with the valve closed ([SISTEMA §5.4](SISTEMA.en.md)) |
| A Climate sensor's cooler stopped | It has no tachometer | That Climate sensor reads 1-2 °C higher than the others ([Climate sensor](../Nodos/Clima/README.en.md#what-happens-on-failures)) | The round: check that they spin |
| A CO₂ sensor that reads low but still moves | It cannot be told apart from a healthy one ([SISTEMA §5.4](SISTEMA.en.md)) | — | The independent alarm |
| The dim open at night | The lamps stay at 100 % | Light at night | The light-leak rule ([PUESTA-EN-MARCHA §3](PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)) |
| A burnt-out lamp | The relay does not measure | Fewer lux on the BH1750 | The round |
| An irrigation valve stuck, or a dripper clogged | Without a flow sensor, it is not measured ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.en.md#4-first-checks)) | Dry substrate, plants | The round |
| A water leak | There is no sensor | Water on the floor | The round |

**Optional, to see the limit:** turn off the dehumidifier from its panel for 1 h, during the day.

- **What must happen:** the relay stays on and humidity rises. The report shows no failed order: the relay's state is
  the requested one.
- **What it shows:** the limit, nothing more. It does not count toward passing.
- **Do not open the box:** it is done from the device's panel.

## 3. Schedule

| Day | What |
|---|---|
| 1 to 4 | **Clean:** the baseline. Nothing is touched except maintenance (§4). |
| 5 | F3 in the morning; F6 in the afternoon, at least 2 h later and with F3 already recovered. |
| 6 | F1. |
| 7 | F5a. F9 (optional), at another time. |
| 8 | F4, with the lights on. |
| 9 | F5b. |
| 10 | F2, at night. F10 (optional), during the day. |
| 11 | F7 in the morning; F8 in the afternoon, at least 4 h later. |
| 12 to 15 | **Clean:** for comparing against the baseline, and for checking whether anything from the failures is left. |

F11 and the optional dehumidifier test, if you do them, go on day 8 or 10, apart from the other failure.
**If a failure does not recover by itself,** fix it, note it, and run the next one the next day.

## 4. Daily routine

**Where:** a `prueba-larga\` folder on the master PC, outside the repo, with `BITACORA.md`, `informes\` and
`capturas\`. The logbook holds the installation's data: it is not published. [decision: where to keep it]

**Every day, at the same time:**

1. Run `python tools/informe_prueba.py %USERPROFILE%\canopilot-master\datos --desde AAAA-MM-DD` (the day-1 date) and
   save the output in `informes\dia-NN.txt`.
2. In the master's web, note the **% in band** of each controller and the active alerts. A screenshot of Status goes
   to `capturas\`.
3. **The physical round** (5 min):
   - the lamps, per the schedule;
   - the dehumidifier runs, and its tank;
   - the gas cylinder: valve and pressure;
   - the solution tank;
   - the Climate sensor coolers spin;
   - the independent CO₂ alarm, if you have one, with power;
   - the plants.
4. Complete the day's entry in `BITACORA.md`.

**Maintenance** is noted with the time: filling the tank, emptying the dehumidifier, changing the gas cylinder. If it
does not go through the web, it is not an intervention. [decision]

**Configuration changes:** none during the test. If one is needed, it is an intervention (§5).

**Each day's entry:**

```text
## Day NN · AAAA-MM-DD
Versión (master,arranque): …
Informe: informes/dia-NN.txt
Arranques: N (provocados: N) · Silencios > 5 min: N · Órdenes sin estado a los 60 s: N (explicadas: N)
Intervenciones: N · Avisos: N
Cobertura más baja: <clave> NN % (por qué)
% en banda: <controlador> NN % · <controlador> NN % · …
Falla provocada: F? de HH:MM a HH:MM
  Predicción: …
  Resultado: …
  Recuperación medida: …
Mantenimiento: …
Ronda física: ok / qué no
Fuera de lo esperado: …
```

## 5. Pass criteria

**[decision]** The owner sets everything in this section before day 1. This is a proposal.

**To pass, all of this is needed:**

| # | Criterion | How it is checked |
|---|---|---|
| A | **Availability.** On the clean days, no start or silence that is not explained. | The report |
| B | **Data.** On the clean days, each sensor with coverage of at least [decision: a threshold, or the baseline one], and every gap explained. | The report |
| C | **Caused failures.** Each one shows up in the report and alerts as §2.1 says, and recovers by itself within [decision: a time per failure]. | The report and the logbook |
| D | **Orders.** No order without the requested state at 60 s that is not explained by a caused failure. | The report |
| E | **Control.** The % in band of each controller on days 12 to 15 is not worse than on days 1 to 4 [decision: tolerance]. The lights follow the schedule, and the scheduled irrigations run. | The logbook |
| F | **Interventions.** None outside the caused failures. | The report |

**What resets the count: [decision]**

Proposal:

1. **A manual intervention,** be it an order or a configuration change from the web, that is not part of a caused
   failure.
2. **A real failure that the system did not detect, or did not alert on,** when the docs say it must.

To decide:

- **What does "reset" mean?**
  - (a) back to day 1;
  - (b) keep going until 4 clean days in a row are collected after the fix.
- **A failure from table 2.2 that shows up on its own** (a stopped cooler, for example). Proposal: it does not reset. It
  is noted as a known limit, because the system does not promise to see it.
- **The master going down alerts no one** (F7). If that happens on its own, does it reset under point 2?
- **A firmware or master fix mid-test.** Proposal: it resets, because it changes what is being tested.
- **Turning the PC on by hand** if it does not start by itself (F8). Proposal: it counts as an intervention.

**The test stops,** without waiting for the criterion, if the independent CO₂ alarm goes off, if there is a burnt smell,
or if a relay or a load overheats. First make it safe, then diagnose ([12 · Diagnosing](../aprender/12-diagnosticar.en.md)).

## 6. When finished

- **The 15 reports and the logbook.**
- **A table of the caused failures,** with the prediction, the result and the measured recovery time. Those times go
  into the docs: today almost none is measured.
- **The verdict,** criterion by criterion (A to F), with what reset the count, if anything did.
