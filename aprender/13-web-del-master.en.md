[Español](13-web-del-master.md) · **English**

# 13 · The master's web app, first steps

You do not need hardware: the site's home page runs this same web app on a simulated room
([README › Try it without hardware](../README.en.md#try-it-without-hardware)). To have your own, [Assembling the master](../guias/armar-el-master.en.md).

## What it's for in Canopilot

- **Everything is set up here, from your phone and without recompiling:** phases, climates, rules and alerts
  ([SISTEMA §3](../docs/SISTEMA.en.md#3-principles-that-break-ties)).
- **A freshly flashed node does nothing until you onboard it.** It shows up as **New**: the master reads it, but does
  not send it commands ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).

What you do on each screen, step by step: [Using the master, screen by screen](../guias/usar-el-master.en.md). What
each alert means: [Alerts](../guias/avisos.en.md).

## Core theory

**Where it is.** At `http://<master-ip>:8080/cp/`, from your phone or any PC on your network
([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)). The first login and changing the password:
[Building the master › Stage C](../guias/armar-el-master.en.md#stage-c--settings-and-backup).

**Devices** (More → Devices) has one card per device. The master finds the nodes on your network by itself. With Devices empty it says «Connect your device; it will show up here.» and looks again on its own while the screen is open. If one does not show up, add it by IP in **Add device** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)).

**Add** is telling the master what each thing is: the device's name, what kind it is, and the name and the **Function** of each entity ([PUESTA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).

**The Function** says what each output is for: dehumidifier, exhaust fan, light, CO₂ valve, pump, irrigation zone. With that, the master knows which climate or rule uses it. Several outputs with the same Function switch on together. An output with no Function is run by a rule or by your hand ([Power node](../Nodos/Potencia/README.en.md#configurable-outputs)). The web shows only what exists: without a CO₂ sensor, there is no CO₂ climate ([SISTEMA §5.1](../docs/SISTEMA.en.md#51-adding-a-device)).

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

- **Expecting a New node to obey.** It gets no commands until you onboard it.
- **Two outputs with the same Function, expecting them to take turns.** They switch on together.
- **Looking for a climate without its sensor.** The web app does not offer it: first the sensor, onboarded.
- **Not testing Telegram.** The alert that never arrives is discovered on the day you needed it
  ([How do I see the temperature and humidity, and get alerts?](../guias/recorrido-clima-y-avisos.en.md#5-set-it-up-on-the-master)).
- **Opening the web app to the internet.** It is not encrypted. To get in from outside, use a VPN
  ([Getting in from outside](../guias/entrar-desde-afuera.en.md)).
- **Thinking it will alert you if it goes down.** The master cannot alert about its own outage. With the master on a PC, a check from outside alerts you, if you set it up ([master README](../recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)).

## Where to go next

- [PUESTA-EN-MARCHA §3 and §4](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices): onboarding each node and the first checks.
- [SISTEMA §5](../docs/SISTEMA.en.md#5-how-it-behaves): phases, climates, rules and alerts, in detail.
- [ATAJOS](../docs/ATAJOS.en.md): «I'm in the room» and «Fumigate».
- [All lessons](README.en.md).
