[Español](HARDWARE.md) · **English**

# Reference installation hardware

The hardware of the test room where Canopilot is tested: which board each node uses, what is connected to it, on which pin, and how it is powered. It serves as a starting point for building your own. If this file and a node's recipe disagree, the recipe wins. Prices and purchase links are not included here: they change.

## 1. Hardware decisions

- **Nodes on ESP32-WROOM-32 devkits** (`board: esp32dev`), except the Camera (ESP32-CAM) and the Waveshare boards for the Power node and Irrigation (below). The C3 SuperMini has its own recipe (`<nodo>-c3.yaml`), but it was discarded here: the antenna is a batch lottery (−62 dBm against −33 dBm for a PCB antenna in the same place). It is worth keeping a spare board.
- **The boards used (CP2102):** ESP32-D0WD-V3 rev v3.1, 4 MB flash
  (manufacturer 0xC4), ADC VRef factory-calibrated, blank eFuses (no encryption or secure boot, UART and JTAG download enabled) and factory AT firmware 2.4.0. **Auto-reset does not put them in download mode** (esptool:
  `Wrong boot mode detected (0x13)`, also with a slow reset): to flash over USB, **hold BOOT pressed** while
  connecting. The usual fix if it is a nuisance: 10 µF between EN and GND. Later flashes go over OTA.
  The flash voltage is not fixed by an eFuse: GPIO12 decides it at boot, and when it is high the board does not boot.
  No recipe uses GPIO12.
- **Power node on WROOM + an 8-relay module and a 4-relay one (12 outputs)** (`Nodos/Potencia/potencia.yaml`). Same firmware on Waveshare boards
  with built-in relays: ESP32-S3-ETH-8DI-8RO (`potencia-s3.yaml`, with `pca9554_caliente`) and ESP32-S3-Relay-6CH (`potencia-s3-6ch.yaml`).
- **Irrigation, the same:** the same firmware on the ESP32-S3-ETH-8DI-8RO (`riego-s3.yaml`) and on the ESP32-S3-Relay-6CH
  (`riego-s3-6ch.yaml`, up to five zones).
- **A central 5 V supply for all nodes** (§3); with runs longer than 10 m, 12 V and a buck at each node.
- **No node has a relay except the Power node and irrigation.** The CO₂ valve goes to a relay on the Power node; the CO₂ sensor goes on the Climate sensor.

## 2. Nodes

| Node | Recipe | What it has | Pins |
|---|---|---|---|
| Climate sensor 1, 2 and 3 | [`Nodos/Clima/clima.yaml`](../Nodos/Clima/clima.yaml), the same for all | Catalog sensors present, including CO₂ (SCD30/40/41, MH-Z19, S8); BH1750 optional; buzzer | 5 V input; I²C 3V3 SDA 21/SCL 22; DHT at 5 V via BSS138, GPIO4/16/17; 5 V rail GPIO35; CO₂ UART TX→33, RX→32; buzzer GPIO18 |
| Power | `Nodos/Potencia/potencia.yaml` | 8-relay and 4-relay modules + door input | see §2.1 |
| Irrigation | `Nodos/Riego/riego.yaml` | 4- or 8-relay module of the same type as the Power node's (irrigation pump and up to 6 zones, all optional) + 2 contact floats (to GND) in the nutrient solution tank, optional. Draining is not part of the system | pump 16 · zones 1 to 6: 17, 18, 21, 22, 23, 13 · BAJO de solución 27 (solution low) · CORTE de solución 32 (solution cut-off) |
| Air | `Nodos/Aire/aire.yaml` | 940 nm IR LED with an NPN 2N2222 transistor; optional DS18B20 | GPIO25 (IR), GPIO26 (optional DS18B20) |
| Camera | [`Nodos/Camara/camara.yaml`](../Nodos/Camara/camara.yaml) | ESP32 with a camera (AI-Thinker ESP32-CAM by default, or another of the boards in its README); delivers one JPEG photo on request. Only with the master on a PC or a Raspberry Pi | those of each board, in [`Nodos/Camara/modelos/`](../Nodos/Camara/modelos/) |
| Power and Irrigation on a Waveshare board | `potencia-s3.yaml`, `potencia-s3-6ch.yaml`, `riego-s3.yaml` and `riego-s3-6ch.yaml`, each in its node's folder | ESP32-S3 with the relays included: ESP32-S3-ETH-8DI-8RO (8 relays, over WiFi or a network cable) or ESP32-S3-Relay-6CH (6 relays, over WiFi); 7 to 36 V supply on the terminal block | [Power node › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards) and [Irrigation › Waveshare boards](../Nodos/Riego/PINOUT.en.md#waveshare-boards) |

