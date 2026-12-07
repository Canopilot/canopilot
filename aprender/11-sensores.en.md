[Español](11-sensores.md) · **English**

# 11 · Sensors: what they really measure

Before that, [08 · Buses](08-buses.en.md) and [10 · Flashing and reading logs](10-grabar-y-logs.en.md): you are going
to look at readings from a node that is running.

## What it's for in Canopilot

- **The Climate sensor** measures temperature and humidity with any SHT, AHT, BME280 or DHT it has, and light with the BH1750
  ([Climate sensor › What it measures](../Nodos/Clima/README.en.md)).
- **The Climate sensor's CO₂ sensor** measures CO₂ in ppm, and with that the evacuation buzzer sounds
  ([Climate sensor](../Nodos/Clima/README.en.md)).
- **The master decides with those readings:** if a sensor reads badly, the room is run badly even if the rest works.

## Minimum theory

**A sensor measures the air touching it, at its own temperature.** If something heats it (the ESP32, the lamp, the
sun), it reads too high. That is why the Climate sensor goes inside a white tube or one lined with aluminum, with a fan
that brings in air from the room ([where each sensor goes](../guias/donde-va-cada-sensor.en.md)).

**Relative humidity depends on temperature.** The same air, one degree warmer, reads less humidity: near
25 °C and 60 % RH, about 3 to 4 points less. A heated sensor is wrong in two ways, and the VPD (worked out from temperature and humidity; see [SISTEMA](../docs/SISTEMA.en.md)) comes out shifted. With the lights on, the master decides with the leaf VPD if you enter the room's «Offset de hoja» (leaf offset) in Control › Ambiente (climate) › «Medición» (measurement), which comes at 0; the leaf is measured with an infrared thermometer, which is optional.

**Decimals are not precision.** A screen that says 24.37 °C does not mean it is exact. Between two SHTs in the
same air, a difference of ±0.3 °C is normal ([Climate sensor › Calibrating humidity](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test)).
That is why the reference installation has two: if they drift apart a lot, one of them is wrong.

**Light is measured in lux, which is not what the plant uses.** Lux weighs light as the eye sees it; the plant uses
something else (PPFD), and the ratio between the two changes with each lamp. The BH1750 shows if the light is on, or
whether it dropped with the same lamp, not the dose ([what Canopilot does not do](../guias/que-no-hace.en.md)).

**CO₂ does not calibrate itself in a grow room.** Many sensors have self-calibration that assumes they see outside air
every so often and read it as 400 ppm; the real figure today is about 430 ([NOAA](https://gml.noaa.gov/ccgg/trends/)), less than the sensor's error. In a room with added CO₂ that does not happen, and the correction shifts them.
That is why the node turns it off in all models ([Climate sensor](../Nodos/Clima/README.en.md)).

## Practice: make each sensor react

**You need:** a Climate sensor flashed and running, with its readings in view in the logs or on the master's web page
([10](10-grabar-y-logs.en.md)). If the Climate sensor has a CO₂ sensor, too.

**You do:**

1. Write down the temperature and humidity of each sensor on the Climate sensor.
2. Rest a finger on one SHT for 30 seconds, then take it away. Look at its temperature.
3. Blow gently near the same sensor. Look at its humidity.
4. If you have two SHTs in the tube, wait 10 minutes without touching anything and compare the two.
5. Blow near the CO₂ sensor and look at the ppm.

**You should see:**

- **Step 2:** the temperature rises while the finger is on it and comes back down by itself in a few minutes.
- **Step 3:** the humidity jumps and comes back. Both steps show that it measures what touches it.
- **Step 4:** the two within 0.3 °C. If they drift further apart, do the
  [salt test](../Nodos/Clima/README.en.md#calibrating-humidity-the-salt-test) to find out which one is right.
- **Step 5:** the ppm rise a lot and drop in a few minutes. Above 5000 the evacuation buzzer sounds: on the bench
  that is expected, and it proves the buzzer works.

## Common mistakes

- **The sensor stuck to the ESP32 or its regulator.** It measures the heat of the board.
- **The sensor under the lamp, without a tube.** The light heats it.
- **The fan stopped.** There is no warning: it looks like «the room rose 1 or 2 °C»
  ([Climate sensor › What happens on failures](../Nodos/Clima/README.en.md)).
- **Comparing sensors in different air.** One under the plant canopy and another in the tube can differ and both be right.
- **Believing the decimals.** One sensor alone does not tell you how wrong it is; two in the same air do.
- **Calibrating CO₂ inside the room.** The only reference is the air outside.
- **Reading lux as if it were the light the plant receives.** It is good for comparing, not for dosing.

## Keep reading

- [Where each sensor goes](../guias/donde-va-cada-sensor.en.md).
- [Climate sensor](../Nodos/Clima/README.en.md): what it measures, failures and the salt test.
- [What to buy › Climate sensors](../guias/que-comprar.en.md#climate-sensors).
- [12 · Troubleshooting](12-diagnosticar.en.md).
- [All lessons](README.en.md).
