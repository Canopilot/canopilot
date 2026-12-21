[Español](README.md) · **English**

# `master` recipe — the room's master

File: [`../master.yaml`](../master.yaml).

## What it does

It is the brain of the room:
- discovers the devices on the network and lets you add them;
- runs phases, lights, controllers, rules and irrigation;
- sends commands to the nodes, Shelly and Tasmota;
- saves the data to the microSD;
- sends alerts via Telegram;
- serves the web interface at `http://<master-ip>/cp/`.

With the master down, each of our nodes keeps repeating what it was doing (see the node recipes).

## Parts

| Part | What for | Notes |
|---|---|---|
| ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM), DevKitC-1 type board | the master | the recipe uses `board: esp32-s3-devkitc-1` |
| microSD module over SPI + card | data per day in CSV | optional: without an SD card only the last hours stay in the web interface, and the web interface warns about it |
| 5 V USB power supply | power | — |

## Wiring

> With octal PSRAM, GPIO26 to GPIO37 are taken by the memory: do not use them.

| microSD signal | S3 GPIO |
|---|---|
| CS | GPIO10 |
| MOSI | GPIO11 |
| CLK | GPIO12 |
| MISO | GPIO13 |
| VCC / GND | 3V3 (or 5 V if the module has a regulator) / GND |

Without an SD card, delete the `sd:` block of `cp_master` in the recipe.

![Master schematic: ESP32-S3 with the microSD module over SPI; CS on GPIO10, MOSI on GPIO11, CLK on GPIO12, MISO on GPIO13, VCC to 3V3 and GND to GND](diagramas/esquema.en.png)

## How to flash

