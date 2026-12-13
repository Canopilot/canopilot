[Español](PUESTA-EN-MARCHA.md) · **English**

# Commissioning

Checklist for commissioning an installation like the reference one ([HARDWARE.md](HARDWARE.en.md)), in the order you do it. Each step says what to do and what you must see to accept it as done; if something doesn't match, stop right there. Commands go in PowerShell, in the repo folder, with ESPHome installed ([Installing › No browser](../guias/instalar.en.md#no-browser-flashing-with-esphome)).

⚡ Step 1 runs **with no loads**: the board powered by USB (or its 5 V supply), and no 220 V on the relays until 1.7.

## 0. Once, before you start

- [ ] **The master's web UI works:** open `http://<master-ip>:8080/cp/` from the PC and from your phone.
  Pass: the Status page opens (bottom bar). If it doesn't open, check that Task Scheduler is running `Canopilot master`.
  Installing it: [Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc).
- [ ] **First access.**
  - A new installation asks for user `admin` and password `canopilot`.
  - In the first walkthrough, fill in **Room name (optional)** or tap **Not now**.
  - **Change password** opens Settings → Access, with **User: admin** in view. After changing it, the browser asks for
    it again.

  Pass: the name appears in the header and you get in with the new password.
- [ ] **Fixed IP for the PC:** reserve the PC's IP in the router (`master_ip` in `recipes/secrets.yaml`). The recipes use it as the time server; if it changes, the nodes fall back to `pool.ntp.org`.
- [ ] **`recipes/secrets.yaml`:** copy it from `recipes/secrets.example.yaml` and fill in `wifi_ssid` and `wifi_password`
  (2.4 GHz network: the ESP32s can't see 5 GHz), `fallback_password` (the password of the nodes' rescue network, §2: 8 to 64 characters) and `ota_password` (8 or more).
  Pass: `tools/flash.ps1` stops saying "sigue con un valor de ejemplo" ("still has an example value").
- [ ] **COM port of each board:** plug it in by USB and run `[System.IO.Ports.SerialPort]::GetPortNames()`.
  The new port that appears is the board's. In the commands below, `COMn` stands for it: replace it with that port.

## 1. Power node bench, no loads

**Which steps apply, by board:**

