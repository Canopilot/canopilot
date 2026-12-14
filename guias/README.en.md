[Español](README.md) · **English**

# Practical guides

What you need to build an installation: tools, shopping, building each box, mounting, and safety. Each guide links to the docs and to the [lessons](../aprender/README.en.md) that explain the why. The technical words are in the
[Glossary](../aprender/glosario.en.md).

**First time:** [Installing Canopilot](instalar.en.md); then the walkthrough for what you want to achieve.
**Something does not work:** [Alerts: what each one means and what to do](avisos.en.md) and [12 · Troubleshooting](../aprender/12-diagnosticar.en.md).

Before wiring anything at 220 V or connecting the gas cylinder: [00 · Safety](../aprender/00-seguridad.en.md).

## What do you want to achieve?

Each walkthrough answers a question: what you need, trying it in the simulator before buying, building it, setting it
up on the master and checking that it works. The first one is the main path: the master, a Climate sensor and its readings in
Status.

| Walkthrough | What you will achieve |
|---|---|
| [How do I see the temperature and humidity, and get alerts?](recorrido-clima-y-avisos.en.md) | the master, a Climate sensor and Telegram |
| [How do I control the humidity of my room?](recorrido-humedad.en.md) | the first output and the first target: the dehumidifier |
| [How do I build the crop plan by phases?](recorrido-fases.en.md) | the light schedule and the targets of each phase |
| [How do I control the temperature?](recorrido-temperatura.en.md) | heater and exhaust fan, with the phase temperature |
| [How do I irrigate a zone?](recorrido-riego.en.md) | the pump and one valve per zone |
| [How do I run the lights?](recorrido-luces.en.md) | the phase schedule and the DIM |
| [How do I add CO₂ to my room?](recorrido-co2.en.md) | the Climate sensor, the solenoid valve and the cylinder, and the recommended alarm |
| [How do I control the air conditioner in my room?](recorrido-aire.en.md) | the Air node, which sends it the setpoint over IR |
| [How do I see the room with a camera?](recorrido-camara.en.md) | photos on demand and on a schedule |
| [How do I set up a rule?](usar-reglas.en.md) | When, If and Do, and how to test it on the master |
| [How do I stop the outputs when I enter the room?](usar-atajos.en.md) | the I'm in the room and Fumigate shortcuts |
| [Reading the charts and tuning the control](leer-graficos-y-afinar.en.md) | what the curves show and what to adjust with it |
| [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md) | node backup and the master's return |

### For the first room, in this order

Each walkthrough uses what you built in the previous ones.

1. [Temperature, humidity and alerts](recorrido-clima-y-avisos.en.md): the master, the first Climate sensor and
   Telegram. Everything that follows uses them.
2. [Humidity](recorrido-humedad.en.md): adds the Power node and its first output, which it regulates with the Climate
   sensor's readings.
3. [Phase plan](recorrido-fases.en.md): the light schedule and the targets the next walkthroughs take.
4. [Temperature](recorrido-temperatura.en.md): more outputs on the same Power node, with the phase target. If the room
   has an air conditioner, [Air](recorrido-aire.en.md): its node, with the same Climate sensor.
5. [Lights](recorrido-luces.en.md): the lamps on the Power node, with the phase schedule.
6. [Irrigation](recorrido-riego.en.md): a separate node; of the above it only uses the master.
7. [CO₂](recorrido-co2.en.md): a CO₂ sensor on the Climate sensor and the valve on the Power node; it injects with the
   lights on. Before the cylinder: [15 · Gas cylinder, regulator and flow rate](../aprender/15-garrafa-regulador-caudal.en.md)
   and [the independent CO₂ alarm](alarma-co2.en.md), recommended to build first: it is the only thing that cuts the
   valve if the software fails or the relay sticks.
8. [Rules](usar-reglas.en.md) and [shortcuts](usar-atajos.en.md): on top of the outputs you already have.
9. [Reading the charts and tuning the control](leer-graficos-y-afinar.en.md): with a few days of data.

