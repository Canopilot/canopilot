[Español](mantener-el-master.md) · **English**

# Maintaining the master

What to do with a master that is already running: read the password if you forgot it, update it, move it to another PC,
remove it, load a backup again, change the WiFi and replace a node. It applies to the Windows PC and to the Raspberry Pi;
the ESP32-S3 is noted where it differs. How it is built: [Assembling the master](armar-el-master.en.md).

**Go to:** [Password](#i-forgot-the-password) · [Update](#update-the-master) · [Move to another PC](#move-the-master-to-another-pc) · [Uninstall](#uninstall-the-master) · [Download a backup](#download-a-backup) · [Restore a backup](#restore-a-backup) · [I changed the WiFi](#i-changed-the-router-or-the-wifi-password) · [Replace a node](#replace-a-node-that-broke) · [The installer says there is already a master](#the-installer-says-this-pc-already-has-a-master) · [Port 8080 taken](#the-installer-says-port-8080-is-taken)

## I forgot the password

The web password (user `admin`) is stored in plain text on the master and in every backup you downloaded: reading it is
enough, nothing needs restarting.

- **Windows PC:** with the Windows account that installed the master, open PowerShell (Start → type `powershell`) and
  paste this:

  ```powershell
  Select-String -Path $env:USERPROFILE\canopilot-master\estado\settings.json -Pattern '"web_password":"[^"]*"' | ForEach-Object { $_.Matches.Value }
  ```

  It prints `"web_password":"your-password"`: the password is what sits between the second pair of quotes.
- **Raspberry Pi or Linux:** in the Pi's terminal, or over SSH:

  ```
  sudo grep -o '"web_password":"[^"]*"' /var/lib/canopilot/estado/settings.json
  ```

- **ESP32-S3:** there is no file to open. If you have a downloaded backup, open it with Notepad and look for
  `web_password`: it is the same password. Without a backup, you have to erase the master's flash (`esptool erase-flash`),
  flash it again ([How to flash](../recipes/master/README.en.md#how-to-flash)) and set it up again: the password goes back
  to `canopilot`.

Sign in with that password and, if you want another one: **More → System → Settings → Access**, **Password** and
**Repeat password**, **Save changes**. The browser asks you for it again once.

## Update the master

On the PC and the Pi it keeps the config and the data. The master gets updated; the nodes are not touched.

1. **See which version you have:** **More → System → Settings**, at the very bottom, says «Version …». If it is the one in
   the [latest release](https://github.com/canopilot/canopilot/releases/latest), there is nothing to do.
2. **Download the new package** like the first time: the `.zip` for the PC
   ([Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc)), the `.tar.gz` for the Pi
   ([master README](../recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi)).
3. **Install it on top:**
   - PC: extract the zip, go into the folder inside and double-click the **instalar** whose **Type** column says
     «Windows Command Script». With the same Windows account as the first time and without moving the folder. It
     usually doesn't ask for permissions. The port stays as it was, and at the end it says your configuration and
     password stayed as they were.
   - Pi: in the new folder, `sudo ./instalar.sh`. `--datos` and `--puerto` stay as they were if you don't repeat them.
   - ESP32-S3: download a backup and flash it again with ESPHome ([How to flash](../recipes/master/README.en.md#how-to-flash));
     from the second time on it goes over the network.
4. **Check:** at the very bottom of Settings is the new version, and Status shows the readings. While the master
   restarts, the nodes keep doing what they were doing ([SISTEMA §5.8](../docs/SISTEMA.en.md#58-when-the-master-is-missing)).

**If the new version does not start** (the installer says the master does not respond): the one you had was kept in
the `anterior` folder (PC: inside `canopilot-master`; Pi: `/opt/canopilot-master/anterior`). To go back, install the
package of the previous version again, from [Releases](https://github.com/canopilot/canopilot/releases). Installing
the one that does not start again does not lose that copy. The config and the data are not touched.

**The nodes** keep running with the firmware they have and stay onboarded. A node flashed from
[canopilot.com](https://canopilot.com) checks every 12 h whether the site has another version (it needs internet
access); if it does, in **More → Devices** (on a computer, the menu is on the left) the node's card shows **Update
to** and the version, on the card itself: it is not in its **More**. Tap it: the node downloads that version, signed by the project, restarts
and comes back in a minute or two. It never updates on its own. Before flashing it closes the CO₂, the pump and the
zones, and the Power node turns the lamps off until the master asks for them again
([What Canopilot does not do](que-no-hace.en.md)): better update it with the lights off.

- **A factory node without the button,** if it has internet access, has firmware from before the button: flash it
  once from the site, like the
  first time ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)),
  without ticking «Erase device»: that keeps its settings.
- **A node with your own recipe** (you flashed it with ESPHome) has no button: update it over WiFi with ESPHome, with
  the node's IP in place of the COM port ([No browser](instalar.en.md#no-browser-flashing-with-esphome)). To move a
  factory node to your recipe, the first time goes over USB: the factory firmware only accepts programs signed by the
  project. Without the button, `(there is a newer one)` next to the firmware means another node of the same type has a
  newer one.
- **A Power or Irrigation node with active-high relays** (your recipe with `reles_invertidos: "false"`) is not flashed
  from the browser: the factory firmware inverts every output, and lamps, CO₂ valve and pump stay on while the master
  sees them off.

## Move the master to another PC

There is one master per room: the old one comes out before you restore on the new one. While there is no master, the
nodes keep doing what they were doing ([What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md#1-what-each-thing-does)).

1. **On the old PC, download the backup** ([Download a backup](#download-a-backup)) and take it to the new PC.
2. **On the new PC, install the master** ([Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc)). It
   opens on Status, with no devices yet.
3. **Take out the old master:** [Uninstall the master](#uninstall-the-master), without deleting its folder yet.
4. **Hand the IP to the new one:** on the router, change the MAC of the old PC's reservation to the new PC's
   (`ipconfig /all`, as in Installing Canopilot §2). If you set the IP in Windows, set the same one on the new PC. With
   another IP, the nodes look for the time at `pool.ntp.org` ([What Canopilot does not do](que-no-hace.en.md)).
5. **Restore the backup** on the new master: [Restore a backup](#restore-a-backup).
6. **The charts** (optional, untested): copy the files from the old master's `datos` folder
   (`%USERPROFILE%\canopilot-master\datos` on Windows, `/var/lib/canopilot/datos` on the Pi) into the new one's `datos`,
   without replacing today's.
7. **What does not travel in the backup:** the outside alert (`latido.txt`), and keeping the PC from sleeping, turning
   on by itself and getting stuck on «Automatic Repair» ([Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc)).
8. **Check:** Status shows the readings from all the nodes. When everything works, delete the old master's folder.

## Uninstall the master

- **Windows:** as administrator. Start → type `powershell` → right-click → **Run as administrator**, and paste:

  ```powershell
  Unregister-ScheduledTask -TaskName 'Canopilot master' -Confirm:$false
  Get-CimInstance Win32_Process -Filter "Name = 'powershell.exe'" | Where-Object { $_.CommandLine -like '*canopilot-master\correr.ps1*' } | ForEach-Object { taskkill.exe /F /PID $_.ProcessId }
  Get-Process cp_master_host -ErrorAction SilentlyContinue | ForEach-Object { taskkill.exe /F /PID $_.Id }
  Remove-NetFirewallRule -Group 'canopilot'
  ```

  It removes the task, stops the program and removes its firewall rules. The `canopilot-master` folder stays in your user
  folder, with the config and the data: delete it only if you already downloaded the backup and don't want the charts.
- **Raspberry Pi or Linux:** the commands for
  [installing it](../recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi), with
  `sudo ./instalar.sh --desinstalar` on the last line. It removes the service and the
  program, and leaves the config and the data in `/var/lib/canopilot` and in the `--datos` folder. It does not remove
  Tailscale.

## Download a backup

**More → System → Settings → Backup → Download backup.** Download one when you finish setting up and another every time
you change something big.

- It carries the devices, the phases, the climates, the rules, the room and the settings, with the Telegram token and
  the web password.
- It does not carry the chart data or the Status Notes.
- **It has your passwords: keep it private.**

## Restore a backup

It loads a file from **Download backup** onto this master and replaces what is there.

1. **Open Restore backup:** **More → System → Settings → Backup → Restore backup**.
2. **Choose the file:** **Choose file**. It shows «This is what will be loaded, instead of what is there now» with the
   devices, the climates, the phases, the rules and the room.
   - If it says it is not a Canopilot backup, it is not the one **Download backup** gives you.
3. **Download the current configuration** with **Download…**, in case you want to go back.
4. **Restore:** **Restore backup** and **Confirm restore**. If it says the backup is from a newer version,
   [update the master](#update-the-master) and try again.

What it replaces: everything the backup carries (devices, climates, phases, virtual sensors, rules, tasks, shortcuts,
room, cameras on the PC and the Pi, and settings). The web password and the Telegram token become the backup's. Before
loading it, it turns off the outputs of the current configuration and releases the manual overrides and the irrigation
queue: pick a moment when that doesn't matter. It does not touch the chart data, the alert history or the Notes.

When it finishes, the **Review after restoring** card appears at the top of Settings. It stays, in every browser, until
you tap **Done**:

- **Devices:** «Every device answered», or «No contact yet: …» with **Go to Devices**. At first it is normal. If it
  persists, the device is off, on another WiFi or changed IP: on its card, **Fix address**.
- **Inventory:** «Inventory matches». With «Inventory differs, …», the device lacks a signal the backup had or has a new
  output: **Check terminals**.
- **Outputs:** «Every output reported», or «Outputs not reported: …» with **Go to Status**.
- **Rules and Tasks:** «Rules to review» or «Tasks to review», with **Go to Rules** or **Go to Tasks**. Check each one
  before enabling it.

The card looks again by itself while something is missing. When everything is in order, **Done**.

## I changed the router or the WiFi password

Each node keeps the WiFi on its board and does not find out about the change. Almost all of them move to the new
network from your phone, without flashing them again.

Meanwhile, the nodes without WiFi do not see the master: the Power and Irrigation nodes repeat what they did over the
previous two days, the lights keep their schedule and the CO₂ stays closed
([What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md#1-what-each-thing-does)). If the Power node
is on a cable and the master is still on the network, the master keeps running it: without the Climate sensors'
readings, the climates turn their outputs off until the readings come back ([Alerts › Climate](avisos.en.md#3-climate)).

1. **The new network, 2.4 GHz:** the ESP32 boards do not see the 5 GHz one. What suits the router:
   [master's Common problems](../recipes/master/README.en.md#common-problems).
2. **The master first:**
   - PC or Pi: connect it to the new network and reserve its IP on the router, as in
     [Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc); ideally the same one as before. With
     another IP the web address changes, and the nodes look for the time at `pool.ntp.org`
     ([What Canopilot does not do](que-no-hace.en.md)).
   - ESP32-S3: if the old network still works, load the new one from **More → System → Settings → Master WiFi**,
     **Network** and **Password**. If not, after 90 s without a network it brings up «cp-master rescate»: join it from
     your phone with the `fallback_password` from `recipes/secrets.yaml` and, on the page that opens, choose the new
     network and type its password.
3. **Then the nodes, one at a time, the Climate sensors first:** that way, when the Power and Irrigation nodes come
   back, the master already has readings. After 10 min without WiFi, each node brings up its own network, with its
   name: `cp-clima-` and six letters and numbers, `cp-potencia`, `cp-riego` (`cp-riego-` and six more if you flashed it
   from the site) or `cp-aire`.
   1. On your phone, join that network. The password is `canopilot` if you flashed it from the site, or the
      `fallback_password` from `recipes/secrets.yaml` if you flashed it with your recipe.
   2. On the page that opens, choose the new network, type its password and save.
   3. If its network does not show up after 10 min, unplug the node, plug it back in and wait another 10 min. On the
      Power node, that leaves the lights off until the master comes back.
4. **With your recipe, fix `recipes/secrets.yaml`:** `wifi_ssid`, `wifi_password` and, if it changed, `master_ip`. The
   WiFi you loaded on the page can be lost at the next flash, and then the one in that file applies.
5. **The ones without that page:**
   - The Camera: fix `recipes/secrets.yaml` and flash it again over USB
     ([Installing › No browser](instalar.en.md#no-browser-flashing-with-esphome)).
   - The 8DI-8RO (Power or Irrigation node) that goes over a cable: move its cable to the new router. Its WiFi, if you loaded it,
     changes as in step 3, with the cable unplugged ([Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)).
   - Shelly or Tasmota plugs: as their manual says ([WiFi plugs §4](enchufes-wifi.en.md#4-put-it-on-your-wifi)).
6. **In More → Devices:** if the router gave them another IP, the master finds the nodes by itself, by their name. For
   any still without signal: on its card, **Fix address**, with the IP from the router's list of connected devices.
7. **Check:** Status shows the readings from all the nodes and no device is left without signal.

## Replace a node that broke

The new board takes the old one's place and keeps its rules and climates; what the old board stored does not come
back.

1. **Write down the old one's IP:** **More → Devices**, on its card, **Connection**.
2. **Remove the old one:** on its card, **Remove device** and **Confirm: remove …**
   ([Using the master › Replace a device](usar-el-master.en.md#replace-a-device)).
3. **Flash the new board** with the same recipe and the same keys: from the site, like the first time
   ([Installing Canopilot §3](instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)), with the same
   WiFi; or with your recipe and the same `recipes/secrets.yaml`, the first time over USB
   ([Installing › No browser](instalar.en.md#no-browser-flashing-with-esphome)).
4. **Give it the old one's IP:** on the router, reserve that IP with the new board's MAC, like the PC's in
   [Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc); if it was reserved for the old one, change
   the MAC. The MAC is in the router's list of connected devices. Unplug the node and plug it back in so it takes the
   IP. Without the same IP, the master does not offer the transfer.
5. **If it does not show up as New:** a Power, Air or Irrigation node flashed with your recipe has the same name as
   the old one, and a removed name does not come back in on its own. In **Removed**, **Add again**.
6. **Add it with the old one's settings:** its **New** card says «A removed device used this address…»: leave
   **Transfer …** with the old one's name selected. On a node with outputs, if it says «This device was here before.
   Restore its outputs?», tap **Restore outputs**. Finish adding it like the first time
   ([PUESTA-EN-MARCHA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).
7. **Check:** in PowerShell, in the repo folder:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <ip-del-nodo>
   ```

   Good if it ends in `bringup: 0 fallas`. It looks for the master at the `master_ip` in `recipes/secrets.yaml`; if you
   don't have it, add `-Master <ip-del-master>:8080`. If it asks for a password, it is the web one. Without the repo:
   the card no longer says **New** and Status shows its readings.

**What is kept and what is not:**

- **Move to the new one:** with **Transfer**, the signals of the rules, the climates and the virtual sensors; with
  **Restore outputs**, the function of each output. Only the ones with the same name on the new one: with another board
  or recipe, check the missing ones.
- **Not part of the transfer:** the tasks and the shortcuts. Check them in **Tasks** and **Shortcuts**.
- **The charts and the history** of the old one keep their old keys.
- **What lives on the board goes back to factory:** each output's protections and, on the Power node, «CO2 tope por
  hora» and «CO2 pulso máximo». Load the cap again with your flow rate
  ([15 › Practice](../aprender/15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap)).
- **It does not bring the backup history:** if the master is missing on its first day, its outputs stay off
  ([What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md#1-what-each-thing-does)).

## The installer says this PC already has a master

There is one master per PC, and the Windows task launches it from the folder of the account that installed it. The message
says which one.

- **You wanted to update it:** sign in to Windows with the account that installed it and repeat
  [Update the master](#update-the-master).
- **You wanted to move it to another account or folder:** it is [Move the master to another PC](#move-the-master-to-another-pc), on
  the same PC.

## The installer says port 8080 is taken

The message names the program that uses that port. If it isn't resolved, the master would start and crash over and over,
so the installer stops. Two ways out:

- **Close that program** and install again.
- **Install on another port.** In the zip's folder, click the Explorer address bar, type `cmd` and Enter. In that window:

  ```
  instalar.cmd -Puerto 8081
  ```

  The web ends up at `http://<pc-ip>:8081/cp/`, and updating keeps it: there is no need to repeat `-Puerto`. On
  the Pi it is `--puerto 8081`, and it is kept too.

## What doesn't work as a master

- **A Mac (macOS):** there is no program for macOS.
- **A NAS:** untested. The Linux package installs only on a 64-bit Linux with systemd, and if it doesn't have them the
  installer says so and installs nothing.
- **A 32-bit Linux, or a Raspberry Pi 1, 2 or Zero (the first one):** same, the installer says so and installs
  nothing.
- **A Windows that is not 10 or 11, 64-bit:** untested.
- **A PC that goes to sleep or gets turned off:** with the PC asleep there is no master ([Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc)).

## Next

- [Assembling the master](armar-el-master.en.md): the three master options, stage by stage.
- [master README](../recipes/master/README.en.md): every installer option.
- [All guides](README.en.md).
