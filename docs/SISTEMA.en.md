[Español](SISTEMA.md) · **English**

# Canopilot — the system

What Canopilot does and how it behaves, seen from the person using it. How it is built:
[ARQUITECTURA.md](ARQUITECTURA.en.md). Everything marked *factory default* is changed from the master's web interface.

---

## 1. In one sentence

Cheap ESPHome nodes plus **one master per room** (an ESP32 or an always-on PC) that gathers everything, decides with rules that you build from your phone, stores the data and sends alerts via Telegram. It also handles any ESPHome, Shelly or Tasmota device you already have. It is learned through tutorials; no hardware is sold.

## 2. Who it is for

- Someone who has **never touched an ESP32** and the **maker** with some practice. Each node comes with its guide, its pin-by-pin pinout, its schematic and a bench web page that opens without internet.
- **Cannabis first**, extendable to other crops, mushrooms and drying.
- **It is tested in a real room**: what is published is what runs in a real installation.

## 3. Principles that break ties

1. **If it already exists, use it.** ESPHome, its components, libraries and the local APIs of Shelly and Tasmota. What we build is only what does not exist yet.
2. **The base is that it works.** Latch, panic and extra redundancies are optional **upgrade modules**. People's safety is not an upgrade (§8).
3. **Simple to start, configurable in depth.** Everything that can be changed is changed from the master's web interface, **without recompiling**.
4. **Grows without throwing things away.** Add nodes, enable features, improve hardware, move up to a newer platform.
5. **Nothing military grade.** Anything that adds complexity to the base has to justify itself.

---

## 4. The parts

### 4.1 Master — one per room (optional: one for several rooms)

An ESP32 with 5 V and WiFi, running ESPHome plus **our component**; or the same engine compiled for a Windows PC or for Linux (a Raspberry Pi) that stays on ([recipes/master/README.md](../recipes/master/README.en.md)). It can carry sensors or relays, but that is not the intent, and the tutorials put them on separate nodes.

It does:
- discovers devices on the network and adds them **with one tap**;
- tracks the room's **phase**, its **light schedule** and its **light events**;
- runs the **climate and CO₂ controllers**;
- evaluates the **rules** When / If / Do;
- **sends commands** to nodes and to third-party devices;
- stores the **data** on an SD card and **exports it as CSV**;
- sends **alerts via Telegram**;
- serves a **web interface for the phone** where everything is configured.

### 4.2 Our nodes — ESPHome + recipes

A node is an ESP32 with ESPHome and one of our **recipes** (a ready-to-flash YAML). There are four: Climate sensor (climate, light and CO₂), Power node, Irrigation and Camera. What each one does:
[Nodos/](../Nodos/README.en.md).

Every node of ours also carries the **backup component** (§5.8).

### 4.3 Third-party devices

Any third-party ESPHome, Shelly or Tasmota device on the network. The master reads them and sends commands through the local API they already have, without reflashing. **They have no backup**: if the master is missing, they stay as they were.
**Exception: irrigation on a Shelly or a Tasmota switches itself off.** When the master turns on a pump or a zone valve on a Shelly (Gen2 or newer) or on a Tasmota, it sends with the ON how many more seconds it may stay on: what is left of the irrigation, of the manual command or of the rule, plus a margin. The Shelly gets it in the same ON (`toggle_after`); the Tasmota, on every ON, first gets `PulseTime` written with that cap and is then turned on. On a Tasmota's other outputs, the master writes `PulseTime` 0 (no cap). If the master hangs, the device itself goes back to off when it expires. Zigbee has no such function. The CO₂ valve Function cannot be set on a third-party device: it goes on the Power node, which has its own maximum pulse. How to add one: [WiFi plugs: Shelly and Tasmota](../guias/enchufes-wifi.en.md).

**Smart home (Zigbee, Z-Wave, Matter, Tuya…).** Any relay, plug or sensor from those ecosystems comes in through a bridge, not through a new protocol each time:
- **Native Zigbee2MQTT:** the PC master is an MQTT 3.1.1 client of a local broker (Mosquitto on the PC), and Zigbee2MQTT connects that broker to the USB coordinator. The broker is entered in Settings (`mqtt_host`, port, user, password and `base_topic`, which by default is `zigbee2mqtt`). Devices appear as New from `bridge/devices`: writable binary entities are outputs, and numeric ones are sensors. The ESP32 master has no MQTT. Contract: `ARQUITECTURA.md`, "Native Zigbee2MQTT".
- **Home Assistant** (driver `HA`, later): the master would read `GET /api/states/<entity_id>` and send `POST /api/services/<dominio>/<servicio>` with a long-lived token. It would bring in at once everything HA already integrates (Z-Wave, Matter, Tuya…), with the same HTTP client as Shelly/Tasmota.

One of these devices is added like any other (§5.1) and **behaves the same**: it has a Function, it goes into controllers and rules, and its `_duty` is counted. No backup, like any third-party device. Honest limit: latency and reliability are those of the bridge; neither people's safety (§8) nor critical irrigation should depend on a Zigbee device.

---

## 5. How it behaves

### 5.1 Adding a device

You flash it or plug it in → it shows up in the master as **new** → you confirm it and tell it **which room it belongs to and what it is** (dehumidifier, exhaust fan, air conditioner, pump, zone 2 valve, light, climate sensor…) → done. No console and no serial naming step. A device you have not confirmed receives no commands: the master only reads it, to show you what it has (sensors, relays, channels) before you confirm it.

