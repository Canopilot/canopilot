[Español](CHANGELOG.md) · **English**

# Changes

One section per version, newest first. There is a single version for the whole project (master, nodes and web
UI): it lives in [`VERSION`](VERSION) and follows [SemVer](https://semver.org/). How a version is released:
[docs/DESARROLLO.en.md](docs/DESARROLLO.en.md#versions).

## 0.11.3 — 2027-01-01

- **Updating is recommended:** if two nodes reconnected almost at the same time, the master released the lights and the
  ventilation for a few seconds, and the dehumidifier stayed off for a few minutes. That no longer happens. The air
  conditioner no longer gets an off and an on every time its node comes back, either.
- **The app, with a single look:** Status opens with the four readings and their 24 h curves, Devices is a list with
  its detail, Charts uses one color per reading and Phases shows the plan as a bar.
- **CO₂:** it alerts when the tank is empty and when the hourly cap is reached. In Control, «CO₂ gas» keeps how long the
  valve was open per day and per tank, and the liters if you enter the regulator's flow. The valve is always NO.
- **Air:** «Protect the VPD» takes the dehumidifier into account before moving the setpoint. When its node comes back, the
  air conditioner gets the order right away and resumes the setpoint it had; after an emergency it is never left warmer
  than before.
- **Lamps:** if the Power node restarts, they come back on their own and at their level, and a manual cut is respected.
  It alerts if they are still off 10 min into the schedule. The temporary level ends when the lights go off.
- **Control:** «Fixed cycle», optional, for a dehumidifier that swings back and forth. Saving a setting no longer resets
  the controllers' average.
- **Without the master:** the node repeats the last day it saw, from the third day on as well; it never turns on a
  heater, and if you turned Lamps off by hand they stay off.
- **Manual with no time limit:** it survives a master restart, except for a CO₂, pump or irrigation valve turned on.
- **Rules:** a rule can change a device setting, such as the air conditioner's fan. What a rule activates or pauses
  lasts until you change it.
- **Alerts:** «Room down», a single one when three or more devices go silent, and «Lamp down», when the measured
  light drops. Temperature alerts close after 15 min in a row on the good side.
- **Irrigation:** «Log watering» records a watering done by hand, with optional liters and time.
- **Log:** manuals, node settings and configuration changes are recorded. If the disk rejects a row, it waits in memory
  and goes in in order.
- **Nodes:** ESPHome 2026.11.3, which fixes a fault that could restart them. After a restart caused by an error, the log
  on the node's page shows where it was. A relay that did not obey is retried every second.
  *(Irrigation: not tested on a board.)*
- **Installing:** on Windows and Linux, a version that does not start no longer overwrites the previous one, and the
  guide explains how to go back.

## 0.11.2 — 2026-12-17

- **Irrigation with Waveshare boards:** recipes for the ESP32-S3-Relay-6CH (pump and 5 zones) and the
  ESP32-S3-ETH-8DI-8RO (pump and 6 zones), also flashable from the site *(not tested on a board)*. If you compile your
  own irrigation recipe with ESPHome: `zonas_extra` is now called `zonas`.
- **8DI-8RO:** it runs over WiFi, with its antenna fitted; the network cable is optional.
- **Air:** a node web page with pinout and bench, and it can also be flashed from the site on the ESP32-C3 SuperMini
  *(not tested on a board)*.
- **Power:** «Configurar CHn» sets the times of each output (minimum on, minimum off, accumulated run and rest) and
  whether the contact is NO or NC. The CO₂ valve can go on any channel.
- **Status:** the day and week of the cycle at the top; those of the phase, below its name.
- **Linux master:** node discovery (mDNS) goes out through the network card; on Debian and Raspberry Pi OS it went out
  through the machine's internal address. The Telegram temporary file honors `TMPDIR`.
- **Guides:** the power panel step by step with each board; lessons on [home networks](aprender/09-redes-en-casa.en.md)
  and [large loads with a contactor](aprender/16-cargas-grandes-contactor.en.md); new diagrams; and on the site, a
  general index and the previous and next page on every page.

## 0.11.1 — 2026-12-12

- **Lamps without a light sensor:** the Power node's **Lámparas** group can be set up without a light sensor and
  without DIM: no device is a requirement for another. Without picking anything, the master uses the group: in More →
  Crop → Lights, **Power** comes set to **Automatic** («None» leaves it undriven). It turns them on with the schedule
  and cuts them with the relay at night when the ramp ends. With DIM and a light
  sensor in the room it works as before: at night they stay on with the brightness at zero, and «Fuga de luz» cuts
  them if the dimming fails: [Lights walkthrough](guias/recorrido-luces.en.md).

## 0.11.0 — 2026-12-12

- **Update nodes from the master:** a node flashed from canopilot.com checks the site every 12 h and, when there is a
  new version, its card in Devices shows **Update to X**. It installs only when you tap it, and the node
  accepts only firmware signed by the project. Before flashing it closes the CO₂, the pump and the zones, and the
  Power node turns its outputs off until the master asks for them again. A node flashed from the site with an earlier
  version needs one more flash from the site, over USB, to get the button:
  [Maintaining the master](guias/mantener-el-master.en.md).
- **Security:** the web page of the nodes and of the ESP32 master no longer accepts a firmware upload without a
  password; only the rescue portal allows it.
- **Figures:** the nodes in the real color of each material.
- **Install:** every program you need comes with its download link and version, and the PC and Linux masters
  download from a fixed link to the latest version. On Linux, updating keeps `--datos` and `--puerto`, and the
  installer shows the factory user and password.
- **Fixes:** after changing the password, the web page reloads once instead of asking for it again every few
  seconds; a device card no longer stays on «Updating…»; the PC installer keeps the port when updating.

## 0.10.0 — 2026-12-11

- **Factory names:** the master names the Climate sensor it discovers «Clima 1», «Clima 2»…, and the irrigation node
  «Riego 1»…, instead of its network name. The factory room is called «Sala» (it was «cuarto»); an existing install
  migrates by itself.
- **Shortcuts:** «Turn on at X %» on the dimmable light turns it on at night at that percentage and then goes back to
  the schedule.
- **PC master:** while it runs, Windows does not put the PC to sleep for inactivity. The lid, the power button or
  Sleep still do: [Install](guias/instalar.en.md) says how to keep it always on.
- **Air:** it no longer triggers the device-on-all-day alert, and in Manual it no longer offers Heat for a
  cool-only unit. It adds a recipe for the ESP32-C3 SuperMini (`aire-c3.yaml`) *(unverified)*.
- **Power 8DI-8RO:** **Lamps** brings CH1 and CH2, and CH3 and CH4 can be added from Devices.
- **Guides:** [Installing Canopilot](guias/instalar.en.md), from buying to the room; one path for each thing you want
  to achieve; [WiFi plugs](guias/enchufes-wifi.en.md) (Shelly and Tasmota); the CO₂ alarm becomes recommended; the
  CO₂ valve can be 12 V; the Climate sensor can also run on a phone charger; the irrigation plumbing. Each fact lives
  in one place.
- **Home page:** dark theme, the air-conditioner example and the approximate price of your build. The nodes, more
  compact and aligned; in each one's list, the room parts, the optional ones and what you may already have are folded.

## 0.9.1 — 2026-12-07

First public version, in beta: the software is tested; the hardware and the long test in a real room are not
finished yet. 1.0.0 comes out when they are.

- **Master** on an ESP32-S3 with ESPHome (not yet tested on a board) or on a Windows PC: phases, humidistat, thermostat, VPD and CO₂, When / If /
  Do rules, shortcuts, irrigation per zone, one CSV per day, charts, alerts via Telegram and the web UI from your
  phone.
- **PC master without compiling:** a zip in Releases that installs with a double click.
- **Master on Linux:** a package in Releases that installs with `sudo ./instalar.sh`; tested on a PC with Debian 13.
  It has not been tested on a Raspberry Pi yet. With Tailscale, the
  web opens from your phone away from home, same as with the PC. The web warns if the data goes to the system microSD.
- **Factory password:** a new installation starts with user `admin` and password `canopilot` already active. Change
  it in Settings. The web UI warns while that password is still in use. Existing installations keep their access
  settings. If the saved settings cannot be read, the factory password applies instead of no password.
- **The API rejects changes from another page:** a foreign site open in the same browser cannot drive the master.
- **Nodes without compiling:** Climate sensor, Power node, Irrigation and Air are flashed from the website with Chrome or Edge
  on a computer, and the WiFi is entered over the same USB cable *(unverified)*.
- **Nodes:** Climate sensor, Power node, Irrigation and Camera (PC master only), each with its recipe, its pinout, its schematic and its
  bench web page.
- **Air (beta):** air conditioner node over IR (940 nm LED with an NPN 2N2222 transistor). Still no bench web page or diagrams; see its README.
- **CO₂ on the Climate sensor** (I²C and UART), with no CO₂ node and no permit; optional buzzer on the Climate sensor.
- **What you already have:** ESPHome, Shelly and Tasmota devices on the network; Zigbee through Zigbee2MQTT with the
  PC master.
- **If the master goes down:** each of your own nodes keeps repeating what it was doing in the last 48 h, and the CO₂
  valve stays closed.
