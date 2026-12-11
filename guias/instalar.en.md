[Español](instalar.md) · **English**

# Installing Canopilot

From buying the parts to the grow room, without programming. To get started you don't need to install anything on
your computer: the master goes on a Windows PC with an installer, and the nodes are flashed from the browser at
[canopilot.com](https://canopilot.com).

If you already know your way around, the headings are enough. If not, follow each step in order: each one ends in
something you can see.

## Before you start

- **A Windows PC that can stay on all the time.** It is the master. An old one will do. It also runs on a
  Raspberry Pi (not tested yet) or on an ESP32-S3 (not yet tested on a board): [Building the master](armar-el-master.en.md).
- **2.4 GHz Wi-Fi.** ESP32 boards don't see 5 GHz networks. If your router has two networks, use the 2.4 one.
- **Chrome or Edge on a computer**, to flash the nodes. It can't be done from a phone.
- **A USB data cable.** Many phone charging cables only charge, and the computer doesn't see the board.
- **Access to your router's settings**, to reserve an IP. The address and the password are usually on a label on the
  router.
- **Telegram on your phone**, if you want the alerts.
- Recommended: try the demo at [canopilot.com](https://canopilot.com). It is the real master web app, with a made-up
  room.

## 1. Choose what to build and buy the parts

- At [canopilot.com](https://canopilot.com), **What do you want to do?**: tick what you want and it tells you which
  nodes, which parts, what they cost and in what order.
- **Recommended: start with a single Climate sensor node.** It is an ESP32 DevKit board, an SHT3x or SHT4x sensor and
  Dupont wires. It measures temperature and humidity, and it doesn't touch 220 V. The rest gets added later.
- What to buy and what to avoid: [What to buy](que-comprar.en.md). On the bench the USB cable is enough; the
  multimeter and the soldering iron are needed when you take it to the room ([Tools](herramientas.en.md)).
- Before buying, the limits: [What Canopilot doesn't do](que-no-hace.en.md).

## 2. Install the master on the PC

- Download `canopilot-master-pc-<version>.zip` from the
  [latest release](https://github.com/canopilot/canopilot/releases/latest): it is at the very bottom, under **Assets**.
- Extract the zip and run **instalar**. Accept the administrator prompts. At the end it shows the web address: write
  it down. The details, with what Windows may ask:
  [master README](../recipes/master/README.en.md#install-it-or-update-it).
- Open that address on your phone, connected to the same Wi-Fi. User `admin`, password `canopilot`: change it as soon
  as you're in.
- **Make sure the PC never sleeps: with the PC asleep there is no master.** The master asks Windows not to put it to
  sleep on its own, but **that doesn't stop what you do**: closing the lid, the power button or Start → Sleep put it
  to sleep all the same. So do it anyway: in Windows Settings → System → Power (or «Power & sleep»), **Sleep: Never**.
  On a laptop, also make closing the lid do nothing (Control Panel → Power Options → Choose what closing the lid
  does) and, while plugged in, make the screen never turn off: on newer laptops, turning the screen off also puts it
  to sleep. On a desktop PC, the screen can turn off.
- **Reserve the PC's IP on the router**, in the DHCP section («address reservation» or «static IP»). That way the web
  address doesn't change.
- Recommended: have the PC turn on by itself when power comes back. It is a BIOS setting, «Restore on AC power loss»
  → **Power On**; the name changes from brand to brand.
- **Check:** restart the PC and, without touching anything, the web opens again at the same address.

## 3. Flash the first Climate sensor node from the browser

- At [canopilot.com](https://canopilot.com), on the Climate sensor card, **Flash**. Pick your board.
- Plug in **the board alone**, with no sensors, to the computer. Tap **Connect** and pick its port: it usually says
  CP210x, CH340 or USB JTAG. Then, **Install**.
- **If the port list is empty:** try another cable. If it is still empty, the driver for the board's USB chip is
  missing: the one for [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) or the one for
  [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
- **If it says it couldn't connect:** hold down the board's **BOOT** button while you tap Connect, and let go when
  it starts flashing.
- When it finishes it asks for the Wi-Fi: pick the 2.4 GHz one, enter the password and wait for «Device connected to
  the network!».
- The Camera and the ESP32-S3 master can't be flashed from the browser yet: they go [with ESPHome](#no-browser-flashing-with-esphome).

## 4. Connect the sensor and add it on the master

- **With the board unplugged**, connect the sensor with four Dupont wires, as [Building the Climate sensor node](armar-el-clima.en.md)
  says. Never wire with the board powered.
- Plug it back in. On the master, **More → Devices** (on a computer, the menu is on the left), `cp-clima-…` shows
  up as **New**: tap it, give it the room and a short name, for example `clima1`, and tap **Add**
  ([Building the Climate sensor node › Onboarding](armar-el-clima.en.md#stage-7--onboarding-in-canopilot)).
- **Check:** temperature and humidity show up in **Status**. Before trusting the humidity, do the
  [salt test](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test).
- **Telegram alerts:** in **More → System → Settings → Alerts** paste the bot token @BotFather gives you, send the bot a message, tap
  **Find the chat** and a test alert arrives ([13 · The master's web app](../aprender/13-web-del-master.en.md)).
- **Download a backup:** **More → System → Settings → Backup**, **Download backup**. It has your passwords: keep it
  private.

With this your room is already measured, with charts and alerts.

## 5. Add what it controls

- **First, [00 · Safety](../aprender/00-seguridad.en.md).** The Power node and the Irrigation node carry 220 V: if
  you have never wired 220 V, have an electrician do it ([What to ask the electrician](que-pedirle-al-electricista.en.md)).
- **The first output:** the Power node with one appliance, for example the dehumidifier, and a climate in **Control**
  that runs it with its target ([How do I control humidity?](recorrido-humedad.en.md)). The reference Power node goes
  over a network cable: it is flashed from the browser all the same.
- **The rest, one thing at a time:** temperature, irrigation, lights and camera, each with its path in
  [What do you want to achieve?](README.en.md#what-do-you-want-to-achieve). Each path can be tried in the simulator
  before buying.
- **CO₂: the independent alarm is mandatory**, wired in series with the valve and tested before connecting the
  cylinder ([The CO₂ alarm](alarma-co2.en.md), [How do I add CO₂?](recorrido-co2.en.md)).

## 6. Take it to the room

- What worked on the bench with Dupont wires gets soldered, or goes on a screw-terminal shield, or on Wago-type
  connectors ([14 · Joining wires](../aprender/14-unir-cables.en.md)).
- **Power:** run 5 V and GND to each node's 5V/VIN pin from a 5 V supply, with wire of at least 0.5 mm² per pole, up
  to 10 m. Farther than that, a 12 V supply and one buck per node ([What to buy](que-comprar.en.md)).
  **Never the supply and the USB at the same time.**
- Where each thing goes and how to protect it from humidity: [Where each sensor goes](donde-va-cada-sensor.en.md) and
  [Mounting in a humid room](montaje-sala-humeda.en.md).
- Print the [Commissioning checklist](checklist-puesta-en-marcha.en.md) and tick it in order.
- Optional: the web from outside home, with Tailscale ([Getting in from outside](entrar-desde-afuera.en.md)).

## No browser: flashing with ESPHome

You need it for the Camera, for the ESP32-S3 master or to change a recipe. It is done on the computer, once:

1. Install **Python 3.12 or 3.13**, from [python.org](https://www.python.org/downloads/windows/).
2. Download the repo (**Code → Download ZIP**, or `git clone`) and put it in a short path, such as `C:\canopilot`:
   if it is buried deep inside other folders, ESPHome fails because of the path length.
3. In PowerShell, in that folder, install ESPHome at the pinned version:

   ```powershell
   py -3.12 -m venv .venv    # with Python 3.13: py -3.13
   .venv\Scripts\python -m pip install -r requirements.txt
   ```

4. Copy `recipes\secrets.example.yaml` as `recipes\secrets.yaml` and fill in the 2.4 GHz Wi-Fi, the two passwords
   (8 characters or more) and the master's IP. With example values it won't flash.
5. Plug in the board and see which COM port is new. Flash with the script, replacing `COMn` with that port:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\flash.ps1 Nodos\Camara\camara.yaml COMn
   ```

   The following times, over Wi-Fi: the node's IP instead of the COM port. The ESP32-S3 master:
   [master README › How to flash](../recipes/master/README.en.md#how-to-flash).

**The binaries built here carry your Wi-Fi:** don't share them. More detail:
[10 · Flashing and reading logs](../aprender/10-grabar-y-logs.en.md).

## Next

- [Building the master](armar-el-master.en.md): the three master options, stage by stage.
- [Building the Climate sensor node](armar-el-clima.en.md): from the devkit to the tube in the room.
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md): the full installation, step by step.
- [Glossary](../aprender/glosario.en.md): every technical word, in one line.
- [All the guides](README.en.md).
