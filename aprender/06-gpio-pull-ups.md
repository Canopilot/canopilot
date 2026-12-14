**Español** · [English](06-gpio-pull-ups.en.md)

# 06 · GPIO, pull-up y pull-down

Antes, [03 · 5 V y 3,3 V](03-5v-y-3v3.md).

## Para qué te sirve en Canopilot

- **Puerta de la Potencia con devkit, en GPIO35:** lleva un pull-up de **1 kΩ a 3,3 V, obligatorio**, porque ese pin no tiene
  pull-up propio ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)). En la 8DI-8RO va
  entre DI1 y DGND, sin resistencia: la entrada está aislada por optoacoplador. En la Relay-6CH, en GPIO4 del conector H1,
  con el pull-up interno, y 1 kΩ de GPIO4 a 3V3 si el cable es largo
  ([PINOUT de Potencia › Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)).
- **Flotantes del tanque de riego con devkit:** 10 kΩ a 3V3 además del interno, 100 nF a GND y 1 kΩ en serie
  ([PINOUT de Riego](../Nodos/Riego/PINOUT.md)). En la 8DI-8RO van entre DI1 o DI2 y DGND, sin resistencias; en la
  Relay-6CH, con las mismas piezas ([PINOUT de Riego › Waveshare](../Nodos/Riego/PINOUT.md#placas-waveshare)).
- **I²C de Clima:** pull-ups de 4,7 kΩ a 3V3 si los módulos no traen
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- **Pines que no se usan:** los de strap (0, 2, 5, 12 y 15) y los de la flash (6 a 11). GPIO12 en alto al arrancar
  deja la placa sin bootear ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)).

## Teoría mínima

Un **GPIO** es un pin que el programa usa como salida o como entrada.

- **Como salida** lo pone en alto (3,3 V) o en bajo (0 V).
- **Como entrada** lee si hay alto o bajo ([03](03-5v-y-3v3.md)).

**Una salida con un LED.** Un LED no limita su corriente: sin una resistencia en serie pasa todo lo que la fuente deje y se quema. La resistencia pone el tope: corriente = (tensión − caída del LED) ÷ resistencia ([02](02-tension-corriente-gnd.md)). En el LED infrarrojo del Aire, (5 V − 1,2 V del LED − 0,2 V del transistor) ÷ 100 Ω ≈ 36 mA. Es casi todo lo que da un GPIO (unos 40 mA, [03](03-5v-y-3v3.md)): por eso el LED va por un transistor ([07](07-reles.md)) y nunca directo al GPIO ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica)).

**Una entrada al aire flota:** lee cualquier cosa, según el ruido o lo que toques. Por eso se le pone una resistencia
que la sostenga cuando nadie la maneja:

- un **pull-up** va a 3,3 V: la entrada lee alto, y el contacto, al cerrar, la lleva a GND;
- un **pull-down** va a GND: lee bajo, y el contacto la lleva a 3,3 V.

![Pull-up de la puerta (1 kΩ a 3V3, GPIO35) y un pull-down genérico, con lo que lee la entrada abierta y cerrada](img/06-pull-up-pull-down.svg)

**Los internos.** El ESP32 trae pull-ups y pull-downs de unos **45 kΩ** que se prenden por programa. Pero los
**GPIO34 a 39 son sólo entrada y no tienen**
([hoja del ESP32, tabla 5-3 y notas de la tabla 6-1](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)).
Por eso la puerta en GPIO35 necesita el 1 kΩ de afuera.

**El valor.** Más chico, más corriente y menos sensible al ruido. Con 1 kΩ pasan 3,3 mA, que además mantienen
limpio el contacto de plata del switch y aguantan un cable largo. Con un reed (un interruptor que cierra con un imán) y cable largo, la referencia es
4,7 kΩ ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

**Que la falla quede a la vista.** El pull-up se elige para que un cable cortado se lea del lado seguro:

- la puerta, cortada, se lee **abierta**;
- un flotante cortado, **seco** ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)).

**Los pines de strap** se leen al arrancar y deciden cómo arranca el chip. Por eso tienen sus propios pulls de
fábrica ([hoja del ESP32, tabla 3-1](https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf)).
Si les colgás algo, puede cambiar el arranque.

## Práctica: leé la puerta con el tester

Esta práctica es con devkit (GPIO35). Una Waveshare no tiene GPIO35: la lectura es la del paso 4, con la puerta cerrada y abierta.

**Necesitás:** la Potencia en el banco, con la puerta cableada y el 1 kΩ puesto
([PUESTA-EN-MARCHA §1.3b](../docs/PUESTA-EN-MARCHA.md#paso-1-3b)), y el tester en tensión continua.

**Sin la Potencia** (si empezás por un Clima): el devkit por USB, una protoboard, una resistencia de 10 kΩ de 3V3 a
una fila libre y un Dupont de esa fila que puedas apoyar en GND. Es la misma puerta: el Dupont suelto es «abierta» y
apoyado en GND, «cerrada». Medí en la fila en vez de GPIO35; el paso 4 no va.

**Hacés:**

1. Medí entre **3V3 y GND** del devkit. Anotalo.
2. Con la puerta **abierta**, medí entre **GPIO35 y GND**.
3. Con la puerta **cerrada**, repetí la medición.
4. En la web del nodo, mirá «Puerta» en cada caso.

**Tenés que ver:**

- **Paso 2:** lo mismo que en el paso 1. El pull-up lleva el pin a 3,3 V.
- **Paso 3:** casi 0 V, siempre por debajo de 0,8 V, que es el máximo que el ESP32 lee como bajo ([03](03-5v-y-3v3.md)).
- **Paso 4:** «abierta» y «cerrada», como en la puerta. Si se lee al revés, el switch es NC: seguí
  [PUESTA-EN-MARCHA §1.3b](../docs/PUESTA-EN-MARCHA.md#paso-1-3b).

## Errores típicos

- **Usar GPIO34 a 39 sin pull-up de afuera.** No tienen interno: la entrada flota.
- **Poner el pull-up a 5 V.** Va a 3,3 V ([03](03-5v-y-3v3.md)).
- **Colgar algo de un pin de strap.** Puede cambiar cómo arranca la placa. GPIO12 en alto no la deja bootear.
- **Invertir la lógica sin pensar en la falla.** Con «Invertir puerta», un cable cortado se lee «cerrada»
  ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).
- **Usar un pin que se mueve al arrancar para un relé.** GPIO14 oscila, y GPIO4 tiene un pull-down débil durante el
  reset: la Potencia con devkit lo usa en CH11, y que no haga clic al arrancar sigue pendiente de medir ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md), [Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Un cable largo al lado de 220 V sin filtro.** Para la puerta, 100 nF opcional de GPIO35 a GND; los flotantes ya
  lo llevan.
- **Usar GPIO16 y 17 en un WROVER** (otra versión del módulo, con memoria extra que ocupa esos pines). Ahí son de la PSRAM ([PINOUT de Clima](../Nodos/Clima/PINOUT.md)).

## Seguí en

- [07 · Relés](07-reles.md).
- [08 · Buses: I²C, DHT y UART](08-buses.md).
- [Todas las lecciones](README.md).
