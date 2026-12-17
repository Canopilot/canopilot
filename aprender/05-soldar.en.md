[Español](05-soldar.md) · **English**

# 05 · Soldering

Before that, [04 · Multimeter](04-multimetro.en.md): you will check every joint with it.

## What it is for in Canopilot

Almost everything that goes in a node's box is soldered:

- the rail divider and Climate sensor's 1000 µF capacitor, and the jumpers made with UTP wire ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-supply));
- the 2N2222 for the dimmer and the 1 kΩ door pull-up, on the Power node ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md));
- the resistors and capacitor of each Irrigation float ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md)).

The guides' advice: the loose strands of a UTP cable are stiff and solder easily. When you bring the iron with solder close to them, the jacket shrinks back by itself, and you do not need to strip them.

## Minimum theory

Soldering is joining two metals with molten solder. The joint is good when the solder **wets** both parts: the board's pad and the leg or the wire.

**The solder.** Tin-lead solder melts at 183 °C; lead-free SAC305 melts between 217 and 220 °C ([Indium](https://www.indium.com/wp-content/uploads/2025/03/Indalloy256-for-Preforms-PDS-100346-R0-1.pdf)), so it needs more heat. Electronics solder has **flux** inside, which cleans the oxide so the solder wets.

**The temperature.** More heat does not improve the joint. It can lift the pad, and it makes more smoke: between 250 and 400 °C the smoke can triple ([HSE, INDG249](https://www.hse.gov.uk/PUBNS/indg249.pdf)). Start at about 330 °C for leaded solder and 370 °C for lead-free, within the ranges of [LCSC](https://www.lcsc.com/blog/solder-melting-point-guide/), and go up in steps of 10 °C only if the solder takes long to flow.

**How to do it:**

Before you start, clean the hot tip with the damp sponge or the brass wool, and give it a coat of solder.

1. Touch the tip so that it touches the pad and the leg **at the same time**.
2. Bring the solder to the joint, not to the tip. It has to melt by itself and flow.
3. Remove the solder, then the tip. Do not move anything until it cools.

A good joint is smooth, covers the pad and climbs up the leg. If it looks like a blob on top, or looks grainy, it is a **cold joint**: it works sometimes and sometimes not.

![The iron tip touches the pad and the leg at once and the solder is fed to the joint from the other side; below, a good joint, smooth and concave, a cold one as a grainy blob, and a solder bridge between two pads](img/05-soldadura.en.svg)

**Watch out for:**

- **The flux smoke,** which can cause asthma. Work ventilated and keep your face out of the smoke ([HSE, INDG249](https://www.hse.gov.uk/PUBNS/indg249.pdf)).
- **Lead.** Do not eat or drink where you solder, and wash your hands with soap and water when you finish ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)).
- **Solder that spatters,** and the iron, which burns: safety glasses, and the iron always in its stand (Stony Brook EHS).

## Practice: a jumper on the perfboard

**You need:** a piece of perfboard (perforated board, with a copper pad in each hole), a length of UTP cable wire, the soldering iron, solder and the multimeter on continuity.

**Do this:**

1. Cut the wire to join two holes three holes apart. Pass it through the holes and solder both ends, without stripping it (the jacket shrinks back).
2. With the multimeter, measure between the two ends of the jumper.
3. Measure between each soldered pad and the pad next to it, which has nothing connected.
4. Pull the wire gently.

**You should see:**

- **Step 2:** it beeps.
- **Step 3:** it does **not** beep. If it beeps, there is extra solder joining the two pads: remove it with desoldering braid ([Minimal tools](../guias/herramientas.en.md)) and measure again.
- **Step 4:** the wire does not move and the solder does not crack.

## Common mistakes

- **Heating only the solder and letting it drop onto the joint.** It forms a blob that did not wet the pad: a cold joint.
- **Moving the part while it cools.** The solder goes grainy and fails with vibration.
- **Extra solder,** which joins neighboring pads. You see it with the multimeter, not always by eye.
- **Leaving the tip on too long.** The pad lifts off the perfboard.
- **Soldering the 1000 µF capacitor backwards.** It has polarity ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-supply)).
- **Soldering with the board powered.** Always without the 5 V and without USB.
- **Cables without strain relief.** The pull has to be taken by the box, not by the solder joint ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **Eating or drinking next to the iron,** mate included.

## Keep reading

- [Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md), [Power node PINOUT](../Nodos/Potencia/PINOUT.en.md) and [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md): what gets soldered in each node.
- [Minimal tools](../guias/herramientas.en.md): the soldering iron, the solder and everything else.
- [06 · GPIO, pull-up and pull-down](06-gpio-pull-ups.en.md).
- [Mounting in a humid room](../guias/montaje-sala-humeda.en.md): varnish and boxes.
- [All lessons](README.en.md).
