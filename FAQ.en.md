[Español](FAQ.md) · **English**

# Frequently asked questions

**Do I need to know how to program?**
No. The nodes are flashed from the browser, with the firmware already made, and everything else is configured from the master's web app, without recompiling ([README](README.en.md), [10 · Flashing and reading logs](aprender/10-grabar-y-logs.en.md)).

**And electronics?**
Not from the start either. [Learn](aprender/README.en.md) starts from zero, in short lessons, and tells you which ones you need for each node.

**Can I try it without buying anything?**
Yes. [The front page](https://canopilot.com/#muestra) runs the master's web app driving a simulated room, and the simulator also [runs on your PC](https://canopilot.com/#como).

**How much does it cost?**
To start, a Climate sensor is enough, with your PC as the master: from about US$ 15. One node of each kind, with power supply and master, ~US$ 105-290. It is only the electronics: no loads, alarm, enclosures or tools ([front page › How much it costs](sitio/inicio.html#costo)).

**Does it work without internet?**
Yes: everything is local, with no cloud. Internet is used only for Telegram alerts ([SISTEMA §5.10](docs/SISTEMA.en.md#510-alerts))
and for a node flashed from the site to see whether there is another version: without internet, **Update to** does
not show up.

**Do I need a PC on all the time?**
The master, the one that decides for the room, is an always-on Windows PC. It also runs on a Raspberry Pi or an ESP32-S3, neither tested on the board yet ([Front page › A node for each job](https://canopilot.com/#nodos)).

**What happens if the master goes down or the power goes out?**
Power and Irrigation repeat what they did over the last 48 hours. The lights follow their schedule, the CO₂ is cut and the heater stays off; other brands' devices, in general, stay as they were. What each node does, also if power returns without network, in [What happens if the power or WiFi goes out?](guias/cortes-de-luz-y-wifi.en.md#1-what-each-thing-does).

**Does it tell me when something fails?**
Yes, via Telegram: a device with no signal, a sensor with no reading, and whatever you build with rules ([SISTEMA §5.10](docs/SISTEMA.en.md#510-alerts)). If the master itself goes down, it cannot report that itself; with the master on a PC, an outside check alerts you, if you set it up ([master README](recipes/master/README.en.md#no-esp32-the-master-on-a-windows-pc)).

**And if something does not work?**
Each master alert says what it means and what to check in [Alerts](guias/avisos.en.md). If there is no alert, [12 · Troubleshooting](aprender/12-diagnosticar.en.md) isolates the fault with a multimeter and a log.

**Can I use the sensors I already have?**
Climate sensor recognizes the sensors in its catalog. One that is not there requires adding it once to the common firmware; a commercial name does not prove that a clone is compatible ([Climate sensor › What it measures](Nodos/Clima/README.en.md#what-it-measures)). ESPHome, Shelly or Tasmota devices you already have on the network are added as they are ([Front page › Everything stays at home](https://canopilot.com/#como)).

**Do I have to solder?**
Almost everything that goes in a node's box is soldered: resistors, capacitors, jumpers and transistors. The soldering lesson starts from zero ([05 · Soldering](aprender/05-soldar.en.md)).

**Do I have to handle 220 V?**
Only if you build the Power node or the Irrigation node with 220 V loads. If you have never wired 220 V, a licensed electrician does that part ([Assembling the control panel](guias/armar-el-tablero.en.md), [00 · Safety](aprender/00-seguridad.en.md)).

**Is it safe with CO₂?**
Canopilot is not a safety device. With CO₂ injection and people entering the room, an independent CO₂ alarm is recommended: it is the only thing that cuts the valve if the software fails or the relay sticks ([Front page › Not a safety device](https://canopilot.com/#seguridad), [The independent CO₂ alarm](guias/alarma-co2.en.md)).

**Is the CO₂ cut if I open the door?**
Yes, if the Power node has a door sensor and you tick «Cut the CO₂ while the door is open»: it comes off. You can also see how much gas is left in the tube ([CO₂ walkthrough › Set it up](guias/recorrido-co2.en.md#5-set-it-up-on-the-master)).

**Can I see it from outside the house?**
Not directly: the master's web app is for your network. To connect from outside, use a VPN: the step by step, with Tailscale, is in [Getting in from outside home](guias/entrar-desde-afuera.en.md) ([README › Safety](README.en.md#safety)).

**Is it useful for other crops?**
Yes. It is designed for cannabis first, and works just as well for other crops, mushrooms and drying ([README](README.en.md)).

## Where do I get help?

In the [Issues of the GitHub repo](https://github.com/canopilot/canopilot/issues): open one with the
**Falla · Bug** template. A question that is not a bug also goes as an issue: there is no forum. Paste:

- the output of **Copy diagnostics**, in **More → Settings** ([Diagnostics](guias/usar-el-master.en.md#diagnostics)):
  the version, the devices, the sensors and the alerts, with no passwords;
- the node's log (`esphome logs`, [10 · Flashing and reading logs](aprender/10-grabar-y-logs.en.md)) or the master's
  `master.log` (in `%USERPROFILE%\canopilot-master\` on the PC, in `/var/lib/canopilot/` on the Pi), if you have them;
- the version, if you could not copy the diagnostics: at the very bottom of **More → Settings**;
- what you expected to see and what happened.

If the bug can open the CO₂ valve or leave a load on, do not open a public issue: follow
[SECURITY.md](SECURITY.en.md).
