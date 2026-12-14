**Español** · [English](README.en.md)

# Aprender

Toda la electrónica que hace falta para armar los nodos, desde cero, en diecisiete lecciones cortas. Cada una tiene cinco partes:

1. para qué te sirve en Canopilot;
2. la teoría que hace falta;
3. una práctica con un resultado que se mide;
4. los errores típicos;
5. dónde seguir.

**La 0 va primero si vas a tocar 220 V o CO₂.** Después, la primera vez conviene seguirlas en orden: cada una se apoya en las anteriores.
Lo que hace falta para las prácticas está en [Herramientas mínimas](../guias/herramientas.md).
Las prácticas de la 02, 06, 08 y 12 miran la web de un nodo o del master: hacelas después de grabar un nodo ([10](10-grabar-y-logs.md)) y darlo de alta ([13](13-web-del-master.md)).

| # | Lección | Qué aprendés | Te sirve para |
|---|---|---|---|
| 00 | [Seguridad](00-seguridad.md) | 220 V, térmica y diferencial, la tierra (PE), CO₂ | tocar 220 V o CO₂, antes de empezar |
| 01 | [Leer un esquema](01-leer-un-esquema.md) | líneas, uniones, rótulos, símbolos, el nombre de cada pin | seguir el esquema y el PINOUT de cada nodo |
| 02 | [Tensión, corriente y GND común](02-tension-corriente-gnd.md) | ley de Ohm, potencia, caída en el cable, masa común | alimentar los nodos |
| 03 | [5 V y 3,3 V](03-5v-y-3v3.md) | qué aguanta el ESP32, el regulador, cómo se cruza de 5 a 3,3 V | conectar sensores sin romper nada |
| 04 | [Multímetro](04-multimetro.md) | tensión, continuidad, resistencia, categorías | la prueba de banco de cada nodo |
| 05 | [Soldar](05-soldar.md) | estaño, flux, soldadura fría, humo y plomo | armar las cajas |
| 06 | [GPIO, pull-up y pull-down](06-gpio-pull-ups.md) | entradas y salidas, un LED con su resistencia, que la falla quede a la vista, pines de strap | la puerta y los flotantes |
| 07 | [Relés](07-reles.md) | bobina y contacto, NA y NC, el módulo, JD-VCC, el transistor, límites | la Potencia y el Riego |
| 08 | [Buses: I²C, DHT y UART](08-buses.md) | direcciones, pull-ups del bus, 1-Wire, TX y RX cruzados | el Clima y el sensor de salida del Aire |
| 09 | [Redes en casa](09-redes-en-casa.md) | la red de casa, 2,4 GHz, IP, DHCP, MAC, reservar una IP | que el master y los nodos se encuentren |
| 10 | [Grabar y leer logs](10-grabar-y-logs.md) | puerto serie, modo descarga, OTA, niveles de log | grabar cada nodo |
| 11 | [Sensores: qué miden de verdad](11-sensores.md) | qué mide de verdad cada uno, calor, decimales, lux, CO₂ sin autocalibración | confiar en las lecturas |
| 12 | [Diagnosticar](12-diagnosticar.md) | el método: varias causas, la prueba más chica, predecir antes de mirar | cuando algo no anda |
| 13 | [La web del master, primeros pasos](13-web-del-master.md) | dónde está, Equipos, dar de alta, la Función de cada salida, la sala simulada | dar de alta cada nodo |
| 14 | [Unir cables](14-unir-cables.md) | Dupont y protoboard, placa perforada, shield de borneras, Wago, faston | pasar del banco a la caja |
| 15 | [Garrafa, regulador y caudal](15-garrafa-regulador-caudal.md) | la cadena del gas, el caudal, el tope por hora, seguridad con la garrafa | conectar la garrafa |
| 16 | [Cargas grandes: el contactor](16-cargas-grandes-contactor.md) | de watts a amperes, cuándo no alcanza el relé, el contactor y su bobina | un calefactor, un motor o una lámpara que no entran en el relé |

## Por nodo

Si vas a armar un solo nodo, éstas son las lecciones que necesitás. «Para empezar» es lo mismo que el «Antes de empezar» de la guía del nodo. La 09, la 12 y la 13 sirven para todos.

| Nodo | Para empezar | Después |
|---|---|---|
| Clima | 02, 03, 04, 05, 08 | 00, 01, 06, 10, 11, 14, 15 |
| Potencia | 00, 04, 07 | 01, 02, 03, 05, 06, 10, 14, 15, 16 |
| Riego | 00, 04, 06, 07 | 01, 02, 03, 05, 10, 14, 16 |
| Aire | 02, 03, 04, 05 (y 08 con el DS18B20) | 00, 01, 10, 14 |
| Cámara | 02, 04, 14 | 00, 01, 03, 05, 10 |
| Master ESP32-S3 | 03, 14 | 01, 10 |

## Seguí en

- [Glosario](glosario.md): cada palabra técnica, en una línea.
- [Preguntas frecuentes](../FAQ.md): programar, costo, internet, cortes de luz, 220 V y CO₂.
- [Guías prácticas](../guias/README.md): qué comprar, dónde va cada sensor, montaje y la alarma de CO₂.
- [Puesta en marcha](../docs/PUESTA-EN-MARCHA.md): el banco y la puesta en marcha, paso a paso.
