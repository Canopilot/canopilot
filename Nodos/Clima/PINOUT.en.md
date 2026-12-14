[Español](PINOUT.md) · **English**

# Climate sensor node — pinout and connections

Board: ESP32-WROOM-32 devkit with 38 or 30 pins (the drawing is the 30-pin one, DOIT DevKit V1 type), with USB, a 3.3 V regulator and a 5V/VIN input. **The pin order changes between clones and between 38- and 30-pin boards: follow your board's silkscreen, not the drawing.** Do not use this map for the S3, C3 or WROVER. The bare WROOM module has no 5 V input. On a board, the I²C (SHT31, SHT30 and BH1750), the DHTs through the BSS138 and the OTA were tested ([PRUEBAS](PRUEBAS.en.md)).

```
                                antena
                          ┌──────────────────┐
                       EN ┤                  ├── D23
                  VP (36) ┤                  ├── D22  → SCL de todos los I²C
                  VN (39) ┤                  ├── TX0
                      D34 ┤                  ├── RX0
   D35 ← divisor del riel ┤                  ├── D21  → SDA de todos los I²C
             D32 → RX CO₂ ┤                  ├── D19
             D33 ← TX CO₂ ┤                  ├── D18 → buzzer
                          ┤                  ├── D5
                          ┤                  ├── TX2 (17) → LV3 BSS138 → DHT 3
                          ┤                  ├── RX2 (16) → LV2 BSS138 → DHT 2
                          ┤                  ├── D4       → LV1 BSS138 → DHT 1
                          ┤                  ├── D2
                          ┤                  ├── D15
                      GND ┤                  ├── GND
                5 V → VIN ┤                  ├── 3V3  → VCC de los I²C y LV del BSS138
                          └───────┬──┬───────┘
                                 USB
```

![Climate sensor schematic: SHT31, SHT30 and BH1750 over I²C on GPIO21/22, three DHTs through the BSS138, rail divider on GPIO35 and a 5 V fan](diagramas/esquema.en.png)

![CO₂ schematic: SCD over I²C at 3V3, MH-Z19 or S8 over UART on GPIO32/33 with +5 V, and buzzer on GPIO18](diagramas/esquema-co2.en.png)

Pins free of strapping (0, 2, 5, 12, 15) and flash (6-11) functions. GPIO16/17 are usable on the WROOM-32; on a WROVER they belong to the PSRAM. The DHTs use 16 and 17, so the board must be a WROOM-32.

## Power supply

