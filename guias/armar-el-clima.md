**Español** · [English](armar-el-clima.en.md)

# Armar el Clima

El Clima mide el clima a la altura de las plantas. Adentro van:

- un devkit ESP32 WROOM-32;
- los sensores que consigas, del catálogo: no hay combinación mínima;
- el divisor del riel de 5 V;
- en la instalación de referencia, un tubo aspirado por un cooler.

No lleva relés ni 220 V: sólo mide. Los tres Clima usan el mismo firmware, así que esta guía se repite igual por cada
uno. La prueba de banco ya está en [PRUEBAS › Primera prueba con una placa](../Nodos/Clima/PRUEBAS.md): acá se
ordena el trabajo y se manda ahí.

**Antes de empezar:** [02 · Tensión, corriente y GND](../aprender/02-tension-corriente-gnd.md),
[03 · 5 V y 3,3 V](../aprender/03-5v-y-3v3.md), [05 · Soldar](../aprender/05-soldar.md) y
[08 · Buses](../aprender/08-buses.md).

## 1. Lista de materiales

Están en el [PINOUT › Materiales](../Nodos/Clima/PINOUT.md#materiales), que viaja con la carpeta del nodo. Las
herramientas, en [Herramientas](herramientas.md).

## 2. El tubo

![El tubo aspirado: SHT abajo, ESP32, cooler arriba como tapa y BH1750 afuera](img/clima-tubo.svg)

Es el armado de la instalación de referencia: cada uno es libre de inventar el suyo, siempre que el sensor quede
primero en el camino del aire y el calor del ESP32 después. El orden, las medidas y el porqué:
[PINOUT › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado). **Medí el devkit antes de cortar:** con Dupont
entra justo. Dónde va el tubo en el cuarto: [Dónde va cada sensor](donde-va-cada-sensor.md#clima-clima).

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** Hasta la etapa 6, el devkit va
por USB, sin la fuente central: USB y fuente nunca a la vez ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Los
sensores se conectan siempre con el nodo apagado: el I²C se detecta sólo al arrancar.

### Etapa 1 · El devkit solo, grabado

- **Qué se hace:** grabar `clima.yaml` por USB, con **BOOT apretado** mientras conecta
  ([README › Grabar](../Nodos/Clima/README.md#grabar)). Sin nada conectado.
- **Prueba:** la web del nodo responde y no muestra sensores de temperatura, humedad ni luz que no existen
  ([PRUEBAS](../Nodos/Clima/PRUEBAS.md), paso 2).

### Etapa 2 · El capacitor y el divisor del riel

- **Qué se hace** ([PINOUT › Alimentación](../Nodos/Clima/PINOUT.md#alimentación)):
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad;
  - una de 10 kΩ de VIN a GPIO35 y otra de GPIO35 a GND. Nunca GPIO35 directo al riel.
- **Prueba:** con el nodo por USB, `Riel 5V` en la web del nodo da un valor parecido al del multímetro entre VIN y GND.
  Parecido, no igual: la medida que vale es la del multímetro ([02](../aprender/02-tension-corriente-gnd.md)).

### Etapa 3 · Los sensores I²C

- **Qué se hace** ([PINOUT › I²C](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3),
  [08 · Buses](../aprender/08-buses.md)):
  - VCC a 3V3, aunque el módulo diga que admite 5 V; GND a GND;
  - SDA a GPIO21 y SCL a GPIO22, todos en paralelo;
  - una dirección distinta por sensor: dos SHT3x, uno con ADDR a GND (0x44) y otro con ADDR a 3V3 (0x45);
  - los pull-ups de 4,7 kΩ, sólo si ningún módulo los trae.
- **Prueba:** al encender aparece cada sensor, con su dirección y sus propios valores
  ([PRUEBAS](../Nodos/Clima/PRUEBAS.md), paso 5). Tapá el BH1750: poca luz o cero es una medida, no un sensor
  ausente.

### Etapa 4 · Los DHT por el BSS138 (si van)

- **Qué se hace** ([PINOUT › DHT](../Nodos/Clima/PINOUT.md#dht--5-v-con-bss138)):
  - el BSS138 con LV a 3V3, HV a 5 V y sus GND a GND;
  - LV1, LV2 y LV3 a GPIO4, GPIO16 y GPIO17; HV1, HV2 y HV3 al DATA de cada DHT;
  - VCC de cada DHT a 5 V. Un DHT de cuatro patas, con la rejilla de frente y las patas abajo: 1 VCC, 2 DATA, 3 NC,
    4 GND. Uno de tres pines, según su serigrafía.
- **Prueba:** cada DHT aparece como un par propio de temperatura y humedad. En el DATA del lado del ESP32, el
  multímetro mide un alto de 3,3 V, **nunca 5 V** ([PRUEBAS](../Nodos/Clima/PRUEBAS.md), paso 3). Esta parte todavía no
  se probó en banco: si no da, abrí un issue en el repo ([CONTRIBUTING](../CONTRIBUTING.md)).

### Etapa 5 · El tubo y el cooler

- **Qué se hace:** montar todo en el tubo, como en el
  [PINOUT › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado). El cooler, rojo a 5 V y negro a GND. Los
  conectores rotulados y con alivio de tracción ([PINOUT › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Prueba:** con el nodo alimentado, el cooler gira y el aire entra por abajo: una tira de papel en la boca de abajo
  se va hacia adentro (criterio de esta guía). El SHT cuelga sin tocar la placa. El cooler no tiene aviso si se para:
  hoy lo delata un Clima que mide 1-2 °C más que los otros ([README](../Nodos/Clima/README.md#qué-pasa-ante-fallas)).

### Etapa 6 · La fuente central

- **Qué se hace:** desenchufar el USB. El cable de la fuente a VIN (+5 V) y GND, de 0,5 mm² por polo
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Prueba:** con el WiFi activo y el cooler andando, medí entre VIN y GND **en el nodo**. Con la fuente en
  5,1-5,2 V tiene que dar 4,8 V o más (el criterio de [Armar el tablero](armar-el-tablero.md)). Después, el paso 9 de
  [PRUEBAS](../Nodos/Clima/PRUEBAS.md): reconexión WiFi, AP de rescate y una OTA.

### Etapa 7 · Alta en Canopilot

- **Qué se hace:** en Equipos, confirmar `cp-clima-...` y darle cuarto y nombre corto, por ejemplo `clima1`. El master
  agrega solo las señales; la fuente principal se elige en Control › Ambiente
  ([README › Alta](../Nodos/Clima/README.md#alta-en-canopilot), [PUESTA §3](../docs/PUESTA-EN-MARCHA.md)).
- **Prueba:**
  - Sacá el cable de un sensor: la lectura pasa a «—» con «Sin lectura» y llega el aviso
    ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md)).
  - Antes de confiar en la humedad, la prueba de la sal
    ([README](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal)).

### Etapa 8 · CO2 y buzzer (si van)

- **Qué se hace** ([PINOUT](../Nodos/Clima/PINOUT.md)); pueden ir varios a la vez (por UART, uno solo), y el recomendado es el SCD41:
  - SCD30, SCD40 o SCD41 por I²C, en el mismo bus que las demás (SDA a GPIO21, SCL a GPIO22; 0x61 el SCD30, 0x62 el SCD4x). Va en el tubo, después del SHT: si el tubo ya está cerrado, abrilo;
  - MH-Z19B/C o SenseAir S8 por UART a 9600: alimentado a 5 V desde VIN, el TX del sensor a GPIO33 y el RX del sensor a GPIO32. Medí el TX con el multímetro antes de conectarlo: nunca 5 V en un GPIO;
  - el buzzer activo de 3 pines: VCC según la hoja del módulo, GND a GND, I/O a GPIO18. El módulo trae su propio transistor;
  - si el devkit es un ESP32-C3: I²C en 6 y 7, TX a GPIO1, RX a GPIO0 y buzzer en GPIO20.
- **La válvula:** no es de este nodo. Es el relé CH7 de la [Potencia](../Nodos/Potencia/README.md), con un tope por hora de 120 s de fábrica (ajustable de 1 a 3600 s). Va en [Armar el tablero](armar-el-tablero.md) y en [recorrido CO₂](recorrido-co2.md).
- **Prueba:**
  - En Canopilot aparece «CO2 clima_scd4x_62» (o `scd30_61`, `mhz19_uart` o `s8_uart`, según el sensor), con el valor en ppm.
  - «Calibrar CO2» al aire libre, con el sensor quieto y el nodo andando ([README](../Nodos/Clima/README.md)).
  - «Alarma CO2» suena desde 5000 ppm y se apaga por debajo de 4000 ppm ([alarma CO₂](alarma-co2.md)).

## 4. Fotos de control

Una carpeta por Clima, con las fotos nombradas por etapa (por ejemplo `E3-sht-addr.jpg`). Sirven para revisar después
lo que el tubo cerrado ya no deja ver.

| Etapa | Qué fotografiar |
|---|---|
| 1 | La pantalla con el log de grabado, donde se lea la IP. |
| 2 | El capacitor, donde se vea la polaridad. Las dos resistencias del divisor y GPIO35. |
| 3 | Cada sensor, del lado de la serigrafía: VCC, SDA, SCL y cómo quedó ADDR. |
| 4 | El BSS138 con LV y HV a la vista. Cada DHT con su pata 1 marcada. |
| 5 | El tubo abierto antes de cerrarlo: el SHT colgado, el ESP32 y el cooler. El BH1750 afuera. Los conectores rotulados. |
| 6 | El multímetro en VIN con el WiFi activo, con el número legible. |

## Seguí en

- [PRUEBAS de Clima](../Nodos/Clima/PRUEBAS.md): la prueba completa en banco.
- [PINOUT de Clima](../Nodos/Clima/PINOUT.md) y [README de Clima](../Nodos/Clima/README.md).
- [Dónde va cada sensor](donde-va-cada-sensor.md).
- [Montaje en un cuarto húmedo](montaje-cuarto-humedo.md).
- [Todas las guías](README.md).
