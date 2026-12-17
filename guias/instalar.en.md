[Español](instalar.md) · **English**

# Installing Canopilot

From buying the parts to the grow room, without programming. The master goes on a Windows PC, with an installer. The
nodes are flashed from the browser at [canopilot.com](https://canopilot.com), without installing any programs.

If you already know your way around, the headings are enough. If not, follow each step in order: each one ends in
something you can see.

**The steps:** [1 Choose what to build](#1-choose-what-to-build-and-buy-the-parts) · [2 The master on the PC](#2-install-the-master-on-the-pc) · [3 The first Climate sensor node](#3-flash-the-first-climate-sensor-node-from-the-browser) · [4 The sensor and adding it](#4-connect-the-sensor-and-add-it-on-the-master) · [5 What it controls](#5-add-what-it-controls) · [6 The room](#6-take-it-to-the-room) · [No browser](#no-browser-flashing-with-esphome)

## Before you start

- **A Windows 10 or 11, 64-bit PC that can stay on all the time.** It is the master. An old one will do. It also runs on a
  Raspberry Pi (not tested yet) or on an ESP32-S3 (not yet tested on a board): [Assembling the master](armar-el-master.en.md).
  A Mac won't do: [what doesn't work as a master](mantener-el-master.en.md#what-doesnt-work-as-a-master).
- **2.4 GHz WiFi.** ESP32 boards don't see 5 GHz networks. If your router has two networks, use the 2.4 one.
- **Chrome, Edge or Firefox 151 or newer, on a computer**, to flash the nodes: Edge comes with Windows. It can't be done from a phone.
- **A USB data cable.** Many phone charging cables only charge, and the computer doesn't see the board.
- **Access to your router's settings**, to reserve an IP ([what it is](../aprender/09-redes-en-casa.en.md); the steps, in [§2](#2-install-the-master-on-the-pc)). The address and
  the password are usually on a label on the router.
- **[Telegram](https://telegram.org/apps) on your phone**, if you want the alerts.
- Recommended: try the demo at [canopilot.com](https://canopilot.com). It is the real master web app, with a made-up
  room.

![The master, the phone and the nodes talk through the 2.4 GHz WiFi router; the master sends warnings to the phone over Telegram; the central supply, in the Power node's box, gives 5 V to the Climate sensor, Irrigation and Camera, and the Air node has its own USB supply](img/mapa-del-sistema.en.svg)

## 1. Choose what to build and buy the parts

- At [canopilot.com](https://canopilot.com), **What do you want to do?**: tick what you want and it tells you which
  nodes, which parts, what they cost and in what order.
- **Recommended: start with a single Climate sensor node.** It is an ESP32 devkit board, an SHT3x or SHT4x sensor and
  female-to-female Dupont wires. It measures temperature and humidity, and it doesn't touch 220 V. The rest gets added later.
- What to buy and what to avoid: [What to buy and what to avoid](que-comprar.en.md). On the bench the USB cable is enough; the
  multimeter and the soldering iron are needed when you take it to the room ([Minimal tools](herramientas.en.md)).
- Before buying, the limits: [What Canopilot does not do](que-no-hace.en.md).

## 2. Install the master on the PC

- Nothing needs to be installed first. Download
  [canopilot-master-pc.zip](https://github.com/canopilot/canopilot/releases/latest/download/canopilot-master-pc.zip):
  it is the latest version.
- Extract the zip (right-click → **Extract All**). If Windows says it is running a security scan, wait: it is normal
  and takes a few seconds. A folder opens with another folder inside: go into it. There are two **instalar** files:
  double-click the one whose **Type** column says «Windows Command Script» (the other one is «Windows PowerShell
  Script»). If Windows warns «Unknown publisher», tap **Run**. It asks for administrator permission twice: tap **Yes**
  both times; if the second one doesn't show up, tap the shield blinking on the taskbar. At the end it shows the web
  address, ending in `:8080/cp/`: write it down. The
  details: [master README](../recipes/master/README.en.md#install-it-or-update-it).
- Open that address on your phone, connected to the same WiFi. User `admin`, password `canopilot`: change it as soon
  as you're in ([Assembling the master › Stage C](armar-el-master.en.md#stage-c--settings-and-backup)).
- **If the black window ends in an error**, it says what happened: [this PC already has a master](mantener-el-master.en.md#the-installer-says-this-pc-already-has-a-master)
  or [port 8080 is taken](mantener-el-master.en.md#the-installer-says-port-8080-is-taken). Later on, to update it, move it
  to another PC, remove it or if you forgot the password: [Maintaining the master](mantener-el-master.en.md).
- **Make sure the PC never sleeps: with the PC asleep there is no master.** The master asks Windows not to put it to
  sleep on its own, but **that doesn't stop what you do**: closing the lid, the power button or Start → Sleep put it
  to sleep all the same. So do it anyway: in Windows Settings, type **sleep** in the search box and open what comes
  up: set it to sleep **Never**. On a laptop, also make closing the lid do nothing (Control Panel → Power Options → Choose what closing the lid
  does) and, while plugged in, make the screen never turn off: on newer laptops, turning the screen off also puts it
  to sleep. On a desktop PC, the screen can turn off.
- **Reserve the PC's IP on the router**, so the web address doesn't change:
  1. On the PC, open PowerShell (Start → type `powershell`) and type `ipconfig /all`. In the block for your connection
     (WiFi or Ethernet: the one with a «Default Gateway»), write down the **Physical Address** (the MAC, like
     `A1-B2-C3-D4-E5-F6`), the **IPv4 Address** and the **Default Gateway**. For the IPv4, only the numbers:
     sometimes it ends in «(Preferred)».
  2. In the browser, open the gateway you wrote down (it almost always ends in 1) and sign in with the user and
     password on the router's label.
  3. Look for the DHCP section ([what it is](../aprender/09-redes-en-casa.en.md#core-theory)): «Address reservation», «Static lease» or «Static IP». Add one with the MAC and the
     IPv4 you wrote down, and save.
  4. **If your router doesn't have that option**, set it in Windows: Settings → Network & internet → your connection
     → IP assignment → **Edit** → **Manual**, with IPv4 on. Enter the IPv4 you wrote down with its last number changed to
     200, mask `255.255.255.0` (or subnet prefix length `24`), the gateway you wrote down and DNS
     `8.8.8.8`. That 200 has to be outside the range the router hands out (you can see it in its DHCP section): if it
     falls inside, use another number.
     **The web address changes:** it is now `http://<the IPv4 with the 200>:8080/cp/`. Write it down in place of the old
     one and use that one on your phone.
- **Have the PC turn on by itself when power comes back** (recommended): in the BIOS, «Restore on AC power loss» to
  **Power On** ([how to get in and what happens if it is missing](cortes-de-luz-y-wifi.en.md#3-if-it-does-not-work)).
- **Keep Windows from waiting:** if the power goes out twice in a row while Windows is starting, «Automatic Repair»
  shows up and waits for someone to press Enter: the master doesn't come back. To avoid it: Start → type
  `powershell` → right-click → **Run as administrator**, paste these two lines (right-click or Ctrl+V) and press
  Enter:

  ```powershell
  bcdedit /set "{current}" recoveryenabled No
  bcdedit /set "{current}" bootstatuspolicy IgnoreAllFailures
  ```

  It has to say «The operation completed successfully.» twice. Then restart once. To undo it:
  `bcdedit /set "{current}" recoveryenabled Yes` and `bcdedit /set "{current}" bootstatuspolicy DisplayAllFailures`.
- **Alert if the master goes down** (optional): the master can't report that it went down itself. At
  [healthchecks.io](https://healthchecks.io) create a check with a 1-minute period and a 5-minute grace, and add
  Telegram to it (under **Integrations**). Copy its URL (`https://hc-ping.com/…`). In PowerShell, type
  `notepad $env:USERPROFILE\canopilot-master\latido.txt`, say yes to creating it, paste the URL and save with **File → Save**. **Good if:**
  with the PC off for 10 minutes, the alert reaches you.
- **Check:** restart the PC and, without touching anything, the web opens again at the same address.

## 3. Flash the first Climate sensor node from the browser

- At [canopilot.com](https://canopilot.com), on the Climate sensor card, **Flash**. Pick your board.
- Plug in **the board alone**, with no sensors, to the computer. Tap **Connect** and pick its port: it usually says
  CP210x, CH340 or USB JTAG. Then, **Install**. It takes a minute or two: **don't unplug it until it says
  «Installation complete!»**.
- **If the port list is empty:** try another cable. If it is still empty, the driver for the board's USB chip is
  missing (the chip next to the USB connector says which): the one for
  [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) (**CP210x Universal Windows Driver**) or the one for
  [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html). Install it and tap Connect again.
- **If it says it couldn't connect:** hold down the board's **BOOT** button while you tap Connect, and let go when
  it starts flashing. On the C3 SuperMini: unplug it, plug it back in while holding BOOT, then let go.
- When it finishes, tap «Next» and «Connect to Wi-Fi»: pick the 2.4 GHz one, enter the password and wait for «Device connected to
  the network!».
- **If you skipped the WiFi or the password was wrong:** the board starts its own network, `cp-…`, with the password
  `canopilot`. If the WiFi password was wrong, it takes 10 min to appear. Join it from your phone and pick your WiFi.
- The Camera and the ESP32-S3 master can't be flashed from the browser yet: they go [with ESPHome](#no-browser-flashing-with-esphome).

## 4. Connect the sensor and add it on the master

- **With the board unplugged**, join the sensor to the board with four female-to-female Dupont wires. To add or
  change a sensor, power the node off: never wire with the board powered, and I²C is only detected at startup. It's the same for SHT3x and SHT4x. Go by what is printed next to each pin: GPIO21 may say
  21, D21 or G21 ([how each pin is named](../aprender/01-leer-un-esquema.en.md)).

  | Sensor | ESP32 devkit board | C3 SuperMini |
  |---|---|---|
  | VCC (or VIN) | 3V3 | 3V3 (or 3.3) |
  | GND | GND | GND (or G) |
  | SDA | GPIO21 | GPIO6 |
  | SCL | GPIO22 | GPIO7 |

- Plug it back in. On the master, **More → Devices** (on a computer, the menu is on the left), **Clima 1** shows
  up as **New**: tap it. The temperature and the humidity come ticked: tap
  **Register the 2 ticked ones** (with more sensors, the number is different). What onboarding is and how to
  walk through the web app: [13 · The master's web app, first steps](../aprender/13-web-del-master.en.md).
- **If it doesn't show up within a minute:** tap **Refresh list**. The PC and the board have to be on the same WiFi
  (not the guest one). If it still doesn't show up: **Add device**, with the ESPHome type (it comes selected), the
  board's IP (it is in the router's list of connected devices) and a name, and tap **Add**.
- **Check:** temperature and humidity show up in **Status**.
- **Salt test** (recommended; you don't need it to start): it corrects the sensor's humidity in 8 to 12 hours
  ([Assembling the Climate sensor › Stage 7](armar-el-clima.en.md#stage-7--onboarding-in-canopilot)).
- **Telegram alerts:** [How do I see the temperature and humidity, and get alerts? §5](recorrido-clima-y-avisos.en.md#5-set-it-up-on-the-master).
- **Download a backup:** **More → System → Settings → Backup**, **Download backup**
  ([what it carries and how to restore it](mantener-el-master.en.md#download-a-backup)).

With this your room is already measured, with charts and alerts.

## 5. Add what it controls

- **First, [00 · Safety](../aprender/00-seguridad.en.md).** The Power node and the Irrigation node carry 220 V: if
  you have never wired 220 V, have an electrician do it ([What to ask the electrician for](que-pedirle-al-electricista.en.md)).
- **The first output:** the Power node with one appliance, for example the dehumidifier, and a climate in **Control**
  that runs it with its target ([How do I control the humidity of my room?](recorrido-humedad.en.md)). The Waveshare Power node
  (ESP32-S3-ETH-8DI-8RO), the recommended one, goes over WiFi, with its antenna, or over a network cable to the router, and is powered separately,
  with a 12 or 24 V supply: it is flashed from the browser all the same.
- **The rest, one thing at a time:** temperature, irrigation, lights, air and camera, each with its path in
  [What do you want to achieve?](README.en.md#what-do-you-want-to-achieve). In the simulator you see the web app
  before buying; rules and the camera are tested on the real master.
- **What you already have on a WiFi plug** (Shelly or Tasmota): what to plug into it and what not, in
  [WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md).
- **CO₂: the independent alarm is recommended:** it is the only thing that cuts the valve if the software fails or
  the relay sticks. Without an alarm, the valve goes straight to its output; with one, it goes in series and is tested before
  connecting the cylinder ([The CO₂ alarm](alarma-co2.en.md), [How do I add CO₂ to my room?](recorrido-co2.en.md)).

## 6. Take it to the room

- What worked on the bench with Dupont wires gets soldered, or goes on a screw-terminal shield, or on Wago-type
  connectors ([14 · Joining wires](../aprender/14-unir-cables.en.md)).
- **Power:** 5 V to each node's 5V/VIN pin, with the wire, the capacitor and the supply listed in
  [What to buy › Power supplies](que-comprar.en.md#power-supplies). **Never the supply and the USB at the same time.**
- Where each thing goes and how to protect it from humidity: [Where each sensor goes](donde-va-cada-sensor.en.md) and
  [Mounting in a humid room](montaje-sala-humeda.en.md).
- Print the [Commissioning checklist](checklist-puesta-en-marcha.en.md) and tick, in order, the sheets that apply to
  you (it says so at the very top).
- Optional: the web from outside home, with Tailscale ([Getting in from outside home](entrar-desde-afuera.en.md)).

## No browser: flashing with ESPHome

You need it for the Camera, for the ESP32-S3 master or to change a recipe. It is done on the computer, once:

1. Install **Python 3.13** from python.org:
   [python-3.13.17-amd64.exe](https://www.python.org/ftp/python/3.13.17/python-3.13.17-amd64.exe), with **Install Now**.
2. Download the code of the same version as the master: in the
   [latest release](https://github.com/canopilot/canopilot/releases/latest), under **Assets**, **Source code (zip)**.
   Extract it to `C:\` and rename the folder to `canopilot`, so you get `C:\canopilot\requirements.txt`: if it is
   buried deep inside other folders, ESPHome fails because of the path length.
3. In PowerShell, go into that folder and install ESPHome at the pinned version:

   ```powershell
   cd C:\canopilot
   py -3.13 -m venv .venv
   .venv\Scripts\python -m pip install -r requirements.txt
   ```

4. Fill in `recipes\secrets.yaml` and find the board's port, as
   [10 · Flashing and reading logs](../aprender/10-grabar-y-logs.en.md#secretsyaml-and-port) explains.
5. Flash with the script, replacing `COMn` with that port:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\flash.ps1 Nodos\Camara\camara.yaml COMn
   ```

   The first time it downloads the ESP32 tools to `C:\ESPHome\idf` (about 4.5 GB): do it on a good connection.
   The following times, over WiFi: the node's IP instead of the COM port. For another node, change the recipe to
   `Nodos\<Nodo>\<recipe>.yaml`, for example `Nodos\Potencia\potencia.yaml` or `Nodos\Riego\riego.yaml`. To change a
   value in it, open it with Notepad (`notepad Nodos\Potencia\potencia.yaml`), edit with spaces, not Tab, save and
   flash again. The ESP32-S3 master:
   [master README › How to flash](../recipes/master/README.en.md#how-to-flash).

**The binaries built here carry your WiFi:** don't share them.

## Next

- [Using the master, screen by screen](usar-el-master.en.md): every screen of the web app.
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md): the full commissioning, step by step. If you flashed from the browser, follow the [checklist](checklist-puesta-en-marcha.en.md): its commands are for ESPHome.
- [Glossary](../aprender/glosario.en.md): every technical word, in one line.
- [All the guides](README.en.md).