| From | To | Note |
|---|---|---|
| +5 V and GND of the supply | VIN and GND | power draw: see [Power draw](#power-draw) |
| Phone charger, 5 V and 1 A or more | USB of the devkit | if the Climate sensor runs on its own, instead of the supply: never both at once |
| — | VIN–GND | 1000 µF / 10 V or more, observing polarity |
| 5 V (VIN) | VCC of the DHTs, HV of the BSS138 and the fan | |
| 3V3 of the devkit | VCC of the I²C sensors and LV of the BSS138 | |
| GND | everything | common ground |

**Do not connect 5 V to 3V3 or to the GPIOs.** To flash over USB, disconnect the node's 5 V supply: this way two supplies are not joined blindly.

**Tip:** for jumpers and short connections (sensors and such), the loose wires from a UTP cable work well: they are stiff and solder easily. Cut them to the exact length and, when you bring the soldering iron with solder close to them, the jacket pulls back by itself: no need to strip them. Use only the wires you need: two are enough to carry 5 V and GND to a sensor.

### Measuring the 5 V rail

The node publishes `Riel 5V` (5 V rail) (V, 2 decimal places, every 60 s, median of 5 readings) using a divider of two **10 kΩ, 1 %** resistors on the devkit (on the C3, 15 kΩ on top: [Other boards](#other-boards)):

| Resistor | From | To |
|---|---|---|
| 10 kΩ | 5V/VIN | GPIO35 |
| 10 kΩ | GPIO35 | GND |

The pin sees 2.5 V with the rail at 5 V, within the 12 dB range; the firmware multiplies by 2. It draws about 0.25 mA. **Do not connect GPIO35 directly to the rail.** Without the divider the pin is left floating and the reading is useless.

`Riel 5V` measures the voltage of the 5V/VIN pin, whether it arrives from the supply or from USB. On USB it can read a little under 5 V; how much is normal has not been measured. No built-in alert watches it: the node compares `Riel 5V` with no threshold.

## I²C · all sensors at 3V3

| Module pin | Goes to |
|---|---|
| VCC / VDD | 3V3 |
| GND | GND |
| SDA | GPIO21 |
| SCL | GPIO22 |

All in parallel, bus at 50 kHz. Even if a module says it accepts 5 V, here it runs at **3.3 V**, and so do its pull-ups. The bus stays local to the node: wires up to about 30 cm as a starting point.

Address and extra pins for each family:

- **SHT30/31/35:** ADDR to GND = 0x44; ADDR to 3V3 = 0x45. ALERT is not used. If the module exposes nRESET, respect its pull-up and do not force it to GND. An SHT30 and an SHT31 in parallel go one at 0x44 and the other at 0x45.
- **SHT40/41/45:** factory address depending on variant (0x44, 0x45 or 0x46), no ADDR pin. Check the part number before buying two of the same.
- **AHT10/AHT20:** 0x38. Only one per bus.
- **HTU21D / Si7021 / SHT21:** 0x40. Only one among these.
- **BME280:** SDO to GND = 0x76, to 3V3 = 0x77; CSB/CS to 3V3 for I²C mode. On modules labeled for SPI, SDI is SDA and SCK is SCL. The **BMP280** does not measure humidity and is not accepted as a BME280.
- **BH1750:** ADDR to GND = 0x23, to 3V3 = 0x5C. Publishes lux; it does not convert it to PPFD.
- **SCD30 and SCD40/41**: fixed addresses, 0x61 for the SCD30 and 0x62 for the SCD40/41. They share the same bus.

Pull-ups: if the modules already include the SDA/SCL pull-ups to 3V3, do not add a pair per sensor. If there are none, add one **4.7 kΩ from SDA to 3V3 and another from SCL to 3V3**. Many modules in parallel add up to too many pull-ups: check the equivalent.

Each address is unique on the bus: two SHT30s at 0x44 and 0x45 work; two AHT20s at 0x38 collide. There is no multiplexer: the way out is another supported address or a second node.

## DHT · 5 V with BSS138

DHT11, DHT22 and AM2302: **5 V, DATA and GND**, one sensor per port. DATA goes through a **4-channel bidirectional BSS138** module with pull-ups on both sides.

| BSS138 | Goes to |
|---|---|
| LV | 3V3 of the ESP32 |
| HV | 5 V |
| GND (both, if it has two) | GND |
| LV1 / HV1 | GPIO4 / DATA of DHT 1 |
| LV2 / HV2 | GPIO16 / DATA of DHT 2 |
| LV3 / HV3 | GPIO17 / DATA of DHT 3 |
| LV4 / HV4 | unused |

VCC of each DHT to 5 V and GND to the common ground.

The BSS138 module usually already has the resistors. Built with discrete MOSFETs, each line needs a pull-up to 3V3 on the LV side and to 5 V on the HV side, 4.7-10 kΩ per side (Nexperia AN10441). A resistive divider does not work: DATA travels in both directions.

DHT with **four pins**, looking at the grille from the front with the pins facing down: **1 VCC, 2 DATA, 3 NC, 4 GND**. On three-pin modules and wired AM2302s, follow their silkscreen: do not guess from color or order.

## UART · CO₂ sensors
MH-Z19B/C and SenseAir S8 speak UART at 9600 baud, with the sensor powered at 5 V. The SCD30/40/41 do not use UART: they go over I²C.

| Sensor pin | Goes to (devkit) | Goes to (C3) |
|---|---|---|
| 5 V | 5 V | 5 V |
| GND | GND | GND |
| Sensor TX | GPIO33 (ESP32 RX) | GPIO1 |
| Sensor RX | GPIO32 (ESP32 TX) | GPIO0 |

Sensor logic level: 3.3 V according to the MH-Z19B and S8 datasheets. Measure the TX with the multimeter before connecting it: never 5 V on a GPIO.

## Buzzer · CO₂ alarm
Active 3-pin module (VCC, GND, I/O), high-trigger (sounds with the I/O high), with its own transistor: the I/O goes directly to **GPIO18** on the devkit or **GPIO20** on the C3. VCC and GND, as printed on the module's silkscreen. A low-trigger one sounds all the time and goes silent during the alarm.

## Aspirated tube

This is how I built it: the whole node inside a vertical 40 mm PVC tube (everyone is free to come up with their own). From bottom to top:

1. **SHT** (or SHT30 + SHT31 in parallel, 0x44 and 0x45) at the bottom opening, first in the airflow path. Hanging from its cable 3-5 cm below the board, not stuck to it: the board also heats it by conduction.
2. **SCD30/40/41**, downstream of the SHT: the CO₂ is measured with air that has already passed the SHT.
3. **ESP32**, downstream of the sensor: its heat (~0.5 W with WiFi) leaves through the exhaust. In reverse, with a flow of ~1 CFM, the SHT would read ~0.9 °C too high *(estimated, not measured)*.
4. **Fan** at 5 V on top, pulling upward: air enters from below. The flow we want is minimal; at 0.5 m/s most of the radiation error is already removed. Red to 5 V, black to GND.
5. **BH1750** above the fan, separated by a few millimeters so that the exhaust leaves sideways. It has to see the light: **never inside the tube**. The warm air does not change its measurement.

Dimensions: the 40 mm are outer dimensions; inside it is 34-36 mm depending on the wall. A devkit with Dupont connectors fits just barely: measure before cutting. The 30×30 fan has a 42 mm diagonal: cut the four corners of its frame, where the screws go, and it fits snugly in the top opening. The blades are not touched.

White tube, or grey wrapped in aluminum tape, so the lamps do not heat it. Keep the electronics dry and the sensor away from the devkit's regulator.

## Power draw

Per Climate sensor node: ~0.25 A average (~1.3 W) and ~0.6 A during WiFi peaks *(typical, not measured)*: ESP32 0.10-0.13 A, fan 0.06-0.15 A depending on model, sensors under 1 mA. The 5 V supply, or the phone charger of 1 A or more, has to deliver those peaks with margin.

The devkit's AMS1117 needs ~4.3 V at its input; the peaks last milliseconds and are absorbed by the 1000 µF capacitor. Measure the 5 V **at the node** with WiFi active: with a long or thin cable, the drop during the peaks leaves the regulator with no margin.

## Materials

- ESP32-WROOM-32 devkit with USB, regulator and accessible 5V/VIN; not WROVER: the DHTs use GPIO16 and 17.
- Capacitor of 1000 µF / 10 V or more.
- Catalog sensors that are available ([README › What it measures](README.en.md#what-it-measures)): there is no mandatory minimum combination. The reference installation has an SHT30 and an SHT31 in parallel (0x44 and 0x45) and a BH1750.
- Up to 3 DHT11, DHT22 or AM2302 and, if any, a 4-channel BSS138 with pull-ups.
- Two 4.7 kΩ resistors for SDA and SCL, only if no module includes them.
- 10 kΩ + 10 kΩ (devkit) or 15 kΩ + 10 kΩ (C3), 1 % for the rail divider.
- For CO₂: an SCD30, SCD40/41, MH-Z19B/C or S8, and an active 3-pin buzzer. Wiring: the «UART» and «Buzzer» sections of this file.
- 40 mm PVC tube, white or gray lined with aluminum tape, and a 5 V 30×30×10 mm fan, preferably with a ball bearing.
- Different connectors for **PWR (5V/GND)**, **I²C (3V3/GND/SDA/SCL)** and **DHT1/2/3 (5V/DATA/GND)**, with that order written on the box and on both ends: do not swap I²C and DHT just because they use the same connector.
- Loose wires from UTP cable for jumpers and short connections (see [Power supply](#power-supply)).
- Power, one of two: a 5 V cable to the central supply ([What to buy › Power supplies](https://canopilot.com/guias/que-comprar.en.html#power-supplies)),
  or a 5 V phone charger of 1 A or more with its USB cable.
- Strain relief, access to the USB and to BOOT/EN, antenna away from metal. Label with `cp-clima-...`, its name in Canopilot, date and ports in use.

## Sources

- [Espressif: ESP32 DevKitC](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) and [ESP32-WROOM-32](https://documentation.espressif.com/esp32_wroom-32_datasheet_en.pdf): power supply, GPIO and module variant.
- [Sensirion: SHT3x](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf) and [SHT4x](https://sensirion.com/resource/datasheet/sht4x): voltage and addresses.
- [Bosch: BME280](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf): I²C pins, addresses and identifier.
- [Silicon Labs: Si7021](https://www.silabs.com/documents/public/data-sheets/Si7021-A20.pdf), [ASAIR: AHT20](https://www.aosong.com/userfiles/files/media/AHT20%20%E8%8B%B1%E6%96%87%E7%89%88%E8%AF%B4%E6%98%8E%E4%B9%A6%20A0%2020201222.pdf) and [ESPHome: HTU21D/Si7021/SHT21](https://esphome.io/components/sensor/htu21d/): families and bus.
- ROHM: BH1750 (datasheet): power supply, addresses and lux.
- [ASAIR: DHT11](https://www.aosong.com/en/Products/info.aspx?itemid=2257), DHT11 manual V1.3 and AM2302 manual: power supply, frame and pinout.
- [Nexperia AN10441](https://assets.nexperia.com/documents/application-note/AN10441.pdf): bidirectional level conversion with MOSFET. Using it on the DHT DATA line is this node's choice.

The diagrams describe connections by **pin name**: they are not photos and do not replace the silkscreen of a different module.

## Other boards

- **38-pin DevKitC:** the same firmware and the same recipe (`clima.yaml`); only the location of each pin on the board changes.
- **ESP32-C3 SuperMini:** `clima-c3.yaml`, the same firmware with different pins. With `clima.ps1`, add `-C3`. In the reference installation it was ruled out because of its antenna: in the same spot it got −62 dBm against −33 dBm for a PCB antenna ([HARDWARE §1](comun/docs/HARDWARE.en.md)). The pin order differs between manufacturers: follow the silkscreen. Pins 2, 8 and 9 (strapping) and 18 and 19 (USB) are left unused.

| Function | Devkit (38 or 30) | C3 SuperMini |
|---|---|---|
| DHT 1 / 2 / 3 | 4 / 16 / 17 | 4 / 5 / 10 |
| SDA / SCL | 21 / 22 | 6 / 7 |
| 5 V rail (ADC1) | 35 | 3 |
| CO₂ UART: sensor TX / sensor RX | 33 / 32 | 1 / 0 |
| Active buzzer | 18 | 20 |

The C3's ADC saturates near 2.5 V: the rail divider changes to **15 kΩ on top and 10 kΩ below** (5 V → 2.0 V), and `clima-c3.yaml` already multiplies by 2.5.
