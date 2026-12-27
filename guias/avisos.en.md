[Español](avisos.md) · **English**

# Alerts: what each one means and what to do

Everything the master shows you as an alert or sends you by Telegram, with the text as it appears, what it means, what
to do and where it is adjusted or turned off. The numbers in the texts are examples; the factory thresholds are the real ones.

Where it says **Settings → Alerts** it means **More → System → Settings → Alerts**.

**Go to:** [1 Where you see them](#1-where-you-see-them-and-how-they-reach-you) · [2 On by default](#2-what-is-on-by-default) · [3 Climate](#3-climate) · [4 CO₂](#4-co₂) · [5 Lights](#5-lights) · [6 Irrigation](#6-irrigation) · [7 Devices and network](#7-devices-and-network) · [8 Air](#8-air) · [9 Configuration](#9-configuration) · [10 If it does not arrive or arrives too much](#10-if-it-does-not-arrive-or-arrives-too-much)

## 1. Where you see them and how they reach you

- **On the master:** Status, **Alerts** card. Each active alert says how long ago it started and has a button that
  leads to the cause (**See the device**, **See the setting**, **See the cause** or **Reassign**). **Clear alert** (or
  **Clear all**, with two or more) takes it out of that view: it does not delete the history or fix the cause.
  **History** keeps the latest ones that happened.
- **By Telegram:** the text starts with ⚠️. If the alert stays active and repeats, it starts with «⚠️ Sigue:». When it
  is resolved, it closes with ✅ and its own text, only if the alert had gone out. Those that go out together (within 5 s)
  come in one message, one line each. What a rule writes with «notify by Telegram» goes out as is, without ⚠️. Telegram
  always gets them in Spanish; the English web translates most of them, and the ones quoted in Spanish below show in Spanish there too.
- **Without Telegram,** the card says «No Telegram: alerts stay only here» with the **Set it up** link. The step by step
  is in [See the temperature and humidity, and get alerts](recorrido-clima-y-avisos.en.md#5-set-it-up-on-the-master).
  If it says «The last Telegram send failed», tap **Check**.
- **What it watches:** under the list, the lines «Watching: …», «No reading: …» and «Not evaluated: …» say which alerts
  are looking at something, which have nothing to read from and which are configured but cannot be evaluated (with the
  reason). In Settings → Alerts, «Off: …» is added.
- **Repetition:** with **Repeat the same alert every** at 0, an alert goes out once while it stays active; with a
  value, it repeats every that many minutes with «⚠️ Sigue:». If it closes and comes back, it does not go out again
  before that time (with 0, 10 min).
- **A device you unplug on purpose:** in More → Devices, on its card, **Pause alerts** (**1 h**, **8 h**, **24 h** or
  **Until re-enabled**) silences the alerts of that device and its sensors; **Re-enable** brings them back. A pause
  by hours needs the master to have the time.

## 2. What is on by default

**On:**

- Device without signal, after 5 min.
- Sensor without reading, after 10 min.
- Light at night, after 10 min (only with lights on a schedule and a phase with a night).
- High humidity, above 85 % RH for 15 min.
- Deviation from target, for 15 min: 5 °C of temperature, 15 RH points and 500 ppm of CO₂ above target.
- Main and backup that disagree (only on a virtual sensor with «They measure the same air»): 0.6 °C or 5 % RH of
  difference for 15 min.
- A node that restarts more than 3 times per hour.
- Device on almost all day: that yesterday it was on 90 % of the day or more.
- CO₂ guard: cap of 2000 ppm and a rise of 30 ppm/min with the valve closed.
- High temperature (32 °C) and low temperature (15 °C), only on a new installation: one that already existed keeps
  them as they were (at 0 they do not alert).

   ![The Climate sensor buzzer sounds at 5000 ppm or more and stops below 4000; the master cuts the gas above 2000 ppm and releases it below 1900](img/histeresis-alarma-co2.en.svg)
- No setting, whenever what they watch exists: manual for over 12 h, irrigation, fault, air conditioner, duplicate name, lost output
  or sensor, finished phase, discarded reading, command not sent, unsaved history, CO₂ that does not rise and lamps that are still off
  after 10 min of their light hours.

**Off** (at 0; you turn them on in Settings → Alerts):

- Door open.
- Door open that cuts the CO₂ gas.
- The «Fuga de luz» rule comes as a template that is not activated: it does not alert until you complete it and activate it
  ([Using rules](usar-reglas.en.md)).

## 3. Climate

| Alert | What it means and what to do | Setting |
|---|---|---|
| `High temperature: 31 °C in Clima 1 (alerts from 30 °C)`. Closes with `Temperature back to normal` | Some room temperature sensor went past the limit. Look at the room and at the device that lowers it. It closes half a degree inside the limit; meanwhile the text adds «clears below …». | High temperature, alert from (°C): 0 to 50, 0 turns it off |
| `Low temperature: 17 °C in Clima 1 (alerts below 18 °C)`. Closes with `Temperature back to normal` | The same, downwards. | Low temperature, alert below (°C): 0 to 50, 0 turns it off, lower than the high one |
| `Temperature above target: 29 °C in Temperatura (target 25 °C) for 15 min`; also `Temperature below target`, `Humidity above target` and `Dry air relative to target`. They close with `Deviation from target resolved in …` | The reading moved away from the climate's target by more than the margin and did not come back within the sustained time. It only alerts: it changes no output. See whether that climate's device turns on, and its capacity. | Temperature deviation (°C), Humidity deviation (RH points), Sustained deviation, alert after (min); 0 turns that threshold off |
| `High humidity: 88 % (limit 85 %)`. Closes with `Humidity back to normal` | The main humidity (the first humidity climate's) stayed above the limit, whatever the target is. It closes 2 points inside. | High humidity (% RH): 50 to 100, 0 turns it off; the time is that of Sustained deviation |
| `Clima 1 and Clima 2 disagree: 0.8 °C and 6 % RH difference` | Two sensors that measure the same air read differently: one is badly placed, wet or damaged. Compare with another thermometer and check [where each sensor goes](donde-va-cada-sensor.en.md). It does not change which one rules. | Main and backup: temperature difference (0.1 to 5 °C), humidity difference (0.5 to 30 %) and alert after (1 to 240 min); in More → Devices, the virtual sensor with «They measure the same air: warn if they disagree» |
| `Controller Humedad has no valid reading: its outputs were turned off`. Closes with `Controlador Humedad: volvió el dato, retoma el control` | The climate lost its reading and turned its outputs off (a cut shorter than 1 min does not touch them; the CO₂ one turns them off at once). Look for the sensor-without-reading or device-without-signal alert. In Control → Climate it says «No sensor reading: not regulating». | Maximum age of a signal (s): 60 to 600 |
| `Out-of-range reading discarded: clima1/sht3x_44/rh = -2.000000`. Closes with `Reading back in the valid range: …` | The sensor sent an impossible value (for example a negative humidity) and the master ignored it. Check the sensor's cable and power. | No setting |

## 4. CO₂

| Alert | What it means and what to do | Setting |
|---|---|---|
| `CO2 above target: 1400 ppm in CO2 (target 900 ppm) for 15 min` | The CO₂ is more than 500 ppm above target. Only above: below it does not alert. It changes no output. | CO₂ above target (ppm): 0 to 5000, 0 turns it off |
| `CO2 blocked: the reading exceeded 2000 ppm. Unblocks automatically below 1900 ppm.` | The master cut the gas. Ventilate and look at why it rose. It releases by itself when it falls 100 ppm below the cap. | CO2 cap (ppm): 500 to 2000 |
| `CO2 blocked: rising with the valve closed. Close the cylinder tap and check the valve and regulator. Unblocks automatically when it stops rising.` | The CO₂ rises with the valve closed: it is stuck or leaking. Close the cylinder tap first. | Rise with the valve closed (ppm/min): 5 to 500 |
| `CO2 blocked: the CO2 sensor has repeated exactly the same number for 5 min; it may be stuck. Unblocks automatically when the reading changes.` | The sensor is frozen and there is no way to know how much CO₂ there is: it cuts the gas. Check the sensor (cable and power); if it stays the same, replace it. | No setting |
| `CO2 blocked: the CO2 sensor readings jump erratically (wet or damaged?). Unblocks automatically after 10 min of normal readings.` | The sensor gives impossible jumps. Check it (humidity, cable) before letting the gas come back. | No setting |
| `CO2 unblocked: …` (one sentence for each block above) | The block ended and the gas is allowed again. It only informs. | No setting |
| `CO2 is at 380 ppm with the valve pulsing: empty cylinder or closed tap?` | With the lights on and the door closed, there is less CO₂ than outside the valve pulsed in the last 20 min and it is not rising: no gas is coming in. With a new cylinder it closes above 420 ppm. Check the cylinder and the tap; if both are fine, calibrate the sensor. | No setting |
| `CO2 has not risen with the pulses for 1 h: empty cylinder, closed tap, undersized regulator or room leak?` | The gas is sent and the CO₂ does not rise. Check the cylinder, the tap, the regulator and that the room does not leak. | No setting |
| «Door open» that cuts the gas | With the door open or not reporting, the master cuts the gas but sends no alert: you see it on the valve, which says «Won't open: CO2 blocked: the door has been open for N min, so no gas is injected…». | Door open, cut the gas after (min, 0 = never): 0 to 60, 0 turns it off |
| `CO₂ sensor not calibrated: the device's Advanced → Calibrar CO2`, or `The last calibration did not take: the reading did not go to ~400 ppm` | Calibrate outdoors: [Assembling the Climate sensor](armar-el-clima.en.md). | No setting |
| `Less than 400 ppm` or `More than 1500 ppm`, on the CO₂ card in Status | The reading is outside what is expected in a room. It explains itself; if it is always like that, calibrate. | No setting |

## 5. Lights

| Alert | What it means and what to do | Setting |
|---|---|---|
| `Light output on at night for 10 min: Lámparas`, or `Light detected at night for 10 min: Clima 1 reads 340 lx`. Closes with `No more light at night` | During the phase's night, a light reports on or the light sensor reads above «Off with lux». Almost always a forgotten manual or a light leak. It only alerts. | Light at night, alert after (min): 0 to 240, 0 turns it off |
| `Not evaluated: Light at night (no clock)`, `(lights are not on a schedule)` or `(the phase has no night)` | It is configured but cannot be watched: the time is missing, the lights go by sensor or the phase has light 24 h or none. | Lights (the mode); Phases |
| `Lámparas has not turned on for more than 10 min during light hours`. Closes with `Lámparas turned on` | The node says the lamps are off and nobody asked for it. Turn them on from the node's web page; if they do not turn on, check the Power node and its supply. It only alerts. | No setting |
| `Fuga de luz: corté las lámparas` | The «Fuga de luz» rule cut the lamps because the light sensor went past 1000 lx. Look for where light comes in. It only goes out if you completed and activated the rule. | Control → Rules |
| `Lights not responding` | The device reports a state different from the one the master asked for. Check the device and its power. | No setting |
| `Lights unconfirmed` | The master does not know how the lights are. Check that the device has signal. | No setting |
| `Lights in manual` or `Lights off schedule` | The lights differ from what the schedule asks: by hand (go back to automatic) or for another cause (shortcut, rule). | No setting |
| `Lights off by …` | A shortcut has them off; the phrase says which. | Control → Shortcuts |
| `Lights waiting for a reliable clock` or `Lights turn off in …` | The master has no reliable time and cannot follow the schedule. «Lights turn off in …» says how long is left until they go off; the other phrase cannot say yet. It is fixed when the master gets the time back. | No setting |
| `Power cut · Schedule resumes in …` or `Power cut (maintenance) · Tap Resume` | The lamps' power was cut to work in the room. **Resume** goes back to the schedule. | Lights |

## 6. Irrigation

| Alert | What it means and what to do | Setting |
|---|---|---|
| `Sin flujo a mitad de riego (zona 2)` | There was flow and it stopped: the master cut the run. Check the tank, the pump and the hoses. | Irrigation → Installation → Flow rate and flow check → Flow check (s), Minimum flow |
| `La bomba prendió y no hubo flujo (Bomba)`, or `La válvula abrió y no hubo flujo (Zona 2)` | The check passed and the flow signal never arrived. Empty tank, unprimed pump, closed tap or a bad flow sensor. | Flow check (s), from 5 to 120; factory 15 |
| `The valve in zone 2 did not confirm` | The master sent the open command and the node did not confirm in time. Check that the irrigation node has signal. | No setting |
| `Riego cortado (zona 2): el nodo no confirmó la válvula abierta en 120 s`, or `…la bomba apagada en …`, or `…bomba sin válvula abierta (…)` | The irrigation was cut for safety: the node did not answer, or the pump asked for water with no valve open. Check the node's connection and test the zone. | No setting |
| `Venció la espera del apagado de la bomba. Se ordena cerrar la válvula sin confirmación.` | The pump did not confirm it turned off and the master closed the valve anyway. Look at the pump by eye: if it is still on, cut it. | No setting |
| `Se canceló la cola de riego (2 zonas): no se confirmó el cierre de la zona anterior ni el apagado de su bomba.` | The zones that were waiting do not irrigate until the node confirms. Check the node and irrigate again. | No setting |
| `Se canceló la reanudación del riego (zona 2): no se confirmó el apagado de la bomba. La zona sigue en pausa.` | It could not resume. Look at the pump and tap **Resume** in Irrigation → Today, or **Stop irrigation**. | No setting |
| `Irrigation paused for 1 h` | The irrigation has been paused for an hour. **Resume** or **Stop irrigation** in Irrigation → Today. | No setting |
| `The irrigation run marker could not be saved; the run will not start.` | The master could not save the mark that this run started, and does not start it so as not to irrigate twice. You can irrigate by hand from Irrigation → Today. | No setting |
| `El riego perdió su límite: Riego reporta 0 s y el máximo pedido era 120 s` | The irrigation node reports 0 s of maximum time with the valve open and you had asked for more. When the node connects again, the master sends it again; it closes with `El riego recuperó su límite`. | No setting |
| `Interrupted by restart`, on the Irrigation screen, with the zone and the last confirmed stage | The master restarted during an irrigation and does not resume it by itself. Check the zone's state and irrigate again. | No setting |
| `Tanque de riego bajo`, `Riego trabado por tanque vacío` or `Flotantes incoherentes` | The solution tank's floats report it, after 60 s. Refill the tank or check the floats ([Irrigating a zone](recorrido-riego.en.md)). They close with `…: normal de nuevo`. | No setting; each sensor's **Fault** Function, in More → Devices |

## 7. Devices and network

| Alert | What it means and what to do | Setting |
|---|---|---|
| `Clima 1 has no signal`. Closes with `Clima 1 volvió tras 7 min sin señal` | The master has not heard from the device for longer than the configured time. Check its power and the WiFi ([Power and WiFi outages](cortes-de-luz-y-wifi.en.md)). If you unplugged it on purpose: **Pause alerts**. | Device without signal, alert after (min): 1 to 60 |
| `Clima 1 · Temperatura no reading for 12 min`. Closes with `Clima 1 · Temperatura volvió a dar lectura` | The device answers but that sensor sends no value: cable or sensor. It does not go out if the device has no signal. | Sensor without reading, alert after (min): 1 to 120 |
| `Clima 1 se reinició 4 veces en la última hora (último motivo: …). Revisá la alimentación y el cable del nodo; cada reinicio está en su ficha, en Equipos.` | The node drops and starts again: almost always the power supply or the cable. Each restart, with its reason, is on its card. | Node that restarts: alert with more than (per hour): 0 to 60, 0 turns it off |
| `Clima 1 lost its configured sensor: …` or `Potencia lost its assigned output: …` | The device no longer reports a signal or an output you had assigned. **Reassign** opens the device to assign it again. | No setting |
| `orden no enviada: Deshumidificador …` | The master could not send the command to that output. Check that the device has signal. It closes when a command goes out. | No setting |
| `Duplicate name: cp-clima at <new IP>, already at <registered IP>` | Two devices on the network announce the same name. **See the device** opens the one that was already registered; change the name of one of the two. | No setting |
| `Deshumidificador has been in manual mode for over 12 h` | An output was left on or off by hand. Tap **AUTO** in Status. | No setting |
| `Yesterday the dehumidifier was on 94 % of the time: check the device (it may be undersized, have a full tank, a fault or be switched off)` | It goes out once, at the start of the day. Check the tank and that the device is enough. It applies to dehumidifier, humidifier, extractor and heater. | Device on almost all day, alert from (% of the day): 50 to 100, 0 turns it off |
| `Door open for 15 min`. Closes with `Door closed` | The door has been open longer than the time. | Door open, alert after (min): 0 to 240, 0 turns it off |
| The sensor's name, for example `Tanque de riego bajo` | A sensor with the **Fault** Function triggered and stayed that way for 60 s. It closes with `…: normal de nuevo`. | The Function, in More → Devices |
| `The history cannot be saved to the disk; rows in memory: 35` (or `to the SD card`). Closes with `El historial se volvió a guardar` | The master keeps controlling and holds the rows in memory until the disk accepts them; if it restarts before that, they are lost. Close the CSV if you have it open in Excel, and check that the disk is not full or the card loose. | No setting |
| `History rows lost: 1; the SD card did not take them and there was no room in memory` (or `the disk`) | That record is not in the CSV. Control goes on as usual and the alert closes by itself after an hour. Check that the disk is not full or the card loose. | No setting |
| `The master started at 14:32; last record yesterday at 23:10` | The master restarted. It only informs and stays in the history. | No setting |

## 8. Air

These alerts come from the Air conditioner page ([Controlling the air conditioner](recorrido-aire.en.md)). The master
writes them in Spanish.

| Alert | What it means and what to do | Setting |
|---|---|---|
| `Emergencia: el canopy promedió 31 °C en 10 min. Pedí Frío con consigna de 18 °C y le reenvié ON. Revisá que el aire esté prendido y enfriando.` | The canopy reached the emergency temperature and the master asks for cool at the equipment's minimum setpoint. Check that the air conditioner is on and cooling. | Air conditioner → Control settings → Safety → Emergency when the canopy reaches (°C), Over the last (min) |
| `Alarma de temperatura: el canopy promedia 33 °C. Revisá el aire ya: que esté prendido, en frío y que el equipo enfríe.` | The canopy went past the alarm. Go to the room. | Alarm when it reaches (°C) |
| `The air conditioner is at its minimum, 20 °C, and the canopy is still at 22,7 °C; target 22 °C` | In Dynamic, the setpoint is already at its minimum and the canopy did not drop in about 90 min. The master cannot lower it further: the minimum is changed in Air. | Minimum setpoint (°C) |
| `El aire está enfriando pero no le da la potencia`, `El aire no está enfriando: revisá que reciba la señal (prendido, en Frío, LED)` or `El aire no logra bajar la temperatura. Puede que no reciba la señal (…) o que no le dé la potencia` | In Dynamic, the canopy did not drop in about 90 min even though the master lowered the setpoint by 3 °C or more. The first says the equipment cools but is not enough; the second, that it is not cooling; the third is when it cannot be known (without the grille probe, or with an in-between difference). | No setting |
| `Sin dato del canopy: el aire quedó en 24 °C`, or `…el nodo no informó la consigna` | There is no canopy temperature and the air conditioner stays at the last setpoint. Check the sensors. | Air conditioner → Control settings → Canopy sensors |
| `El aire no obedece: el equipo perdió el protocolo «…» (pasa si se corta la luz poco después de configurarlo). Abrí Aire, tocá «Cambiar protocolo» y repetí la prueba.`, or `…tiene otro protocolo o tipo que el confirmado…` | After 2 min, the master sees that the node does not have the protocol you confirmed. On the Air conditioner page, **Change protocol**, choose it again and repeat the test. | No setting |
| `El aire quedó sin control: el equipo no informa su protocolo hace 10 min. Revisá su WiFi y reinicialo.` | The node responds, but the master did not receive its protocol or its type. Until it does, the master sends no setpoint. Check the node's WiFi signal and restart it. | No setting |
| `Hay 2 salidas con rol Aire y el master maneja una sola («…»). Quedan sin control: «…». Sacales el rol Aire en Equipos.` | More than one device has the Air Function; the master drives one. Take that Function off the others in More → Devices. | No setting |
| `Lectura del canopy apartada de los demás puntos: Clima 3` | With three or more canopy sensors, one reads very differently from the others and is left out of the average. Check that sensor. | Air conditioner → Control settings → Canopy sensors |

The texts on the Air conditioner page, under «Now», are in
[How do I control the air conditioner in my room? §8](recorrido-aire.en.md#8-if-it-does-not-work).

## 9. Configuration

| Alert | What it means and what to do | Setting |
|---|---|---|
| `La fase Floración terminó su duración y no tiene fase siguiente` | The plan ran out of phases: it stays on the last one. In Phases, choose the **Following phase** or lengthen the duration. | More → Crop → Phases |

## 10. If it does not arrive or arrives too much

- **None arrives by Telegram.** Check «No Telegram…» in Status and the send state in Settings → Alerts; the step by
  step is in [See the temperature and humidity, and get alerts](recorrido-clima-y-avisos.en.md#7-if-it-does-not-work).
- **The same one keeps arriving.** With **Repeat the same alert every** at 0 it goes out once while it stays active; a
  higher value repeats it with «⚠️ Sigue:».
- **One you do not want arrives.** Set its setting to 0, or **Pause alerts** on the device.
- **One you expected does not arrive.** Look at «Off» and «Not evaluated» in Settings → Alerts: they say whether it is off or
  why it cannot be watched.

## Keep reading

- [How do I see the temperature and humidity, and get alerts?](recorrido-clima-y-avisos.en.md).
- [Using rules](usar-reglas.en.md), for an alert of your own.
- [13 · The master's web app, first steps](../aprender/13-web-del-master.en.md).
- [All the guides](README.en.md).
