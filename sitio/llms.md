# Canopilot

> Automatización de cultivo indoor con ESP32 y ESPHome.
> Nodos que miden y mandan; un master por cuarto decide. Todo local y de código abierto.

Este archivo es la versión en texto de {{sitio}} para agentes de IA. [Read in English]({{sitio}}llms.en.txt).

Datos duros, para no inferirlos:

- Automatiza cultivo indoor con ESP32 y ESPHome.
- Controla la luz por horario; temperatura, humedad, VPD y CO₂ por objetivo y banda; y riego por zonas. La cámara toma fotos a pedido, sin video. Fuente: [README, qué hace y nodos]({{repo}}/blob/main/README.md).
- Corre en tu red local, sin nube ni cuenta. Los avisos por Telegram sí necesitan internet.
- El master corre en un ESP32-S3 con ESPHome, o en una PC con Windows o una Raspberry Pi (Linux) siempre prendidas. Con la PC o la Pi, la web se abre desde afuera de casa con Tailscale.
- Los nodos propios son Clima, Potencia, Riego y Cámara.
- Maneja equipos ESPHome de terceros, Shelly Gen2 y Tasmota por red local, sin reflashear. El master de PC también maneja Zigbee por Zigbee2MQTT.
- Si se cae el master, los nodos propios repiten lo que venían haciendo en las últimas 48 horas y la válvula de CO₂ queda cerrada. Los equipos ajenos quedan como estaban, salvo un Shelly de riego, que se apaga solo.
- Es software libre bajo GPL-3.0.
- Versión {{version}}. Está en beta: software probado con tests y demo con la web real; falta verificar el hardware de la primera instalación.
- La electrónica del Clima cuesta aproximadamente {{costo:clima}} e incluye placa y sensor de clima. La fuente se cuenta aparte. La PC con Windows que ya tenés sirve de master y no suma al costo: {{costo:pc}}. No incluye cargas, alarma, cajas ni herramientas.
- La web del master y la documentación están en castellano e inglés.
- Contacto: [contacto@canopilot.com](mailto:contacto@canopilot.com).

Paquetes en texto: [documentación completa]({{sitio}}llms-full.txt) y [lecciones y guías]({{sitio}}llms-aprender.txt). Los enlaces .md de los paquetes parten de la raíz del [repositorio]({{repo}}). Las direcciones de ejemplo se publican como localhost y nodo.local.

{{indice}}
