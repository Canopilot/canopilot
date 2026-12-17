**Español** · [English](armar-el-aire.en.md)

# Armar el Aire

El Aire manda la consigna al aire acondicionado por IR, como un control remoto. Adentro van:

- un devkit ESP32-WROOM-32;
- un LED IR de 940 nm con un transistor NPN y tres resistencias;
- en la rejilla de salida, si querés medirla, un DS18B20.

No abre el equipo ni toca su placa, y no lleva 220 V ni relés. Todavía no tiene web de banco, y el
IR no confirma si el equipo está prendido. La prueba del LED se hace con el tester.

**Antes de empezar:** [02 · Tensión, corriente y GND común](../aprender/02-tension-corriente-gnd.md),
[03 · 5 V y 3,3 V](../aprender/03-5v-y-3v3.md), [04 · Multímetro](../aprender/04-multimetro.md) y
[05 · Soldar](../aprender/05-soldar.md). Si va el sensor de salida, [08 · Buses: I²C, DHT y UART](../aprender/08-buses.md). Y el master andando ([Instalar Canopilot](instalar.md)): la prueba de la etapa 1 se mira ahí.

## 1. Lista de materiales

- Devkit ESP32 con cable USB y fuente USB de 5 V (el LED toma esos 5 V del pin **VIN** del devkit; en algunas placas dice **5V**).
- LED IR de 940 nm.
- Transistor NPN, por ejemplo 2N2222.
- Resistencias de ¼ W: 100 Ω, 1 kΩ y 10 kΩ.
- Cables y aislación.
- Si va el sensor de salida: un DS18B20 y una resistencia de 4,7 kΩ (o un módulo que ya la traiga).
- En lugar del devkit puede ir una ESP32-C3 SuperMini, con la receta `aire-c3.yaml`, sin probar todavía en una
  placa: se graba igual que el devkit, eligiendo esa placa, y el IR y el DS18B20 cambian de pin
  ([PINOUT › ESP32-C3 SuperMini](../Nodos/Aire/PINOUT.md#esp32-c3-supermini)).

Detalle en el [README del Aire › Armado](../Nodos/Aire/README.md#armado). Las herramientas, en [Herramientas mínimas](herramientas.md).

## 2. Dónde apuntar el LED (no hay tubo)

El Aire no lleva tubo: el LED va afuera del equipo, apuntado a su receptor IR.

- Empezá a **1-3 cm** de la ventana del receptor, apuntá el LED hacia ella y fijalo sin tapar las ventilaciones.
- Aislá las conexiones del LED y del transistor. Ningún cable entra al split, ni al interior ni a su masa.
- La orientación del LED y las patas del transistor se confirman con la hoja de datos, no por la forma:
  [PINOUT del Aire](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica).

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente**
([qué hacer](../aprender/14-unir-cables.md#si-una-prueba-no-da)). Primero armalo con Dupont sobre la protoboard; para
dejarlo fijo, en placa perforada o en un shield de borneras
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)). El devkit va por USB, y
el LED toma sus 5 V de ese mismo USB por el pin **VIN** (o **5V**), nunca de 3V3 ni de un GPIO. Los sensores se conectan con el nodo apagado: el DS18B20
se detecta sólo al arrancar.

![Esquema del Aire: VIN con 100 Ω al LED IR y el LED al colector de un NPN; GPIO25 con 1 kΩ a la base y 10 kΩ a masa; el DS18B20 opcional en GPIO26 con 4,7 kΩ a 3V3](../Nodos/Aire/diagramas/esquema.png)

### Etapa 1 · El devkit solo, grabado

- **Qué se hace:** grabá el Aire con el devkit solo, sin LED, sin transistor y sin sensor
  (como en [Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador), pero en la tarjeta **Aire**; sin navegador, o para cambiar la receta,
  [con ESPHome](instalar.md#sin-navegador-grabar-con-esphome)).
- **Prueba:** en el master, **Más → Equipos** muestra `cp-aire` como **Nuevo**, con su IP. Abrí `http://<IP>/` en
  el celular: se ve la página del nodo, con **Prender**, **Apagar** y **Buscar**.

### Etapa 2 · LED y transistor

- **Qué se hace:** con el nodo apagado, armá el circuito de
  [PINOUT › LED IR con transistor](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica): VIN (5 V del USB) → 100 Ω → ánodo del
  LED; cátodo → colector; emisor → GND; GPIO25 → 1 kΩ → base; 10 kΩ entre base y emisor.
- **Prueba:** con el nodo encendido y en reposo, sin consigna enviándose, medí en DC con el tester los dos extremos de la
  resistencia de 100 Ω. Debe leer cerca de **0 V**, porque el transistor no conduce. Si lee varios voltios, el transistor
  está conduciendo: apagá y revisá el transistor y su orientación.
- **Prueba de que el LED emite:** apuntá el LED a la cámara del celular, no al aire, y en `http://<IP>/` tocá
  **Buscar**. Manda un protocolo cada 8 s: cada 8 s se ve un destello violeta o blanco (algunas cámaras traseras
  filtran el IR: probá con la frontal). Con dos o tres destellos alcanza: tocá **Cancelar** (si no, sigue unos 11 min). Si no se ve nada, apagá y revisá, en este orden: el LED invertido, las patas
  del transistor y GPIO25.

### Etapa 3 · El DS18B20 (opcional)

- **Qué se hace:** con el nodo apagado, VDD a 3,3 V, GND a GND, DATA a GPIO26 y 4,7 kΩ entre DATA y 3,3 V, o un
  módulo que ya la traiga. Qué pata es cada una, según la hoja de tu sonda: el color de los cables no es garantía. Va en la rejilla ([README › Sensor opcional](../Nodos/Aire/README.md#sensor-opcional-de-salida)). Sin él, el nodo
  funciona igual.
- **Prueba:** con el nodo arrancado, en `http://<IP>/` el sensor «Salida del aire» muestra la temperatura y se
  actualiza cada 30 s. Sacá el cable de DATA y reiniciá: queda sin dato.

## 4. Fotos de control

Una carpeta por Aire, con las fotos nombradas por etapa (por ejemplo `E2-led-100ohm.jpg`). Sirven para revisar después lo
que el equipo y la rejilla tapan.

| Etapa | Qué fotografiar |
|---|---|
| 1 | La tarjeta **Nuevo** del Aire en Más → Equipos, donde se lea la IP. |
| 2 | El LED con sus patas identificadas, y las resistencias de 100 Ω, 1 kΩ y 10 kΩ, con su valor legible. |
| 3 | El DS18B20 con la pata 1 marcada, y las conexiones de DATA y 3,3 V, si va. |

## Seguí en

- [¿Cómo controlo el aire acondicionado de mi sala?](recorrido-aire.md): el alta en el master, el protocolo y los modos.
- [Qué comprar: Aire por IR](que-comprar.md#aire-por-ir).
- [Todas las guías](README.md).
