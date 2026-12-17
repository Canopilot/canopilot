[Español](07-reles.md) · **English**

# 07 · Relays

Read first: [00 · Safety](00-seguridad.en.md). This practice is done **without 220 V**: nothing connected to the load terminals.

## What it's for in Canopilot

- The **Power node** with a devkit has an 8-relay module and a 4-relay one: 12 outputs, CH1-CH12 (the 4 on CH1-CH4, the lamps, and the 8 on CH5-CH12). They are **low-trigger** modules, with the **JD-VCC jumper removed**, VCC at 3.3 V and JD-VCC at the 5 V of the power supply ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md)).
- The **Waveshare** boards have the relays on board, with COM, NO and NC: the 8DI-8RO has 8 and the Relay-6CH, 6. They have no relay module and no JD-VCC, and they are powered with 7 to 36 V on a terminal block ([Power node PINOUT › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)).
- Each output goes on **NO** or on **NC**; what each CH does and whether it is NO or NC is chosen in the master when you add the equipment. Choosing one or the other means choosing what happens when the ESP32 loses power or restarts ([Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs)).
- An output that drives a compressor (dehumidifier or air conditioner) does not start again right away: its minimums
  are in [What to buy › Dehumidifier](../guias/que-comprar.en.md#dehumidifier).
- **Irrigation** uses a 4- or 8-relay module of the same type (or a Waveshare board, with the relays on board): pump and up to 6 zones ([HARDWARE §2](../docs/HARDWARE.en.md#2-nodes)).

## Core theory

A relay is a switch that moves an electromagnet. The **coil** is the electromagnet and the **contact** is the switch. They are isolated from each other: the ESP32 drives the coil with little current, and the contact switches the 220 V.

The contact has three terminals:

- **COM**, the common;
- **NO** (normally open, marked NA in Spanish): it connects to COM with the coil on;
- **NC** (normally closed): it connects to COM with the coil off.

"Normal" means **unpowered relay**: no power or during a reboot. On the Power node each channel is set to NO or NC («Salida N NC»): a heater suits NO because, if the ESP32 loses power or restarts, it is better that it turns off; ventilation suits NC: that way it keeps running. A hung ESP32 does not release the relay: the pin stays as it was until the watchdog restarts the board.

**The module.** The ones Canopilot asks for, with opto and JD-VCC jumper ([What to buy and what to avoid](../guias/que-comprar.en.md)), have an optocoupler, a transistor and an LED on each channel. On the low-trigger ones, IN to GND turns the relay on. Without the JD-VCC jumper (the little plastic bridge that joins two pins), the INs get 3.3 V (VCC) and the coils get 5 V (JD-VCC). So the ESP32's 3.3 V high really releases the relay. All 12 relays on draw ~1 A from the power supply ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md)).

![One relay channel: IN and VCC to the ESP32's 3V3, JD-VCC to the 5 V supply, COM, NO and NC contacts](img/07-modulo-reles.en.svg)

**The transistor.** It is a switch you control with electricity, with no moving parts. An NPN like the 2N2222 has three legs: base, collector and emitter. With a small current into the base, it lets a large one flow from collector to emitter; without it, it stays open. There is a transistor on each channel of the relay module (it drives the coil), in the Power node's dim and in the air conditioner node's infrared LED. On those last two you wire it yourself: the base goes to the GPIO through 1 kΩ, and a 10 kΩ from base to emitter keeps it open while the ESP32 boots. The order of the legs changes with the maker: confirm it in the datasheet or with the multimeter in diode mode ([Power node PINOUT › Dimming](../Nodos/Potencia/PINOUT.en.md#dimming-by-pwm-2n2222)).

**The contact has a limit.** It is printed on the case; typically 10 A at 250 V. A motor starts at 5 to 10 times its normal current, and an incandescent lamp at 10 to 15 ([Omron](https://www.ia.omron.com/support/faq/answer/36/faq02165/index.html)). If you go over the limit, or switch more often than the relay allows, the contact can **weld**: it stays closed even when the coil is off ([Omron](https://www.ia.omron.com/support/faq/answer/29/faq02182/index.html)). That is why a relay is not a safety barrier.

**DC loads.** A DC pump or valve of 12 or 24 V needs a diode in parallel with the load, with the band (the cathode) on the + side ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). An AC load, like a 24 VAC valve, goes without a diode: there a diode makes a short circuit.

## Practice: COM, NO and NC, and what happens when the relay drops

This practice uses the devkit's relay module. On a Waveshare, step 1 is done the same way on a channel's terminals, with the board unpowered; steps 2 to 4 do not apply.

**You need:** an unpowered relay module (no ESP32 and nothing on the load terminals), a multimeter in continuity mode (with beep), a closed 5 V power supply (like the bench one in [Assembling the control panel](../guias/armar-el-tablero.en.md#3-build-stages)) and female-to-female Dupont cables, bought ready-made.

**Do this:**

1. With the module unpowered, put the multimeter between COM and each of the other two terminals of channel 1.
2. For this test, put the JD-VCC jumper on and power the module with 5 V between VCC and GND (the IN strip). Make a jumper from IN1 to GND and repeat step 1.
3. With the jumper in place, unplug the power supply and repeat step 1.
4. **Take the JD-VCC jumper off again.** On the Power node and the Irrigation node it stays off.

**You should see:**

- **Step 1:** it beeps **only one** pair. That is COM–NC and the other terminal is NO. Write it down, even if the printed letters on the board (the silkscreen) already label it.
- **Step 2:** the channel LED turns on, you hear the click, and now COM–NO beeps, not COM–NC. If nothing changes with the jumper, it may be a high-trigger module: continue with [PUESTA-EN-MARCHA §1.0b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0b) before flashing.
- **Step 3:** without the power supply, COM–NC beeps again even with the jumper still on. That is an «unpowered relay», the same as what happens during a reboot.

## Common mistakes

- **Leaving the JD-VCC jumper on with VCC at 3.3 V and JD-VCC at 5 V.** The jumper joins VCC to JD-VCC: the ESP32's 3V3 pin ends up tied to the 5 V of the power supply and can be damaged ([03](03-5v-y-3v3.en.md#common-mistakes)). With everything at 5 V, the 3.3 V high may not release the relay ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md)).
- **Choosing NO or NC out of habit.** Ask yourself what must happen with the relay unpowered: on the [Irrigation node](../Nodos/Riego/README.en.md#what-each-output-does), the column «Without 5 V or during a reboot» says it output by output; on the [Power node](../Nodos/Potencia/README.en.md#configurable-outputs), you decide it with each channel's contact.
- **A heater bigger than the relay.** It is a continuous load and the relay sits in a closed box: it is used up to 80 %, with margin for when the mains runs high. On a 10 A one, up to ~1500 W (the calculation is in [16](16-cargas-grandes-contactor.en.md)); above that, use a contactor (a large relay, for heavy loads) ([Power node › What each output does](../Nodos/Potencia/README.en.md#configurable-outputs)).
- **Starting a compressor in quick succession.** Every start wears it: leave it off for its minimum before turning it
  on again ([What to buy › Dehumidifier](../guias/que-comprar.en.md#dehumidifier)).
- **Cutting the neutral instead of the live.** See [00 · Safety](00-seguridad.en.md#common-mistakes).
- **Using any GPIO for a relay.** The strapping pins (0, 2, 5, 12 and 15) and GPIO14, which toggles at boot, are off limits ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md)).
- **Relying on the valve relay alone to shut off the CO₂.** If the contact welds, the valve stays energized. That is why the independent alarm in series is recommended: it cuts even if the software fails ([alarm guide](../guias/alarma-co2.en.md)).
- **A DC load without a diode.** When the relay releases, the load's coil gives a voltage spike that wears the
  contact. The diode goes in parallel with the load, with the band (the cathode) on the + side. An AC one (24 VAC) goes without a diode.

## Where to go next

- [PUESTA-EN-MARCHA §1.0 to §1.2 and §1.5](../docs/PUESTA-EN-MARCHA.en.md#paso-1-0): assembly, polarity, cold start and reboot.
- [Irrigation node](../Nodos/Riego/README.en.md).
- [03 · 5 V and 3.3 V](03-5v-y-3v3.en.md) and [06 · GPIO, pull-up and pull-down](06-gpio-pull-ups.en.md): VCC, JD-VCC and pins that move at boot.
- [16 · Big loads: the contactor](16-cargas-grandes-contactor.en.md): what does not fit the relay.
- [All lessons](README.en.md).
