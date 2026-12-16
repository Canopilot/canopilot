[Español](que-comprar.md) · **English**

# What to buy and what to avoid

Canopilot does not sell hardware: every part is bought separately. This is the catalog: for each part, what it is
for, what to look for so another brand works, and what replaces it. Which parts what you want to do needs is on the
[home page](../sitio/inicio.html#lograr), under «What do you want to do?», and in the «What you need» of each
walkthrough. No prices or stores: they change. Whatever you buy, **test it on the bench before mounting it**.

**Index:** [Boards](#boards) · [Climate sensors](#climate-sensors) · [CO₂ sensor](#co₂-sensor) · [Relays](#relays) · [Climate equipment](#climate-equipment) · [Air over IR](#air-over-ir) · [Lights and DIM](#lights-and-dim) · [Assembly](#assembly-breadboard-cables-and-resistors) · [Power supplies](#power-supplies) · [Boxes](#boxes) · [Gas, irrigation and door](#gas-irrigation-and-door) · [Camera](#camera).

## Boards

### ESP32-WROOM-32 devkit

- **What for:** it is the ESP32 of the Climate sensor, Irrigation and Air conditioner, and of the Power node if you do not use the Waveshare below.
- **What to look for:** the ESP32-WROOM-32 module (the module's metal can says so), on a 38-pin or 30-pin devkit, with
  USB, a regulator and 5V/VIN reachable ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)). Both
  take the same firmware. Pin order changes between clones: follow the silkscreen on your board. The USB chip (CP2102,
  CH340 or other) decides which driver you install ([10 · Flashing and reading logs](../aprender/10-grabar-y-logs.en.md)).
- **Avoid:** a **WROVER** for Climate sensor, Power or Irrigation. On the WROVER, GPIO16 and 17 belong to the PSRAM, and the recipes
  use them ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md)).
- **Replaced by:** the ESP32-C3 SuperMini, only if you need it. Climate sensor, Irrigation and Air conditioner have a recipe for it, but
  the antenna varies a lot from batch to batch ([HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions)). The Power node does not fit on a C3, and the
  Irrigation recipe for the C3 lacks zones 3 to 6 ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#other-boards)).
