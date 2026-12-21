[Español](recorrido-aire.md) · **English**

# How do I control the air conditioner in my room?

A walkthrough from start to finish: what you need, building it, adding it to the master, choosing how it drives the air
conditioner and checking that it works. The example numbers are for learning how to use it, not a growing recommendation.

The Air node sends the setpoint to the air conditioner by infrared, like a remote control. It does not open the unit,
it carries no 220 V or relays, and it does not know whether the air conditioner is on: what it shows is the last thing
it sent.

## 1. What you will achieve

The master keeps the room temperature by moving the air conditioner's setpoint on its own, and warns you if the air
conditioner is not enough.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: a Windows PC or a Raspberry Pi that is always on, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | Climate sensor: an ESP32-WROOM-32 devkit and a climate sensor (SHT3x or SHT4x), in its PVC tube with the 5 V fan: it is the canopy temperature the master reads | [Boards](que-comprar.en.md#boards), [Climate sensors](que-comprar.en.md#climate-sensors) |
| 1 | Air node: an ESP32-WROOM-32 devkit | [Boards](que-comprar.en.md#boards) |
| 1 | A 940 nm IR LED and an NPN transistor, for example 2N2222 | [IR LED and transistor](que-comprar.en.md#ir-led-940-nm-and-npn-transistor) |
| 3 | ¼ W resistors: 100 Ω, 1 kΩ and 10 kΩ | [IR LED and transistor](que-comprar.en.md#ir-led-940-nm-and-npn-transistor) |
| 1 | An air conditioner with an infrared remote control (the one you already have) | — |

**Easy to forget**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | USB cable and 5 V USB power supply for the Air node: the LED takes its 5 V from there | [Assembling the Air node](armar-el-aire.en.md#1-parts-list) |
| 1 | For the Climate sensor: a 5 V, 2-3 A supply, adjustable to 5.1-5.2 V, a 1000 µF capacitor rated 10 V or more and two-pole copper cable of 0.5 mm² | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors, only if the supply feeds several nodes | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Dupont cables and a breadboard to test; to make it permanent, perfboard or a screw terminal shield | [Assembling the Air node](armar-el-aire.en.md#1-parts-list) |
| — | Tape or a bracket to hold the LED in front of the air conditioner's receiver, without covering its vents | [Assembling the Air node](armar-el-aire.en.md#2-where-to-aim-the-led-no-tube) |

**Optional:** a DS18B20 with its 4.7 kΩ resistor on the outlet grille, so the master can tell an air conditioner that
cools but is not enough from one that is not receiving the signal ([Outlet sensor](que-comprar.en.md#outlet-sensor-ds18b20-optional)).

**You may already have:** the PC, the WiFi router, the phone and the multimeter.

## 3. Try it before buying

The [site simulator](../web/index.html) has no air conditioner set up: the Air conditioner page only shows the first
step, «Connect an air conditioner». Before buying, check that your air conditioner has an infrared receiver for its
remote and that you can put the LED 1-3 cm from it.

## 4. Build it

- The master: [Assembling the master](armar-el-master.en.md).
- The Climate sensor: [Assembling the Climate sensor](armar-el-clima.en.md) and [Where each sensor goes](donde-va-cada-sensor.en.md).
- The Air node: [Assembling the Air node](armar-el-aire.en.md). Each stage ends with a test you measure; the LED one is
  done with the multimeter and the phone camera.
- Flash the Climate sensor and the Air node, each from its card on the website ([Installing §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).

## 5. Add it to the master

1. In More → Devices, the Air node shows up as **New** (`cp-aire`). Open its card.
2. On its card, onboard it with [PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#alta-potencia-riego): on its output choose «Air» in **Function**. Without that function, the Air conditioner page drives nothing. If another device (an
   ESPHome `climate/` or the `IRHVAC` of an IR Tasmota) also has the Air function, the node wins and an alert
   names the one left without control.
3. In More → Crop → Air conditioner, **Equipment** card, tap **Set up equipment** (or **Change protocol** if there is
   already one). The assistant opens (the detail of the search is in [Air node › Protocol](../Nodos/Aire/README.en.md#protocol)):
   - **Equipment type:** **Cool only**, or **Cool and heat** if your air conditioner also heats. Only with «Cool and heat» does Heat appear.
   - Choose the protocol, the language the remote speaks to the air conditioner. Three ways:
     - **I know it:** type the brand in «Search brands or protocols» and tap the protocol in the list.
     - **Search:** aim the LED at the receiver, tap **Start the search** and watch the air conditioner: it tries one
       protocol every 8 s (all 82 take about 11 min). When it reacts,
       tap **That one!** and choose among the candidates left (the last one tried and the one before). **Cancel**
       stops the search without choosing.
     - **Test:** with a protocol chosen, test it with **Turn on**, **Turn off**, **Minimum** and **Maximum** (and **Heat**
       with «Cool and heat»). Look at the air conditioner's display and at the temperature to see that it turns on,
       turns off and changes: a beep is not enough. Respect the compressor pauses the manufacturer indicates.
   - Wait 3 min after the last test **Turn off**: on saving, the master turns the air conditioner on in cool mode, and
     this protects the compressor. Tick **The air conditioner responded to the test** (it cannot be ticked until you have
     tested) and tap **Save**. It says «Equipment saved».
   - If none responds, check the LED's power, orientation and wiring ([Assembling the Air node](armar-el-aire.en.md)).
4. An air conditioner already driven by an ESPHome `climate/` or an IR Tasmota (`IRHVAC`) does not use the assistant and
   its state is assumed; on the `IRHVAC`, choose its brand on the Air conditioner page.

## 6. Choose how it drives it

In More → Crop → Air conditioner, on the **Now** card, choose the **Mode** and tap **Apply changes**. The factory
default is Manual.

| Mode | What it does | What you fill in |
|---|---|---|
| **Manual** | You ask for the temperature, the mode and the fan; the master does not move them. | **Requested temperature (°C)**, **Equipment mode**, **Fan speed** |
| **Fixed** | Asks for a fixed setpoint according to the lights, without looking at the room: even if the room is cold, it keeps asking for it. | **Lights on (°C)** and **Lights off (°C)** |
| **Dynamic** | Moves the setpoint so the canopy temperature ends up at the phase target, by day or by night. | The temperature targets of each phase, in More → Crop → Phases |

In **Dynamic**, the master checks every 30 min: it takes the average of the last 15 min, not counting the open door, and if
it is more than 0.4 °C from the target it moves the setpoint 1 or 2 °C, between 20 and 27 °C. When changing from day to
night (or back), the setpoint jumps at once to the one that worked best in that period, if it has learned one. It never turns the air conditioner off.

In all three modes, the master resends ON every 30 min, because the air conditioner starts in automatic at 24 °C when
the power comes back.

**Control settings** (collapsible) changes the above and the safety:

- **How it adjusts** (Dynamic only): **Margin ± (°C)**, **Check every (min)**, **Average over the last (min)**,
  **Minimum setpoint (°C)**, **Maximum setpoint (°C)**. **Protect the VPD** is off by default: near the target
  (**Healthy band ± (°C)**, 1), the master does not raise the setpoint when the VPD is low and the dehumidifier is at
  its limit, nor lower it when the VPD is high and the dehumidifier is off. It needs a climate that controls the VPD and
  an output with the Dehumidifier function.
- **Safety:** **Emergency when the canopy reaches (°C)** (30), **Over the last (min)** (10) and **Alarm when it reaches
  (°C)** (32). In an emergency, the master requests Cool at the equipment's minimum setpoint and resends ON; when it falls
  half a degree below the limit it resumes: the fixed one, the manual one from before or, in Dynamic, the previous one
  minus 1 °C. The emergency and the alarm alert you by Telegram ([Alerts › Air](avisos.en.md#8-air)).
- **Canopy sensors:** with none ticked, it uses the Climate sensors.

**Force off**, at the bottom of the page, turns the air conditioner off and the master stops sending it commands, even
in an emergency. **Resume control** releases it.

## 7. Check that it works

1. In **Manual**, choose **Equipment mode** Cool and a **Requested temperature (°C)** that the air conditioner accepts,
   and tap **Apply changes**. It says «Settings requested from the node» and the air conditioner turns on in cool with
   that temperature; you see it on its display. If it does not turn on within a minute, see §8.
2. Switch to **Dynamic** and tap **Apply changes**. On **Now**, **Canopy** shows the canopy temperature and its target,
   and next to it the label **Requested setpoint** with its value. If it says «Calculated setpoint, not sent», the
   master is not sending it: the text below says why.
3. Let it run for a few hours. With the room off target, the setpoint changes by 1 or 2 °C, at most every
   **Check every** minutes.

## 8. If it does not work

- **«The protocol needs confirmation. Complete the setup assistant.»** Open the assistant from §5 and save a tested equipment.
- **«There is no air conditioner to drive…»** The node's output lacks the Air function: §5, step 2.
- **«The air conditioner is not answering…»** The master cannot reach the node (weak signal or hung): check its power and the WiFi. It sends nothing until it comes back; if it does not come back on its own, restart the node.
- **The air conditioner reacts to nothing.** Repeat the LED test with the phone camera
  ([Assembling the Air node › Stage 2](armar-el-aire.en.md#stage-2--the-led-and-transistor)); then the LED position.
- **You turned it off and it does not turn on at once.** The master protects the compressor and holds the ON up to 3 min
  from the last turn-off; the **Compressor protection** tick is on the output, in More → Devices.
- **The original remote changed something.** The Air node does not know: it sends the last thing the master asked
  for. Apply again.
- **An alert.** The Air ones, with their text and what to do, are in [Alerts › Air](avisos.en.md#8-air).

## Keep reading

- [How do I run the lights?](recorrido-luces.en.md).
- [Air node](../Nodos/Aire/README.en.md).
- [Using the master, screen by screen](usar-el-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
