[Español](glosario.md) · **English**

# Glossary

The technical words in the lessons and the guides, one line each. The link goes to where it is explained well.

- **3V3:** 3.3 V. It is also the name of the devkit pin that delivers those 3.3 V. → [03](03-5v-y-3v3.en.md)
- **ADC:** the part of the ESP32 that measures a voltage on a pin. Good for seeing trends, not for measuring finely. → [02](02-tension-corriente-gnd.en.md)
- **Independent CO₂ alarm:** a separate device, with its own sensor, that shuts the valve without going through Canopilot. With CO₂ injection and people entering the room, it is recommended. → [The independent CO₂ alarm](../guias/alarma-co2.en.md)
- **Self-calibration (ASC or ABC):** automatic correction of a CO₂ sensor that assumes it sees outside air every so often. In a grow room it runs it, so the node turns it off. → [11](11-sensores.en.md)
- **Bench:** the tests on the table, before installing. → [Commissioning §1](../docs/PUESTA-EN-MARCHA.en.md#1-power-node-bench-no-loads)
- **Coil:** the electromagnet that moves a relay's contact. → [07](07-reles.en.md)
- **BOOT:** the devkit button you press so that it starts in download mode and can be flashed. → [10](10-grabar-y-logs.en.md)
- **BSS138:** module that passes a signal from 5 V to 3.3 V and back. The DHT sensors use it. → [03](03-5v-y-3v3.en.md)
- **Buck:** small regulator that, in each node, steps 12 V down to 5 V. It is for cable runs longer than 10 m. → [02](02-tension-corriente-gnd.en.md)
- **Test screwdriver:** a screwdriver with a little light that comes on when you touch the phase. → [00](00-seguridad.en.md)
- **Capacitor:** stores charge. The 1000 µF one covers the consumption peaks. If the drawing has a +, it has polarity: installed the wrong way, it overheats. → [01](01-leer-un-esquema.en.md)
- **COM, NO and NC:** the three terminals of a relay contact: common, normally open and normally closed. → [07](07-reles.en.md)
- **Contactor:** a big relay, for heavy loads: the module's relay switches on its coil and its contacts carry the load's
  current. → [16](16-cargas-grandes-contactor.en.md)
- **Continuity:** the multimeter mode that beeps if two points are connected. → [04](04-multimetro.en.md)
- **Current (A, amperes):** what flows through a wire. The load draws it. → [02](02-tension-corriente-gnd.en.md)
- **Add a device:** register a node in the master's web app (Devices), with its name and the Function of each output. → [Commissioning §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices)
- **Devkit:** the ESP32 board with USB, regulator and pins. → [01](01-leer-un-esquema.en.md)
- **DHCP:** what the router does to give a free IP to each device that connects. → [09](09-redes-en-casa.en.md)
- **DHT:** temperature and humidity sensor that runs at 5 V, with a single data wire. → [08](08-buses.en.md)
- **Residual-current device:** the protection that trips when current leaks to ground, for example through your body. It protects people. → [00](00-seguridad.en.md)
- **DIM:** the wire that lowers the lamps' intensity. → [HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)
- **Voltage divider:** two resistors in series that leave part of the voltage in the middle. → [02](02-tension-corriente-gnd.en.md)
- **Dupont:** a wire with connectors on the ends, for joining pins without soldering. They are sold ready-made. → [Tools](../guias/herramientas.en.md)
- **Solenoid valve:** a valve that a coil opens or closes. Canopilot's must close by themselves with no voltage. The CO₂ one
  goes on CH7 by default (on the Relay-6CH, CH6); in irrigation, one per zone. → [15](15-garrafa-regulador-caudal.en.md)
- **ESP32:** the WiFi chip that is the brain of each node. → [03](03-5v-y-3v3.en.md)
- **ESPHome:** the program used to build and flash the nodes' firmware. → [10](10-grabar-y-logs.en.md)
- **Fail-safe:** if something gets cut or switched off, everything stays on the side that does no harm. → [06](06-gpio-pull-ups.en.md)
- **Phase (of the grow):** each step of the grow, with its light schedule and its targets. They are set in More → Crop →
  Phases. → [How do I run the lights?](../guias/recorrido-luces.en.md)
- **Phase and neutral:** the two 220 V wires. The phase carries voltage; the neutral is the return. → [00](00-seguridad.en.md)
- **Firmware:** the program that runs inside the ESP32. → [10](10-grabar-y-logs.en.md)
- **Float switch:** a switch that floats in a tank and closes or opens a contact depending on the water level. Irrigation reads
  two: BAJO, which warns, and CORTE, which locks the pump. → [Irrigation › Float switches](../Nodos/Riego/README.en.md#nutrient-solution-tank-float-switches)
- **Flux:** what the solder has inside it to make it wet the metal. → [05](05-soldar.en.md)
- **GND (ground):** the common negative. Voltages are measured against GND. → [02](02-tension-corriente-gnd.en.md)
- **GPIO:** each ESP32 pin the program uses as an input or an output. → [06](06-gpio-pull-ups.en.md)
- **Flash:** copy the firmware to the ESP32, over USB the first time and over WiFi after that. → [10](10-grabar-y-logs.en.md)
- **RH (relative humidity):** how much water the air holds, compared with the maximum it can hold at that temperature. → [11](11-sensores.en.md)
- **I²C:** a two-wire bus, SDA (data) and SCL (clock), with several sensors attached. Each one answers to its address, such as `0x44`. → [08](08-buses.en.md)
- **IP:** a device's address on the network: four numbers from 0 to 255 separated by dots. → [09](09-redes-en-casa.en.md)
- **JD-VCC:** the relay module pin that powers the coils, separate from VCC. → [07](07-reles.en.md)
- **Log:** what the firmware reports while it runs. → [10](10-grabar-y-logs.en.md)
- **Lux:** how much light the human eye sees. The BH1750 measures it, and it is not the light the plant uses. → [11](11-sensores.en.md)
- **MAC:** the unique number of each device's network card. An IP is reserved with it. → [09](09-redes-en-casa.en.md)
- **Master:** the PC, the Raspberry Pi or the ESP32-S3 that decides for the room: it gathers the data and sends it to the nodes. → [README](../README.en.md#how-it-is-built)
- **Relay module:** a board with several relays, each with its own IN input. → [07](07-reles.en.md)
- **Multimeter (tester):** the device that measures voltage, continuity and resistance. → [04](04-multimetro.en.md)
- **Node:** each ESP32 with its job: Climate sensor, Power, Irrigation, Air conditioner or Camera. → [README](../README.en.md#how-it-is-built)
- **Leaf offset:** how many degrees the leaf is from the air (negative = colder). It comes at 0, which is the air VPD, and it only applies with the lights on. It is measured with an infrared thermometer, which is optional. → [11](11-sensores.en.md)
- **OTA:** flashing a node over WiFi, without a cable. → [10](10-grabar-y-logs.en.md)
- **Perfboard (perforated board):** a board with holes and a copper pad on each one, for soldering components. → [05](05-soldar.en.md)
- **PPFD:** the light the plant uses to grow. Lux does not measure it. → [11](11-sensores.en.md)
- **ppm:** parts per million. It is how much CO₂ there is in the air: outside, about 430 today; the sensors calibrate it as
  400. → [11](11-sensores.en.md)
- **Cable gland:** the piece that seals the hole where a cable enters a box. → [Mounting in a humid room](../guias/montaje-sala-humeda.en.md)
- **Serial port (COM):** the USB connection between the PC and the board. → [10](10-grabar-y-logs.en.md)
- **Pull-up and pull-down:** a resistor that holds an input high or low when nothing is driving it. → [06](06-gpio-pull-ups.en.md)
- **PWM:** a signal that switches on and off very fast: how long it is on in each cycle sets the intensity. The lamps' DIM
  uses it. → [HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)
- **Recipe:** the configuration file of each node, ready to flash. → [README](../README.en.md#how-it-is-built)
- **Regulator (gas cylinder):** drops the cylinder's gas pressure to working pressure and has the flow meter (L/min). →
  [15](15-garrafa-regulador-caudal.en.md)
- **Regulator (devkit):** the devkit component that steps 5 V down to 3.3 V. It needs about 4.3 V at the input. → [03](03-5v-y-3v3.en.md)
- **Relay:** a switch moved by an electromagnet, the coil. The ESP32 switches it on with very little current. → [07](07-reles.en.md)
- **IP reservation:** asking the router to always give the same address to a device, so the master's web address does not
  change. → [09](09-redes-en-casa.en.md)
- **Resistance (Ω, ohms):** how much something opposes the flow of current. Ohm's law: V = I × R. → [02](02-tension-corriente-gnd.en.md)
- **Silkscreen:** the letters printed on the board. They override any drawing. → [01](01-leer-un-esquema.en.md)
- **Terminal-block shield:** a board where the devkit plugs in, with one screw terminal per pin: no soldering. →
  [14](14-unir-cables.en.md)
- **Cold solder joint:** a joint that did not wet well. It sometimes works and sometimes does not. → [05](05-soldar.en.md)
- **Control panel:** in the guides, the Power node's box, with the relays and the power supply. The one in the house, with the circuit breakers and the residual-current device, is named in full: house electrical panel. → [Building the control panel](../guias/armar-el-tablero.en.md)
- **Voltage (V, volts):** the difference between two points. “5 V” means 5 V against GND. → [02](02-tension-corriente-gnd.en.md)
- **Circuit breaker (thermomagnetic):** the switch in the house electrical panel that trips if a wire overloads. It protects the wires, not you. → [00](00-seguridad.en.md)
- **Transistor:** an electronic switch: a small signal from the ESP32 controls a larger current. The relay modules and the
  buzzer module have their own. → [03](03-5v-y-3v3.en.md)
- **UART:** two crossed wires, the TX of one to the RX of the other. The MH-Z19 uses it. → [08](08-buses.en.md)
- **UTP (network cable):** the internet cable, with 4 twisted pairs.
- **VIN:** the pin where the 5 V enter the devkit. → [02](02-tension-corriente-gnd.en.md)
- **VPD:** how much the air “dries out” the plant. The master calculates it from the temperature and humidity at the same point. → [SISTEMA §5.4](../docs/SISTEMA.en.md)
- **Wago:** the lever connector for joining wires without soldering: lift the lever, push the stripped wire in and lower it.
  → [14](14-unir-cables.en.md)
