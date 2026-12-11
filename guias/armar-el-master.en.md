[Español](armar-el-master.md) · **English**

# Assembling the master

The master makes the decisions for the room. It collects the readings, runs phases, controllers and rules, stores the data and sends the alerts. There is one per room, and it can be one of three things ([SISTEMA §4.1](../docs/SISTEMA.en.md#41-master--one-per-room-optional-one-for-several-rooms)):

- a **PC with Windows** that stays on all the time;
- a **Raspberry Pi** (or any Linux) that stays on all the time;
- an **ESP32-S3** (not yet tested on a board) with a microSD card.

With the PC or the Pi you can open the web from outside home ([Getting in from outside](entrar-desde-afuera.en.md)). With the ESP32, only at home.

It has no sensors or relays: the tutorials put those on separate nodes. Build it first, because without a master the nodes can be flashed but nobody can onboard them.

**Before you start:** with the PC or the Pi, nothing. With the ESP32-S3, [03 · 5 V and 3.3 V](../aprender/03-5v-y-3v3.en.md) and [14 · Joining wires](../aprender/14-unir-cables.en.md).

## 1. PC, Raspberry Pi or ESP32-S3

> **The ESP32-S3 is not yet tested on a board, and the Raspberry Pi has not been tested on a Pi yet** (it runs the
> same program as the PC, tested on Linux on a PC, Debian 13). **If you don't know which to pick, use the PC.**

| | PC with Windows | Raspberry Pi (Linux) | ESP32-S3 |
|---|---|---|---|
| What you need | a PC that is always on, on the same network as the nodes | a Pi 3, 4, 5 or Zero 2 W with 64-bit Raspberry Pi OS, and a USB stick or drive for the data | an ESP32-S3 N16R8 (16 MB of flash, 8 MB of PSRAM), a microSD module over SPI, and its card ([ARCHITECTURE §4.1](../docs/ARQUITECTURA.en.md#41-hardware)) |
| Where the data is stored | on the PC | on the USB stick. The microSD works too, but the web warns you: a power cut can damage it | on the microSD card; without a card, only the latest readings, for the short chart, and the web warns you ([ARCHITECTURE §4.7](../docs/ARQUITECTURA.en.md#47-data-on-sd)) |
| From outside home | yes, with Tailscale | yes, with Tailscale | no |
| Zigbee | yes, with Zigbee2MQTT ([Zigbee](../docs/ZIGBEE.en.md)) | yes, with Zigbee2MQTT | no |
| How to install it | with a double click: [the steps](../recipes/master/README.en.md#install-it-or-update-it) | the [master README](../recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi) | with ESPHome: [how to flash](../recipes/master/README.en.md#how-to-flash) |

With any of the three, the router must let you reserve an IP address: that way the web address doesn't change and,
if you flash with ESPHome, the nodes' `master_ip` stays valid
([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)).

## 2. Build stages

Each stage ends with a test that you measure or see in the web. **If it does not pass, you do not move on to the next one.**

### With a PC

#### Stage P1 · Install it

- **What to do:** install it with a double click, following [these steps](../recipes/master/README.en.md#install-it-or-update-it).
- **Test:** open `http://<pc-ip>:8080` from the PC and from your phone: **Status** opens. In the Windows Task Scheduler there is a task called `Canopilot master` ([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)).
- **If the installer ends in an error:** [Maintaining the master](mantener-el-master.en.md#the-installer-says-this-pc-already-has-a-master) explains the two most common ones.

#### Stage P2 · Make it come back on its own

- **What to do:** the settings in [Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc): that it
  never sleeps (the master doesn't let it go to sleep on its own, but the lid, the button or Sleep do), that it turns
  on by itself when the power returns, and that Windows doesn't get stuck in «Automatic Repair». Then, restart the PC.
- **Test:** after the restart, the web is back without you touching anything ([PUESTA §4](../docs/PUESTA-EN-MARCHA.en.md#4-first-checks)).

#### Stage P3 · From outside and as an app (optional)

- **What to do:** Tailscale on the PC and on the phone, and `tailscale serve --bg 8080` on the PC for https ([Getting in from outside](entrar-desde-afuera.en.md)). With https, the web installs as an app: on the phone open `https://<pc>.<your-tailnet>.ts.net/cp/` and, from the browser menu, **Add to home screen** (on iPhone, from Safari: **Share › Add to Home Screen**).
- **Test:** on mobile data, `https://<pc>.<your-tailnet>.ts.net/cp/` opens Status. Installed as an app, it opens without the browser bar.

### With a Raspberry Pi

#### Stage L1 · Install it

- **What to do:** 64-bit Raspberry Pi OS on the microSD (with Raspberry Pi Imager), the USB stick mounted, and install the master with `--datos` and `--tailscale`, as the [master README](../recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi) says.
- **Test:** open `http://<pi-ip>:8080/cp/` from your phone: **Status** opens, without the microSD warning. `systemctl status canopilot-master` says `active (running)`.

#### Stage L2 · Make it come back on its own

- **What to do:** unplug the Pi and plug it back in. The Pi switches itself on when the power returns.
- **Test:** within 2 minutes the web is back without you touching anything, and from outside too ([Getting in from outside](entrar-desde-afuera.en.md)).

### With an ESP32-S3 (not yet tested on a board)

#### Stage S1 · The S3 alone, flashed

- **What to do:** flash it over USB with ESPHome, as the [master README › How to flash](../recipes/master/README.en.md#how-to-flash) explains. There is no browser-flashable binary for the S3. Nothing connected.
- **Test:** from your phone, the master's web app opens and warns that there is no SD card: you have not connected it yet ([ARCHITECTURE §4.7](../docs/ARQUITECTURA.en.md#47-data-on-sd)).

#### Stage S2 · The microSD, on the breadboard

- **What to do:** with the S3 off, connect the microSD module with Dupont wires, to the pins in the [master README › Wiring](../recipes/master/README.en.md#wiring). GPIO26 to GPIO37 are used by the S3's memory: connect nothing there ([ARCHITECTURE §4.1](../docs/ARQUITECTURA.en.md#41-hardware)).
- **Test:** when you power it on, the web stops warning that there is no SD card. A while later, the day's CSV can be exported from the web and has rows ([SISTEMA §5.9](../docs/SISTEMA.en.md#59-data)).

#### Stage S3 · On the final board

- **What to do:** move what is on the breadboard to a perfboard or a shield, one wire at a time ([14 · Joining wires](../aprender/14-unir-cables.en.md)), and put it in its box. It is powered through its USB port, with a 5 V charger ([master README › Parts](../recipes/master/README.en.md#parts)).
- **Test:** repeat the stage S2 test.

### For all three

#### Stage A · A fixed IP

- **What to do:** reserve the master's IP on the router, as
  [Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc) says. With the Pi or the ESP32-S3, its MAC
  and its IP are in the router's list of connected devices.
- **Test:** restart the master and the router: the web opens again at the same IP.

#### Stage B · The clock

- **What to do:** nothing. The master takes the time from the internet and, if there is none, from your phone when you open the web ([ARCHITECTURE §4.8](../docs/ARQUITECTURA.en.md#48-time)).
- **Test:** **Status** shows the time on your clock. Without a reliable time, the web says “No time”
  and **Status** shows how long remains until the cutoff. (An on light completes its slot according
  to elapsed time and stays off until reliable time returns; time rules and scheduled phase changes
  remain paused.)

#### Stage C · Settings and backup

- **What to do:**
  1. Open `http://<master-ip>:8080/cp/`. User `admin`, password `canopilot`.
  2. If it asks for the **Room name (optional)**, type it or tap **Not now**. You can change it later in Settings.
  3. Tap **Change password** (or, on the «Factory password in use.» notice, **Change it**). Settings → Access opens:
     enter a password of your own and save. The browser asks you for it again once. If you forget it:
     [I forgot the password](mantener-el-master.en.md#i-forgot-the-password).
  4. In **More → System → Settings → Alerts**, paste the Telegram token and tap **Find the chat**
     ([13 · The master's web app](../aprender/13-web-del-master.en.md)).
  5. In **More → System → Settings → Backup**, tap **Download backup**
     ([PUESTA §4](../docs/PUESTA-EN-MARCHA.en.md#4-first-checks)).
- **Test:**
  - the Telegram test alert reaches your phone;
  - a JSON file is downloaded, with devices, phases, climates and rules. **It has credentials: keep it private.**

#### Stage D · The first node

- **What to do:** flash a node and onboard it. The simplest one is a Climate sensor ([Assembling the Climate sensor](armar-el-clima.en.md#stage-7--onboarding-in-canopilot)).
- **Test:** the node's card stops saying **New**, and its readings show up in **Status** ([PUESTA §4](../docs/PUESTA-EN-MARCHA.en.md#4-first-checks)).

#### Stage E · It goes down and comes back

- **What to do:** with the node running, turn the master off for 5 minutes, then back on. The PC, with Start → Shut
  down: closing only the program proves nothing, because it relaunches itself after ~6 s. The Pi or the ESP32-S3, by
  unplugging them.
- **Test:** when it comes back, the readings show up in **Status** by themselves. While it is off, the nodes keep doing what they were doing ([SISTEMA §5.8](../docs/SISTEMA.en.md#58-when-the-master-is-missing)). The master cannot alert about its own outage. With a PC or a Pi, a check from outside alerts you, if you set it up (the PC:
[Installing Canopilot §2](instalar.en.md#2-install-the-master-on-the-pc); the Pi:
[master README](../recipes/master/README.en.md#no-esp32-the-master-on-linux-raspberry-pi)).

## 3. Control photos

A folder for the master, with the photos named by stage (for example `S2-microsd.jpg`).

| Stage | What to photograph |
|---|---|
| P1 | The Windows Task Scheduler, with `Canopilot master`. |
| L1 | The output of `systemctl status canopilot-master`. |
| S2 | The microSD module, with each Dupont wire and its GPIO readable. |
| S3 | The perfboard or the shield, both sides. |
| A | The IP reservation on the router. |
| C | The Settings screen, with the Telegram token out of sight. |

## Keep reading

- The main path goes on with **an output and a target**: the Power node with one device
  ([Building the control panel](armar-el-tablero.en.md)) and a climate in Control that drives it
  ([13 · The master's web app](../aprender/13-web-del-master.en.md)). It is the same order as in [Installing Canopilot](instalar.en.md).
- [13 · The master's web app](../aprender/13-web-del-master.en.md).
- [PUESTA-EN-MARCHA §0, §3 and §4](../docs/PUESTA-EN-MARCHA.en.md).
- [SISTEMA §5.8](../docs/SISTEMA.en.md#58-when-the-master-is-missing): what the nodes do without a master.
- [master README](../recipes/master/README.en.md).
- [Maintaining the master](mantener-el-master.en.md): update, move, uninstall and restore a backup.
- [Getting in from outside](entrar-desde-afuera.en.md).
- [All guides](README.en.md).