**Capabilities: the interface shows only what is there.** Each device says what it has: an ESPHome/HA/Shelly/Tasmota device lists its entities, and one of our nodes also declares its recipe. From the set of confirmed devices in a room, the master **derives the capabilities**:
- available variables = the signals that exist: without any temperature and humidity sensor there is no Temperature, Humidity or VPD to choose from; **VPD** requires temperature and humidity **from the same point**; CO₂ requires a CO₂ sensor; and likewise with light, substrate moisture, EC, pH, etc.;
- available Functions and actions = those that have an output: without valves there is no "irrigate", without an IR device there is no "send IR", without dimming there is no "set dim";
- controllers, conditions, triggers and web charts are offered only if their variable or their output exists. When a new sensor is plugged in (with the node off), they appear when the node starts; when one is removed, a controller that used it does not disappear: it is left **with no source** and shows that (§5.4: with no valid data it turns off its outputs and raises an alert).

### 5.2 Phases

Each room has a phase: **veg, flower, drying** (you can add, rename and reorder them). Changing the phase changes the light schedule and the controller targets in one go. Phases **come with default values**, and the first use of the master takes you to review them: they have to be editable as soon as you get in.

**Factory values: a starting point, not validated agronomy. Adjust them to your crop:**

| Phase | Light | On at | Day climate | Night climate |
|---|---|---|---|---|
| veg | 18/6 | 06:00 | 25 °C, 65 %RH | 21 °C, 65 %RH |
| flower | 12/12 | 06:00 | 25 °C, 50 %RH | 20 °C, 50 %RH |
| drying | off | — | 18 °C, 60 %RH | 18 °C, 60 %RH |

The on time is a field of the phase. By default it is **the same in all of them**, so moving from veg to flower only brings the off time forward, without shifting the start of the day.

Renaming a phase changes the name everywhere it is used (plan, targets, rules, irrigation); history keeps the old
one. The list order is the screen order; each phase chooses its next phase.

### 5.3 Lights

The user chooses:
- **the master controls them**: relay or plug, plus 0-10 V dimming with optional ramp. It keeps them according to the phase schedule the whole time, not only at the moment of change: if the master restarts in the middle of the day, it turns them back on. A manual action, a timed rule or a shortcut overrides the schedule; or
- **the master measures them** with a light sensor (the light is driven by an external timer).

In both cases the master generates the **"lights on"** and **"lights off"** events, which are the anchor point for the rules.

- **Sensor mode:** turns on when a threshold is exceeded and turns off when it drops below another (factory default: on at ≥ 1000 lx, off at ≤ 100 lx). Between the two thresholds, the state does not change.
- **On startup**, the first valid reading sets the state **without firing an event**: a restart with the lights on does not fire the rules for "when the lights turn on".
- **Switching mode** (schedule ↔ sensor) leaves the state unknown until the next reading.
- **Light at night:** with the lights on a schedule, a light on (or daytime lux) during the phase's night raises an alert; see §5.10.

### 5.4 Climate and CO₂ controllers

A controller is a ready-made rule: it is configured with a **target and band**, with a **day and night value**, and **per phase**.

**What the band means:** it is the **total width centered on the target**, with edges at **target ± band/2**.
Target 1.0 and band 0.2 give 0.9-1.1. With target 60 %RH and band 5:
- the dehumidifier turns on at ≥ 62.5 % and turns off at ≤ 57.5 %;
- a humidifier on the same target turns on at ≤ 57.5 % and turns off at ≥ 62.5 %.

**Band floor:** it is never below 2 °C for temperature, 5 %RH for humidity, 0.2 kPa for VPD or 100 ppm for CO₂. Narrower,
a compressor behind a relay switches on and off with the sensor noise. An old config with a smaller band loads with the
floor, and the web does not let you save less.

Inside the band each output keeps its state: it crosses the whole band before turning off,
without switching at the target. Both edges count as in band.

This way two opposite outputs are never on at the same time.

**No outputs, watch only.** A controller with no outputs turns nothing on, but it still keeps its band: the status says "en banda" (in band) or "fuera de banda" (out of band), it counts the day's % in band and the charts show it. It is meant for what another device runs, such as an AC with its own thermostat. Any controller that is not pushing and sits more than half a band from the target says "fuera de banda" (`why`: `out_of_band`).

**Unknown light** (startup with no time and no light reading): the controllers use the **night** target, and the CO₂ one does not inject.

At startup without reliable time, the light schedule waits 60 s before imposing an OFF. If reliable
time returns during that grace, the schedule applies immediately; estimated time does not count as
reliable. CO₂ remains inhibited during the grace. Manual, rule, and shortcut OFF commands still
pass through. Losing time later does not restart the grace.

**Factory targets:** a hygrostat or a thermostat without its own target takes the phase's targets (§5.2). The **VPD and CO₂ controllers stay inactive until the user sets a target for them**, because the factory phases do not include one. CO₂ uses only the day target.

- **Hygrostat**: dehumidifier or humidifier by %RH.
- **Thermostat**: heater or exhaust fan by temperature. Not the air conditioner: the Air page drives it.
- **VPD**: decides using T and RH together.
  **Leaf offset:** there is a single one for the room, in Control › Climate › «Measurement», and it comes at 0.
  It is the leaf temperature minus the air temperature. With the lights on, everything that decides with VPD uses
  the leaf VPD: the VPD environments, rules (When and If), the phases' VPD targets (the day band) and the wet-leaf
  count. In the dark or when the light state is unknown, they use air VPD. With offset 0 everything still uses air
  VPD. Each point's readings (`<punto>/vpd`) and history remain air VPD. In Phases, the RH derived from a VPD target
  uses the offset only in the day band; State shows that same RH. The leaf temperature is measured with an
  infrared thermometer, which is optional: if you did not measure it,
  leave it at 0.
