[Español](15-garrafa-regulador-caudal.md) · **English**

# 15 · Gas cylinder, regulator and flow rate

Before that, [00 · Safety](00-seguridad.en.md) and [The independent CO₂ alarm](../guias/alarma-co2.en.md). This lesson does not replace the alarm, which is recommended: it is the only thing that cuts the valve if the software fails or the relay sticks.

## What it's for in Canopilot

- **Before you open the cylinder, commissioning asks for two numbers:** the flow rate, which the regulator's flow meter shows, and the per-hour cap, chosen using that flow rate ([PUESTA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads), [HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)).
- **The per-hour cap** («CO2 tope por hora» (CO2 hourly cap), 120 s from the factory) is how long the valve can stay open in any hour, even if the sensor reads low ([SISTEMA §5.8](../docs/SISTEMA.en.md#58-when-the-master-is-missing)).
- **The pulse and the mixing wait** depend on the flow rate and the size of the room ([SISTEMA §5.4](../docs/SISTEMA.en.md)).

## Core theory

**The chain.** The cylinder, with its hand valve. The regulator, which drops the cylinder pressure to working pressure, with its flow meter. The Power node's solenoid valve (CH7 from the factory), normally closed and spring-return ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). The hose to the room.

**How it joins.** The order is cylinder › regulator › valve › hose to the room, with a short piece of hose between the
regulator and the valve: the valve only sees working pressure. The valve has an NPT thread and the hose does not:
between the two goes a hose barb, a fitting with an NPT thread on the valve side and a barb for the hose on the other.
The NPT thread is tapered and seals with PTFE (Teflon) tape on the thread; check whether your valve's thread is
female or male so you buy the barb that screws in. The hose slides onto the barb and is secured with a clamp. When connecting, soapy water on every joint.

![CO₂ cylinder strapped to the wall with its hand valve, regulator with gauge and flowmeter, short hose run, normally closed solenoid valve wired to output CH7 of the Power node through the alarm contact, barb fitting with NPT thread and barb, and clamped hose to the room](img/15-garrafa.en.svg)

**Flow rate** is how many liters of gas pass per minute with the valve open. The way you set the regulator fixes it. If you touch it, it changes, and you have to read it again.

**How much the room's CO₂ rises.** The volume, in liters, is length × width × height in meters, times 1000. For each second the valve is open, CO₂ rises by:

> ppm per second = flow rate (L/min) ÷ 60 ÷ volume (L) × 1,000,000

This is the worst case: closed room, no leaks and no plants. **Round the flow rate up and the volume down:** both errors then fall on the safe side.

**Example, with made-up numbers for the arithmetic.** A 2 × 2 × 2 m room: 8000 L. Flow rate of 4 L/min: 4 ÷ 60 ÷ 8000 × 1,000,000 = **8.3 ppm per second**. A 5 s pulse raises it by about 42 ppm. The factory 120 s, in one hour, raise it by about 1000 ppm.

**The cap.** Choose it so that one hour at the cap does not take the closed room from outside air (about 430 ppm today, [11](11-sensores.en.md)) up to 2000 ppm. In the example: (2000 − 430) ÷ 8.3 = 189 s, rounded down: the factory 120 s fit with room to spare. The cap is changed on the master's web page, in **More** → **Devices**, «Avanzado» (advanced) on the Power node card: «CO2 tope por hora», in seconds, from 1 to 3600 ([13](13-web-del-master.en.md)). It stays stored on the Power node and survives a restart, and so does what was already opened in the last hour.

## Safety with the gas cylinder

| What | Where it comes from |
|---|---|
| Upright and secured to something solid, so it cannot fall; the strap at about two-thirds of its height | [Air Products, CO₂ safety data sheet §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf); [Griffith, cylinder change-over](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), step f |
| Where it is, the temperature does not go above 50 °C: away from lamps and heaters | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| A regulator made for CO₂ and for the cylinder's pressure | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| The valve opens slowly, standing to the side of the regulator, never in front of it or behind it | [Griffith](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), step k; [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| Leaks: soapy water on every joint. If it bubbles, close the valve, adjust, and test again | [Griffith](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), step l |
| The valve is closed when the cylinder runs empty, even if it stays connected | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| It is moved on a trolley: not dragged, not rolled | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| CO₂ has no smell, is heavier than air, and collects low down. At 10 % or more, it makes you faint or kills you | [Air Products §9 and §11](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf); the limits, in [00](00-seguridad.en.md) |
| If the master warns that CO₂ is rising with the valve closed, close the cylinder valve: the software cannot close it | [SISTEMA §5.4](../docs/SISTEMA.en.md) |

## Practice: read the flow rate and work out your cap

**You need:** the regulator with its flow meter, a tape measure, paper, and your phone's calculator. For the last step, the cylinder, when you connect it: after meeting [PUESTA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads).

**You do:**

1. Measure the room inside and work out its volume in liters. Round down.
2. Read the flow rate on the regulator's flow meter, set the way it will stay. Round up.
3. Do the math: ppm per second, how much a pulse raises it, and your cap. Enter the cap in «CO2 tope por hora».
4. When you connect the cylinder: secure it, open the valve slowly, standing to the side, and put soapy water on every joint.

**You should see:**

- **Step 2:** a number in L/min. Check in the regulator's manual that the flow meter scale is for CO₂.
- **Step 3:** three numbers written on the [commissioning checklist](../guias/checklist-puesta-en-marcha.en.md): the flow rate, the ppm per second, and the cap. When you open Equipos again, «CO2 tope por hora» shows your cap.
- **Step 4:** no bubbles. If there are some, close, adjust, and repeat.

## Common mistakes

- **Reading the flow rate and then touching the regulator.** The number is no longer valid.
- **Keeping the factory 120 s without doing the math.** They fit in the example, but in a 1 × 1 × 2 m room
  (2000 L) with the same flow rate they are about 4000 ppm in one hour.
- **Rounding in the wrong direction.** Flow rate up, volume down.
- **Thinking the cap protects people.** It is a limit in the Power node's software. The independent alarm is what protects people: [the independent alarm](../guias/alarma-co2.en.md).
- **A cylinder left loose or lying down.** It falls and breaks the valve or the regulator.
- **Looking for leaks by smell.** CO₂ has no smell: use soapy water.
- **A solenoid valve with a closing capacitor.** It does not work here ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).

## Where to go next

- [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads): the three requirements before you connect the cylinder.
- [The independent CO₂ alarm](../guias/alarma-co2.en.md).
- [SISTEMA §5.4](../docs/SISTEMA.en.md): the pulse, the mixing wait and the CO₂ guard.
- [Assembling the Climate sensor](../guias/armar-el-clima.en.md).
- [All lessons](README.en.md).
