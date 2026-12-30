**Español** · [English](que-no-hace.en.md)

# Qué no hace Canopilot

Sale sólo de lo que dicen las docs del repo; cada punto lleva su fuente. Sirve para saber, antes de
comprar, qué no vas a tener.

## Seguridad

- **No es un dispositivo de seguridad.** Un ESP32 se cuelga, un relé se pega, un sensor se traba
  ([Portada](https://canopilot.com/#seguridad)).
- **No reemplaza la alarma de CO₂ independiente ni la térmica.** La alarma es recomendada: es lo único que corta la
  válvula si falla el software o se pega el relé ([La alarma de CO₂ independiente](alarma-co2.md)). El corte por sobrecorriente lo
  hace la térmica, nunca un ESP32 ([SISTEMA §8](../docs/SISTEMA.md), [SECURITY](../SECURITY.md)).
- **No cierra una válvula de CO₂ trabada abierta.** Avisa que cierres la llave de la garrafa
  ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **No distingue un sensor de CO₂ que lee de menos, pero se mueve,** de uno sano ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **No corta el gas si los pulsos no suben el CO₂** (garrafa vacía, llave cerrada): sólo avisa
  ([SISTEMA §5.4](../docs/SISTEMA.md)).

## Control de clima

- **Controla cuatro variables:** temperatura, humedad, VPD y CO₂. La luz llega como señal para reglas y avisos, pero
  no se controla. La humedad de sustrato, la EC o la potencia todavía no entran como variable
  ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **El CO₂ se dosifica sólo con luces prendidas,** salvo que tildes «Inyectar también de noche», y no mientras corre un extractor asignado
  ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **No lee el control remoto del aire, tampoco con el nodo Aire:** el nodo sólo transmite IR, no tiene receptor. Si
  tocás el aire con el control, el master no se entera y el equipo queda con lo que le mandaste
  ([Nodo Aire](../Nodos/Aire/README.md), [SISTEMA](../docs/SISTEMA.md)).

## Riego

- **No mide caudal:** sólo flujo sí/no, y la receta del nodo de Riego no trae sensor de flujo
  ([SISTEMA §5.6](../docs/SISTEMA.md), [PUESTA-EN-MARCHA §4](../docs/PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).
- **No hay humedad de sustrato ni nivel continuo de tanque** en v1. El tanque de solución tiene dos flotantes: bajo y
  vacío ([SISTEMA §5.6](../docs/SISTEMA.md)).
- **Una zona por vez.** Si pedís otra, queda en cola ([SISTEMA §5.6](../docs/SISTEMA.md)).
- **No hay nodo de EC ni de pH** en el repo ([Nodos](../Nodos/README.md)).

## Cuando falta el master

- **Los equipos ajenos** (ESPHome de terceros, Shelly, Tasmota, Zigbee) **no tienen respaldo:** quedan como estaban
  ([SISTEMA §4.3 y §5.8](../docs/SISTEMA.md)). Una excepción: la bomba y la válvula de riego en un **Shelly** o un
  **Tasmota** se apagan solas al vencer el tope que el master les mandó con el ON
  ([Enchufes WiFi](enchufes-wifi.md#3-qué-pasa-si-se-cae-el-master-o-la-wifi)).
- **Los nodos Canopilot no repiten las luces ni el CO₂:** qué hace cada uno y qué pasa si vuelve la tensión sin red,
  en [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa). El RTC es un upgrade
  ([SISTEMA §5.8](../docs/SISTEMA.md#58-cuando-falta-el-master)).
- **Un OTA o un reinicio de la Potencia apagan las lámparas a propósito,** en el devkit ESP32-WROOM-32 y en la Waveshare: nunca
  restauran un ON, y vuelven escalonadas cuando el master las pide. La WROOM, además, no tiene arranque en caliente y
  suelta los 12 relés unos segundos ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)).

## Red y datos

- **No usa la nube.** El master sale a internet sólo para Telegram, la hora y, si lo configurás, el aviso de healthchecks.io ([SISTEMA §5.10](../docs/SISTEMA.md)). Un nodo
  grabado desde el sitio consulta canopilot.com cada 12 h para ver si hay otra versión: el sitio ve tu IP pública y
  qué nodo es. Los nodos
  toman la hora del master; si su IP cambia, la buscan en `pool.ntp.org`
  ([PUESTA-EN-MARCHA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).
- **No se abre a internet:** la web va por HTTP. Una instalación nueva arranca con usuario `admin` y contraseña
  `canopilot` (cambiala). Desde afuera se entra por Tailscale, una VPN ([Entrar desde afuera de casa](entrar-desde-afuera.md),
  [README](../README.md#seguridad), [SECURITY](../SECURITY.md)).
- **El master ESP32 no tiene MQTT,** así que tampoco Zigbee: eso es sólo con el master de PC
  ([SISTEMA §4.3](../docs/SISTEMA.md)).
- **El MQTT (el de Zigbee) no va cifrado:** el broker tiene que estar en tu red local ([ARQUITECTURA](../docs/ARQUITECTURA.md)).
- **Los avisos, las causas y los errores que manda el firmware siguen en castellano**, aunque la web del master esté en
  inglés ([portada](../sitio/inicio.html)).

## Nodos

- **Clima:**
  - no detecta sensores en caliente: para agregar o cambiar uno, el nodo va apagado;
  - no lee RS485, multiplexores I²C ni sensores analógicos, y su UART es sólo para el sensor de CO₂ (MH-Z19 o S8);
  - no avisa si el cooler se para ([Nodo Clima](../Nodos/Clima/README.md)).
- **BH1750:** da lux, no PPFD ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- **Cámara:** una foto JPEG por pedido. Sin video ni timelapse, y no le habla al master por su cuenta: es el master de PC
  el que le pide cada foto, a pedido o programada (el master ESP32 no tiene esa función)
  ([Nodo Cámara](../Nodos/Camara/README.md)).
- **El sensor de CO₂ del Clima no es la alarma de personas:** el sensor que dosifica es el mismo con el que suena el buzzer
  ([Clima](armar-el-clima.md)).
- **La Potencia no entra en un C3 SuperMini** ([PINOUT de Potencia › Otras placas](../Nodos/Potencia/PINOUT.md#otras-placas)).

## El proyecto

- **No vende hardware,** y no compite con Home Assistant, pero **todavía no se integra con él**: está planeado
  ([SISTEMA §4.3](../docs/SISTEMA.md#43-equipos-ajenos)).
- **Una sola versión de ESPHome:** 2026.11.3 ([README](../README.md)).

## Seguí en

- [Qué comprar y qué evitar](que-comprar.md).
- [La alarma de CO₂ independiente](alarma-co2.md).
- [Todas las guías](README.md).