- **CO₂**: target in ppm **only with the lights on** (by default; in Advanced you can tick **inject at night too**, `co2_night`: at night the night target applies and, if empty, the day one); it opens the valve in pulses and **does not inject while an assigned exhaust fan is running**. If no output has the Exhaust fan Function, that barrier is considered met: you do not have to install an exhaust fan to save or use the controller. With an exhaust fan assigned, it must be observed off and the air fresh. Each pulse lasts `pulse` and then waits `wait` so the air can mix before measuring again (factory default: 5 s pulse and 120 s wait). They depend on the regulator's flow and the size of the room: each user tunes them to their own setup.
  The cycle starts at a reading ≤ target − band/2; after each mixing wait it repeats if the reading is still below the target.
  **Proportional pulse:** with `pulse_max` (optional, up to 30 s) the pulse grows with the distance to the target, linear between `pulse` at the target and `pulse_max` in outdoor air (400 ppm) or below. With target 1200 and 5-30 s: 800 ppm opens 17.5 s; 1100 ppm, 8 s. The length is fixed when the valve opens, using the reading at that moment. Empty = fixed pulse. In the web interface: Minimum pulse, Maximum pulse and Mixing wait.
  **The valve goes only on the Power node** (`switch/Valvula CO2` or a common Power output): a Shelly or a Tasmota does not accept it. The node cuts each opening with its «CO2 pulso máximo» (30 s by default): if the master hangs with the valve open, the node closes it.
  **No CO₂ reading, no gas.** Without a CO₂ sensor with a current reading, the CO₂ output does not open, neither in automatic nor in manual; nor from 2000 ppm, the hard cap. Without a CO₂ sensor in the room it is not armed: the CO₂ valve Function (`co2_valvula`) is not assigned, nor a CO₂ climate that raises it. If it was already armed and the sensor or its node goes down, the manual ON shows disabled with the reason.

**CO₂ guard.** It cuts the gas for as long as one of these faults lasts and releases it on its own when it clears, with no button. While it blocks, no command opens the valve (neither the controller, nor a manual action, nor a rule), and the front page says so:
- **Cap:** the reading went past the maximum (factory default 2000 ppm, in Settings → Alerts, which can lower it and never raise it).
  It releases when it drops 100 ppm. The guard reads the sensor always: even with the CO₂ climate off, without a target or
  with the lights off.
- **Rising with the valve closed:** with the gas off and the mixing wait plus 2 min elapsed, it rises more than 30 ppm/min (adjustable) for three minutes in a row. It may be a stuck valve, a welded relay, a leak or something from outside: the software cannot close it, so the alert asks you to close the gas cylinder valve. It releases once it has stopped rising for 5 min. At night respiration raises CO₂ by a few ppm/min: the threshold doubles (60 ppm/min by default), and a stuck valve still exceeds it. The high CO₂ cutoff stays active and releases by itself as the reading falls; at dawn the rise is measured afresh.
- **Fast rise with the valve closed:** it does not wait for the settle. Once the mixing wait has passed, if it rises at least 3 times the slow-rise threshold (90 ppm/min with the factory setting; at night it is not doubled) in two one-minute windows in a row, it blocks: a pulse does not explain a rise like that. It releases like the slow rise: after the settle, once it has stopped rising for 5 min.
- **Frozen sensor:** it repeats exactly the same number for 5 min. It releases when the reading moves again for real (8 changes of at least 3 ppm each: a broken sensor that alternates between two numbers does not qualify).
- **Erratic sensor:** three impossible readings (below 20 or above 10000 ppm) or jumps of more than 300 ppm at more than 30 ppm/s within 5 min, such as a wet sensor. Jumps count only while the valve is still: near the gas outlet a pulse gives real spikes. It releases after 10 min of normal readings.
- **Open door:** the door has been open for the duration in Settings → Alerts (1-60 min, factory setting 0 leaves it off).
  This blocks gas even if the CO₂ reading is valid. Closing the door releases the block. Assign a sensor the Puerta Function to use it (on the Power node, the «A door contact is connected» switch). The front page shows the reason in yellow and the history records it.
- **Door reading unavailable:** with the door block enabled, an offline device, an unknown state, or a sensor that has
  yet to report counts as an open door. The block releases when it reports again. Device and sensor alerts tell you
  which reading is missing.

If the pulses do not raise CO₂ within an hour (empty cylinder, closed valve, undersized regulator, a room that leaks), it **does not block**: that direction is safe, so it only alerts and keeps dosing. With the lights on and the door closed, under 400 ppm and with a pulse in the last 20 min, if the pulses have not been raising it, it alerts without waiting the hour: there is less CO₂ than outside and no gas is coming in. The guard does not replace the independent CO₂ alarm: a sensor that reads low but still moves cannot be told apart from a healthy one (§8).

Precision is not critical: getting close to the target is enough.

**Any output with any controller.** Each output says whether it **raises** or **lowers** the variable: VPD is controlled in both directions (a humidifier lowers it, a dehumidifier raises it, a heater raises it). The two thresholds are the band's hysteresis, so nothing oscillates; a single output on one side is enough. The variable is one of four: **temperature, humidity, VPD or CO₂**. Light (lux) reaches the rules (§5.5) and the alerts as a signal, but no output moves it, so it is not controlled. Other signals (substrate moisture, EC, power…) are not yet variables: adding them requires changing the master.
Threshold triggers
in the rules (§5.5) have their own hysteresis: they re-arm only when the value comes back past it (factory default: 2 % of the value, editable per rule).

**What each controller watches is chosen by the user:**
- **the variable**: temperature, humidity, VPD or CO₂;
- **the source**: one sensor, another, the average of several, or a calculation between them (for example, the maximum).

By default it uses the **average** of the room's sensors.

**Average the reading (optional, per controller):** instead of the last reading, the controller uses the average of the readings over the last minutes you choose (2 to 30). It helps when the equipment moves a slow variable and sensor noise makes it swing, such as a dehumidifier working against a split's cycle. The cost is delay: the average arrives a few minutes late, about half the window. If the equipment goes back and forth with a fixed period, the window should be that period. **Do not use it on fast controls**, such as the CO₂ valve: it overdoses while the average catches up. Unchecked, it follows the last reading, as before.

