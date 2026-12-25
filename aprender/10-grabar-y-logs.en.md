[Español](10-grabar-y-logs.md) · **English**

# 10 · Flashing and reading logs

Read first: [03 · 5 V and 3.3 V](03-5v-y-3v3.en.md): to flash over USB, the 5 V supply must be disconnected.

## What it's for in Canopilot

- **The first time, each node is flashed over USB:** from the browser at [canopilot.com](https://canopilot.com) (Climate sensor, Power, Irrigation and Air, with nothing to install) or with `tools/flash.ps1`; after that, over WiFi (OTA) to its IP ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes)). Climate sensor has its own script, `clima.ps1`, with `validar`, `compilar`, `flashear` and `logs` ([Climate sensor › Flashing](../Nodos/Clima/README.en.md#flashing)).
- **The reference boards have a CP2102 chip** and do not enter download mode on their own: you have to **hold BOOT** while esptool connects ([HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions)).
- **The log** says whether the node started, with which IP and which sensors it found.
- **Pinned version:** ESPHome 2026.11.3. Changing the version means repeating the tests ([Climate sensor › Flashing](../Nodos/Clima/README.en.md#flashing)).

## Core theory

**Flashing** means copying the firmware into the ESP32's flash memory. The PC talks to the board through a **serial port** that comes in over USB. On the board, a bridge chip converts USB to serial (CP2102, CH340 or others), and Windows needs its driver. Espressif links the [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) driver and says to check your board's guide for which chip it has ([Espressif](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/establish-serial-connection.html)). The CH340 driver comes from its maker, WCH ([CH341SER](https://www.wch-ic.com/downloads/CH341SER_EXE.html)).

**Download mode.** To flash it, the ESP32 has to start in download mode. Many boards do this on their own; if yours does not, hold **BOOT** and press **RESET** once (Espressif). On the reference boards, holding BOOT while it connects is enough.

![The PC connects over a USB data cable to the devkit's bridge chip and on to the ESP32; BOOT and EN next to the USB, VIN and 3V3 at the ends of the pin rows](img/10-devkit.en.svg)

**OTA.** Once the first firmware is in, the node is already on the WiFi, and later flashes go to its IP, without a cable.

**The log** is what the firmware reports as it runs. ESPHome has levels: ERROR (something stops it from working), WARN (recoverable problems, like an invalid reading), INFO and DEBUG, which is the factory default ([ESPHome, logger](https://esphome.io/components/logger/)). You read it over USB or WiFi.

**One program at a time.** If you have a serial monitor open, the port stays busy and you cannot flash: close it first (Espressif).

**The binary carries your WiFi.** Do not publish it or push it to Git ([Climate sensor › Flashing](../Nodos/Clima/README.en.md#flashing)).

## `secrets.yaml` and port

With ESPHome installed ([Installing › No browser](../guias/instalar.en.md#no-browser-flashing-with-esphome)),
flashing needs two things:

1. **`recipes/secrets.yaml`, once:** in PowerShell, in the repo folder:

   ```powershell
   copy recipes\secrets.example.yaml recipes\secrets.yaml
   notepad recipes\secrets.yaml
   ```

   Fill in the 2.4 GHz WiFi, the two passwords (8 characters or more) and the master's IP
   ([09 · Home networks](09-redes-en-casa.en.md)), and save. With an example
   value, `flash.ps1` won't flash.
2. **The board's port:** in PowerShell, with the board unplugged, type
   `[System.IO.Ports.SerialPort]::GetPortNames()`; plug it in and type it again: the one that shows up extra is the
   board's. It is also in Device Manager, under **Ports (COM & LPT)**.

## Practice: flash a node and read its IP

**You need:** a node with no load wires, a USB data cable ([Minimal tools](../guias/herramientas.en.md)), the PC with ESPHome installed and a complete `recipes/secrets.yaml` (above).

**Do this:**

1. Without the board plugged in, run `[System.IO.Ports.SerialPort]::GetPortNames()` in PowerShell. Plug it in and run it again.
2. Flash it with `tools/flash.ps1` and that COM, holding BOOT while it connects. Let the log run.
3. Open `http://<IP>/` on your phone.
4. Flash the same node again, now over OTA, with the IP in place of the COM.

**You should see:**

- **Step 1:** one **new** COM appears. That is the board's. If none appears, check the cable and the driver.
- **Step 2:** it compiles, flashes, and the log shows the IP. Write it down.
- **Step 3:** it opens the node's web page.
- **Step 4:** the log shows `Update complete` and the node restarts ([Climate sensor PRUEBAS](../Nodos/Clima/PRUEBAS.en.md#first-test-on-a-board)).

## Common mistakes

- **A cable that only charges.** The PC does not see any port.
- **The 5 V supply connected while you flash over USB.** Two power sources are joined blindly.
- **Not holding BOOT.** esptool does not connect. If it keeps happening, the usual fix is a 10 µF capacitor between EN and GND ([HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions)).
- **A serial monitor left open.** The port stays busy.
- **Flashing the wrong COM.** Check which one appears when you plug it in; do not guess.
- **A 5 GHz network.** The ESP32 cannot see it: you need the 2.4 GHz one ([09 · Home networks](09-redes-en-casa.en.md#core-theory)).
- **Leaving the example WiFi or keys in place.** `flash.ps1` will not flash while any example value is left: WiFi, keys or the master's IP.
- **A different ESPHome version.** It changes what was tested.
- **Sharing the binary.** It carries your WiFi.

## Where to go next

- [PUESTA-EN-MARCHA §0 and §2](../docs/PUESTA-EN-MARCHA.en.md#2-flash-the-other-nodes): secrets, ports and flashing each node.
- [HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions): the boards and download mode.
- The "Flashing" section of each node's README, for example [Climate sensor](../Nodos/Clima/README.en.md#flashing).
- [11 · Sensors: what they really measure](11-sensores.en.md).
- [12 · Troubleshooting](12-diagnosticar.en.md).
- [All lessons](README.en.md).
