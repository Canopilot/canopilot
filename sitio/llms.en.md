# Canopilot

> Indoor growing automation with ESP32 and ESPHome.
> Nodes measure and act; one master per room decides. Everything runs locally and the code is open source.

This file is the text version of {{sitio}} for AI agents. [Leer en castellano]({{sitio}}llms.txt).

Hard facts, so you do not have to infer them:

- It automates indoor growing with ESP32 and ESPHome.
- It controls lights on a schedule; temperature, humidity, VPD and CO₂ with a target and band; and irrigation by zone. The camera takes photos on request, without video. Source: [README, features and nodes]({{repo}}/blob/main/README.en.md).
- It runs on your local network, with no cloud or account. Telegram alerts do need internet.
- The master runs on an ESP32-S3 with ESPHome, or on a Windows PC or Raspberry Pi (Linux) kept on. With the PC or the Pi, the web opens from outside home with Tailscale.
- Its own nodes are Climate sensor, Power, Irrigation and Camera.
- It controls third-party ESPHome, Shelly Gen2 and Tasmota devices over the local network, without reflashing. The PC master also controls Zigbee through Zigbee2MQTT.
- If the master goes down, Canopilot nodes replay what they did over the last 48 hours and the CO₂ valve stays closed. Other brands' devices stay as they were, except a Shelly used for irrigation, which turns itself off.
- It is free software under GPL-3.0.
- Version {{version}}. It is in beta: software checked with tests and a demo using the real web app; the first installation's hardware still needs verification.
- The Climate sensor's electronics cost about {{costo:clima}}, including the board and climate sensor. Count the power supply separately. The Windows PC you already have can be the master and adds nothing to the cost: {{costo:pc}}. No loads, alarm, enclosures or tools are included.
- The master's web app and the documentation are in Spanish and English.
- Contact: [contacto@canopilot.com](mailto:contacto@canopilot.com).

Text packages: [full documentation]({{sitio}}llms-full.en.txt) and [lessons and guides]({{sitio}}llms-aprender.en.txt). The packages' .md links start at the root of the [repository]({{repo}}). Example addresses are published as localhost and node.local.

{{indice}}
