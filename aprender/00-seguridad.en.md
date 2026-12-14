[Español](00-seguridad.md) · **English**

# 00 · Safety

It comes before any other lesson. If you cannot meet something on this page, do not build the Power node or connect the gas cylinder.

## What it is for in Canopilot

- The relay terminals (the screws where each appliance's wires go; a relay is a switch that the ESP32 operates, see [07](07-reles.en.md)) on the **Power node** (CH1-CH12) carry **220 V**: lamps, dehumidifier, exhaust fan, ventilation, heating and humidification ([Power node](../Nodos/Potencia/README.en.md#configurable-outputs)). On the **Irrigation** node, the pump and the valves can run on 220 V ([Irrigation node](../Nodos/Riego/README.en.md)).
- The **CO₂ valve** lets gas flow from a gas cylinder into a room where people come in.
- Canopilot **is not a safety device**: an ESP32 can hang, a relay can stick, a sensor can jam ([Front page](https://canopilot.com/#seguridad)).

## Minimum theory

In a room with Canopilot there are two things that can kill you: the 220 V mains and CO₂.

**220 V.** What hurts is the current that goes through your body, and the mains can push it through. The phase is the wire that carries voltage; the neutral is the return. There are two protections, and neither replaces the other:

- The **circuit breaker** (thermal-magnetic) protects the wires from overloads and short circuits ([UNMdP, Electroconciencia No. 7](https://electrica.fi.mdp.edu.ar/electroconciencia/electroconciencia-hojita-n7-protecciones-electricas-domiciliarias.pdf)). It does not protect you.
- The **RCD** (residual-current device) protects people: it cuts the power when part of the current leaks to earth, for example through your body. For that, its operating current cannot exceed **30 mA** ([UNR notes on AEA 90364-7-771, 2006 edition](https://www.fceia.unr.edu.ar/de-sire/Apunte_ProyectoInstalacionesElectricas.pdf)). It does not trip if you touch the phase and the neutral at the same time: that current returns through the neutral and does not leak to earth. Nor does it protect what is connected before it.
- The ESP32 does not cut an overcurrent. The circuit breaker does ([README](../README.en.md#safety)).

![The breaker cuts phase and neutral and protects the wires; if part of the current leaks to earth, through a faulty casing or through the body, the 30 mA RCD trips](img/00-termica-diferencial.en.svg)

**Protective earth (PE).** It is the third wire: it joins an appliance's metal parts to the house's earth. If a casing becomes live through a fault, that current goes to earth instead of through your body, and that is how the RCD detects it and trips. In Canopilot the relay cuts only the phase; the earth goes straight from the terminal to each load, and with everything off the multimeter must show continuity up to each load and each metal part of the enclosures ([Assembling the control panel, stage 4](../guias/armar-el-tablero.en.md#stage-4--220-v-last-with-the-breakers-down)).

Argentine plugs do not say which pin is phase and which is neutral. To find out, use a buscapolo (neon test screwdriver) ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). The buscapolo is a screwdriver with a little light: it lights up when the tip touches the phase. Always wire with the breakers off, and turning one off is not enough: you have to check that you turned off the right one: with the multimeter on AC, no voltage on what you are going to touch, checked before and after on a live socket. An unlit buscapolo does not prove there is no voltage.

**CO₂.** It is heavier than air (relative density 1.53) and collects low down. NIOSH sets 5000 ppm (ppm: parts per million, how much CO₂ there is in the air) as the 8-hour average, 30,000 ppm as a 15-minute ceiling, and 40,000 ppm as immediate danger to life ([NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html)). The buzzer on the Climate sensor, with its CO₂ sensor, sounds at 5000 ppm ([Climate sensor node](../Nodos/Clima/README.en.md)).

The CO₂ valve is normally closed, but it can get stuck open. The software does not close it, it only warns ([SISTEMA §5.4](../docs/SISTEMA.en.md)). So before you connect the gas cylinder, you need two things: the **manual shut-off valve** within reach and the **flow rate measured** on the regulator's flow meter, with the hourly cap loaded in the master ([how, in 15](15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap)). A third one is recommended, the **independent CO₂ alarm**: it is the only thing that cuts the valve if the software fails or the relay sticks ([alarm guide](../guias/alarma-co2.en.md)).

## Practice: find the room's breaker and test the RCD

**You need:** a bedside lamp you know works, masking tape and a marker.

**Do this:**

1. Plug the bedside lamp into an outlet in the room and turn it on.
2. On your home's electrical panel (where the breakers are), press the RCD test button (it is usually marked **T** or **Test**; check which one yours has). Then switch it back on.
3. Turn the breakers off one at a time until the bedside lamp goes out. Put a strip of tape on that one that says «Grow room», and switch it back on.
4. Repeat step 3 for every outlet that will power the Power node or the Irrigation node.

**You should see:**

- In step 2, the RCD trips and **the bedside lamp goes out**. If it does not trip, if the lamp stays on, or if your home's panel has no RCD, do not wire anything: a licensed electrician has to sort that out before Canopilot does.
- In step 3, **one** breaker turns off the bedside lamp. If the room draws from more than one circuit, write down all of them: turn off every one of them before you open the Power node box.

## Common mistakes

- **Switching off the neighboring breaker.** The bedside lamp in step 3 is the proof that you turned off the right one.
- **Cutting the neutral instead of the phase.** The relay has to cut the phase ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)). If it cuts the neutral, the load stays live even when it is switched off.
- **Opening the Power node box with the ESP32 off and thinking there is no 220 V.** With the breakers on, the terminals are live even if the board is unplugged.
- **Using the CO₂ sensor of the Climate sensor as an alarm.** It is the same one that doses the gas, so it does not count as an alarm ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.en.md#paso-1-8)).
- **Having the gas cylinder connected while you test.** It stays disconnected until you meet §1.8.
- **Leaving loose wire strands.** The DIM (the wire that lowers the intensity of the lamps) and the door are low voltage, but on the terminal block they sit right beside the 220 V terminals ([PUESTA-EN-MARCHA §1.7](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7)).
- **Leaving the box open or without cable glands in a humid room.** Closed box, cable glands, earth continuity and a fuse (recommended), all in place before you energize it ([HARDWARE §6](../docs/HARDWARE.en.md#6-what-the-installer-decides-before-powering-up)). More on the cable gland, in the [glossary](glosario.en.md); how it is mounted, in [Mounting in a humid room](../guias/montaje-sala-humeda.en.md).

## Keep reading

- [README › Safety](../README.en.md#safety) and [SECURITY.md](../SECURITY.en.md): what the software covers and what it does not.
- [PUESTA-EN-MARCHA §1.7 and §1.8](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7): wiring the loads and what must be in place before the gas cylinder.
- [HARDWARE §5 and §6](../docs/HARDWARE.en.md): traps, and what the installer decides.
- [The independent CO₂ alarm](../guias/alarma-co2.en.md).
- [07 · Relays](07-reles.en.md).
- [Mounting in a humid room](../guias/montaje-sala-humeda.en.md): the 220 V box.
- [All lessons](README.en.md).
