[Español](montaje-sala-humeda.md) · **English**

# Mounting in a humid room

A grow room has high humidity, irrigation water, condensation and fumigation. The electronics must stay **dry**: that is
the repo rule ([Climate sensor PINOUT › Suction tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube)). First, read [00 ·
Safety](../aprender/00-seguridad.en.md).

## The 220 V box

- **Closed IP65 box, with cable glands,** a ceramic fuse and a 30 mA RCD at the top
  ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).
- **What IP65 means:** the 6 means dust-tight; the 5 means it resists jets of water at low pressure from any
  direction. It is not for submersion ([RS](https://uk.rs-online.com/web/content/discovery/ideas-and-advice/ip-ratings)).
  The IP rating applies to the box as assembled, as the manufacturer states: every hole you drill without its cable
  gland voids it. Follow your box manufacturer's mounting instructions.
- **Before powering up:** box closed, cable glands fitted, earth continuity, fuse, and a test with an ordinary lamp
  in place of the dehumidifier ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).
- **The relay switches the live wire,** and earth goes straight to the load ([Irrigation PINOUT › Power](../Nodos/Riego/PINOUT.en.md#power-supply)).

## Cables

- **One cable gland per cable,** sized to the cable diameter: each gland's datasheet states the range it seals.
- **Entries from below or from the side,** with the cable making a downward curve before it enters, so that water
  running along the cable drips off before it reaches the cable gland (*drip loop*).
- **Strain relief:** the pull is taken by the box, not by the solder joint or the terminal block
  ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **Low voltage far from 220 V.** The DIM, the door and the floats run through the room and reach terminals with 220 V
  right next to them: no loose strands ([PUESTA-EN-MARCHA §1.7](../docs/PUESTA-EN-MARCHA.en.md)). If the door cable runs
  next to the 220 V cables, add 100 nF from GPIO35 to GND
  ([Power › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).

![The cable curve before the cable gland: water drips at the lowest point](img/curva-cable.svg)

## Condensation

When a box cools down, it draws in humid air from outside, and the humidity and condensate corrode the components
([AutomationDirect](https://www.automationdirect.com/adc/overview/catalog/enclosure_thermal_management_-a-_lights/breathers_-a-_drains)).

**Optional.** Breathers, drains and coating are only needed if the box stays in the room and cools down and warms up
with the lights. If in doubt, don't coat: badly applied coating ruins the sensor.

- **Breathers:** equalize the pressure inside and outside without losing the box's IP rating (AutomationDirect).
- **Drains:** let out the water that collects inside (AutomationDirect). Put them at the lowest point of the box,
  which is where the water gathers.
- **Do not mount the box where condensate from the dehumidifier or the air will fall,** or below the irrigation line.

## Protective coating

With condensed water or corrosive gases, Sensirion suggests protecting the board with a coating (*conformal coating*),
but the humidity sensor opening is **never** coated: that makes it useless
([Sensirion, handling instructions, rev. 4, 2014](https://www.sos.sk/docs/1/1872/Sensirion_Humidity_Sensors_Handling_Instructions_V4.pdf)).

**What is not coated** ([PCBWay](https://www.pcbway.com/blog/PCB_Design_Layout/PCB_Conformal_Coating_Which_Components_Need_Masking_8826be3b.html)):

- the connector contacts: the USB, the terminal blocks and the sensor plugs;
- the buttons, such as BOOT and EN;
- the optical windows, such as the one on the BH1750;
- the relays, which are judged case by case because their contacts are mechanical;
- the sensors: the SHT, the SCD and the MH-Z19.

Coat **after** testing the node on the bench, and cover first whatever must stay bare.

## The nodes in the room

- **Climate sensor:** inside the suction tube, with the electronics dry and the sensor away from the regulator. White tube, or
  grey tube wrapped in aluminum tape, so the light does not heat it
  ([Climate sensor PINOUT › Suction tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube)).
- **Camera:** in its box, with the lens clear, at the height given by the calculation in
  [Where each sensor goes](donde-va-cada-sensor.en.md#camera).
- **Aire:** the LED outside the split unit, 1-3 cm from the receiver window, without covering the vents. No wire goes
  into the unit ([Building the Aire node](armar-el-aire.en.md)).
- **Irrigation:** if it carries 220 V, a box with the two zones, like the control panel; the solution tank, a few
  meters away, because the float switches are read by wire ([Building the irrigation node](armar-el-riego.en.md)).
- **Antenna away from metal,** and access to the USB and to BOOT/EN without disassembly
  ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **A label on each node** with its name in Canopilot, the date and the ports in use (same source).

## Keep reading

- [HARDWARE §5 and §6](../docs/HARDWARE.en.md).
- [Where each sensor goes](donde-va-cada-sensor.en.md).
- [What to buy and what to avoid](que-comprar.en.md).
- [All guides](README.en.md).
