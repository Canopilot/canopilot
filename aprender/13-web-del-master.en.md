[Español](13-web-del-master.md) · **English**

# 13 · The master's web app, first steps

You do not need hardware: the site's home page runs this same web app on a simulated room
([README › Try it without hardware](../README.en.md#try-it-without-hardware)). To have your own, [Assembling the master](../guias/armar-el-master.en.md).

## What it's for in Canopilot

- **Everything is set up here, from your phone and without recompiling:** phases, climates, rules and alerts ([SISTEMA §3](../docs/SISTEMA.en.md#3-principles-that-break-ties)).
- **A node you have just flashed does nothing until you onboard it.** It shows as **New**. The master reads it, but does not send it commands ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).
- **Alerts reach you on Telegram,** if you set it up ([SISTEMA §5.10](../docs/SISTEMA.en.md#510-alerts)).

## Core theory

**Where it is.** With the PC master, at `http://<master-ip>:8080`, from your phone or any PC on your network ([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)).

**Where each screen is.** On a phone, at the bottom there is a bar: **Status**, **Control**, **Charts** and **More**. On
a computer there is no **More** button: everything is in the left-hand column.

- **Control** has four tabs: **Climate** (the temperature, humidity and CO₂ targets, and which device meets them),
  **Rules**, **Shortcuts** and **Tasks**.
- **More** opens Irrigation, Camera (only if you have one), Phases, Lights, Air conditioner, Devices and Settings.
- **Irrigation** has three tabs: **Today**, **Programs** and **Installation**.

What you do on each screen, step by step: [Using the master, screen by screen](../guias/usar-el-master.en.md).

**Status** is the room's front page: the phase, each reading with its target, the outputs and what is driving each one, the shortcuts such as «I'm in the room», and the active alerts.

**Devices** (More → Devices) has one card per device. The master finds the nodes on your network by itself. With Devices empty it says «Connect your device; it will show up here.» and looks again on its own while the screen is open. If one does not show up, add it by IP in **Add device** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)).

**Add** is telling the master what each thing is: the device's name, what kind it is, and the name and the **role** of each entity ([PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).

**The role** (rol) says what each output is for: dehumidifier, exhaust fan, light, CO₂ valve, pump, irrigation zone. With that, the master knows which climate or rule uses it. Several outputs with the same role switch on together. An output with no role is run by a rule or by your hand ([Power node](../Nodos/Potencia/README.en.md#configurable-outputs)). The web shows only what exists: without a CO₂ sensor, there is no CO₂ climate ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).

**By hand** (manual). In Status, each output has **ON**, **AUTO** and **OFF**. ON or OFF overrides rules and climates,
and starts with no expiry: it stays that way until you tap **AUTO**. To have it go back on its own, enter the minutes
in **Change duration**. If something stays on manual for more than 12 h, it alerts you ([SISTEMA §5.11](../docs/SISTEMA.en.md#511-the-masters-web-interface)).

**Alerts**. From the factory these already alert, among others: a device with no signal after 5 minutes; a sensor
with no reading and a light left on at night after 10; humidity above 85 %; and temperature, humidity or CO₂ off
target for 15 minutes. The high and low temperature alerts start at 0, which means «no alert»
([SISTEMA §5.10](../docs/SISTEMA.en.md#510-alerts)). The full list and what to do with each one: [Alerts](../guias/avisos.en.md).
Set them in **Settings** → **Alerts**. That is also where you set up Telegram: paste the bot token (@BotFather gives it to you: [Telegram](https://core.telegram.org/bots/tutorial#obtain-your-bot-token)), send the bot any message, tap **Find the chat** and pick yours; a test alert goes out. The master finds the conversation for you ([Telegram](https://core.telegram.org/bots/api#getupdates)), and if something fails (the token copied wrong, nobody has written to it yet, a webhook) it tells you what to do. The token is not shown and does not go to the log.

**Password**. On a new installation, the user is `admin` and the password is `canopilot`, already active. Change it
under **Settings** → **Access**. Use the web UI on your network and use a VPN for remote access
([README › Security](../README.en.md#safety)).

## Practice: walk through the simulated room

**You need:** a phone or a PC, with the site's home page open at «La web del master · simulada» (the master's web app · simulated). Tap **Tap to try it**. Nothing you do is saved.

**You do:**

1. On **Status**, note the phase, the CO₂, and whether it says «On target». Also note which outputs are on.
2. In **More** → **Devices**, open the Power node card and see which outputs it has.
3. Go back to **Status**. In **Outputs**, pick one that is off and tap **ON**. Then open **Change duration**, untick
   **No expiry**, enter 5 in **Minutes** and tap **ON** again.
4. Tap **AUTO** on that output.

**You should see:**

- **Step 1:** each reading shows its target and whether it is on target.
- **Step 2:** each output with the name of what it drives: air, CO₂, dehumidifier, lights.
- **Step 3:** the output on, first with «Manual · no expiry» and, with the minutes, «Manual · … left» with the
  countdown.
- **Step 4:** it goes back to what the climate decides. If the climate had it off, it turns off.

With your first real node, onboarding follows that node's guide; for example, [Assembling the Climate sensor, stage 7](../guias/armar-el-clima.en.md#stage-7--onboarding-in-canopilot).

## Common mistakes

- **Waiting for a New node to obey.** It takes no commands until you onboard it.
- **Forgetting something on manual.** A manual ON or OFF does not expire on its own: it stays until **AUTO**. Status
  marks it «Manual · no expiry» and at 12 h the alert «… has been in manual mode for over 12 h» goes out.
- **Two outputs with the same role, expecting them to take turns.** They switch on together.
- **Looking for a climate without its sensor.** The web does not offer it: first the sensor, onboarded.
- **Leaving the temperature alerts at 0.** They will not alert you.
- **Not testing Telegram.** The alert that does not arrive is found out on the day you needed it.
- **Opening the web to the internet.** It is not encrypted. To connect from outside, use a VPN.
- **Mistyping the password when you change the master's WiFi.** It is not lost: the master brings up its own rescue
  network, «cp-master rescate», so you can fix it ([SISTEMA §5.11](../docs/SISTEMA.en.md#511-the-masters-web-interface)).
  The **Master WiFi** card only exists with the master on an ESP32-S3; on a PC or a Raspberry Pi, the network is the
  computer's own.
- **Thinking it will alert you if it goes down.** The master cannot alert about its own outage. With the master on a PC, a check from outside alerts you, if you set it up ([master README](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)).

## Where to go next

- [PUESTA-EN-MARCHA §3 and §4](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices): onboarding each node and the first checks.
- [Using the master, screen by screen](../guias/usar-el-master.en.md): Phases, Charts, Tasks, Devices and Settings.
- [Alerts](../guias/avisos.en.md): what each one means and what to do.
- [SISTEMA §5](../docs/SISTEMA.en.md#5-how-it-behaves): phases, climates, rules and alerts, in detail.
- [ATAJOS](../docs/ATAJOS.en.md): «I'm in the room» and «Fumigate».
- [Assembling the master](../guias/armar-el-master.en.md).
- [All lessons](README.en.md).
