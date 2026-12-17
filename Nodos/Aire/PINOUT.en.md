[Español](PINOUT.md) · **English**

# Air node — pinout and connections

ESP32-WROOM-32 (`esp32dev`), 30- or 38-pin devkit. **GPIO25 / IO25 / D25** identifies the signal, not physical pin number 25. The standard assembly stays outside the split unit.

![Air node schematic: VIN through 100 Ω to the IR LED and the LED to the collector of an NPN; GPIO25 through 1 kΩ to the base and 10 kΩ to ground; the optional DS18B20 on GPIO26 with 4.7 kΩ to 3V3](diagramas/esquema.en.png)

## IR LED with transistor (factory)

```text
VIN 5 V ----[100 Ω, ¼ W]---- 940 nm IR LED anode
                              cathode ---- NPN collector
GPIO25 --------[1 kΩ]---------------------- base
ESP32 GND -------------------------------- emitter
                            base --[10 kΩ]-- emitter
```

- Power the devkit over USB; the LED branch takes that 5 V from the **VIN** pin (labelled **5V** on some boards), never from 3V3 or a GPIO.
- NPN, for example 2N2222: identify base/collector/emitter in the exact part's datasheet; do not infer lead order from its flat face.
- LED anode is usually the long lead; cathode is usually marked by a flat edge. Verify if unmarked or trimmed.
- 100 Ω limits mark current to approximately 36 mA, depending on actual voltage drops. Use an LED rated for that current; do not drive it directly from a GPIO.
- 10 kΩ keeps the transistor off during boot.
- LED, transistor and ESP32 share GND. **No wire connects inside the split or to its ground.**

Use `ir_portadora: "50%"`, a non-inverted output and `eot_level: false`. GPIO high turns on the NPN; the LED stays off after transmission. Each protocol determines the carrier frequency, usually 38 kHz. Start 1-3 cm from the receiver window and aim and secure the LED without covering vents. The original remote still works.

GPIO27 stays free; the node does not use `remote_receiver`. IR does not confirm the unit's physical state.

## Optional outlet sensor (DS18B20)

Place **one DS18B20** at the outlet grille: VDD to **3.3 V**, GND to ESP32 GND, and DATA to **GPIO26 / IO26 / D26**. Add a **4.7 kΩ pull-up between DATA and 3.3 V**, or use a module that includes it. Check the probe's pinout; wire colors are not a guarantee. Use three-wire power, without parasite mode.

GPIO26 is separate from IR on GPIO25 and leaves GPIO27 free. The sensor is discovered automatically at boot, without a fixed address or setting. Without a sensor, `sensor/Salida del aire` stays unavailable and the node keeps working.

`ir_portadora: "100%"` exists for installations inside the equipment; it is outside this guide.

## ESP32-C3 SuperMini

`aire-c3.yaml` is the same firmware with the IR emitter on **GPIO4** and the optional DS18B20 on **GPIO5**; the wiring is as above. Strap pins (2, 8, 9) and USB pins (18, 19) are not used. It is flashed from the browser, picking the ESP32-C3 SuperMini board, or [with ESPHome](https://canopilot.com/guias/instalar.en.html#no-browser-flashing-with-esphome). Not tested on a board yet.
