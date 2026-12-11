[Español](que-no-hace.md) · **English**

# What Canopilot does not do

This comes only from what the repo's docs say; each point carries its source. It tells you, before buying, what you
will not get.

## Safety

- **It is not a safety device.** An ESP32 can hang, a relay can stick, a sensor can get stuck
  ([README](../README.en.md#safety)).
- **It does not replace the independent CO₂ alarm or the circuit breaker.** The alarm is recommended: it is the only
  thing that cuts the valve if the software fails or the relay sticks ([The CO₂ alarm](alarma-co2.en.md)).
  Overcurrent protection is done by the circuit breaker, never by an ESP32 ([SISTEMA §8](../docs/SISTEMA.en.md), [SECURITY](../SECURITY.en.md)).
- **It does not close a CO₂ valve stuck open.** It warns you to shut the cylinder's valve
  ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **It cannot tell a CO₂ sensor that reads low but still moves** from a healthy one ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **It does not cut the gas if the pulses do not raise the CO₂** (empty cylinder, valve closed): it only warns
  ([SISTEMA §5.4](../docs/SISTEMA.en.md)).

## Climate control

- **It controls four variables:** temperature, humidity, VPD and CO₂. Light comes in as a signal for rules and alerts,
  but it is not controlled. Substrate moisture, EC and power do not yet enter as variables
  ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **CO₂ is dosed only with the lights on,** and not while an assigned exhaust fan is running
  ([SISTEMA §5.4](../docs/SISTEMA.en.md)).
- **It does not read the air conditioner's remote:** an IR unit without the Air node (`climate/` or Tasmota IR) keeps
  the last command the master sent; if you use the remote, the master does not know ([SISTEMA](../docs/SISTEMA.en.md)).

## Irrigation

- **It does not measure flow:** only yes/no flow, and the irrigation node's recipe has no flow sensor
  ([SISTEMA §5.6](../docs/SISTEMA.en.md), [PUESTA-EN-MARCHA §4](../docs/PUESTA-EN-MARCHA.en.md)).
- **There is no substrate moisture and no continuous tank level** in v1. The nutrient tank has two floats: low and
  empty ([SISTEMA §5.6](../docs/SISTEMA.en.md)).
- **One zone at a time.** If you ask for another, it waits in a queue ([SISTEMA §5.6](../docs/SISTEMA.en.md)).
- **There is no EC or pH node** in the repo ([Nodes](../Nodos/README.en.md)).

## When the master is missing

- **Third-party devices** (third-party ESPHome, Shelly, Tasmota, Zigbee) **have no backup:** they stay as they were
  ([SISTEMA §4.3 and §5.8](../docs/SISTEMA.en.md)) One exception: the pump and the irrigation valve on a **Shelly** switch themselves off when the time the master sent with the ON runs out.
- **The CO₂ valve is not repeated in backup:** it stays closed until the master comes back
  ([SISTEMA §5.8](../docs/SISTEMA.en.md)).
- **If power returns without network,** the node goes on with the estimated time, behind by however long the outage
  lasted: irrigation follows its profile, the CO₂ stays closed, the rest repeats its average duty until it syncs and
  **the lights stay off until the master returns**. The RTC is an upgrade
  ([SISTEMA §5.8](../docs/SISTEMA.en.md#58-when-the-master-is-missing)).
- **An OTA update or a reboot of the Power node turns the lamps off on purpose,** on the WROOM and on the Waveshare: they
  never restore an ON, and they come back staggered when the master asks for them. The WROOM also has no hot start and
  drops the 12 relays for a few seconds ([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)).

## Network and data

- **It does not use the cloud.** The master reaches the internet only for Telegram ([SISTEMA §5.10](../docs/SISTEMA.en.md)).
  The nodes take the time from the master; if its IP changes, they look for it at `pool.ntp.org`
  ([PUESTA-EN-MARCHA §0](../docs/PUESTA-EN-MARCHA.en.md)).
- **It is not exposed to the internet:** the web interface runs on HTTP. A new installation starts with user `admin`
  and password `canopilot` (change it). From outside you get in through Tailscale, a VPN
  ([Getting in from outside](entrar-desde-afuera.en.md), [README](../README.en.md#safety), [SECURITY](../SECURITY.en.md)).
- **The ESP32 master has no MQTT,** so no Zigbee either: that is only with the PC master
  ([SISTEMA §4.3](../docs/SISTEMA.en.md)).
- **MQTT (the one Zigbee uses) is not encrypted:** the broker has to be on your local network ([ARQUITECTURA](../docs/ARQUITECTURA.en.md)).
- **The alerts, causes and errors the firmware sends are still in Spanish**, even with the master's web interface in
  English ([home page](../sitio/inicio.html)).

## Nodes

- **Climate sensor:**
  - it does not detect sensors while running: you have to reboot;
  - it does not read RS485, I²C multiplexers or analog sensors, and its UART is only for the CO₂ sensor (MH-Z19 or S8);
  - it does not warn if the cooler stops ([Climate sensor](../Nodos/Clima/README.en.md)).
- **BH1750:** gives lux, not PPFD ([Climate sensor PINOUT](../Nodos/Clima/PINOUT.en.md#i²c--all-sensors-at-3v3)).
- **Camera:** one JPEG photo per request. No video or timelapse, and it does not talk to the master on its own: the PC master
  asks it for each photo, on demand or scheduled (the ESP32 master does not have that function)
  ([Camera](../Nodos/Camara/README.en.md)).
- **The Climate sensor's CO₂ is not a people alarm:** the sensor that doses is the same one that sounds the buzzer
  ([Climate sensor](armar-el-clima.en.md)).
- **The Power node does not fit on a C3 SuperMini** ([Power PINOUT › Other boards](../Nodos/Potencia/PINOUT.en.md#other-boards)).

## The project

- **It does not sell hardware,** and it does not compete with Home Assistant, but **it does not integrate with it
  yet**: it is planned ([SISTEMA §4.3](../docs/SISTEMA.en.md#43-third-party-devices)).
- **Only one ESPHome version:** 2026.8.2 ([README](../README.en.md)).

## Keep reading

- [What to buy and what to avoid](que-comprar.en.md).
- [The independent CO₂ alarm](alarma-co2.en.md).
- [All guides](README.en.md).