**Fixed cycle (optional, per controller):** instead of turning on at one edge of the band and stopping at the other, the equipment runs a share of each cycle, in a single stretch. The cycle lasts 10 to 60 minutes; 15 is the suggested value. The master corrects the share on every cycle, from how far the average of the previous one was from the target. It helps when the equipment moves the variable slowly and overshoots the band, such as a dehumidifier. The cost is more starts: up to one per cycle (4 per hour with 15 minutes). A one-hour cycle is less steady than the band alone.

- More than one total band away from the target, the equipment runs nonstop or not at all; it returns to the cycle at half a band.
- Each stretch and each pause lasts at least 3 minutes, or the output's **Minimum on** and **Minimum off** if they are longer: the right value comes from the equipment's manual. Whatever falls short of the minimum is added to the next cycle.
- Two devices with the same role run the same share, half a cycle apart.
- It cannot be used for CO₂ or in a controller with outputs that raise and outputs that lower.
- If another climate pushes the opposite way, such as a humidifier, leave at least one total band between the two targets: with the same one, both run at times.

### 5.5 Rules When / If / Do

They are built from the phone with a form and **nothing is recompiled**. Catalog v1:

**When** (a trigger):
- at a time of day;
- light event, with an offset in whole minutes (*"1 h before the lights turn on"*);
- a sensor crosses a threshold, optionally sustained for N minutes (an on/off input, like the door, is set to "opens" or "closes");
- a device changes state;
- every N minutes.

**Usage of each device.** Each confirmed output, whether it has a Function or not, publishes a signal `<clave de la salida>_duty`: the % of time it was on in the **last exact 24 h**. It is used like any sensor, in the "When" (with sustain) and in the "If", and it is kept in the data. It is meant for *"the dehumidifier has been at 100 % for 3 days"*. Rules:
- **No value until it has 24 full hours** of known state. It starts over if the device loses its signal, if it reports a state that is not understood, if the output is removed or reassigned, and if the master restarts: the history lives in memory.
- It measures the **reported state**, not the consumption: a relay that is on counts even if the equipment it powers is stopped, and an air conditioner counts by its mode, not by its compressor.
- An output that turns on and off more than ~500 times in 24 h (for example, a CO₂ valve that pulses every 2 min) **never gets a value**: the memory per output is fixed and the master does not approximate.

**If** (optional conditions; all of them must be met):
- lights on or off;
- the phase is X;
- between this and that time;
- a sensor is above or below a value (an on/off input: open or closed);
- a device is on or off.

**Do** (one or more actions, in order):
- turn a device on or off, optionally for N minutes;
- irrigate zone N for M minutes;
- change a controller's target;
- set the dim to X %, with optional ramp;
- send an IR command (mode, temperature);
- send a Telegram alert;
- enable or disable another rule: it lasts until you change it or the master restarts.

**How they run:**
- The actions of a "Do" go out **in order and at the same moment**. An action with a duration does not hold up the next one; waiting between actions is "sequences", which is an upgrade.
- **Turning on or off with a duration:** the rule takes over that device until the duration expires, and then whoever was in control returns (the controller, if there is one).
- **Turning on or off without a duration:** it is a one-off command. On a device that no controller handles, it stays that way. On one that a controller handles, the controller keeps control and the command is logged as ignored: to override it, use a duration or disable the controller.

Examples the catalog can express:
- *When the lights turn off → do X.*
- *When 60 min remain before the lights turn on → irrigate zone 1 for 5 min.*
- *When the dehumidifier has been on 95 % or more, sustained for 24 h → send the alert "check the dehumidifier, it can't keep up".*
- *When the lights turn off → turn on the chosen output for 15 min* (for example, a far-red light on a free output of the Power node). With offset −15 min it falls in the last 15 min of light.
- *When the door opens → alert "the door was opened"*, or *sustained 5 min → turn off the exhaust fan*.

### 5.6 Irrigation

- **It is built by capabilities, starting from the minimum.** All three forms are valid, and you move from one to another by adding devices, without changing the rules:

  | Has | "Irrigate zone N for M min" |
  |---|---|
  | **Only the pump** (the minimum, no zones) | a single zone, 1: turns the pump on for M min |
  | **Only valves** (demand pump with pressure switch, or gravity) | opens the zone's valve for M min |
  | **Pump and valves** | opens the valve, turns the pump on, M min, turns the pump off, closes the valve |

  With no valves configured there is no interlock to apply: the pump turns on by itself. With at least one, the pump does not turn on without an open valve.
