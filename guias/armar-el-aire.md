**Español** · [English](armar-el-aire.en.md)

# Armar el Aire

El Aire manda la consigna al aire acondicionado por IR, como un control remoto. Adentro van:

- un devkit ESP32 WROOM-32;
- un LED IR de 940 nm con un transistor NPN y tres resistencias;
- en la rejilla de salida, si querés medirla, un DS18B20.

No abre el equipo ni toca su placa, y no lleva 220 V ni relés. Todavía no tiene web de banco ni diagramas, y el
IR no confirma si el equipo está prendido. La prueba del LED se hace con el tester.

**Antes de empezar:** [02 · Tensión, corriente y GND](../aprender/02-tension-corriente-gnd.md),
[03 · 5 V y 3,3 V](../aprender/03-5v-y-3v3.md), [04 · Multímetro](../aprender/04-multimetro.md) y
[05 · Soldar](../aprender/05-soldar.md).

## 1. Lista de materiales

- Devkit ESP32 con cable USB y fuente USB de 5 V (el LED toma su 5 V de ahí).
- LED IR de 940 nm.
- Transistor NPN, por ejemplo 2N2222.
- Resistencias de ¼ W: 100 Ω, 1 kΩ y 10 kΩ.
- Cables y aislación.
- Si va el sensor de salida: un DS18B20 y una resistencia de 4,7 kΩ (o un módulo que ya la traiga).

Detalle en el [README del Aire › Armado](../Nodos/Aire/README.md#armado). Las herramientas, en [Herramientas](herramientas.md).

## 2. Dónde apuntar el LED (no hay tubo)

El Aire no lleva tubo: el LED va afuera del equipo, apuntado a su receptor IR.

- Empezá a **1–3 cm** de la ventana del receptor, apuntá el LED hacia ella y fijalo sin tapar las ventilaciones.
- Aislá las conexiones del LED y del transistor. Ningún cable entra al split, ni al interior ni a su masa.
- La orientación del LED y las patas del transistor se confirman con la hoja de datos, no por la forma:
  [PINOUT del Aire](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica).

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** El devkit va por USB, y el LED toma
sus 5 V de ese mismo 5 V USB, nunca de un GPIO. Los sensores se conectan con el nodo apagado: el DS18B20 se detecta sólo
al arrancar.

**Banco y definitivo:** primero armá el LED, el transistor y las resistencias con Dupont sobre la protoboard, y pasá
las pruebas. Para dejarlo fijo, soldado en placa perforada o en un shield de borneras. Pasalo pin por pin, de a uno,
con el esquema al lado, y repetí la prueba de la etapa
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)).

**Si una prueba no da:** apagá y desenchufá, revisá la polaridad y cada cable contra el PINOUT, probá otro cable USB
y, si sigue sin dar, abrí un issue con la foto de esa etapa ([CONTRIBUTING](../CONTRIBUTING.md)).

### Etapa 1 · El devkit solo, grabado

- **Qué se hace:** en [canopilot.com](https://canopilot.com), tarjeta del Aire, **Grabar**. Enchufá el devkit solo,
  sin LED, sin transistor y sin sensor, tocá **Conectar**, elegí su puerto e **Install**; al final le pasás la WiFi
  ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Sin navegador, o para cambiar la receta:
  [con ESPHome](instalar.md#sin-navegador-grabar-con-esphome).
- **Prueba:** en el master, **Más → Equipos** muestra `cp-aire-…` como **Nuevo**, con su IP. Abrí `http://<IP>/` en
  el celular: se ve la página del nodo, con **Prender**, **Apagar** y **Buscar**.

### Etapa 2 · LED y transistor

- **Qué se hace:** con el nodo apagado, armá el circuito de
  [PINOUT › LED IR con transistor](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica): 5 V USB → 100 Ω → ánodo del
  LED; cátodo → colector; emisor → GND; GPIO25 → 1 kΩ → base; 10 kΩ entre base y emisor.
- **Prueba:** con el nodo encendido y en reposo, sin consigna enviándose, medí en DC con el tester los dos extremos de la
  resistencia de 100 Ω. Debe leer cerca de **0 V**, porque el transistor no conduce. Si lee varios voltios, el transistor
  está conduciendo: apagá y revisá el transistor y su orientación.
- **Prueba de que el LED emite:** en `http://<IP>/` tocá **Buscar** mientras mirás el LED con la cámara del celular:
  en la mayoría se ve una luz violeta o blanca que parpadea (algunas cámaras traseras filtran el IR: probá con la
  frontal). Después tocá **Cancelar**. Si no se ve nada, apagá y revisá, en este orden: el LED invertido, las patas
  del transistor y GPIO25.

### Etapa 3 · El DS18B20 (opcional)

- **Qué se hace:** con el nodo apagado, VDD a 3,3 V, GND a GND, DATA a GPIO26 y 4,7 kΩ entre DATA y 3,3 V, o un
  módulo que ya la traiga. Qué pata es cada una, según la hoja de tu sonda: el color de los cables no es garantía. Va en la rejilla ([README › Sensor opcional](../Nodos/Aire/README.md#sensor-opcional-de-salida)). Sin él, el nodo
  funciona igual.
- **Prueba:** con el nodo arrancado, en `http://<IP>/` el sensor **Salida del aire** muestra la temperatura y se
  actualiza cada 30 s. Sacá el cable de DATA y reiniciá: queda sin dato.

### Etapa 4 · Alta en Canopilot y protocolo

- **Qué se hace:** seguí [README › Alta en Canopilot](../Nodos/Aire/README.md#alta-en-canopilot) para confirmar el nodo,
  asignar el rol Aire y elegir el tipo de equipo (frío, o frío y calor). Después
  [README › Protocolo](../Nodos/Aire/README.md#protocolo), en **Más → Cultivo → Aire**: en **Lo sé**, elegí el
  protocolo si lo conocés; si no, en **Buscar**, con el LED apuntado, tocá **Empezar la búsqueda** y **¡Ese!** cuando
  responda el equipo. Tildá **El aire respondió a la prueba** sólo cuando lo viste responder, y **Aplicar cambios**.
- **Prueba:** el equipo prende y apaga con las pruebas del master, y lo confirmás en su display y en la temperatura, no con
  un pitido. Respetá las pausas del compresor que indique el fabricante.

## 4. Fotos de control

Una carpeta por Aire, con las fotos nombradas por etapa (por ejemplo `E2-led-100ohm.jpg`). Sirven para revisar después lo
que el equipo y la rejilla tapan.

| Etapa | Qué fotografiar |
|---|---|
| 1 | La tarjeta **Nuevo** del Aire en Más → Equipos, donde se lea la IP. |
| 2 | El LED con sus patas identificadas, y las resistencias de 100 Ω, 1 kΩ y 10 kΩ, con su valor legible. |
| 3 | El DS18B20 con la pata 1 marcada, y las conexiones de DATA y 3,3 V, si va. |
| 4 | La página Aire del master, con el equipo confirmado y el tipo elegido. |

## Seguí en

- [README del Aire](../Nodos/Aire/README.md) y [PINOUT del Aire](../Nodos/Aire/PINOUT.md).
- [Qué comprar: Aire por IR](que-comprar.md#aire-por-ir).
- [Herramientas](herramientas.md).
- [Todas las guías](README.md).