- **Waveshare (8DI-8RO, the recommended one, or Relay-6CH):** the bench in
  [Building the control panel §5](../guias/armar-el-tablero.en.md#5-with-a-waveshare-board) instead of 1.0 to 1.3b,
  1.4b, 1.5 and 1.6. Then, here: 1.4, 1.7, 1.7b and 1.8, with the channels and the dimmer GPIO from its §5.1 or
  §5.2 (this section's map, CH9 to CH12 included, is the devkit's).
- **ESP32 WROOM devkit with 8-relay and 4-relay modules:** all of this step, in order. Recipe
  `Nodos/Potencia/potencia.yaml`; it connects over WiFi, no Ethernet.

Use a continuity tester (beep) between COM and NO of the channel indicated.

- [ ] **1.0 Assemble the module.** Everything with the ESP32 unpowered and with the
  [Power node PINOUT](../Nodos/Potencia/PINOUT.en.md) at hand: which cable goes to which pin. The dimming 2N2222 (PINOUT, «Dim por PWM» = PWM dimming) and the door's 1 kΩ, from GPIO35 to 3.3 V (mandatory), go on the low-voltage board before 1.3; the DIM wires to the lamps, in 1.7.

  Low-trigger relay modules (the common type in the 8-channel and 4-channel ones): **remove the JD-VCC jumper** on both, VCC of the module to 3.3 V and JD-VCC to 5 V.
  That way the 3.3 V high really releases the relay. If the module triggers on high, `reles_invertidos: "false"` in the recipe.
- [ ] **1.0b Module polarity (IN to GND), before flashing.** The module as in 1.0 but with no IN connected to the
  ESP32, and the tester on COM–NO of one channel. Power the module: 5 V on JD-VCC and 3.3 V on VCC, from the 3V3 pin of
  the ESP32 powered over USB or from a bench supply (common GND). Without 3.3 V on VCC the IN side is unpowered and the
  jumper switches nothing. Jumper one IN to the module's GND. Pass: that channel
  closes (beep, and the channel's LED lights up); when you remove the jumper, it opens. That confirms low-trigger, which is what
  `reles_invertidos: "true"` assumes, the factory value in `Nodos/Potencia/potencia.yaml`. If with IN to GND the channel **does not** close, the module
  is high-trigger: set `reles_invertidos: "false"` before flashing.
- [ ] **1.1 Flash.**
  `powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml COMn`
  Pass: it compiles, flashes, and the log shows the IP over WiFi. Write the IP down. Ctrl+C exits the log. If Windows doesn't show a
  COM port: another data cable or the driver ([Installing §3](../guias/instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).
  If it doesn't connect, hold BOOT down while it connects.
- [ ] **1.2 Cold start.** With no loads and no cables, cut the power, wait 10 s and turn it back on. Pass:
  - CH1, CH2, CH3 and CH4 stay with COM–NO open: before onboarding, **Lámparas** does not turn on, because the master
    only gives permission to an onboarded device. The lamps are tested in 1.5 and 1.6, after onboarding (1.4b);
  - CH5, CH6, CH7 and CH9 to CH12 stay with COM–NO open;
  - CH8 has COM–NC closed with the ESP32 unpowered and **opens** as soon as the recipe starts (relay energized = load
    stopped), until the master commands it.
- [ ] **1.3 CO₂ valve (CH7 from the factory).** Without power the valve is NC and stays closed.
  - Turn on "Valvula CO2" in the node's web UI: its CH closes COM–NO and, without touching anything, **opens by itself after 30 s**.
  - Turn it on again and tap **Reiniciar** (restart) in the node's web UI: it is left released (open) and does not close again by itself; "Valvula CO2" does not open again until 15 min later.
  - With the valve on the regulator and unpowered, no gas flows (it is NC).
  - Without the cable: the 30 s pulse, the hourly cap and the master's guard protect it; the independent CO₂ alarm is recommended (§1.8).
- [ ] **1.3b Door.** Before wiring, with the tester: the switch beeps between the terminals you will use with the plunger pressed
  and does not beep when released (COM–NO). In the node's web UI, "Puerta" ("door") says closed with the door closed, and open when it is opened 1-2 cm.
  Unplug one spade connector: it has to read open (the fault shows up). This also checks the 1 kΩ: GPIO35 has no internal pull-up of its own, and without the resistor it can read closed with the faston unplugged. If it reads closed, the resistor is missing: do not continue until the 1 kΩ is fitted. If it reads the wrong way round (open with the door closed), the switch is NC: swap it for a NO one or tick "Invertir puerta" (Invert door) in the node's web UI (inverted, the loose faston reads closed). Whatever the door does ("Puerta corta CO2", the alert, a rule) comes off: turn on only what you want.
- [ ] **1.4 Dehumidifier, still without the board.** Turn it on from its panel, unplug it while it is running, wait 10 s
  and plug it back in. Pass: it restarts by itself, perhaps after the compressor delay. **If it stays
  off, no output can control it:** don't wire it to the Power node.
- [ ] **1.4b Onboarding the Power node in Devices, before wiring.** With the Power node on the network, in the master's web UI:
  More → Devices. The card's title comes from its id: `Potencia` if you added it by IP with Name `Potencia`; `Cp-potencia` if mDNS found it, from the `name: cp-potencia` in the recipe.
  1. On the Power node's **New** card, tap **Configure outputs**.
     Pass: the **Light** block opens and, below it, **Outputs**: one row per CH, with its Function selector on «Choose…».
  2. Pick the **Function** of each output, as in the table below (always reviewable). Each one's **Name (optional)** is in the «Configure CH…» dropdown of its row.
     Pass: each CH in the table shows its Function.
  3. Tap **Review and save**. With Heater, the review asks you to tick «I confirm the heater is connected to …»: tick it only with the heater wired (1.7); until then leave that output on «Choose…»: it is assigned in §3.
     Pass: each output shows its CH and its Function («… / CH*n* → *Function*»); the ones you left on «Choose…» say «no changes».
  4. Tap **Save outputs**: with that, the Power node is onboarded.
     Pass: «Saved» appears, the card stops being **New**, and Status → Outputs lists the outputs with a Function, with the Name you gave them or, if it is empty, the Function's: Light, Exhaust fan, Dehumidifier, Fan, Heater, Humidifier. An output with no Function and no Name only shows while on or in manual: Salida 7 shows up in §3, with the CO₂ valve.

  | Entity | Function |
  |---|---|
  | Lámparas (CH1-CH4) | They come in the **Lamps** section of the **Light** block: leave them there, even if it says «There is no light sensor in the room» (the group is completed in §3, with the sensor). While they are in that section, **never Light (`luz`)**: it is the power feed, and it is only cut for maintenance. Without a BH1750 or without DIM, each one goes with Function «Light» on its CH (§3) |
  | Salida 5 and Salida 6 (CH5, CH6) | **The Function of whatever you will wire on each one** |
  | Salida 7 (CH7) | **No Function yet:** leave it on «Choose…»; the **CO₂ valve** is chosen in §3, after the CO₂ sensor |
  | Salida 8 (CH8) | **The Function of whatever you will wire there**: it is wired NC, so it only suits what must keep running with the relay released |
  | Salida 9 to Salida 12 (CH9-CH12) | **The Function of whatever you will wire on each one** |
  | Luces dim as `luces_dim` | **Light** (`luz`), in the **Light** block, «Brightness (dimmer)»: the schedule turns it on and off with the "Rampa luces" ("lights ramp"); by hand or with a shortcut it takes 5 s. "Luces" ("lights") does not appear: it is internal, and the backup uses it |

  No output has a fixed device. The available Functions: **Light**, **Exhaust fan**, **Dehumidifier**, **Humidifier**,
  **Heater**, **Fan** (on unless a shortcut, a manual command or a timed rule stops it) and **CO₂ valve**; for anything
  else, **Other**, with the Name you give it. An output with no Function is left for manual control and rules (Rules,
  in the master's web page).

- [ ] **1.5 Restart, once onboarded (1.4b).** A restart or an OTA **turns the lamps off on purpose** (they never restore an ON), as on the Waveshare; this recipe
  also has **no hot start**: all 12 relays release for a few seconds. In the node's web UI (`http://<IP>/`), turn on
  "Lámparas" ("lamps"; before onboarding it does not turn on: the master only gives permission to an onboarded device). With CH1-CH4 closed, continuity tester beeping on COM–NO of CH1, tap **Reiniciar** (restart) on the same page.
  Pass: the beep **cuts out** and does not come back: "Lámparas" stays off. Until §3 the lamps are turned on from the
  node's web UI; with the light sensor and its rules (§3), the master asks for them.
- [ ] **1.6 Staggering from the node's web UI, once onboarded.** Open `http://<IP>/`. Turn "Lámparas" ("lamps") on: CH1 to CH4 close one at a time
  ("Espera entre lámparas", wait between lamps: 60 s from the factory). Turn it off: they open together. "Escalonar lámparas" ("stagger lamps") comes ticked: leave it that way.
- [ ] **1.7 Wiring.** With the board unpowered and the breakers down: lamps to CH1-CH4 (NO), the DIM to the 2N2222 (collector to `DIM+`,
  RJ45 pin 3; emitter to `DIM−`, pin 5), valve to its CH (CH7 from the factory), straight or, if you have a CO₂ alarm, with its contact in series (§1.8), and each device on the output you gave its Function: COM–NO, except CH8, which goes on **COM–NC**. The DIM is low voltage next to 220 V terminals: no loose strands. Switch the breakers on and power the board.
  Pass: the lamps do not light: "Lámparas" starts off (1.5).
  ⚡ With the DIM open they go to 100 %: the breaker and the room's cable have to handle it
  ([how much it adds up to](../guias/que-pedirle-al-electricista.en.md#2-what-you-ask-for)).

- [ ] **1.7b Dimming.** In the node's web UI, turn on "Lámparas": they connect one at a time **without lighting** if "Luces dim" is off
  (the 2N2222 keeps the DIM shorted). In the master's Status → Outputs, on the light with a **Level** (the "Luces dim" one), tap **ON**
  (30 min by default): within 5 s they light. Lower the **Level**: they dim. **OFF**: they switch off completely, with no dimmed state at all. Tap
  **AUTO** and turn "Lámparas" off in the node's web UI. Without DIM, skip this step: in §3 each lamp goes with Function «Light».
  What the author measures (voltages, the 16 drivers, the ramp and the lux) is in
  [DESARROLLO › Author's bench](DESARROLLO.en.md#authors-bench).

- [ ] **1.8 Before connecting the CO₂ gas cylinder.** Without the first two, the cylinder stays disconnected; the
  third is recommended. The electric valve is not a barrier for people: it is NC and can get stuck open.
  - [ ] **Manual shutoff valve on the cylinder,** within reach: it shuts by hand and the cylinder is closed at rest.
  - [ ] **Flow and hourly cap:** the flow, on the regulator's flow meter, at the working pressure. With that flow, the
    cap in «CO2 tope por hora» (CO2 hourly cap) (More → Devices, "Advanced" on the Power node's card):
    [the calculation, in lesson 15](../aprender/15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap). Without the flow, the ppm per hour is unknown.
  - [ ] **Independent CO₂ alarm, recommended, armed by whoever installs it:** it is the only thing that cuts the valve
    if the software fails or the relay sticks, and it sounds on its own sensor even if the master and the Power node
    are down. Without an alarm, the valve goes straight to its output (CH7 from the factory). With an alarm, it goes in series with the valve relay:
    its contact, between that output and the valve, closes only when the alarm is powered and not tripped. The Climate node's
    SCD does not count: it is the same sensor that doses. If you have an alarm, test it with the valve wired and
    **no cylinder** ([how](../guias/alarma-co2.en.md#how-to-test-it)):
    - [ ] Alarm powered and not tripped: the valve opens *(if it doesn't open, the test is void)*.
    - [ ] Alarm tripped (its test button, no gas): the valve does not open.
    - [ ] Alarm unplugged: the valve does not open.

    If any of them doesn't do what it says, the cylinder stays disconnected.

## 2. Flash the other nodes

For each node, the first time over USB and then over OTA to its IP:
`powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/<Nodo>/<receta>.yaml COMn`, with **BOOT
held down** while esptool connects (many devkit boards don't enter download mode on their own: HARDWARE §1).

**Node power:** a central 5 V supply to each node's 5V/VIN pin; the wire gauge, the capacitor and when 12 V with a
buck is needed, in [What to buy › Power supplies](../guias/que-comprar.en.md#power-supplies). To flash over USB, unplug
the supply cable from the node.

**Climate nodes (Climate sensor 1-3): same adaptive firmware for all of them.** Use [`Nodos/Clima/clima.yaml`](../Nodos/Clima/clima.yaml)
and its [diagram guide](../Nodos/Clima/PINOUT.en.md): 5 V input, I2C at 3V3 on SDA GPIO21/SCL GPIO22,
DHT at 5 V through a BSS138 on GPIO4/16/17, 5 V rail on GPIO35, CO₂ UART TX→GPIO33 and RX→GPIO32, buzzer on GPIO18. BH1750 optional on the Climate sensor; the CO₂ SCD goes in the tube, after the SHT (for CO₂ the SCD41 is recommended). Don't delete any sensor blocks.
Power off, connect and restart to detect I2C. Temperature/humidity together in the radiation shield; BH1750 exposed to light.

- [ ] **Two SHT3x on one Climate node:** the second needs ADDR high to answer at `0x45` (the first uses `0x44`).

- **Buzzer.** Active 3-pin module with its own transistor: VCC, GND and I/O; the I/O goes directly to GPIO18 of the Climate node, without a BC337.

| Node | Recipe | Chip | Pass if the node's web UI (`http://<IP>/`) shows… |
|---|---|---|---|
| Climate sensor 1, 2 and 3 | `Nodos/Clima/clima.yaml` | ESP32 WROOM-32 | One entity per channel that has given a valid reading; no fake sensors. Each SHT and DHT shows its own values; BH1750 shows light if it is connected. With a CO₂ sensor: «CO2 clima_scd4x_62» (or its variant) gives ppm within a few seconds; «Alarma CO2» off. |
| Irrigation | `Nodos/Riego/riego.yaml` | ESP32 WROOM | Pump and the zones, Zone 1 to Zone 6 (no water in the circuit, don't turn them on) |
| Irrigation (solution tank) | `Nodos/Riego/riego.yaml` | ESP32 WROOM | Before testing: install the two floats and tick «Flotantes instalados» (Floats installed) in More → Devices, "Advanced" on the irrigation node's card (unticked, the factory setting, there is no lock and no alert). Test each one by wetting and drying it: the sensor in Devices and the node's log must follow the change. With CORTE dry, the pump doesn't start and isn't left pending, and the log says «bomba: trabada por tanque de solución vacío» ("pump: locked by empty solution tank") once; with BAJO (low) dry, «Tanque de riego bajo» ("irrigation tank low") turns on and irrigation runs. When CORTE is wet again it unlocks by itself. Cut cable = dry (fail-safe) |

**In the master's web UI:** More → Devices. Pass: each node appears as a card labeled **New**;
the master finds them by itself via mDNS. With Devices empty, the screen says «Connect your device; it will
show up here.». While Devices is open the list looks again on its own, including when nodes are already onboarded; **Refresh list** looks right away. If one doesn't show up: «Add device», with
Type **ESPHome**, IP and Name, and **Add**: the master tests that address and the card appears only if the device
answers; if not, it says what to check and keeps what you typed. The «Automatic search (mDNS)» line says whether the
master is searching. To prepare a device that is still off: **Advanced** → **Add without contact** (it stays «pending contact»).

- [ ] **Check after flashing:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>`; if it shows New, complete §3 and repeat.

**If a node doesn't connect to the WiFi** (for example, with a mistyped password), after 10 min it opens its own network.
Join it from your phone and load the WiFi. The network is named like the node in its recipe (`name:`):
`cp-potencia` (not the 8DI-8RO: it goes over a cable), `cp-riego`, and each Climate sensor `cp-clima-` followed by six letters and numbers from its
board. Flashed from the home page, the Irrigation node carries that suffix too (`cp-riego-a1b2c3`). The password is `fallback_password`, from `recipes/secrets.yaml`. Flashed from the home page, the password is `canopilot`, and
until it has the WiFi loaded the network is there from boot. The details, in
[DESARROLLO › Author's bench](DESARROLLO.en.md#authors-bench).

**The Camera does not have that page:** after 90 s it brings up its network (`cp-camara`), but it offers nowhere to
load the WiFi. Fix `wifi_ssid` and `wifi_password` in `recipes/secrets.yaml` and flash it again over USB
([Installing › No browser](../guias/instalar.en.md#no-browser-flashing-with-esphome)).

## 3. Onboarding in Devices

Each node appears in More → Devices as a **New** card. The Power node was onboarded earlier, in 1.4b; here, the rest.
The Functions in the table are a proposal, always reviewable.

- [ ] **Climate sensor, each one: register its signals.**
  1. On its **New** card, look at the «Signals to add» list: the ones the master recognizes come ticked with **Use**; tick any that are missing.
     Pass: each ticked signal shows its name, as in the table below.
  2. Tap **Register the N ticked ones**.
     Pass: «Saved» appears and the card stops being **New**.
- [ ] **Irrigation: the Function of the pump and each zone.**
  1. On its **New** card, tap **Configure outputs**.
     Pass: each output comes with the Function the node gives it: **Pump**, **Zone 1**…
  2. On the zones you did not wire, pick «Nothing connected (stays off)». Tap **Review and save**.
     Pass: each output shows its Function.
  3. Tap **Save outputs**.
     Pass: «Saved» appears and the card stops being **New**.
- [ ] **Signals with a Function (light sensor, flow, tank).** On the device's card, **Edit device** → **Signals**: pick the signal's **Function**, as in the table, and tap **Save device**.
  Pass: «Saved» appears.

| Device | Entity | Name | Function |
|---|---|---|---|
| Climate sensor 1, 2 and 3 | Channels `clima_<familia>_<dirección>` and `clima_dht_1/2/3` | Automatic after confirming the node: for example `clima1/sht4x_44/temp`, `clima1/sht4x_44/rh`, `clima1/dht_1/temp`. Pick the primary source in Control › Climate. | No automatic Function |
| Any Climate sensor with BH1750 | `Luz clima_bh1750_23` (or `_5c`) | Automatic: `clima1/bh1750_23/lux` | Assign **Light sensor** (`luz_sensor`) only if you want to use it for that climate |
| Climate with CO₂ sensor | CO2 `clima_scd4x_62` (or `clima_scd30_61`, `clima_mhz19_uart`, `clima_s8_uart`), «Alarma CO2», «Calibrar CO2», «Calibracion CO2» | Automatic, with suffix `co2` | No automatic Function |
| Irrigation | Pump, Zone 1 to Zone 6 | `bomba`, `zona1` … `zona6` (only the zones you wired) | **Pump** (`bomba`), **Zone 1** to **Zone 6** (`zona1` … `zona6`) |
| Irrigation | flow, if installed | `flujo` | **Flow** (`flujo`) |
| Irrigation (solution tank) | Tanque de riego bajo, Riego trabado por tanque vacío (irrigation locked by empty tank), Flotantes incoherentes (inconsistent floats) | the three sensors of the irrigation node, with the id that Devices shows | **Falla** on all three. They alert after 60 s, once per power-on; the lock is handled by the node on its own |

- The suffixes `temp`, `rh`, `co2` and `lux` are the ones the app understands. The temperature and humidity of
  the same place must share the same prefix.
- **Virtual Climate sensor:** in More → Devices, under "Virtual sensors", "Add virtual sensor", with **Average** of the points you want.
- "Escalonar lámparas" and "Espera entre lámparas" are in More → Devices, the Power node's card, **Configure outputs**, **Light** block, **Lamps** section.
- [ ] **Lamps, with the light sensor and the DIM.** With the BH1750's Clima registered (its `…/lux` signal) and the DIM wired (1.7b):
  1. On the Power node's card, **Configure outputs**, **Light** block: the **Lamps** section no longer says «There is no
     light sensor in the room» (to add a CH, **Add lamp**). Tap **Review and save** and then **Save outputs**.
     Pass: the section reads «Lamps · N outputs» and lists them.
  2. Under Control › Rules, enable **Lámparas antes del día** (lamps before daytime), which comes paused: it turns the
     lamps on 5 min before the light, and it is what turns them back on the next day after a light-leak cut (step 3).
     **Power**, in More → Crop → Lights, stays empty: it does not turn them back on after a cut, and it is not saved
     while this rule is enabled.
     Pass: it stays active; 5 min before the light the lamps turn on, and at night they stay on (the dimming makes it dark).
  3. **Fuga de luz** (light leak: if the dimming fails at night, the lamps go to 100 %): under Control › Rules it
     comes **paused**, set for `clima1/bh1750_23/lux` (the light of the first Climate sensor), `cp-potencia/luces_dim`
     and `cp-potencia/lamparas`: enable it. If your BH1750 is `_5c` or sits on another Climate sensor, it does not show
     up: tap **Add rule** and build it with your sensor: when the light sensor is above 1000 lx, with the "sustained =
     lights ramp + 1 min" box ticked, and if Luces dim is off (condition "a device"): Turn off Lámparas (no duration)
     and alert "Fuga de luz: corté las lámparas" ("light leak: I cut the lamps").
     Pass: it stays active under Control › Rules. If you are coming from an earlier version and it is missing, add it with these values. Without the master it does not run.

  Without a BH1750 the group is not formed, and without DIM nobody would turn the lamps off at night: in both cases,
  remove each lamp from the list and choose the Function «Light» on its CH; the schedule turns it on and off with the relay. The group's CHs are the power feed: the master does not turn them
  off if they are left on with no owner. Outputs with a Function are turned off if left on with no owner; the ones on
  «Manual and rules only» are not (in the API it is `"apagar_sin_dueno"` in the link).
- [ ] **CO₂ valve, after the sensor.** With the CO₂ Clima added and its reading in Status:
  1. On the Power node's card, **Configure outputs**: on the CH where it is wired (CH7 by default) pick the Function «CO₂ valve». Without a sensor the option is disabled and leads to the Clima.
  2. Tap **Review and save**, tick «I confirm the CO₂ valve is connected to …» and tap **Save outputs**.

  Pass: the output shows the reading, the requested or confirmed channel and, if it will not open, why. An older node without «Puerto de la válvula CO2» shows a **Valvula CO2** row: the Function goes there.
- [ ] **Heater, once wired (1.7).** On the Power node's card, **Configure outputs**: on its CH pick the Function
  «Heater», tap **Review and save**, tick «I confirm the heater is connected to …» and tap **Save outputs**.
  Pass: «Saved» appears and Status → Outputs lists it.
- **Luces dim has the "Dimmable" box ticked** (Devices → **Configure outputs** on the Power node, **Light** block, on the «Brightness (dimmer)» row, only with the Light Function; it comes ticked by default). With the box ticked, the master sends it brightness: light at a shortcut's %, manual level and dim rules. Without the tick it only turns it on and off, and a rule's dim is treated as on (above 0 %) or off. In the API it is `"dimmable"` in the link; a Save without the field keeps the value. The schedule's ramp is set under Advanced → Lights → "Rampa luces" ("lights ramp") on the same card (5-3600 s, 60 by default); by hand or with a shortcut, a dimmable light takes 5 s from any level to any other.

- [ ] **Check after onboarding (Register, Save outputs or Save device), per node:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>` (takes the master from `master_ip` in `recipes/secrets.yaml`; otherwise `-Master <ip>:8080`) (with a password, it asks for it without displaying it; it also accepts `$env:CP_CLAVE`; simulator or a node without OTA: `-SinOta`); for mDNS resolution use `-Nodo nombre.local`.

## 4. First checks

With the devices and settings final. Do it from the phone.

- [ ] Before the first irrigation test, set "Zona max abierta" ("zone maximum open time") in Irrigation › Installation: the factory value `max=0` blocks opening.

What each goal tests (the alert that arrives when a sensor drops out, the dehumidifier, the heater, irrigating a
zone, the CO₂ cycle and the light schedule) is in the «Check that it works» of its walkthrough, and is not repeated
here: [see temperature and humidity](../guias/recorrido-clima-y-avisos.en.md#6-check-that-it-works), [humidity](../guias/recorrido-humedad.en.md#6-check-that-it-works), [temperature](../guias/recorrido-temperatura.en.md#6-check-that-it-works), [irrigation](../guias/recorrido-riego.en.md#6-check-that-it-works), [CO₂](../guias/recorrido-co2.en.md#6-check-that-it-works) and [lights](../guias/recorrido-luces.en.md#6-check-that-it-works). What stays here is the whole system.

| Case | How | Pass if |
|---|---|---|
| Each node appears | Go through More → Devices and Status (bottom bar) | no card is left at **New**; the readings and Functions are those from §3 |
| Each goal | The «Check that it works» of the walkthrough of each one you built | what each walkthrough says |
| Manual command | Status → Outputs: on an output with a Function, tap **ON**, then **OFF** and finally **AUTO**. The time limit is under «Change duration»: «No expiry» comes ticked except on a dimmable light; untick it and fill in Minutes (empty = 30 min; on an air conditioner, also Mode and Temperature) | it turns on, off and back to automatic; you can see who sent it and, with a time limit, when it expires |
| Power node restart | **Reiniciar** (restart) in the node's web UI, as in 1.5, now with loads | the lamps turn off on purpose and come back staggered when the master asks for them (it never restores an ON; the WROOM also has no hot start); the dehumidifier and the valve do what they did on the bench |
| CO₂ paused | In Status, tap the «I'm in the room» shortcut and **Start**; then restart the master | the valve (`co2_valvula`) stays inhibited after the restart too |
| PC down | Restart the PC | the automation comes back by itself (task `Canopilot master`). If you set up the heartbeat, the external alert arrives ([master README](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)) |
| Configuration downloaded | More → System → Settings → Backup: **Download backup** (`http://<master-ip>:8080/cp/api/backup`) | downloads a JSON with devices, phases, climates and rules. **It has credentials: keep it private** |

Zigbee is optional and comes separately, after this: [Zigbee](ZIGBEE.en.md).
