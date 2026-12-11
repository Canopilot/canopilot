[Español](13-web-del-master.md) · **English**

# 13 · The master's web app, first steps

Before that, [Assembling the master](../guias/armar-el-master.en.md). You can still follow this without hardware: the site's home page runs this same web app on a simulated room ([README › Try it without hardware](../README.en.md#try-it-without-hardware)).

## What it's for in Canopilot

- **Everything is set up here, from your phone and without recompiling:** phases, controllers, rules and alerts ([SISTEMA §3](../docs/SISTEMA.en.md#3-principles-that-break-ties)).
- **A node you have just flashed does nothing until you onboard it.** It shows as **New**. The master reads it, but does not send it commands ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).
- **Alerts reach you on Telegram,** if you set it up ([SISTEMA §5.10](../docs/SISTEMA.en.md#510-alerts)).

## Core theory

**Where it is.** With the PC master, at `http://<master-ip>:8080`, from your phone or any PC on your network ([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)). On a phone, at the bottom there is a bar: **Status**, **Control**, **Charts** and **More**. Under **More** are Irrigation, Camera, Phases, Lights, Air conditioner, Devices and Settings; Rules and Shortcuts are tabs of **Control**. On a computer there is no **More** button: everything is in the left-hand column.

**Status** is the room's front page: the phase, each reading with its target, the outputs and what is driving each one, the shortcuts such as «Estoy en la sala» (I'm in the room), and the active alerts.

**Devices** (More → Devices) has one card per device. The master finds the nodes on your network by itself. With Devices empty it says «Connect your node; it will show up here» and looks again on its own while the screen is open. If one does not show up, add it by IP in **Add device** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)).

**Add** is telling the master what each thing is: the device's name, what kind it is, and the name and the **role** of each entity ([PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).

**The role** (rol) says what each output is for: dehumidifier, exhaust fan, light, CO₂ valve, pump, irrigation zone. With that, the master knows which controller or rule uses it. Several outputs with the same role switch on together. An output with no role is run by a rule or by your hand ([Power node](../Nodos/Potencia/README.en.md#configurable-outputs)). The web shows only what exists: without a CO₂ sensor, there is no CO₂ controller ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).

**By hand** (manual). Switching something on or off from the web overrides rules and controllers. With no duration, it stays that way until you set it back to automatic ([SISTEMA §5.11](../docs/SISTEMA.en.md#511-the-masters-web-interface)).

**Alerts**. From the factory, a device with no signal alerts after 5 minutes, and a sensor with no reading and a light left on at night after 10. The high and low temperature alerts start at 0, which means «no alert» ([SISTEMA §5.10](../docs/SISTEMA.en.md#510-alerts)). Set them in **Settings** → **Alerts**. That is also where you set up Telegram: paste the bot token (@BotFather gives it to you: [Telegram](https://core.telegram.org/bots/tutorial#obtain-your-bot-token)), send the bot any message, tap **Find the chat** and pick yours; a test alert goes out. The master finds the conversation for you ([Telegram](https://core.telegram.org/bots/api#getupdates)), and if something fails (the token copied wrong, nobody has written to it yet, a webhook) it tells you what to do. The token is not shown and does not go to the log.

**Password**. On a new installation, the user is `admin` and the password is `canopilot`, already active. Change it
under **Settings** → **Access**. Use the web UI on your network and use a VPN for remote access
([README › Security](../README.en.md#safety)).

## Practice: walk through the simulated room

**You need:** a phone or a PC, with the site's home page open at «La web del master · simulada» (the master's web app · simulated). Tap **Tap to try it**. Nothing you do is saved.

**You do:**

1. On **Status**, note the phase, the CO₂, and whether it says «On target». Also note which outputs are on.
2. In **More** → **Devices**, open the Power node card and see which outputs it has.
3. Switch on by hand an output that is off, with a few minutes of duration. Go back to **Status**.
4. Set that output back to automatic.

**You should see:**

- **Step 1:** each reading shows its target and whether it is on target.
- **Step 2:** each output with the name of what it drives: air, CO₂, dehumidifier, lights.
- **Step 3:** the output on, marked as manual, with the duration you set.
- **Step 4:** it goes back to what the controller decides. If the controller had it off, it turns off.

With your first real node, onboarding follows that node's guide; for example, [Assembling the Climate sensor, stage 7](../guias/armar-el-clima.en.md#stage-7--onboarding-in-canopilot).

## Common mistakes

- **Waiting for a New node to obey.** It takes no commands until you onboard it.
- **Leaving something on manual with no duration.** It stays that way until you set it back to automatic. Status shows you what is on manual.
- **Two outputs with the same role, expecting them to take turns.** They switch on together.
- **Looking for a controller without its sensor.** The web does not offer it: first the sensor, onboarded.
- **Leaving the temperature alerts at 0.** They will not alert you.
- **Not testing Telegram.** The alert that does not arrive is found out on the day you needed it.
- **Opening the web to the internet.** It is not encrypted. To connect from outside, use a VPN.
- **Mistyping the password when you change the master's WiFi.** It is not lost: the master brings up its own rescue network so you can fix it ([SISTEMA §5.11](../docs/SISTEMA.en.md#511-the-masters-web-interface)).
- **Thinking it will alert you if it goes down.** The master cannot alert about its own outage. With the master on a PC, a check from outside alerts you, if you set it up ([master README](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)).

## Where to go next

- [PUESTA-EN-MARCHA §3 and §4](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices): onboarding each node and the first checks.
- [SISTEMA §5](../docs/SISTEMA.en.md#5-how-it-behaves): phases, controllers, rules and alerts, in detail.
- [ATAJOS](../docs/ATAJOS.en.md): shortcuts such as «Estoy en la sala» (I'm in the room) and «Fumigar» (spray).
- [Assembling the master](../guias/armar-el-master.en.md).
- [All lessons](README.en.md).
