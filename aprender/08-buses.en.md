[Español](08-buses.md) · **English**

# 08 · Buses: I²C, DHT and UART

Read first: [03 · 5 V and 3.3 V](03-5v-y-3v3.en.md) and [06 · GPIO, pull-up and pull-down](06-gpio-pull-ups.en.md).

## What it's for in Canopilot

- **I²C in Climate sensor:** all the sensors in parallel, SDA on GPIO21 and SCL on GPIO22, bus at 50 kHz. Each family has its own address: SHT3x at 0x44 or 0x45 depending on ADDR, SHT4x at 0x44, 0x45 or 0x46 depending on variant, AHT10/20 at 0x38, HTU21D at 0x40, BME280 and BMP280 at 0x76 or 0x77, BH1750 at 0x23 or 0x5C ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
- **I²C in the Climate sensor's CO₂ sensor:** SCD40/41 at 0x62 and SCD30 at 0x61, on the same pins ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md)).
- **DHT in Climate sensor:** one sensor per port (GPIO4, 16 and 17), at 5 V and with the DATA line through the BSS138. They are read every 5 s ([Climate sensor › How it behaves](../Nodos/Clima/README.en.md#how-it-behaves)).
- **1-Wire in the air conditioner node:** the optional DS18B20 in the outlet grille: DATA on GPIO26, with 4.7 kΩ to 3V3 ([Aire PINOUT](../Nodos/Aire/PINOUT.en.md#optional-outlet-sensor-ds18b20)).
- **UART in the Climate sensor,** for an MH-Z19 or a SenseAir S8, at 9600: the sensor's TX goes to GPIO33 and its RX to GPIO32 ([HARDWARE §2](../docs/HARDWARE.en.md#2-nodes), [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md)).
- **Detection happens at boot:** the node tries the catalog and enables what answers. To change a sensor: power off, connect and restart ([Climate sensor › How it behaves](../Nodos/Clima/README.en.md#how-it-behaves)).

## Core theory

A **bus** is a few wires that several devices share, or that carry data back and forth.

**I²C:** two lines, **SDA** (data) and **SCL** (clock), plus 3.3 V and GND. No chip drives the lines high: they only pull them down to GND, and the **pull-up resistors** raise them ([TI, SLVA689](https://www.ti.com/lit/an/slva689/slva689.pdf)). That is why pull-ups are required and go to 3.3 V. If the modules already include them, do not add more; many modules in parallel can add up to too many ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).

![Climate sensor I²C bus: SDA on GPIO21, SCL on GPIO22, 4.7 kΩ pull-ups to 3V3 and three sensors with their addresses](img/08-bus-i2c.en.svg)

Each chip responds to an **address**. Two chips with the same address collide: two AHT20 cannot share a bus. Two SHT30 can, one with ADDR to GND (0x44: written in hexadecimal, with 0x in front; for you it is just a name) and another with ADDR to 3V3 (0x45).

**Length.** The longer the cable, the harder it is for the signal to rise ([TI, SLVA689](https://www.ti.com/lit/an/slva689/slva689.pdf)). That is why, if there are errors, you lower the frequency ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). On Climate sensor the bus stays inside the node, with cables up to about 30 cm.

**DHT:** a single data wire that goes back and forth. The ESP32 asks for a reading and the sensor replies with a frame that includes its checksum, a control number to know whether it arrived intact ([Climate sensor › How it behaves](../Nodos/Clima/README.en.md#how-it-behaves)).

**1-Wire:** a single data wire that goes back and forth, like the DHT, plus 3.3 V and GND. It needs a 4.7 kΩ pull-up between DATA and 3.3 V (or a module that already has one). The air conditioner node has just one DS18B20, so no address is needed: the node finds it at boot ([Aire](../Nodos/Aire/README.en.md#optional-outlet-sensor)).

**UART:** two lines that **cross**: one device's TX goes to the other's RX. Both sides must talk at the same speed (9600 baud: bits per second; for the MH-Z19 and the S8). The MH-Z19 is powered from 4.5 to 5.5 V, but its lines are 3.3 V ([Winsen, MH-Z19B datasheet](https://www.winsen-sensor.com/d/files/manual/mh-z19b.pdf)).

![The CO₂ sensor's TX goes to GPIO33 and its RX to GPIO32, crossed; the sensor is powered from 5 V via VIN](img/08-uart.en.svg)

## Practice: two SHT3x on the same bus

**You need:** a working Climate sensor and two SHT30, SHT31 or SHT35 modules.

**Do this:**

1. With the node off, connect both to the bus. On one, the ADDR pin to GND with a Dupont; on the other, the ADDR pin to 3V3.
2. Power on the node and check the node's web page and, on the master's web page (the PC, the Raspberry Pi or the ESP32-S3 that decides for the room), the Devices screen.
3. With the node running, disconnect the SCL of both sensors and wait half a minute.
4. Reconnect it.

**You should see:**

- **Step 2:** two sets of readings, one per address; in the master, keys like `clima1/sht3x_44/temp` and `clima1/sht3x_45/temp` ([Climate sensor › What it measures](../Nodos/Clima/README.en.md#what-it-measures)).
- **Step 3:** after 15 s, both show no data (`NA`), and the rest of the node keeps running ([Climate sensor › What happens on failures](../Nodos/Clima/README.en.md#what-happens-on-failures)).
- **Step 4:** the readings come back on the same entities: the node had already detected them at boot.

## Common mistakes

- **Two sensors with the same address.** There is no multiplexer: the way out is another address or a second node.
- **A pull-up or a 5 V module on the I²C.** See [03](03-5v-y-3v3.en.md).
- **TX to TX.** On UART they cross.
- **Adding or changing a sensor with the node running** and waiting for it to appear. It is only detected at boot: power off, connect and restart.
- **Using the same connector for I²C and DHT.** Different connectors, with the order written on the box ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **Buying a BMP280 thinking it is a BME280.** The BMP280 does not measure humidity.
- **An MH-Z19 of 0-5000.** It saturates right at the evacuation threshold: the recipe (the node's configuration file) calls for the 0-10000 one ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).

## Where to go next

- [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md): I²C, addresses and DHT.
- [What to buy and what to avoid](../guias/que-comprar.en.md).
- [All lessons](README.en.md).