The [Camera](recorrido-camara.en.md) goes whenever you want, with the master on a PC or a Raspberry Pi.

## The guides by topic

### Before you start

| Guide | What it is for |
|---|---|
| [Installing Canopilot](instalar.en.md) | from buying the parts to the room: the big steps and their detail |
| [What Canopilot does not do](que-no-hace.en.md) | its limits, before you buy |

### Buying

| Guide | What it is for |
|---|---|
| [What to buy and what to avoid](que-comprar.en.md) | boards, sensors, relays, power supplies, and what is not worth buying |
| [Minimal tools](herramientas.en.md) | what you need on the bench to build and test |
| [What to ask the electrician for](que-pedirle-al-electricista.en.md) | what you ask for, what you show them and what they must measure on the Power and Irrigation nodes |
| [WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md) | add a humidifier or a fan without an electrician: what to plug in and what happens if the master goes down |

### Building

| Guide | What it is for |
|---|---|
| [Assembling the master](armar-el-master.en.md) | the PC, the Raspberry Pi or the ESP32-S3 that decides for the room, by stage with its test |
| [Assembling the Climate sensor](armar-el-clima.en.md) | the Climate sensor: materials, the tube, stages with their test and check photos |
| [Assembling the control panel](armar-el-tablero.en.md) | the Power node's box: materials, layout, stages with their test, and check photos |
| [Assembling the Irrigation node](armar-el-riego.en.md) | relays, floats, loads and the plumbing, by stage |
| [Assembling the Air node](armar-el-aire.en.md) | the node that sends the setpoint to the air conditioner over IR, like a remote control |
| [Assembling the Camera node](armar-la-camara.en.md) | the board, the power supply and the height |
| [Where each sensor goes](donde-va-cada-sensor.en.md) | where to place Climate sensor, CO₂, door, irrigation, and camera |
| [Mounting in a humid room](montaje-sala-humeda.en.md) | boxes, cable glands, condensation, and varnish |
| [The independent CO₂ alarm](alarma-co2.en.md) | why it is recommended, what it must meet, and how to wire it |

The door input: where it goes, in [Where each sensor goes](donde-va-cada-sensor.en.md#door); how to wire it, in
[Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch). The signal alone does not trigger a
shortcut or cut CO₂: configure that separately.

### Commissioning

| Guide | What it is for |
|---|---|
| [Commissioning checklist (to print)](checklist-puesta-en-marcha.en.md) | to print and tick off at the bench |

### Using

| Guide | What it is for |
|---|---|
| [Using the master, screen by screen](usar-el-master.en.md) | Status, Phases, Charts, Tasks, Devices and Settings: what each one is for and how to use it |
| [Alerts: what each one means and what to do](avisos.en.md) | every master alert, its cause and what to check, by topic: [Climate](avisos.en.md#3-climate), [CO₂](avisos.en.md#4-co₂), [Lights](avisos.en.md#5-lights), [Irrigation](avisos.en.md#6-irrigation), [Devices and network](avisos.en.md#7-devices-and-network), [Air](avisos.en.md#8-air) |

### Maintaining

| Guide | What it is for |
|---|---|
| [Maintaining the master](mantener-el-master.en.md) | [forgotten password](mantener-el-master.en.md#i-forgot-the-password), [update](mantener-el-master.en.md#update-the-master), [move to another PC](mantener-el-master.en.md#move-the-master-to-another-pc), [uninstall](mantener-el-master.en.md#uninstall-the-master), [restore a backup](mantener-el-master.en.md#restore-a-backup), [change the WiFi](mantener-el-master.en.md#i-changed-the-router-or-the-wifi-password) and [replace a node](mantener-el-master.en.md#replace-a-node-that-broke) |
| [Getting in from outside home](entrar-desde-afuera.en.md) | the master's web from your phone, away from home, with Tailscale |
| [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md) | node backup and the master's return |
