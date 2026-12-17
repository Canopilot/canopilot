[Español](donde-va-cada-sensor.md) · **English**

# Where each sensor goes

A well-chosen sensor placed badly measures badly. What is not in the repo is marked.

![Side cutaway of the room: the Climate sensor with its CO₂ sensor at plant height and away from the gas outlet and the extractor, the BH1750 on top in view of the lamps, the CO₂ alarm 30-45 cm off the floor and the door switch fixed to the frame](img/sensores-en-la-sala.en.svg)

## Climate sensor

- **At plant height** ([Climate sensor node](../Nodos/Clima/README.en.md)).
- **Away from anything that heats.** A heat source near the sensor raises the temperature it reads and lowers the humidity.
  Sensirion asks that it be decoupled from any heat source and shielded from hot air and radiation
  ([Sensirion, SHTxx and STSxx Design Guide, rev. 1.1 (2019)](https://asset.conrad.com/media10/add/160267/c1/-/en/003533330IN01/informacije-3533330-sensirion-senzor-temperature-1-st-sht40-ad1b-r2.pdf)).
  That is why, in the tube, the air goes past the sensor first and then past the ESP32.
- **In the aspirated tube** of the reference installation, the SHT goes at the bottom, first in the air path, and the BH1750 on top, outside the tube ([Climate sensor PINOUT › Aspirated tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube)).
- **The tube, white** or covered with aluminum tape, so the lights do not heat it.
- **Two sensors to compare, together** in the same tube ([HARDWARE §2](../docs/HARDWARE.en.md#2-nodes)).
- **How many Climate sensor:** one is enough to control. The reference installation has three: the room reading averages the ones above the plants, and one is left loose to measure corners
  ([HARDWARE §2](../docs/HARDWARE.en.md#2-nodes)).

![The aspirated tube: SHT at the bottom, SCD, ESP32, cooler inside the top opening and BH1750 outside](img/clima-tubo.en.svg)

## Light: BH1750

- **Exposed to light,** on the lamp side. It measures lux, not PPFD
  ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
- If you use it for the light leak rule, write down what it reads with the lights off and with dimming at 10 %. The
  threshold of the «Fuga de luz» (light leak) rule (**Control → Rules**; 1000 lx out of the box) has to sit above the
  second value and well below what it reads with the lamps at 100 %
  (PUESTA-EN-MARCHA [§1.7b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7b) and [§3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)).

## CO₂: the sensor that doses

- **Where and at what height:** at plant height, where the plants consume it, away from the gas outlet and the exhaust fan. This is a criterion of this guide; the repo does not set a height.
- **Careful near the gas outlet:** a pulse gives real spikes, and the CO₂ guard on the master only counts jumps while the valve is still ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **Calibration:** outdoors, with the **Calibrar CO2** (calibrate CO2) button
  ([Assembling the Climate sensor, stage 8](armar-el-clima.en.md#stage-8--co₂-and-buzzer-if-you-fit-them)).
- **The evacuation buzzer** is tested with the fans running: breathe over the sensor until the reading reaches
  5000 ppm ([Assembling the Climate sensor, stage 8](armar-el-clima.en.md#stage-8--co₂-and-buzzer-if-you-fit-them)) and it has to be audible
  ([HARDWARE §4](../docs/HARDWARE.en.md#4-buzzer-and-independent-alarm)).

## CO₂: the independent alarm sensor

If you have the alarm (it is recommended, not mandatory):

- **Low down,** because CO₂ is heavier than air: manufacturers ask for about 30 to 45 cm above the floor
  ([The independent CO₂ alarm](alarma-co2.en.md)).
- **It is a separate sensor,** not the one that doses.

## Door

- **The switch is fixed to the frame;** the door pushes the plunger when it closes. Set it so the door presses it in **before** its travel limit: if it crushes it, it breaks
  ([Power node › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

## Irrigation

- **Float switches in the solution tank** ([Irrigation › Floats](../Nodos/Riego/README.en.md#nutrient-solution-tank-float-switches)):
  - CORTE, 3-5 cm above the irrigation pump intake;
  - BAJO (low), at Δh = daily use × days of margin ÷ tank area above CORTE. The recipe example:
    20 L/day × 2 days ÷ 20 dm² = 2 dm.

## Camera

- **The height follows from the lens angle.** With a common 66° lens, at distance *h* the frame covers
  ≈ 1.04 × *h* wide by 0.78 × *h* high. The node's web interface computes it for another angle
  ([Camera › What it does](../Nodos/Camara/README.en.md#what-it-does)).

![Side view of the camera with a 66° lens at a distance h from the plants and its cone, which covers ≈ 1.04 · h wide; from above, the frame of ≈ 1.04 · h by ≈ 0.78 · h](img/camara-altura.en.svg)

## Continue in

- [Mounting in a humid room](montaje-sala-humeda.en.md).
- [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md).
- [11 · Sensors: what they really measure](../aprender/11-sensores.en.md).
- [All guides](README.en.md).