Climate sensor uses a single adaptive firmware: no blocks are edited based on which sensor is present.
Wiring, catalog, 5 V, images and load: [`Nodos/Clima/README.md`](../Nodos/Clima/README.en.md).
Temperature/humidity go together in the ventilated shield for comparison; the BH1750 must be left exposed to light.
The CO₂ SCD goes in the tube, after the SHT; the recommended CO₂ sensor is the SCD41.
The master keeps each sensor separate; choosing the SHT45 as primary is done in the controller, not in the firmware.
Data-loss detection is implemented; comparing drift or deciding which of two sensors is right is still pending.
All three nodes use `Nodos/Clima/clima.yaml`.

### 2.1 Power: channel map

Which contact each channel uses and what it does without 5 V:
[Power node › Configurable outputs](../Nodos/Potencia/README.en.md#configurable-outputs). Which cable goes to which pin:
[Power node PINOUT](../Nodos/Potencia/PINOUT.en.md). What the design decides:

- **The CO₂ valve output** goes straight to the valve or, if you have the CO₂ alarm (recommended), in series with its contact (§4).
- **The dim** goes by PWM at 500 Hz, with a 2N2222: its emitter joins the ESP32's GND with the drivers' `DIM−`. The dual MOSFET module "15 A 400 W" also works.

With the devkit and two modules (8 + 4), the 4 carries the lamps (CH1-CH4) and the 8 carries CH5-CH12; with a single module, the 8 goes on CH1-CH8 and the 4 on CH1-CH4.

Active-low trigger module: **without the JD-VCC jumper**, the module's VCC at 3.3 V and JD-VCC to the central 5 V. If it triggers high, `reles_invertidos: "false"`. Irrigation uses a 4- or 8-channel module of the same type, with the same wiring and `reles_invertidos: "true"`. If 220 V and low-voltage loads share the module, one channel is left unwired between them. With the floats installed and the solution tank empty, the node does not allow irrigation.
The Power recipe has **no** hot start: an OTA update or a reset releases the 12 relays for a few seconds, and the lamps stay off until the master asks for them.

What each CH does and whether it goes on NO or NC is chosen in the master when you add the device. An NC output is for what should keep running, like ventilation: the coil is energized only to stop it (for example, with a shortcut, `ATAJOS.md`).
Without 5 V or during a restart, the load keeps running. With the ESP32 hung, the pin stays as it was until the watchdog restarts the board: if the load was stopped, it stays stopped until that restart. With the node started and no order from the master, it stays stopped, just like a NO output, until the master commands it (a Ventilador, for example, turns on as soon as the master talks).
500 W at 220 V is ~2.3 A. A fan is a motor: the relay is chosen by what its datasheet says for motors (inductive load and inrush current), not by the 10 A on the housing ([Omron](https://www.ia.omron.com/support/faq/answer/36/faq02771/)).

**PWM dimming.** The MOSO X6E-240M343 accept PWM on the same `DIM` (MOSO datasheet 1022400827: high 9.7-10.3 V, low 0-0.3 V, 300 Hz-2 kHz, 10-100 % of Iset; they switch on at 7-10 % duty and off at 4-7 %). The high level is set by their own 200-400 µA sources, so the module only sinks up to 6.4 mA with the 16 drivers: no DAC or 12 V is needed. The dual 15 A/400 W module drives the gates directly from TRIG and its GND is VIN−, so it does not need VIN; a small NPN does the same. Lights off means dimming at 0. If the module or its cable is left open at night (full light), the master cuts CH1-CH4 (GPIO16, 17, 18 and 19) with the light-leak rule, once enabled (PUESTA §3), until the next day.
The `DIM` runs in a ring: a break at one point is still fed from the other side.
Connect the node's GND to the room's `DIM−`; the MOSO isolate the `DIM` from the mains (3750 Vac). The datasheet warns of residual glow with dimming off: check it with the room in the dark.

**Ramp.** "Luces dim" (dimmable lights) never cuts off abruptly: when turned on it rises from 10 % to the last brightness; when turned off it drops to 10 % and then cuts. On schedule (master or backup) it lasts as long as the node's "Rampa luces" (lights ramp) setting says (Devices → Advanced → Lights; 5-3600 s, 60 from the factory); by hand or with a shortcut, 5 s. The backup handles it with the internal switch "Luces" (Lights): the master does not see it.

## 3. Power supply

- **Central 5 V, 5 A power supply, set to 5.1-5.2 V.** Estimated draw ~2 A sustained and ~3 A peak.
- **To each node, +5 V and GND to the 5V/VIN pin, with copper cable of at least 0.5 mm² per pole, up to 10 m\***;
  **1 mm² to the irrigation node**, for the coils. Any two-pole cable of that cross-section works, such as
  2 × 0.5 mm² figure-8 cable. **1000 µF** at each node.
- **The Power node, with the supply in its box.** Its coils add up to ~1 A, and at 10 m not even 1 mm² is
  enough: with 5 V, the Power node is fed inside with a short cable and the cables to the other nodes leave from there
  ([Armar el tablero](../guias/armar-el-tablero.en.md)). With the supply far away, 12 V and a buck.
- **Runs longer than 10 m: a central 12 V supply and a buck converter at each node.** The buck is a small regulator
  that steps the 12 V down to 5 V at the node: even if the cable drops a few volts, 5V/VIN still gets a steady 5 V,
  and about half the current flows through the same cable; with 0.5 mm² per pole it reaches about 50 m. A 12 V, 3 A
  supply; an LM2596 buck (3 A) at every node, the nearby ones too, with its output to 5V/VIN and the 1000 µF there.
  Its input and output share GND: the grounds stay joined through the cables.
- **Set the buck before connecting the node.** Out of the box it can put out anything, up to the 12 V at its input,
  and that kills the ESP32. With 12 V at the input and nothing on the output, measure the output and turn the trimmer
  screw until it reads 5.1-5.2 V; it is usually a multi-turn one.
- To flash over USB, unplug the supply cable from the node.
- **Valve for each zone**, one that closes by itself without power (normally closed solenoid or motorized with return).
- **Pump and valves**, on 220 V or on a separate supply: the relay breaks the line or the +, with a fuse
  ahead (recommended); with 220 V, the earth goes direct to the load, and if it is DC, a diode in parallel, with the band (cathode) on the + side.

\* A copper network cable (UTP) also works, not "CCA" (copper-clad aluminium, with about 1.5 times the
resistance), using all 4 pairs: 4 wires to +5 V and 4 to GND. It is enough for every node except the irrigation one.

## 4. Buzzer and independent alarm

- **Evacuation buzzer.** Active 3-pin module with its own transistor; direct I/O to GPIO18 of the Climate sensor. It sounds at 5000 ppm and stays quiet below 4000. Test it with the fans running.
- **Independent CO₂ alarm, recommended, armed by whoever installs it.** It is the only thing that cuts the valve if the software fails or the relay sticks, and it sounds on its own sensor if the valve sticks open. Without an alarm, the valve goes straight to its output. With an alarm, it goes in series with the valve relay: between the output and the valve, the alarm contact. It closes only with the alarm powered and not tripped: without power or tripped, it opens and the valve gets no voltage, even if the master sends ON. It does not go through the software. Unverified on the bench; the wiring and the test before the gas cylinder are in `PUESTA-EN-MARCHA.md` §1.8.

## 5. Pitfalls that have already bitten or may bite

- **Relays with 3.3 V:** test each channel that clicks **when turning on and when turning off** before wiring loads.
- **220 V dehumidifier:** the relay cuts the phase; Argentine plugs do not fix phase and neutral (*buscapolo*, phase tester); ceramic
  fuse (recommended), closed IP65 box and cable glands; 30 mA RCD at the panel's input. The dehumidifier has to restart on its own
  when power returns: otherwise no output can control it.
- **Open DIM = lamps at 100 %:** ~18 A with all 4, plus dehumidifier. The breaker and the room's cable have to handle it. The physical breaker cuts it, never an ESP32.
- **Lamp drivers on the relay:** when they turn on they draw an inrush peak that wears or welds the contact. Better a contactor or an SSR switched by the channel's relay; straight on the relay only if that peak fits ([16 · Big loads](../aprender/16-cargas-grandes-contactor.en.md#core-theory)).
- **MH-Z19 (if used):** read the variant printed on it (0-2000, 0-5000 or 0-10000); with 0-5000 it saturates right at the evacuation threshold.
  The node turns off its self-calibration.
- **CO₂ valve: NC solenoid, spring return.** Verify on the bench that without voltage it stays **closed**. NPT thread, not BSP.
  One with a closing capacitor does not work here: it needs about 30 s powered on to charge it, and the CO₂ pulses are 5 s from the factory (the node cuts each opening at 30 s, «CO2 pulso máximo» (CO2 maximum pulse)); a short one leaves it open. Capacitor valves belong in irrigation, where the node waits for the charge.
- **Climate sensor I²C:** up to ~2 m with UTP twisted-pair cable; if there are errors, `frequency: 10kHz` in
  `Nodos/Clima/clima.yaml`, which today uses ESPHome's 50 kHz. The Climate sensor's sensors go in the tube, with cables of up to
  about 30 cm.

## 6. What the installer decides before powering up

- **Powering the 220 V box:** closed box, cable glands, ground continuity, fuse (recommended), and a test with a common lamp in place of the dehumidifier.
- **Opening the gas cylinder:** buzzer tested, SCD installed (or the MH-Z19 variant read), the flow shown by the regulator's flow meter, and the hourly cap chosen with that flow ([the calculation, in lesson 15](../aprender/15-garrafa-regulador-caudal.en.md#practice-read-the-flow-rate-and-work-out-your-cap)).
- **Independent CO₂ alarm for people, recommended: armed by whoever installs it, in series with the valve relay (§4).**
  Unverified: if you have one, the test in `PUESTA-EN-MARCHA.md` §1.8 is the one that accepts it.
The hardware sequence, in order, is in [PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.en.md).
