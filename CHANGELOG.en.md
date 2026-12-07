[Español](CHANGELOG.md) · **English**

# Changes

One section per version, newest first. There is a single version for the whole project (master, nodes and web
UI): it lives in [`VERSION`](VERSION) and follows [SemVer](https://semver.org/). How a version is released:
[docs/DESARROLLO.en.md](docs/DESARROLLO.en.md#versions).

## 0.9.1 — 2026-12-07

First public version, in beta: the software is tested; the hardware and the long test in a real room are not
finished yet. 1.0.0 comes out when they are.

- **Master** on an ESP32-S3 with ESPHome (experimental, not yet tested on a board) or on a Windows PC: phases, humidistat, thermostat, VPD and CO₂, When / If /
  Do rules, shortcuts, irrigation per zone, one CSV per day, charts, alerts via Telegram and the web UI from your
  phone.
- **PC master without compiling:** a zip in Releases that installs with a double click.
- **Master on Linux:** a package in Releases that installs with `sudo ./instalar.sh`; tested on a PC with Debian 13.
  On a Raspberry Pi it is experimental: not tested on one yet. With Tailscale, the
  web opens from your phone away from home, same as with the PC. The web warns if the data goes to the system microSD.
- **Factory password:** a new installation starts with user `admin` and password `canopilot` already active. Change
  it in Settings. The web UI warns while that password is still in use. Existing installations keep their access
  settings. If the saved settings cannot be read, the factory password applies instead of no password.
- **The API rejects changes from another page:** a foreign site open in the same browser cannot drive the master.
- **Nodes without compiling:** Climate sensor, Power node, Irrigation and Aire are flashed from the website with Chrome, Edge
  or Firefox on a computer, and the Wi-Fi is entered over the same USB cable *(unverified)*.
- **Nodes:** Climate sensor, Power node, Irrigation and Camera (PC master only), each with its recipe, its pinout, its schematic and its
  bench web page.
- **Aire (beta):** air conditioner node over IR (940 nm LED with an NPN 2N2222 transistor). Still no bench web page or diagrams; see its README.
- **CO₂ on the Climate sensor** (I2C and UART), with no CO₂ node and no permit; optional buzzer on the Climate sensor.
- **What you already have:** ESPHome, Shelly and Tasmota devices on the network; Zigbee through Zigbee2MQTT with the
  PC master.
- **If the master goes down:** each of your own nodes keeps repeating what it was doing in the last 48 h, and the CO₂
  valve stays closed.
- **Hardware:** the first installation is being commissioned. Each doc marks with *(unverified)* what has not been
  measured on a board yet.