- **Also:** a spare board. The reference installation recommends it
  ([HARDWARE §1](../docs/HARDWARE.en.md#1-hardware-decisions)).


### Power node board: Waveshare ESP32-S3-ETH-8DI-8RO

- **What for:** the Power node on a single board, the recommended one: the ESP32, 8 relays rated 10 A and 8 isolated
  inputs. It goes over WiFi or, if you prefer, over a network cable to the router. Over WiFi, the antenna is mandatory: it screws onto its SMA connector. It is powered with 7 to 36 V on screw terminals: a 12 or 24 V, 1 A or more supply, separate from the 5 V one
  of the other nodes ([Power PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)).
- **What to look for:** ESP32-S3-ETH-8DI-8RO, or the ESP32-S3-POE-ETH-8DI-8RO, which is the same board with PoE. The -C (with
  CAN) also works.
- **Replaced by:** the [ESP32-S3-Relay-6CH](#irrigation-or-power-node-board-over-wifi-waveshare-esp32-s3-relay-6ch) (6 relays, over
  WiFi), or a WROOM devkit with relay modules, up to 12 outputs ([Power node](../Nodos/Potencia/README.en.md)).
- **Also:** it works for Irrigation too, with the `riego-s3.yaml` recipe: the pump on CH1 and six zones on CH2-CH7, and
  the floats with no resistors ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#waveshare-boards)). It is one board per
  node: two for the Power node and Irrigation.

### Irrigation or Power node board over WiFi: Waveshare ESP32-S3-Relay-6CH

- **What for:** the Irrigation node (the recommended one) or the Power node on a single board: the ESP32 and 6
  10 A relays, over 2.4 GHz WiFi. It is powered with 7 to 36 V through a terminal block, from the same 12 or 24 V
  supply as the 8DI-8RO ([Waveshare Power and Irrigation nodes supply](#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes)).
- **What to look for:** ESP32-S3-Relay-6CH, by Waveshare.
- **Avoid:** using it for a Power node that must not go down: the 8DI-8RO can go over a cable and its inputs are
  isolated.
- **Replaced by:** the 8DI-8RO, or a WROOM devkit with relay modules.
- **Also:** it has no inputs: the door and the dim go to its H1 expansion header
  ([Assembling the control panel §5.2](armar-el-tablero.en.md#52-esp32-s3-relay-6ch)). It works for Irrigation too, with
  `riego-s3-6ch.yaml`: the pump on CH1 and five zones on CH2-CH6, and the floats with their resistors
  ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#waveshare-boards)).

### The master: a PC or an ESP32-S3

- **What for:** it decides for the room: it gathers the readings, runs phases, controllers and rules, stores the data
  and sends the alerts. There is one per room ([Assembling the master](armar-el-master.en.md)).
- **What to look for:** a Windows PC, or a Raspberry Pi 3 or newer with a USB stick for the data, that stays on all
  the time, on the same network as the nodes. Or an ESP32-S3
  N16R8 (16 MB flash, 8 MB octal PSRAM) on a DevKitC-1 style board, an SPI microSD module with its card and a 5 V USB
  power supply ([master recipe › Parts](../recipes/master/README.en.md#parts)). Without a microSD only the last hours
  stay in the web app, and the web app says so.
- **Replaced by:** one by the other: the table in
  [Assembling the master › PC or ESP32-S3](armar-el-master.en.md#1-pc-raspberry-pi-or-esp32-s3) compares them. With either one, the
  router has to let you reserve an IP.

## Climate sensors

### The Climate sensor's climate sensor

- **What for:** temperature and humidity at plant height. The master decides with it.
- **What to look for:** an SHT3x or an SHT4x. Climate sensor detects the sensors in its catalog by itself
  ([Climate sensor › What it measures](../Nodos/Clima/README.en.md#what-it-measures)), but «the trade name does not prove a
  clone is compatible». Buy where you can return it, and test it before mounting it
  ([TESTS](../Nodos/Clima/PRUEBAS.en.md)).
  - **There are fake SHT3x.** Once connected, Status has to show reasonable temperature and humidity. How the firmware
    detects them: [Climate sensor › How it behaves](../Nodos/Clima/README.en.md#how-it-behaves).
  - **SHT4x:** the address depends on the variant (0x44, 0x45 or 0x46). Before buying two of the same, check the part
    number ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
- **Replaced by:** another one from the Climate sensor catalog.
  - **BME280, not BMP280.** The BMP280 does not measure humidity, and Climate sensor does not accept it as a BME280
    ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
  - **AHT10/20:** only one per bus (0x38).
  - **Four-leg DHT:** 1 VCC, 2 DATA, 3 NC, 4 GND, looking at the grille with the legs pointing down. On three-pin
    modules, follow the silkscreen ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#dht--5-v-with-bss138)).
- **Also, if you want:** a second sensor in the same Climate sensor, as a backup, or a second Climate sensor.

### BSS138 level shifter (only with DHT)

- **What for:** the DHT11, DHT22 and AM2302 run at 5 V and the ESP32 reads at 3.3 V: the BSS138 passes DATA from one
  to the other. Without it, a DHT cannot be connected
  ([Assembling the Climate sensor, stage 4](armar-el-clima.en.md#stage-4--the-dhts-through-the-bss138-if-you-fit-them)).
- **What to look for:** a 4-channel bidirectional BSS138 module, with pull-ups on both sides. One per Climate sensor
  covers the three DHTs ([Climate sensor PINOUT › DHT](../Nodos/Clima/PINOUT.en.md#dht--5-v-with-bss138)).
- **Replaced by:** nothing. With an SHT3x or an SHT4x it is not needed.

### The Climate sensor's fan and tube

- **What for:** the PVC tube is the Climate sensor's box, and the fan draws air through it: the room's air passes over the
  sensor ([Climate sensor PINOUT › Aspirated tube](../Nodos/Clima/PINOUT.en.md#aspirated-tube)).
- **What to look for:** a 5 V fan, 30×30×10 mm, **ball bearing preferred**, and a 40 mm PVC tube, white, or grey
  wrapped in aluminium tape ([Climate sensor PINOUT › Materials](../Nodos/Clima/PINOUT.en.md#materials)).
- **Replaced by:** whatever box you come up with, as long as the air passes over the sensor
  ([Climate sensor node](../Nodos/Clima/README.en.md)). With the fan stopped there is no alert: the sensor starts measuring the
  ESP32's heat.

### BH1750 light sensor

- **What for:** so the master knows whether the lights are on, and the CO₂ and the lights follow what is measured.
- **What to look for:** a BH1750 module over I²C. ADDR to GND is 0x23; to 3V3, 0x5C. It publishes lux, not PPFD
  ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)). It goes above the fan, seeing the light.
- **Replaced by:** nothing: without it, the master follows the phase schedule and cuts the Power node's «Lámparas»
  with the relay at night.

## CO₂ sensor

### SCD41 sensor

- **What for:** it measures the CO₂ in the Climate sensor. With it the master doses, and the Climate sensor sounds the buzzer ([Climate sensor](armar-el-clima.en.md#stage-8--co₂-and-buzzer-if-you-fit-them)).
- **What to look for:** **SCD41.** The firmware detects it by itself, over I²C.
- **Replaced by:** another one the firmware picks up.
  - **SCD30, SCD40 or S8.** The SCD40 is specified only up to 2000 ppm ([Sensirion, SCD4x datasheet](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf)).
  - **MH-Z19:** read the printed variant. The recipe calls for the **0-10000** one; the 0-5000 saturates right at the
    venting threshold ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).
  - **There are fake MH-Z19s** (black board instead of green, jumpy readings): how to spot them, at
    [Revspace](https://www.revspace.nl/MH-Z19B).

### Evacuation buzzer

- **What for:** it sounds on reaching 5000 ppm and goes quiet below 4000 ppm
  ([Climate sensor](armar-el-clima.en.md#stage-8--co₂-and-buzzer-if-you-fit-them)).
- **What to look for:** an **active** 3-pin module (VCC, GND, I/O), high-trigger (sounds with the I/O high), with its own transistor: the GPIO goes straight to
  its I/O ([Climate sensor](armar-el-clima.en.md#stage-8--co₂-and-buzzer-if-you-fit-them)). It must be heard with the fans running.
- **Replaced by:** one without its own transistor, with a separate transistor: the GPIO does not drive it directly.

## Relays

### 8-relay and 4-relay modules

- **What for:** they switch the 220 V loads. On the Power node, choose modules for the outputs you use: for a small room, one 4-relay module can carry two lamps (CH1-CH2) and two free outputs; add another module only if you need more outputs (with an 8 and a 4, the 4 carries the lamps and the 8 carries CH5-CH12). The Irrigation node uses a 4 or 8-relay one, or none on a Waveshare board, which already has the relays
  ([Power](../Nodos/Potencia/README.en.md#configurable-outputs)).
- **What to look for:** **active-low trigger, with one optocoupler per channel and the JD-VCC jumper.** Contacts rated
  10 A at 250 V: check the housing ([07 · Relays](../aprender/07-reles.en.md)).
- **Avoid:**
  - **modules without the JD-VCC jumper.** Without a way to separate VCC (3.3 V) from JD-VCC (5 V), the ESP32's 3.3 V
    high may not release the relay ([Power PINOUT](../Nodos/Potencia/PINOUT.en.md));
  - **modules without an optocoupler.** You can spot them by a small 4-leg chip next to each input, almost always a
    PC817 or an EL817. Without it there is no JD-VCC jumper, and the input is tied to the 5 V of the coils.
- **Replaced by:** a [contactor](../aprender/16-cargas-grandes-contactor.en.md) or an SSR, for a load that does not fit the relay; with a motor, an AC-3 contactor. A heater, up to 80 % of the relay: on a
  10 A one, up to ~1500 W ([Power](../Nodos/Potencia/README.en.md#configurable-outputs)). With fewer relays, you only wire the
  outputs you use.

## Climate equipment

They go on the Power node's free outputs (CH1-CH4 are for lamps). What each CH does and whether it is NO or NC is chosen in the master when you add the equipment. In Devices, assign each one its equipment and Function; several outputs with the same Function switch on together ([Power](../Nodos/Potencia/README.en.md#configurable-outputs)).

![The Power node relays on the 8DI-8RO, the Relay-6CH and the WROOM devkit with a 4-relay and an 8-relay module: on all three, the lamps go on CH1-CH4](img/salidas-por-placa.en.svg)

A humidifier or a small fan can also go on a WiFi plug, without using an output
([WiFi plugs: Shelly and Tasmota](enchufes-wifi.en.md)).

### Dehumidifier

- **What for:** it lowers the humidity.
- **What to look for:** that it **starts again on its own** when power comes back. If it stays off, the output cannot
  drive it ([PUESTA-EN-MARCHA §1.4](../docs/PUESTA-EN-MARCHA.en.md#paso-1-4)).
- **Compressor minimums:** a compressor does not like starting often; check what your unit's manual asks for.
  Canopilot imposes its own: by default, the output keeps it on 5 min and off 5 min at least, and the master's web
  does not let you lower the off time below 3 min (180 s). If your unit asks for more, raise it in More → Devices, in
  the Power node's **Configure outputs**, in that output's **Configure CH…**: **Minimum off**.
- **Replaced by:** two dehumidifiers on two outputs with the same Function.

### Humidifier

- **What for:** it raises the humidity when it drops.
- **What to look for:** that its current fits the relay.
- **Replaced by:** nothing: it is optional. Without it, humidity control only lowers it.

### Heater

- **What for:** it raises the temperature. As a criterion, use NO (normally open) so it switches off without 5 V.
- **What to look for:** that its current fits the relay and that it has **its own thermostat or thermal cut-off**
  ([Power](../Nodos/Potencia/README.en.md#configurable-outputs)).
- **Replaced by:** a bigger one, with a [contactor](../aprender/16-cargas-grandes-contactor.en.md) or an SSR.

### Exhaust fan

- **What for:** it takes air out of the room.
- **What to look for:** that its current fits the relay.
- **Replaced by:** a bigger one, with an AC-3 contactor, the motor one.

## Air over IR

### IR LED 940 nm and NPN transistor

- **What for:** sending the setpoint to the air conditioner over IR, like a remote control. It has no relays or 220 V.
- **What to look for:** a 940 nm IR LED (its light is not visible), an NPN transistor such as the 2N2222 (TO-92) and ¼ W
  resistors: 100 Ω in series with the LED, 1 kΩ at the base and 10 kΩ between base and emitter. Confirm base, collector
  and emitter on the datasheet of the exact part, not by the flat face
  ([Air node PINOUT](../Nodos/Aire/PINOUT.en.md#ir-led-with-transistor-factory)).
- **Replaced by:** another 940 nm LED, or an NPN with its pins confirmed.

### Outlet sensor, DS18B20 (optional)

- **What for:** measuring the temperature of the air outlet grille.
- **What to look for:** a DS18B20 with a 4.7 kΩ resistor between DATA and 3.3 V, or a module that already has it
  ([Air node PINOUT](../Nodos/Aire/PINOUT.en.md#optional-outlet-sensor-ds18b20)).
- **Replaced by:** nothing needed: it is optional, and the node works without it.

## Lights and DIM

### Lamps

- **What for:** the room's light, on the phase schedule. CH1-CH4, one lamp per channel; on the Waveshare boards,
  CH1 and CH2 from the factory, and CH3 and CH4 are added ([Power](../Nodos/Potencia/README.en.md#configurable-outputs)).
- **What to look for:** better a contactor or an SSR per lamp, switched by its relay; straight on the relay only if the
  inrush current of its drivers fits ([16 · Big loads](../aprender/16-cargas-grandes-contactor.en.md#core-theory)). To set the
  brightness, drivers that accept PWM on their DIM input. With the DIM open, the lamps run at 100 %: the breaker is
  decided by whoever installs it ([What to ask the electrician for](que-pedirle-al-electricista.en.md)).
- **Replaced by:** fewer lamps: from 1 to 4.

### DIM

- **What for:** setting the lamps' brightness from the master, with a ramp.
- **What to look for:** a 2N2222 transistor (TO-92) with a 1 kΩ resistor (base) and a 10 kΩ one (base-emitter)
  ([Power PINOUT › Dimming by PWM](../Nodos/Potencia/PINOUT.en.md#dimming-by-pwm-2n2222)).
- **Replaced by:** a «15 A 400 W» dual MOSFET module (2× D4184). Without the DIM, the lamps only switch on and off.
- **Also:** if your drivers take the DIM through an RJ45 jack, like the ones in the reference installation, a
  PCB-mount female RJ45 jack in the panel: pin 3 (`DIM+`) and pin 5 (`DIM−`) are used
  ([PUESTA §1.7b](../docs/PUESTA-EN-MARCHA.en.md#paso-1-7b)).

## Assembly: breadboard, cables and resistors

### Breadboard and Dupont cables

- **What for:** building and testing the node on the table, without soldering. It does not stay in the room.
- **What to look for:** a regular breadboard and a kit of Dupont cables: which ones, in
  [Tools › On the table](herramientas.en.md#on-the-table-the-first-climate-sensor-no-soldering).
- **Replaced by:** nothing: without it you have to solder from day one.

### Screw terminal shield or perfboard

- **What for:** taking to the room what worked on the table: the board plugs into the shield and each wire is
  screwed down, without soldering ([14 · Joining wires](../aprender/14-unir-cables.en.md)).
- **What to look for:** a screw terminal shield for your devkit, with the same number of pins (38 or 30).
- **Replaced by:** a perfboard, soldering.

### Resistors

- **What for:** two per Climate sensor, so it measures its 5 V rail: 10 kΩ and 10 kΩ, or 15 kΩ and 10 kΩ on the C3
  ([Assembling the Climate sensor](armar-el-clima.en.md#stage-2--the-capacitor-and-the-rail-divider)). On the Power node with a WROOM devkit, one 1 kΩ for the
  door and, with the DIM through a transistor, one more 1 kΩ and one 10 kΩ
  ([Assembling the control panel](armar-el-tablero.en.md)). On the Irrigation node, for each float switch, one 10 kΩ,
  one 1 kΩ and a 100 nF capacitor; on the 8DI-8RO, none ([Assembling the Irrigation node](armar-el-riego.en.md)).
- **What to look for:** ¼ W; the Climate sensor divider ones, 1 %; the capacitor, ceramic (marked 104).
- **Replaced by:** nothing.

### Network cable for the Waveshare Power and Irrigation nodes

- **What for:** optional: it joins the 8DI-8RO (Power or Irrigation node) to the router. With the cable plugged in, its WiFi turns off.
- **What to look for:** a ready-made network cable, as long as you need.
- **Replaced by:** the board's own WiFi, with its antenna ([Power PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)).

## Power supplies

### Central 5 V power supply

![Central 5 V, 5 A supply in the Power node box, a +5 V Wago and a GND Wago, and one cable to each node with 1000 µF; beyond 10 m, a 12 V supply and an LM2596 buck per node](img/alimentacion-5v.en.svg)

- **What for:** it powers all the nodes: the +5 V goes to each one's 5V/VIN pin and the GND to its GND pin. A Climate
  sensor draws ~0.6 A at WiFi peaks, and the Power node's coils ~1 A
  ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-draw), [Power PINOUT](../Nodos/Potencia/PINOUT.en.md)).
  The Power node with a WROOM devkit carries its supply inside the box, with a short cable: at 10 m not even 1 mm² is
  enough for that amp.
- **What to look for:**
  - **5 V and the current of what it powers, oversized a little** to stay safe. The reference installation uses
    a central 5 V, 5 A supply ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply));
  - **that it can be adjusted** to 5.1-5.2 V, as in the reference installation.
- **Avoid:** the supply and the USB connected at the same time to the same node. To flash over USB, unplug the supply
  cable from the node ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- **Replaced by:** for runs longer than 10 m, a central 12 V, 3 A supply and an LM2596 buck (3 A) at each node, the
  near ones too, with a trimmer to set the output. The buck steps the 12 V down to 5 V at the node: even if a few volts
  drop along the cable, the 5V/VIN gets a steady 5 V, and with 0.5 mm² per conductor it reaches about 50 m. Its output
  goes to the 5V/VIN, with the 1000 µF capacitor there, and its input and output share GND
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). **Adjust the buck before connecting the node:** out of the
  box it can put out up to the 12 V of its input, and that burns the ESP32. With 12 V at the input and nothing at the
  output, measure the output with the multimeter and turn the trimmer screw until 5.1-5.2 V (it is usually many turns).

### 5 V phone charger, for a Climate sensor on its own

- **What for:** it powers a Climate sensor over its USB when it runs on its own, instead of the central supply and the
  5 V cable ([Assembling the Climate sensor, stage 6](armar-el-clima.en.md#stage-6--power-in-the-room)).
- **What to look for:** 5 V and 1 A or more, and a USB cable that fits your board: a Climate sensor draws
  ~0.6 A at WiFi peaks ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#power-draw)). Its input is 220 V: plug it
  in outside the humid room and run only the USB cable to the node
  ([Mounting in a humid room](montaje-sala-humeda.en.md)).
- **Avoid:** the charger and the central supply on the same node ([Central 5 V power supply](#central-5-v-power-supply)).
- **Replaced by:** the [central 5 V power supply](#central-5-v-power-supply), if the Climate sensor shares the supply
  with the other nodes.

### 12 or 24 V supply for the Waveshare Power and Irrigation nodes

- **What for:** it powers the Waveshare board of the Power node or the Irrigation node (the 8DI-8RO or the Relay-6CH)
  through its terminal block, which accepts 7 to 36 V. It is separate from the central 5 V supply, which still powers the other nodes
  ([Power PINOUT › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards), [Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#waveshare-boards)).
- **What to look for:** 12 or 24 V and 1 A or more, oversized a little. Its input is 220 V: it goes in the panel's 220 V zone
  and is connected by whoever does that part ([What to ask the electrician for](que-pedirle-al-electricista.en.md)).
- **Also:** if the pump and the CO₂ and irrigation valves are **direct current** (DC) and the **same voltage** as it,
  the same supply powers them and you do not add another. Many irrigation valves are 24 V alternating current (VAC) and
  are not powered from this supply. Add to that 1 A the current on the label of the pump and of each valve that can be
  open at the same time, and oversize a little.
- **Replaced by:** the central 12 V supply, if you use that one (runs over 10 m) and it has 1 A to spare. With the
  WROOM devkit it is not needed: it runs on the central 5 V supply.

### 1000 µF capacitor

- **What for:** it holds up the 5 V rail at each node's input: it goes between VIN and GND
  ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). Mind the polarity: the capacitor's stripe marks the −, which
  goes to GND.
- **What to look for:** electrolytic, 1000 µF and 10 V or more.
- **Replaced by:** one with a higher voltage rating.

### 5 V cable to the nodes

- **What for:** it carries the 5 V from the supply to each node's 5V/VIN, and the supply's GND to its GND.
- **What to look for:** **copper, two-conductor, 0.5 mm² per conductor at least** (for example, 2 × 0.5 mm² zip cord),
  for each node up to 10 m; **1 mm²** for the irrigation node with a devkit ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). A Waveshare board takes no 5 V cable.
- **Replaced by:** another copper two-conductor cable of that gauge, not "CCA" (copper-clad aluminium): it has about
  1.5 times the resistance and falls short.\*

### Lever connectors

- **What for:** joining the supply cables without soldering.
- **What to look for:** Wago type: the 221 series takes 0.14 to 4 mm²
  ([element14](https://my.element14.com/wago/221-412/terminal-block-pluggable-2pos/dp/2534732)).
- **Replaced by:** another of the joins in [14 · Joining wires](../aprender/14-unir-cables.en.md).

## Boxes

### IP65 box for the panel and the irrigation node

- **What for:** it holds the Power node, or the irrigation node, with its 220 V side: low voltage on one side and
  220 V on the other.
- **What to look for:** **closed IP65, with cable glands.** What IP65 means, and that every hole without its cable
  gland takes away the IP: [Mounting in a humid room](montaje-sala-humeda.en.md#the-220-v-box). At the panel's input, a 30 mA RCD;
  the breaker and the fuses are decided by whoever installs it
  ([What to ask the electrician for](que-pedirle-al-electricista.en.md)).
- **Replaced by:** nothing: in a humid room, the 220 V side stays closed.

### Box for the nodes in the room

- **What for:** protecting the node that goes inside the room. The Climate sensor goes in its tube; the Camera, in a box with
  the lens clear.
- **What to look for:** what [Mounting › The nodes in the room](montaje-sala-humeda.en.md#the-nodes-in-the-room)
  says.
- **Replaced by:** whatever you come up with, with what that guide asks for.

## Gas, irrigation and door

### CO₂ solenoid valve

- **What for:** it lets the gas through, on the port you choose in «Puerto de la válvula CO2».
- **What to look for:** **normally closed, spring-return solenoid, NPT thread, not BSP,** at 220 V or direct
  current (DC): the voltage is on its label ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). Check on
  the bench that without power it stays **closed**.
- **If it is DC** (the low-voltage option: no 220 V at the valve):
  - its own supply, at the valve's voltage, that delivers the current on its label and a little more; with a Waveshare,
    the board's, if the valve is at its voltage ([12 or 24 V supply](#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes));
  - a diode in parallel with the coil, with the band (the cathode) on the + side;
  - the relay switches the + of that supply, with a fuse before its COM (recommended), and its datasheet has to allow the valve's
    current in DC ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)).
- **Avoid:** one with a closing capacitor: it needs about 30 s powered to charge it, and the CO₂ pulses are 5 s long
  by default, so a short one leaves it open ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).
- **Replaced by:** nothing that does not meet the above.

### CO₂ cylinder and regulator

- **What for:** the cylinder, with its hand valve, holds the gas; the regulator lowers the pressure to the working one
  ([lesson 15](../aprender/15-garrafa-regulador-caudal.en.md)).
- **What to look for:** a **regulator with a flowmeter (L/min).** What it reads is what the hourly cap is calculated
  from.
- **Replaced by:** nothing: without a flowmeter there is no hourly cap.

### CO₂ hose and clamps

- **What for:** from the regulator to the valve, and from the valve to the room.
- **What to look for:** the one that fits the outlet of the regulator you bought and the barb fitting on the valve (NPT
  thread on one end, barb on the other; check whether your valve's thread is female or male), with clamps.
- **Replaced by:** —

### Independent CO₂ alarm

- **What for:** it cuts the gas even if Canopilot fails: it goes in series with the valve
  ([The CO₂ alarm](alarma-co2.en.md)).
- **What to look for:** a fail-safe contact and the rest of
  [The CO₂ alarm › What it must meet](alarma-co2.en.md#what-it-must-meet).
- **Replaced by:** nothing. It is recommended: without it, its output feeds the valve directly and, if the relay welds shut,
  the gas stays open until you close the cylinder's hand valve.

### Irrigation pump

- **What for:** it irrigates; the irrigation node switches it on at the pump output.
- **What to look for:** that its current fits the relay. A fuse before its relay's COM is recommended. If it is DC, a
  diode in parallel with the coil, with the band (the cathode) on the + side
  ([Irrigation PINOUT › Materials](../Nodos/Riego/PINOUT.en.md#materials)).
- **Replaced by:** a bigger one, with a contactor.

### Irrigation valves

- **What for:** one per zone: they open that zone's water.
- **What to look for:** **that they close on their own without power:** normally closed solenoid, or motorized with
  return ([HARDWARE §3](../docs/HARDWARE.en.md#3-power-supply)). Check the voltage on the label and the thread: NPT
  or BSP. With a Waveshare, the DC ones at the voltage of its supply ([12 or 24 V supply](#12-or-24-v-supply-for-the-waveshare-power-and-irrigation-nodes))
  go with a diode on the coil and, recommended, a fuse before the COM, like the [pump](#irrigation-pump); the 24 VAC ones, with their
  transformer and no diode. The ones with a return capacitor go here, because the node waits for the charge
  ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).
- **Replaced by:** nothing that stays open without power.

### Tank float switches

- **What for:** so it does not irrigate with the nutrient tank empty.
- **What to look for:** **reed floats** with M16 thread, 0.5 A max. Test them with the multimeter before installing
  them ([Irrigation PINOUT](../Nodos/Riego/PINOUT.en.md#nutrient-solution-tank-float-switches)).
- **Replaced by:** nothing: they are optional.

### Door switch

- **What for:** so the Power node knows whether the room's door is open, for rules and alerts.
- **What to look for:** **microwave door switch, NO** (normally open): it closes with the plunger pressed in
  ([Power › The door](../Nodos/Potencia/README.en.md#the-door-microwave-switch)).
- **Replaced by:** an NO reed. An NC one works by ticking «Invertir puerta» (Invert door), but a cut wire then reads
  «closed».

## Camera

### Camera board

- **What for:** a JPEG photo on demand or on a schedule to check on the plant.
- **What to look for:** one of the boards in the [Camera](../Nodos/Camara/README.en.md#board) table. With the
  AI-Thinker, also the ESP32-CAM-MB base for flashing it: it has no USB.
- **Replaced by:** another board, copying a model file with its pins ([Camera](../Nodos/Camara/README.en.md#board)).

## Keep reading

- [08 · Buses: I²C, DHT and UART](../aprender/08-buses.en.md): addresses, and why two identical sensors clash.
- [All guides](README.en.md).

\* Copper network cable (UTP) also works, with all 4 pairs: 4 wires to +5 V and 4 to GND; a single pair is not enough.
It works for every node except irrigation (1 mm²).