- **A Shelly used for irrigation switches itself off.** The initial ON for a valve adds the irrigation duration, a 30 s margin, and the remaining confirmation allowance up to its configured maximum (120 s by default). With the full confirmation allowance, a 5-minute irrigation starts with a 450 s cap; each re-assertion recalculates the remaining time. Once the valve is confirmed, the pump's ON carries the remaining irrigation time plus 30 s. If the master hangs mid-irrigation, the Shelly switches itself off. A manual irrigation or a rule with no duration carries no cap (there is no zone cap in the configuration), and neither does a pump with a pressure switch: the room holds it on on purpose.
- **One valve per zone** and **one zone at a time**. Zones are mutually exclusive: with a single pump and its flow at the outlet, two open zones share the flow, and the yes/no flow signal stops telling you which one it is.
- If a zone is requested while another is irrigating, the request **is queued** and starts when the previous one ends. Requesting a zone that is already queued or irrigating does not duplicate it.
- With pump and valves, the order (valve, pump, pump, valve) is not a failsafe: it is how irrigation works.
- **Stopping irrigation:** the master orders the pump off before closing the valve and waits for an observed OFF. If none arrives,
  it keeps the valve open until the pump's own timer, as the device reports it, expires (Shelly `toggle_after` or the `PulseTime` the master writes to the Tasmota with every ON, which already carries its 30 s margin) plus 5 s of grace;
  if the device applies no timer (ESPHome, Zigbee) or the master does not know it, it waits for the configured confirmation
  timeout (120 s by default). It then closes the valve and raises an unconfirmed pump-off alert. A valve ON re-assertion during
  this wait carries a `toggle_after` long enough to cover the remaining wait. After a restart, an open zone valve with no owner
  waits the same way (the master turns the pump off first); a timed manual irrigation does not count as a recovery, and an
  irrigation requested during that wait stays queued until the valve closes. Outside the sequence (a timed manual that
  expires or is turned off, the "irrigation off" shortcut, a rule) the same applies: if the pump may still be running and
  no other valve stays open, the pump goes off first and the valve waits for its OFF or its timer, then closes with an
  alert. If that valve closes by itself earlier (its own `toggle_after` is shorter than the pump's) while the pump is
  still unconfirmed, the master re-opens it in the same tick it sees it closed, with a `toggle_after` that covers what is
  left of the pump wait. This applies to a valve the master commanded open: one that was only seen open after a restart
  (the master never commanded it) and closes by itself stays closed, and the unconfirmed-close alert stays until the pump
  is seen OFF. An OFF of the running irrigation's valve while it pumps is a stop request, whoever asks for it (by hand, a
  rule with a duration, a shortcut): the pump goes off first and the valve waits as in any stop. If a manual OFF made
  the request, that claim is released once the valve is seen closed, so the zone's next turn opens. A manual OFF, a
  rule or a shortcut during the sequence's wait does not close it earlier: it is logged ("deferred close") and does not
  raise an alert by itself; if the pump confirms in time there is no alert and, if not, the expired wait raises it. The
  cut run keeps the cause of that OFF. The unconfirmed-close alert clears when the pump and the valve are both seen OFF (the valve alone does not clear
  it). If the pump wait expires unconfirmed, the queue does not open the next zone until the previous one is seen closed
  and its pump off; if the confirmation wait expires without that, the queue is dropped with an alert. The same happens
  if, after the irrigation ends, the valve does not confirm its close within that wait (the run keeps closing: it is not
  released unseen), and a new request while it is stuck is dropped the same way, with that alert: it does not stay
  queued. Resuming a pause while the pump is blocked by a pending close stays pending until it is released: it neither
  opens the zone nor spends the remaining time. If that wait expires with the pump unconfirmed, the pending resume is
  cancelled with an alert and the zone stays paused: a run never completes without a pump ON.
- **Yes/no flow** at the pump outlet (with a flow sensor: the Irrigation recipe does not include one): if the pump turned on (or, with no pump command, if the valve opened) and there was no flow after 15 s, it **raises an alert**. It does not measure flow rate.
- **Tank EC and pH**: there is no node or recipe that measures them yet. With a sensor that publishes them they are logged
  like any signal, and the out-of-range alert is built as a rule.
- **What triggers irrigation:** the engine lets any rule irrigate, including based on what a sensor reads. The factory recipes and tutorials irrigate **on a schedule or tied to the lights**.
- Outside v1: substrate moisture and continuous tank level. The nutrient solution tank does enter v1, with two floats (low and empty).

### 5.7 Power node