1. Install Python, the code and ESPHome 2026.11.3 as in
   [Installing › No browser](../../guias/instalar.en.md#no-browser-flashing-with-esphome), steps 1 to 3.
2. Copy `recipes/secrets.example.yaml` to `recipes/secrets.yaml`. Set your WiFi network and change
   `fallback_password`: it is the password of the master's rescue network (at least 8 characters).
3. Connect the S3 over USB and run, in PowerShell, in the repo folder:

   ```powershell
   $env:ESPHOME_ESP_IDF_PREFIX = 'C:\ESPHome\idf'
   .venv\Scripts\esphome run recipes\master.yaml
   ```

   The first line is required on Windows: without it, the ESP32 tools go to a path that is too long and the build
   fails (pitfall T18 in `docs/ARQUITECTURA.md`).
4. The recipe has OTA: after the first USB flash, updates go over the network.

## How to get it running

1. On the router, **reserve a fixed IP** for the master. The nodes use it as their first time server: that IP goes in `master_ip` of `recipes/secrets.yaml`, which all node recipes read.
2. Open `http://<master-ip>/cp/` on your phone. On a new installation, the user is `admin` and the password is `canopilot`. Change it in Settings.
3. **Settings:** room name, Telegram if you want it and, if needed, another WiFi network. When you save the network, the master restarts and connects to the new one.
4. **Devices:** ESPHome nodes and Shelly devices show up on their own as new. Tasmota devices do not announce themselves: add them by IP. Tap each one, tell it what it is and which Function each entity has, and add it. A device that has not been added receives no commands.
5. **Phases, Control and Rules:** load your cycle. The factory values are examples.

## No ESP32: the master on a Windows PC

If the network has a PC that is always on, it can be the master. It does the same as the ESP32, with the same logic and the same web interface.

### Install it (or update it)

You don't need to install anything first. On the PC that will stay on:

1. Download [canopilot-master-pc.zip](https://github.com/canopilot/canopilot/releases/latest/download/canopilot-master-pc.zip), the latest version. It lands in **Downloads**.
2. Right-click the zip → **Extract All** → **Extract**. If Windows says it is running a security scan, wait a few seconds: it is normal. A folder opens with another folder inside: go into it.
3. Double-click **instalar**. There are two with that name: the right one says «Windows Command Script» in the **Type** column.
4. If Windows warns about an unknown publisher, click **Run**.
5. It asks for administrator permission twice: click **Yes** both times. If the second one doesn't show up, a shield is flashing in the taskbar: click it.
6. When it's done, the black window says `listo` and the address for your phone (it starts with `http://` and ends in `:8080/cp/`). Write it down and close the window with any key.
7. On your phone, on the same WiFi, open that address. The browser asks for a username and password: `admin` and `canopilot`. At the top it says «Factory password in use»: tap **Change it** and set your own.

Done: it keeps running on its own, also after restarting the PC. Then reserve the PC's IP in your router and continue from step 3 of [How to get it running](#how-to-get-it-running).

To update to a new version, do the same with the new zip: it usually doesn't ask for permissions and keeps the config and the data. If the black window ends in an error, or to move it to another PC, uninstall it or restore a backup: [Maintaining the master](../../guias/mantener-el-master.en.md).

### How it works

What changes compared with the ESP32:

- the data goes to `datos\` (one CSV per day, same format; downloaded from the web interface);
- the config is kept in `estado\`;
- Telegram goes out through Windows' `curl.exe`;
- the time is Windows' time, and the master passes it to the nodes over UDP/123.

From the repo, with g++:

```
bash sim/build.sh
powershell -NoProfile -ExecutionPolicy Bypass -File tools/pc-master/instalar.ps1
```

- The first time it asks for administrator permission, for two firewall rules in the `canopilot` group (the web interface, from the local network and from Tailscale; the time and discovery, only from the local network) and for the `Canopilot master` task.
- It is installed in `%USERPROFILE%\canopilot-master\`, with the log in `master.log`. **24/7, with no off button**, in three layers:
  1. the supervisor (`correr.ps1`) restarts it after ~6 s if it crashes; if its tick has not advanced for more than 120 s (`tick_age_ms` of `/cp/api/ping`, adjustable with `-TickMaxS`) or if it stops answering the ping for 1 min, it kills it and restarts it. The ping does not wait for the tick: a slow tick (the disk, a build) no longer gets it killed;
  2. the `Canopilot master` task starts the supervisor **when the PC turns on, without waiting for a user logon**, and relaunches it every 1 min if it died (runs as the user, S4U; the mutex makes a second supervisor exit on its own);
  3. outside the PC: if `latido.txt` has a URL (a healthchecks.io check with a Telegram alert), the supervisor calls it once a minute while the master answers. If the power, the network or Windows goes down, the calls stop arriving and the alert goes out from outside.
- **The PC doesn't go to sleep on its own:** while the supervisor runs, Windows doesn't put it to sleep for inactivity (the same request a video player makes; it is noted in `master.log`). **It doesn't stop what a person does:** closing the lid, the power button or Start → Sleep put it to sleep all the same, and on newer laptops (with modern standby) so does turning the screen off. So do it anyway: **Sleep: Never** and, on a laptop, the lid on «Do nothing» and the screen on Never, while plugged in ([Installing Canopilot](../../guias/instalar.en.md#2-install-the-master-on-the-pc)).
- What the software does not cover: the PC has to **turn itself back on** when the power returns (BIOS, "Restore on AC power loss" under *Power On*), and Windows must not stop at "Automatic Repair" if the power drops twice while it starts ([long test §0](../../docs/PRUEBA-LARGA.en.md)). If the master is still missing, the nodes switch to backup and keep repeating what they were doing.
- The web interface is at `http://<pc-ip>:8080/cp/`. On the router, reserve the PC's IP: that IP goes in `master_ip` of `recipes/secrets.yaml`, which all node recipes read.
- From outside home, and to install the web as an app on the phone (https): Tailscale on the PC and `tailscale serve --bg 8080` ([Getting in from outside home](../../guias/entrar-desde-afuera.en.md)).
- `estado\settings.json` stores the Telegram token and the web password, the same way the ESP32's flash does. Do not share that folder.
- A Shelly with a password does not work from the PC (it uses digest authentication). Without a password, it does.
- To take it off the PC: [Uninstall the master](../../guias/mantener-el-master.en.md#uninstall-the-master).

## No ESP32: the master on Linux (Raspberry Pi)

A Raspberry Pi, or any machine with Linux, can also be the master. It is the same program as the Windows PC one: same logic, same web interface, same data. With Tailscale you can get in from your phone away from home ([Getting in from outside home](../../guias/entrar-desde-afuera.en.md)).

> Not tested on a Raspberry Pi yet: the package is tested on a PC with Debian 13.

It works on:

- a Raspberry Pi 3, 4, 5 or Zero 2 W with **64-bit Raspberry Pi OS** (bullseye or newer);
- any PC or laptop with 64-bit Debian, Ubuntu or a derivative, with systemd.

It does not work on a Pi 1, 2 or the first Zero, or on a 32-bit system: the installer says so and installs nothing.

**The data, on a USB stick or drive.** A Pi boots from the microSD, and a microSD that writes all day can get damaged by a power cut; if it does, the master won't boot again. With the data on the microSD it works the same, but the web always warns about it. Even better: have the Pi boot from a USB drive (Pi 4 and 5).

Install or update, on the Pi, with the latest version (keeps the config and the data; when updating, `--datos` and `--puerto` stay as they were if you don't repeat them):

```
cd "$(mktemp -d)"    # an empty folder: so the cd below finds just one
curl -fLO https://github.com/canopilot/canopilot/releases/latest/download/canopilot-master-linux.tar.gz
tar xzf canopilot-master-linux.tar.gz
cd canopilot-master-linux-*/
sudo ./instalar.sh --datos /mnt/usb/canopilot --tailscale
```

If it says `curl` is not found: `sudo apt install curl`.

- `--datos <folder>`: where the data goes. Without this option, `/var/lib/canopilot/datos` (the microSD on a Pi). The USB stick has to mount by itself at boot (one line in `/etc/fstab`; see below).
- `--tailscale`: installs Tailscale and shows a link to sign in to your account. Then it tries `tailscale serve`, for https; the first time Tailscale asks you to enable it with another link. Without this option, the web works only at home.
- `--puerto <n>`: the web port, 8080 if not given.
- `--desinstalar`: removes it. It does not delete the config or the data, and it does not remove Tailscale.

How it ends up:

- the program in `/opt/canopilot-master/`; the config in `/var/lib/canopilot/estado/`; the log in `/var/lib/canopilot/master.log`;
- it runs as the `canopilot` user, without root. Its only permission is for port 123 (the nodes' clock);
- **24/7**: the `canopilot-master` service starts at boot, without a login, and systemd restarts it after 6 s if it crashes. The watchdog (`canopilot-vigia.timer`, every 30 s) restarts it if the tick has not advanced for more than 120 s or if it does not answer the ping for 1 min;
- alert from outside, as on Windows: if `/var/lib/canopilot/latido.txt` has a URL (a healthchecks.io check with a Telegram alert), the watchdog calls it while the master answers;
- **the clock:** a Pi has no clock battery (except a Pi 5 with its battery). At boot it has the time of the last shutdown until it syncs over the internet. Until then the master stays **without time**, like a freshly powered ESP32: it does not pass it to the nodes and the web says "Master clock not set". It takes the phone's time when you open the web, and the system's as soon as it syncs;
- the web interface is at `http://<pi-ip>:8080/cp/`, with user `admin` and password `canopilot`: change it as soon as you log in, in **More → System → Settings → Access**. On the router, reserve the Pi's IP: that IP goes in `master_ip` of `recipes/secrets.yaml`, which all node recipes read;
- `/var/lib/canopilot/estado/settings.json` stores the Telegram token and the web password. Do not share it;
- as on Windows, a Shelly with a password does not work (it uses digest). Without a password, it does.

Check the status and the log:

```
systemctl status canopilot-master
tail -f /var/lib/canopilot/master.log
```

**The USB stick, mounted by itself at boot.** Format it as ext4 (this erases it), and add it to `/etc/fstab` by its label (the `mkfs` below sets it); `nofail` lets the Pi boot even if the stick is missing:

```
lsblk -f                                   # find the stick (sda1)
sudo mkfs.ext4 -L canopilot /dev/sda1      # first time only: erases the stick
sudo mkdir -p /mnt/usb
echo 'LABEL=canopilot /mnt/usb ext4 defaults,noatime,nofail 0 2' | sudo tee -a /etc/fstab
sudo mount -a
findmnt /mnt/usb                           # must show the stick; if it prints nothing, it did not mount
```

From the repo, on Linux with Docker: `CANDIDATE_COMMIT=$(git rev-parse HEAD) bash tools/linux-master/empaquetar.sh` builds the same package in `.build/release/`.

The nodes live in `Nodos/<Nodo>/<nodo>.yaml` (under version control; they include `../../recipes/packages/`).
A private copy `recipes/mi-*.yaml` is still ignored by git. To flash from Windows, use `tools/flash.ps1 Nodos/Riego/riego.yaml COMn` the first time over USB, and after that with the node's IP instead of the COM port. It will not flash if `secrets.yaml` still has the example WiFi.

## Common problems

- **I changed the network from the web interface and the master did not come back.** If it cannot connect (for example, a mistyped password), the master raises its own network **"cp-master rescate"** (rescue network) with the password `fallback_password`.
  Connect with your phone: the captive portal opens so you can choose the network and enter the password again.
- **It does not connect to WiFi or drops often.** The ESP32 only uses 2.4 GHz. On the router:
  - WPA2-AES (not WPA3);
  - mixed n/ax mode (never "ax only");
  - fixed channel 1, 6 or 11;
  - 20 MHz width;
  - band steering off.
- **"No time."** There is no internet for SNTP. Opening the web interface from your phone is enough:
  the master takes the time from the phone. Status shows the time remaining until the cutoff. (An
  on light completes its slot according to elapsed time and stays off until reliable time returns;
  time rules and scheduled phase changes remain paused.)
- **"There is nowhere to save the history".** There is no card, it did not mount, or the wiring is wrong. The rest works the same.
- **A node does not show up as new.** It has to be on the same network and with `web_server:` (the node recipes already include it). Check that it is not on another VLAN or a guest network.
- **"X sin señal" (X has no signal).** The device has not talked in 5 minutes: no power, off the network, or it changed IP and has not announced itself again yet.
- **I forgot the password.** The user is `admin`. A new installation starts with `canopilot`. On the PC and on the Pi the password is kept in `estado\settings.json` (on the Pi, `/var/lib/canopilot/estado/settings.json`) and in every backup, as `web_password`: [how to read it](../../guias/mantener-el-master.en.md#i-forgot-the-password). On the ESP32-S3 there is no file: if you already changed it and cannot remember it and have no backup, erase the master's flash (for example `esptool erase-flash`), flash it again and configure it again.
