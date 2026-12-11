[Español](instalar.md) · **English**

# Installing Canopilot

From buying the parts to the grow room, without programming. The master goes on a Windows PC, with an installer. The
nodes are flashed from the browser at [canopilot.com](https://canopilot.com), without installing any programs.

If you already know your way around, the headings are enough. If not, follow each step in order: each one ends in
something you can see.

## Before you start

- **A Windows 10 or 11, 64-bit PC that can stay on all the time.** It is the master. An old one will do. It also runs on a
  Raspberry Pi (not tested yet) or on an ESP32-S3 (not yet tested on a board): [Building the master](armar-el-master.en.md).
  A Mac won't do: [what doesn't work as a master](mantener-el-master.en.md#what-doesnt-work-as-a-master).
- **2.4 GHz Wi-Fi.** ESP32 boards don't see 5 GHz networks. If your router has two networks, use the 2.4 one.
- **Chrome or Edge on a computer**, to flash the nodes. It can't be done from a phone.
- **A USB data cable.** Many phone charging cables only charge, and the computer doesn't see the board.
- **Access to your router's settings**, to reserve an IP ([§2](#2-install-the-master-on-the-pc)). The address and
  the password are usually on a label on the router.
- **Telegram on your phone**, if you want the alerts.
- Recommended: try the demo at [canopilot.com](https://canopilot.com). It is the real master web app, with a made-up
  room.

## 1. Choose what to build and buy the parts

- At [canopilot.com](https://canopilot.com), **What do you want to do?**: tick what you want and it tells you which
  nodes, which parts, what they cost and in what order.
- **Recommended: start with a single Climate sensor node.** It is an ESP32 DevKit board, an SHT3x or SHT4x sensor and
  female-to-female Dupont wires. It measures temperature and humidity, and it doesn't touch 220 V. The rest gets added later.
- What to buy and what to avoid: [What to buy](que-comprar.en.md). On the bench the USB cable is enough; the
  multimeter and the soldering iron are needed when you take it to the room ([Tools](herramientas.en.md)).
- Before buying, the limits: [What Canopilot doesn't do](que-no-hace.en.md).

## 2. Install the master on the PC

- Download `canopilot-master-pc-<version>.zip` from the
  [latest release](https://github.com/canopilot/canopilot/releases/latest): it is at the very bottom, under **Assets**.
- Extract the zip (right-click → **Extract All**). Inside there are two **instalar** files: double-click the one that,
  when you hover the mouse over it, says «Windows Command Script». If Windows warns «Unknown publisher», tap **Run**.
  It asks for administrator permission twice: tap **Yes** both times; if the second one doesn't show up, tap the
  shield blinking on the taskbar. At the end it shows the web address, ending in `:8080/cp/`: write it down. The
  details: [master README](../recipes/master/README.en.md#install-it-or-update-it).
- Open that address on your phone, connected to the same Wi-Fi. User `admin`, password `canopilot`: change it as soon
  as you're in.
- **If the black window ends in an error**, it says what happened: [this PC already has a master](mantener-el-master.en.md#the-installer-says-this-pc-already-has-a-master)
  or [port 8080 is taken](mantener-el-master.en.md#the-installer-says-port-8080-is-taken). Later on, to update it, move it
  to another PC, remove it or if you forgot the password: [Maintaining the master](mantener-el-master.en.md).
- **Make sure the PC never sleeps: with the PC asleep there is no master.** The master asks Windows not to put it to
  sleep on its own, but **that doesn't stop what you do**: closing the lid, the power button or Start → Sleep put it
  to sleep all the same. So do it anyway: in Windows Settings → System → Power (or «Power & sleep»), **Sleep: Never**.
  On a laptop, also make closing the lid do nothing (Control Panel → Power Options → Choose what closing the lid
  does) and, while plugged in, make the screen never turn off: on newer laptops, turning the screen off also puts it
  to sleep. On a desktop PC, the screen can turn off.
- **Reserve the PC's IP on the router**, so the web address doesn't change:
  1. On the PC, open PowerShell (Start → type `powershell`) and type `ipconfig /all`. In the block for your connection
     (Wi-Fi or Ethernet: the one with a «Default Gateway»), write down the **Physical Address** (the MAC, like
     `A1-B2-C3-D4-E5-F6`), the **IPv4 Address** and the **Default Gateway**.
  2. In the browser, open the gateway you wrote down (it almost always ends in 1) and sign in with the user and
     password on the router's label.
  3. Look for the DHCP section: «Address reservation», «Static lease» or «Static IP». Add one with the MAC and the
     IPv4 you wrote down, and save.
  4. **If your router doesn't have that option**, set it in Windows: Settings → Network & internet → your connection
     → IP assignment → **Edit** → **Manual**, with IPv4 on. Enter the IPv4 you wrote down with its last number changed to
     200, mask `255.255.255.0` (or subnet prefix length `24`), the gateway you wrote down and DNS
     `8.8.8.8`. That 200 has to be outside the range the router hands out (you can see it in its DHCP section): if it
     falls inside, use another number.
     **The web address changes:** it is now `http://<the IPv4 with the 200>:8080/cp/`. Write it down in place of the old
     one and use that one on your phone.
- **Have the PC turn on by itself when power comes back** (recommended): as it starts, press F2, F10 or Del several
  times (depending on the brand) to enter the BIOS, and set «Restore on AC power loss» to **Power On**; the name
  changes from brand to brand. If it doesn't have it (many laptops don't), after an outage that drains the battery
  the master doesn't come back until you turn it on yourself.
- **Keep Windows from waiting:** if the power goes out twice in a row while Windows is starting, «Automatic Repair»
  shows up and waits for someone to press Enter: the master doesn't come back. To avoid it: Start → type
  `powershell` → right-click → **Run as administrator**, paste these two lines and restart once:

  ```powershell
  bcdedit /set "{current}" recoveryenabled No
  bcdedit /set "{current}" bootstatuspolicy IgnoreAllFailures
  ```

  To undo it: `bcdedit /set "{current}" recoveryenabled Yes`.
- **Alert if the master goes down** (optional): the master can't report that it went down itself. At
  [healthchecks.io](https://healthchecks.io) create a check with a 1-minute period and a 5-minute grace, and add
  Telegram to it (under **Integrations**). Copy its URL (`https://hc-ping.com/…`). In PowerShell, type
  `notepad $env:USERPROFILE\canopilot-master\latido.txt`, say yes to creating it, paste the URL and save. **Good if:**
  with the PC off for 10 minutes, the alert reaches you.
- **Check:** restart the PC and, without touching anything, the web opens again at the same address.

## 3. Flash the first Climate sensor node from the browser

- At [canopilot.com](https://canopilot.com), on the Climate sensor card, **Flash**. Pick your board.
- Plug in **the board alone**, with no sensors, to the computer. Tap **Connect** and pick its port: it usually says
  CP210x, CH340 or USB JTAG. Then, **Install**. It takes a minute or two: **don't unplug it until it says
  «Installation complete!»**.
- **If the port list is empty:** try another cable. If it is still empty, the driver for the board's USB chip is
  missing: the one for [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) or the one for
  [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
- **If it says it couldn't connect:** hold down the board's **BOOT** button while you tap Connect, and let go when
  it starts flashing. On the C3 SuperMini: unplug it, plug it back in while holding BOOT, then let go.
- When it finishes it asks for the Wi-Fi: pick the 2.4 GHz one, enter the password and wait for «Device connected to
  the network!».
- **If you skipped the Wi-Fi or the password was wrong:** the board starts its own network, `cp-…`, with the password
  `canopilot`. Join it from your phone and pick your Wi-Fi.
- The Camera and the ESP32-S3 master can't be flashed from the browser yet: they go [with ESPHome](#no-browser-flashing-with-esphome).

## 4. Connect the sensor and add it on the master

- **With the board unplugged**, join the sensor to the board with four female-to-female Dupont wires. Never wire
  with the board powered. It's the same for SHT3x and SHT4x. Go by what is printed next to each pin: GPIO21 may say
  21, D21 or G21.

  | Sensor | ESP32 DevKit board | C3 SuperMini |
  |---|---|---|
  | VCC (or VIN) | 3V3 | 3V3 (or 3.3) |
  | GND | GND | GND (or G) |
  | SDA | GPIO21 | GPIO6 |
  | SCL | GPIO22 | GPIO7 |

- Plug it back in. On the master, **More → Devices** (on a computer, the menu is on the left), **Clima 1** shows
  up as **New**: tap it. The temperature and the humidity come ticked: tap
  **Register the 2 ticked ones** (with more sensors, the number is different).
- **If it doesn't show up within a minute:** tap **Refresh list**. The PC and the board have to be on the same Wi-Fi
  (not the guest one). If it still doesn't show up: **Add device**, with the ESPHome type (it comes selected), the
  board's IP (it is in the router's list of connected devices) and a name, and tap **Add**.
- **Check:** temperature and humidity show up in **Status**.
- **Salt test** (recommended; you don't need it to start): it takes 8 to 12 hours. Leave the sensor in a jar with an
  airtight lid, next to fine salt with a few drops of water (a paste, not a puddle), without touching it. At the end
  it should read 75.3 %. The difference goes in **More → Devices**, the Climate sensor's card › **Edit device**, humidity
  **Correction**, and it is 75.3 minus what it reads: if it reads 78.6 %, enter −3.3
  ([the details](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test)).
- **Telegram alerts:** in **More → System → Settings → Alerts** paste the bot token @BotFather gives you, send the bot a message, tap
  **Find the chat** and a test alert arrives ([13 · The master's web app](../aprender/13-web-del-master.en.md)).
- **Download a backup:** **More → System → Settings → Backup**, **Download backup**. It has your passwords: keep it
  private. How to load it again: [Restore a backup](mantener-el-master.en.md#restore-a-backup).

With this your room is already measured, with charts and alerts.

## 5. Add what it controls

- **First, [00 · Safety](../aprender/00-seguridad.en.md).** The Power node and the Irrigation node carry 220 V: if
  you have never wired 220 V, have an electrician do it ([What to ask the electrician](que-pedirle-al-electricista.en.md)).
- **The first output:** the Power node with one appliance, for example the dehumidifier, and a climate in **Control**
  that runs it with its target ([How do I control humidity?](recorrido-humedad.en.md)). The Waveshare Power node
  (ESP32-S3-ETH-8DI-8RO), the recommended one, goes over a network cable to the router and is powered separately,
  with a 12 or 24 V supply: it is flashed from the browser all the same.
- **The rest, one thing at a time:** temperature, irrigation, lights and camera, each with its path in
  [What do you want to achieve?](README.en.md#what-do-you-want-to-achieve). In the simulator you see the web app
  before buying; rules and the camera are tested on the real master.
- **CO₂: the independent alarm is recommended:** it is the only thing that cuts the valve if the software fails or
  the relay sticks. Without an alarm, CH7 goes straight to the valve; with one, it goes in series and is tested before
  connecting the cylinder ([The CO₂ alarm](alarma-co2.en.md), [How do I add CO₂?](recorrido-co2.en.md)).

## 6. Take it to the room

- What worked on the bench with Dupont wires gets soldered, or goes on a screw-terminal shield, or on Wago-type
  connectors ([14 · Joining wires](../aprender/14-unir-cables.en.md)).
- **Power:** run 5 V and GND to each node's 5V/VIN pin from a 5 V supply, with wire of at least 0.5 mm² per pole up
  to 10 m (1 mm² for the irrigation node). At each node, a 1000 µF capacitor between 5V/VIN and GND. The Power node
  carries its supply inside its box. Farther than that, a 12 V supply and one buck per node, **adjusted with the
  tester before connecting the node** ([What to buy](que-comprar.en.md#central-5-v-power-supply)). **Never the supply
  and the USB at the same time.**
- Where each thing goes and how to protect it from humidity: [Where each sensor goes](donde-va-cada-sensor.en.md) and
  [Mounting in a humid room](montaje-sala-humeda.en.md).
- Print the [Commissioning checklist](checklist-puesta-en-marcha.en.md) and tick, in order, the sheets that apply to
  you (it says so at the very top).
- Optional: the web from outside home, with Tailscale ([Getting in from outside](entrar-desde-afuera.en.md)).

## No browser: flashing with ESPHome

You need it for the Camera, for the ESP32-S3 master or to change a recipe. It is done on the computer, once:

1. Install **Python 3.12 or 3.13**, from [python.org](https://www.python.org/downloads/windows/).
2. Download the repo (**Code → Download ZIP**, or `git clone`) and put it in a short path, such as `C:\canopilot`:
   if it is buried deep inside other folders, ESPHome fails because of the path length. `requirements.txt` has to sit
   directly inside that folder.
3. In PowerShell, go into that folder and install ESPHome at the pinned version:

   ```powershell
   cd C:\canopilot
   py -3.12 -m venv .venv    # with Python 3.13: py -3.13
   .venv\Scripts\python -m pip install -r requirements.txt
   ```

4. Copy `recipes\secrets.example.yaml` as `recipes\secrets.yaml` and fill in the 2.4 GHz Wi-Fi, the two passwords
   (8 characters or more) and the master's IP. With example values it won't flash.
5. Find the board's port: in PowerShell, with the board unplugged, type
   `[System.IO.Ports.SerialPort]::GetPortNames()`; plug it in and type it again: the one that shows up extra is the
   board's (it is also in Device Manager, under **Ports (COM & LPT)**). Flash with the script, replacing `COMn` with
   that port:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\flash.ps1 Nodos\Camara\camara.yaml COMn
   ```

   The following times, over Wi-Fi: the node's IP instead of the COM port. For another node, change the recipe to
   `Nodos\<Nodo>\<recipe>.yaml`, for example `Nodos\Potencia\potencia.yaml` or `Nodos\Riego\riego.yaml`. To change a
   value in it, open it with Notepad (`notepad Nodos\Potencia\potencia.yaml`), edit with spaces, not Tab, save and
   flash again. The ESP32-S3 master:
   [master README › How to flash](../recipes/master/README.en.md#how-to-flash).

**The binaries built here carry your Wi-Fi:** don't share them. More detail:
[10 · Flashing and reading logs](../aprender/10-grabar-y-logs.en.md).

## Next

- [Building the master](armar-el-master.en.md): the three master options, stage by stage.
- [Maintaining the master](mantener-el-master.en.md): forgotten password, update, move, uninstall and restore.
- [Building the Climate sensor node](armar-el-clima.en.md): from the devkit to the tube in the room.
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.en.md): the full installation, step by step.
- [Glossary](../aprender/glosario.en.md): every technical word, in one line.
- [All the guides](README.en.md).