- Turn on and off via relay or smart plug.
- **Dimming** of the lights (PWM on the driver's 0-10 V input).
- **IR** to the air conditioner (mode, temperature). The Air page always turns it on in **cool**, with the setpoint in the same command; to turn it off, **OFF**. Manually or from a rule, an air conditioner is handled by choosing **cool, heat or off** along with its temperature: there is no "turn on" without a mode.
- **Air conditioner**. It drives a single unit with its own thermostat: the Air node or, if there is none, an ESPHome
  `climate/` (`climate_ir`) or else the `IRHVAC` of a Tasmota IR. If several exist, the first wins and an alert names the
  ones left without control. On the Air node, set up the protocol with the assistant. A `climate/` or an `IRHVAC` has no
  assistant and its state is assumed: the last one sent. For an `IRHVAC`, choose the brand on the Air page. The factory setting is **Manual** and leaves the setpoint to you. **Fixed** applies separate day and
  night setpoints based on the lights. **Dynamic** moves the setpoint to bring the canopy average toward
  the phase target. Every 30 min it averages the last 15, excluding time with the door open. More than 0.4 °C off
  target, it moves the setpoint 1 or 2 °C within the node's range and up to a factory cap of 27 °C. When day turns
  into night or back, the setpoint jumps at once, without waiting those 30 min: to the one that worked best in that
  period or, with nothing learned, shifted as much as the target changes (27 → 23: 4 °C lower). What it learns is
  where the canopy ended up with each setpoint, so it still applies when the gradient changes the target. While the node
  reports ON, the master resends ON every 30 min with mode, setpoint and fan. In an emergency, with a 30 °C average
  sustained for 10 min, it requests the minimum setpoint and alerts. Below 29.5 °C it restores the previous setpoint
  minus 1 °C. The alarm is at 32 °C. In Devices, assign the Air Function to the node's switch. Air only goes on a device that drives the air conditioner by IR (the Air node, an ESPHome `climate/` or the `IRHVAC` of a Tasmota IR): a relay or a plug does not. The «Turn off if left on without an owner» checkbox does not
  apply to that air conditioner, which the master runs by setpoint. A climate does not drive the air conditioner: an Air output saved in an old
  climate has no effect.
- **Compressor protection**. Every output with the Dehumidifier or Air conditioner Function comes with the «Compressor
  protection» tick on from the factory (in Devices, when choosing the function). With the tick on, a compressor does
  not start again before 180 s after it last stopped. If the node knows how to protect it (its «piso apagado»
  setting), the master waits to see the value published. If it does not (another kind of device, an air conditioner
  over IR, an older node), the master itself holds the ON until 180 s have passed since the last OFF, observed or
  sent; at startup without that data it counts from startup, unless it sees the output on. The order stays pending
  and goes out by itself when due; an OFF is never delayed. The reason is logged once per hold: «protección del
  master: compresor apagado hace menos de 3 min». To remove it, untick the tick: the web asks «Are you sure you want
  to remove the protection from the …?» and, if you cancel, nothing changes. Without protection the master holds
  nothing and, if the node has «piso apagado», asks it for 0. Removing or restoring it is logged.
- **Consumption measurement** per device: accumulated energy, and an alert if a device "turned on" without consuming.
- **220 V at mains level**: the base tutorial uses ready-made smart plugs or relays; our own 220 V relays are an upgrade, with a chapter of their own.

### 5.8 When the master is missing

- A **node of ours repeats what it was doing**, except for lights, CO₂ and heaters: the on/off of the other outputs over the last 48 h, by time slot (factory default: 15-minute slots). This way it roughly keeps the same duty by day and by night, whether it is the dehumidifier or the irrigation. From the third day without a master it repeats the **last recorded day**, with no limit of days and also if the node restarts: the history is saved, and the node only writes it while the master is alive. If the master returns for a few minutes, that partial slot does not count and does not erase the last complete one.
- **The time**: with a network it gets it synced; without one it keeps counting with its own clock.
- **Never a heater:** the output that has the Heater Function on the master stays **off** on backup, with or without the time and also if the node restarts. The node does not know what is on each output: the master tells it in the heartbeat, and the node saves it. So this holds only **after the first heartbeat with both the master and the node updated**, and only for the output with that Function: a heater set as “Other” is repeated. If you go back to an earlier master, its heartbeat does not name them: the node keeps the last list it received, and it does not find out if you change a Function there.
- **Power returns without a network** → the node goes on with the **estimated time**, behind by however long the outage lasted. The irrigation keeps its previous fallback: it follows its profile with that time and stays off if it has no time at all. CO₂ stays closed and the other outputs repeat their average duty until it syncs. Both go on with no limit of days. The estimated time is not saved: every restart without a network counts again from the last real time, so restarts in a row repeat the same slot. An RTC is the upgrade that keeps the time through an outage.
- **Power node without a master** (no heartbeat for 180 s): every heartbeat carries the 24 h light schedule, and the Power node counts it with its internal clock. It finishes the current period as it was: it keeps lights that were **already on** and does not turn on lights the master had off. At the end of the period, it turns them off. From the next on time it switches them on and off by itself: first the Lamps staircase, then the dimmer, with its ramp and the last brightness. It keeps doing so day after day until the master returns, drifting by seconds per day. That schedule exists only in **RAM**: a restart loses it, and the dimmer and Lamps stay **OFF** until a heartbeat with real time. The historical profile and a stored intention turn on no light. The master does not send the schedule in maintenance or without real time; an older master, with no schedule, only lets the node keep what is on until the deadline of its last heartbeat. With a **live master**, its commands take precedence; fallback does not replace them. An OFF that arrives after 180 s or more without answered heartbeats (or up to 3 min after they came back, if Lamps was not seen on since) was cut by the Power node itself: it does not enter maintenance, the history shows it as `corte del nodo`, and Lamps comes back when the light asks for it. If the schedule was on for that whole gap, the Power node keeps them: that OFF does count as a cut at the device.
- **The CO₂ valve is not repeated on backup:** without the master, the node does not know whether the lights are on or whether the assigned exhaust fan is running, which are CO₂ conditions (§5.4). It stays closed until the master comes back. If the master drops **with the valve open**, the node closes it after «CO2 pulso máximo» (CO2 maximum pulse; factory 30 s, from 1 to 600 s, set like the cap). Nor does it leave it open for more than «CO2 tope por hora» (CO2 hourly cap) in any 60-minute window (factory 120 s, from 1 to 3600 s), even if the sensor reads low: it is the dose ceiling that does not depend on the sensor. Each pulse is shortened to the remaining allowance, without waiting for the check every second. It is chosen with the flow shown by the regulator's flow meter and set on the master's web page, in Devices › "Advanced" on the Power node. The cap and what was opened in the last hour survive a restart: when the node comes back, previous usage still counts for up to 61 min. If it restarts with the valve open, it adds at most one 30 s pulse and waits 15 min before opening again. It then uses only the remaining hourly allowance; if already exhausted, it waits for that usage to expire. A reserve saved by the previous firmware also keeps counting.
- A manual touch on the node during backup lasts until the next slot, except for the Power node's lights: Lamps turned off by hand within the light schedule stays **off**, the following days too, until the master returns or you turn it on by hand. Turning it on by hand only undoes that: at night it does not light, and it comes back with the schedule. «Luces dim» follows the schedule.
- **Lamps off when the master returns:** if the schedule was on for the whole gap, the master had seen Lamps on, did not ask for that OFF, and the node's «Prendido» (uptime) proves it did not restart, it is a cut at the device: the light goes into maintenance, with its alert, until “Resume power”. If a gap of 3 min or more included night hours, or if the Power node or the master restarted, the master turns Lamps on. If it cannot tell, it neither turns Lamps on nor enters maintenance: after 10 min it alerts (§5.10), and you turn it on by hand. That happens when the node does not report «Prendido» within 90 s or started less than 2 min before the gap; when the clock jumped or the schedule changed during the gap; when a gap of less than 3 min crossed dawn; and when the power is a common «Salida N» output, which the node's backup can also turn off. If the connection drops again before the decision, it is still the same gap.
- **Third-party devices** stay as they were. Except an **irrigation output on a Shelly or a Tasmota**: it switches itself off when the cap the master sent with the last ON expires (§4.3, §5.6). Zigbee does not.
- When the master comes back, it takes control again and the node stops repeating.

### 5.9 Data

- The master saves to the **SD** the sensors, the state of each device and the events.
- **Every action is logged with its cause**: which rule or controller triggered it. It is cheap, and it is what later makes it possible to analyze *"what it did and why"*.
- From the web you see a short chart and **export it as CSV**.
- Keeping long history and analysis on a server is an upgrade.

### 5.10 Alerts

- **Telegram from the master**, which goes out to the internet only for that.
- **How they read:** each alert opens with ⚠️ ("⚠️ CO₂ sin señal"); if it is still active and repeats, "⚠️ Sigue: …"
  ("still"); when it clears, if it had gone out, it closes with ✅ and its own text ("✅ CO₂ volvió tras 7 min sin
  señal", "✅ Puerta cerrada", "✅ Temperatura normal de nuevo"). What a rule's "send alert" writes goes out as is,
  without ⚠️.
- Factory defaults: device without signal for N minutes, and pump without flow.
- **High and low temperature** (Settings → Alerts; a new installation starts at 32 and 15 °C, one that already existed keeps what it had, and at 0 it does not alert): if any room temperature sensor
  goes above the high limit or below the low one, it alerts with the worst value and where. It closes with "✅ Temperatura
  normal de nuevo" ("back to normal") after 15 min in a row half a degree inside the limit: a temperature that swings is a single alert. It works even if Canopilot does not run the AC: it measures anyway.
- **High humidity** (Settings → Alerts, 85 % RH by default, 0 = no alert; otherwise between 50 and 100): if the main
  humidity reading (the source of the first humidity climate) stays above the limit for the "Sustained deviation" time
  (15 min by default), it alerts "High humidity: 88 % (limit 85 %)". It closes with "✅ Humedad normal de nuevo"
  ("back to normal") 2 points inside the limit. It does not depend on the climate target: it alerts even if the target is high.
- **Light at night** (Settings → Alerts, 10 min by default, 0 = no alert): only with the lights on a schedule ("the
  master controls them") and a phase that has a night (more than 0 and less than 24 h of light). If, during the
  scheduled night, for N minutes in a row, an output with the Light Function is reported on or a light sensor reads above
  the sensor mode's "off with lux" (100 lx by default), it alerts with what it saw, telling a reported output from measured light: "Salida de luz prendida en la noche hace 10
  min: <output>" or "Luz detectada en la noche hace 10 min: <sensor> marca 340 lx". It closes with "✅ Ya no hay luz en la noche" when everything is dark again or the
  day starts. It only alerts: it does not change the light control. It catches the usual forgotten manual without a
  duration (§5.11). The factory "Light leak" rule turns off the lamps and raises an alert when `luces_dim` is off and
  the reading is above 1000 lx. The night alert also covers manual light at night and leaks from 100 to 1000 lx.
  Set up but without time, with the lights on a sensor or with a phase without night, it cannot be evaluated: Alerts
  says so as "Not evaluated: Light at night (reason)", not as off.
  If an output has no fresh state, that does not mean off: when another fresh source shows light, the count continues.
  The count pauses only when there is no fresh evidence of light and an output or sensor is unknown; the count and
  active alert are preserved until fresh evidence returns.
- **Light off during its hours** (10 min, fixed): with the lights on a schedule and out of maintenance, the lamps' power
  reports off for 10 min in a row and nobody asked for it: “Lámparas has not turned on for more than 10 min during light
  hours”. It includes “Preparing lights”. The 10 min count from the start of the schedule, not from the lead time. A rule
  or a manual that turns it off does not alert, and neither does a node without signal. If its node restarted and
  accepted the command, the alert is the one for that case: “Lámparas did not turn on after its node restarted…”. If you
  change the power output, the 10 min start again. It closes with “✅ Lámparas turned on”. It only alerts: it does not
  send the command again.
- **A node's restarts** (Settings → Alerts, more than 3 per hour from the factory, 0 = no alert): each node says how
  long it has been on and the reason for its last start. A restart goes to the history and to the device card, with
  its reason, but does not alert; many in an hour do. It tells whether a node that drops out restarts (power,
  brownout, watchdog) or only loses the WiFi.
- **Device on almost all day** (Settings → Alerts, 90 % from the factory, 0 = no alert; otherwise 50 to 100): past
  midnight, each dehumidifier, humidifier, extractor or heater that was on that share of yesterday or more alerts
  once: "Yesterday the dehumidifier was on 94 % of the time: check the device (it may be undersized, have a full tank, a
  fault or be switched off)". With a label, the label goes; the full tank is the dehumidifier's and the empty one the
  humidifier's. It is cleared at the next midnight. What the master did not see (restart, no clock) counts as off: a
  restart may cost that day's alert, never add an extra one.
- Everything else is built as a rule with the "send alert" action.

- **No reading:** each sensor key linked to a confirmed device, even if no controller uses it, raises `sin-lectura:<key>` after **10 minutes without receiving a finite value**. The text is "<device> · <sensor> sin lectura hace 10 min" (minutes since the last reading; if device and sensor have the same name, like "CO₂" and "CO2", only one goes): it uses the ESPHome entity name if it is available, and the key otherwise. It closes with "✅ <name> volvió a dar lectura". It does not include outputs, virtual points or derived signals.
- **Startup and add:** if there has never been a valid reading, the 10 minutes count from loading the link at startup or from its confirmation. It does not alert earlier, not even for a sensor that never read. After that, they count from the last finite value; NaN and infinity do not restart the period. A finite reading that goes stale after 180 s has the same 10-minute period as a NaN.
- A finite value **clears the alert as soon as it arrives**. If the device has no signal, `sin-lectura` is suppressed and the alert is left as `sin-senal:<device>`. Editing a setting without changing the source keeps the period; removing or reassigning the link removes its earlier monitoring.
- It uses alert anti-repeat (`alert_repeat_min`, factory default 0 = a single alert while it stays active) and logs an **EVENT** row when it fires and for each repeated alert, with the alert key as id and cause.

### 5.11 The master's web interface

Designed for the phone: at the bottom, **Status**, **Control**, **Charts** and **More**; on a computer, a column on the
left. The screens:
- **Status:** phase, readings, outputs and who drives them, the shortcuts in a row of buttons, alerts, irrigation and
  notes;
- **Control:** **Climate** (climate and CO₂ targets and devices), **Rules**, **Shortcuts** (up to 4, with name,
  minutes and actions) and **Tasks** (saved commands);
- **Charts:** curves, output events, day and night statistics, and export (CSV of the day, JSON of the range);
- **Irrigation:** Today, Programs and Installation;
- **Camera**, if there is one;
- **Phases:** the plan and the cycle;
- **Lights** and **Air conditioner**;
- **Devices:** adding, outputs, virtual sensors, protections and removed devices;
- **Settings:** room, alerts and Telegram, access, backup, Master WiFi (only on an ESP32), integrations, appearance,
  staggered start, diagnostics and history.

Step by step for each one: [Using the master, screen by screen](../guias/usar-el-master.en.md).

On a new installation, the user is `admin` and the password is `canopilot`, already active. Existing installations
keep their access settings. Change it under Settings → Access.

**Changing the WiFi from the web:** the master restarts on the new network. If it cannot connect (for example, a mistyped key), it raises its own rescue WiFi network, protected with a password, so you can correct it from the phone.

**Manual:** turning a device on or off by hand from the web overrides rules and controllers, with or without a duration. Without a duration it stays that way until the user taps **AUTO**, so Status marks each output on manual («Manual · no expiry» or the time it has left) and alerts at 12 h.

**Shortcuts:** they replace the fixed pause for people entering; contract: [ATAJOS.md](ATAJOS.en.md). Factory defaults: **I'm in the room** (15 min, CO₂ off) and **Fumigate** (30 min, CO₂, exhaust fan, fan and light off). Each button shows only its name; the active one stays highlighted, with a countdown. Tapping it again stops it immediately; another button replaces the active one, and starting it again starts from zero. There is no Extend.

In **Control › Shortcuts** you edit the name, the duration (1..1440 min) and the actions per existing target. CO₂ and irrigation are only turned off; the light is turned off or set to X % if it supports brightness; exhaust fan, fan, dehumidifier, humidifier and heater are turned off or on. A shortcut overrides manual, rules and controllers. When it ends, automation resumes without replaying earlier manual commands. The irrigation pause also cuts the queue. Light at X % respects lights that are off and restores the last normal level when it ends (100 % if no other level was ever known), also after a restart. The active copy is stored apart from the configuration: editing it does not change a shortcut that is already running. With no time after a restart, the shortcut is kept until its end can be compared; an unreadable record keeps CO₂ paused until it is stopped. If it ends with the light off, it keeps the pending normal level until the light turns back on. A level for a light that cannot be dimmed is saved and stays inactive: it does not invalidate the configuration or the backup. The ban on turning on CO₂ or irrigation applies to the physical output, even if another Function in the shortcut or the ventilation base reaches it. A manual action with brightness only sends DIM to a dimmable output; a stale reading received after it is stopped does not re-arm that request.

**Ventilation:** outputs with the Fan Function (`ventilador`) turn on by default, and the base reasserts itself on every tick (cause "ventilation"). Manual, a timed rule and a shortcut override it; when they end, it returns on its own. Turning it off by rule requires a duration: without one it is ignored with an event, with no relay pulse. An unknown `exhaust_role` is kept in the configuration and backups, but it blocks CO₂ with a visible error; the absence of outputs for a known Function still counts that barrier as met.

**Language:** Spanish or English. The first time it uses the browser's; it is changed in Settings › Appearance ›
**Language**, and the choice is the same one used by the site and the guides. Changing it reloads the page.

---

## 6. Base and upgrades

| Base (v1) | Upgrade (later, optional) |
|---|---|
| master + nodes, add with one tap | one master for several rooms |
| phases with editable defaults | shareable phase recipes |
| lights: the master controls or measures | timelapse with the camera |
| controllers: hygrostat, thermostat, VPD, CO₂ | several sensors with "worst point", stratification |
| When / If / Do rules | sequences with sensor confirmation |
| irrigation: pump + valves, yes/no flow, nutrient solution tank floats (low and empty) | EC/pH (no node yet), substrate moisture, continuous tank level |
| Power node: on/off, dim, IR, consumption | own 220 V relays |
| 48 h backup on our nodes | RTC on the nodes |
| data on SD + CSV | server with history and charts; Home Assistant |
| Telegram alerts | remote control (HA, VPN) |
| — | leak or irrigation latch, panic, runtime caps |
| — | assistant: watches the data, proposes and adjusts within limits |
| — | outdoor climate via API |

## 7. What it is not

- It does not sell hardware.
- It is not military grade: the extra safety exists as an upgrade, not as an entry toll.
- It does not compete with Home Assistant: the integration is planned and does not exist yet ([§4.3](#43-third-party-devices)).
- It does not publish a tutorial for anything that has not run in a real installation.

## 8. People's safety

It is not an upgrade, and it is said only once:
- With CO₂ injection and people entering the room, an **independent CO₂ alarm** is recommended, with its own sensor, that cuts the valve and alerts: it is the only thing that cuts it if the software fails or the relay sticks. Without an alarm, the valve goes straight to its output; with one, it goes in series with the valve. Canopilot does not replace it: how it is wired is in [HARDWARE.md](HARDWARE.en.md) and [PUESTA-EN-MARCHA.md](PUESTA-EN-MARCHA.en.md) §1.8.
- The base tutorial **does not ask anyone who has never touched an ESP32 to wire 220 V** (§5.7).
- Overcurrent cut-off is done by the **physical breaker**, never by an ESP32.
