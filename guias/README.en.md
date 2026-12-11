[Español](README.md) · **English**

# Practical guides

What you need to build an installation: tools, shopping, building each box, mounting, and safety. Each guide links to the docs and to the [lessons](../aprender/README.en.md) that explain the why.

## What do you want to achieve?

Each walkthrough answers a question: what you need, trying it in the simulator before buying, building it, setting it
up on the master and checking that it works. The first one is the main path: the master, a Climate sensor and its readings in
Status.

| Walkthrough | What you will achieve |
|---|---|
| [How do I see the temperature and humidity, and get alerts?](recorrido-clima-y-avisos.en.md) | the master, a Climate sensor and Telegram |
| [How do I control the humidity of my room?](recorrido-humedad.en.md) | the first output and the first target: the dehumidifier |
| [How do I control the temperature?](recorrido-temperatura.en.md) | heater and exhaust fan, with the phase temperature |
| [How do I control the air conditioner in my room?](recorrido-aire.en.md) | the Aire node, which sends it the setpoint over IR |
| [How do I irrigate a zone?](recorrido-riego.en.md) | the pump and one valve per zone |
| [How do I add CO₂ to my room?](recorrido-co2.en.md) | the Climate sensor, its alarm, the solenoid valve and the cylinder |
| [How do I run the lights?](recorrido-luces.en.md) | the phase schedule and the DIM |
| [How do I see the room with a camera?](recorrido-camara.en.md) | photos on demand and on a schedule |
| [How do I set up a rule?](usar-reglas.en.md) | When, If and Do, and how to test it on the master |
| [How do I stop everything when I enter the room?](usar-atajos.en.md) | the I'm in the room and Fumigate shortcuts |
| [Using the master, screen by screen](usar-el-master.en.md) | Status, Phases, Charts, Tasks, Devices and Settings: what each one is for and how to use it |
| [Alerts: what each one means and what to do](avisos.en.md) | every master alert, its cause and what to check |
| [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md) | node backup and the master's return |

## Three short paths

- **Measure:** connect a Climate node, register it in Devices and check temperature/humidity with source and age in Status. You can use Charts and Alerts without creating a climate. [Walkthrough](recorrido-clima-y-avisos.en.md).
- **Control:** after measuring, register an output with its role and create a climate in Control with a source, target and output. Check the request and the node's reported state, then observe the effect in the room. Being near the target alone does not prove that control is acting. [Humidity example](recorrido-humedad.en.md).
- **Irrigate:** in Irrigation → Installation, link the zone valve and pump if used; review the node's maximum. Test a manual dose and measure flow before scheduling millilitres. Check the run and its result in Today. [Walkthrough](recorrido-riego.en.md).

**Door input:** where it goes, in [Where each sensor goes](donde-va-cada-sensor.en.md#door); how to wire it, in [Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch). The signal alone does not trigger a shortcut or cut CO₂: configure that separately.

## The guides by topic

| Guide | What it is for |
|---|---|
| [Installing Canopilot](instalar.en.md) | from buying the parts to the room: the big steps and their detail |
| [Minimal tools](herramientas.en.md) | what you need on the bench to build and test |
| [What to buy and what to avoid](que-comprar.en.md) | boards, sensors, relays, power supplies, and what is not worth buying |
| [Where each sensor goes](donde-va-cada-sensor.en.md) | where to place Climate sensor, CO₂, door, irrigation, and camera |
| [Building the master](armar-el-master.en.md) | the PC, the Raspberry Pi or the ESP32-S3 that decides for the room, by stage with its test |
| [Maintaining the master](mantener-el-master.en.md) | forgotten password, update, move to another PC, uninstall and restore a backup |
| [Getting in from outside](entrar-desde-afuera.en.md) | the master's web from your phone, away from home, with Tailscale |
| [Building the panel](armar-el-tablero.en.md) | the Power node's box: materials, layout, stages with their test, and check photos |
| [Building the Climate sensor node](armar-el-clima.en.md) | the climate node: materials, the tube, stages with their test and check photos |
| [Building the irrigation node](armar-el-riego.en.md) | relays, floats, and loads, by stage |
| [Building the Camera](armar-la-camara.en.md) | the board, the power supply, the height and adding it in the master |
| [Assembling the Aire node](armar-el-aire.en.md) | the node that sends the setpoint to the air conditioner over IR, like a remote control |
| [WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md) | add a humidifier or a fan without an electrician: what to plug in and what happens if the master goes down |
| [What to ask the electrician](que-pedirle-al-electricista.en.md) | what you ask for, what you show them and what they must measure on the Power and Irrigation nodes |
| [Mounting in a humid room](montaje-sala-humeda.en.md) | boxes, cable glands, condensation, and varnish |
| [The independent CO₂ alarm](alarma-co2.en.md) | why it is recommended, what it must meet, and how to wire it |
| [Commissioning checklist](checklist-puesta-en-marcha.en.md) | two A4 sheets to print and tick off at the bench |
| [What Canopilot does not do](que-no-hace.en.md) | its limits, before you buy |

Before wiring anything at 220 V or connecting the gas cylinder: [00 · Safety](../aprender/00-seguridad.en.md).
