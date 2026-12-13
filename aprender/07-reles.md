**Español** · [English](07-reles.en.md)

# 07 · Relés

Antes, [00 · Seguridad](00-seguridad.md). Esta práctica va **sin 220 V**: nada conectado en los bornes de carga.

## Para qué te sirve en Canopilot

- La **Potencia** lleva un módulo de 8 relés y uno de 4: 12 salidas, de CH1 a CH12 (con el devkit: el de 4 en CH1 a CH4, las lámparas, y el de 8 en CH5 a CH12; la Waveshare 8DI-8RO trae 8 y la Relay-6CH, 6). Son módulos de **disparo en
  bajo**, con el jumper **JD-VCC sacado**, VCC a 3,3 V y JD-VCC a los 5 V de la fuente
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).
- Cada salida va en **NA** o en **NC**; qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo. Elegir uno u otro es elegir qué pasa cuando el ESP32 se queda sin energía o se reinicia
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- Una salida que maneja un compresor (deshumidificador o aire) no rearranca enseguida: sus mínimos están en
  [Qué comprar › Deshumidificador](../guias/que-comprar.md#deshumidificador).
- **Riego** usa un módulo de 4 u 8 relés del mismo tipo (o una Waveshare, con los relés en la placa): bomba y hasta 6 zonas
  ([HARDWARE §2](../docs/HARDWARE.md#2-nodos)).

## Teoría mínima

Un relé es un interruptor que mueve un electroimán. La **bobina** es el electroimán y el **contacto** es el
interruptor. Están aislados entre sí: el ESP32 maneja la bobina con poca corriente y el contacto conmuta los 220 V.

El contacto tiene tres bornes:

- **COM**, el común;
- **NA** (normal abierto; en inglés, NO): se une a COM con la bobina prendida;
- **NC** (normal cerrado): se une a COM con la bobina apagada.

«Normal» quiere decir **relé suelto**: sin alimentación o durante un reinicio. En la Potencia, el calefactor va en NA
porque, si el ESP32 se queda sin energía o se reinicia, mejor que se apague. La ventilación va en NC: así sigue
andando. Un ESP32 colgado no suelta el relé: el pin queda como estaba hasta que el watchdog reinicia la placa.

**El módulo.** Los que pide Canopilot, con opto y jumper JD-VCC ([Qué comprar](../guias/que-comprar.md)), traen en
cada canal un optoacoplador, un transistor y un LED. En los de disparo en bajo, el IN a GND
prende el relé. Sin el jumper JD-VCC (el puentecito de plástico que une dos pines), los IN se alimentan con 3,3 V (VCC) y las bobinas con 5 V (JD-VCC). Así, el
alto de 3,3 V del ESP32 suelta el relé de verdad. Los 12 relés prendidos tiran ~1 A de la fuente
([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).

![Un canal del módulo de relés: IN y VCC a 3V3 del ESP32, JD-VCC a 5 V de la fuente, contactos COM, NA y NC](img/07-modulo-reles.svg)

**El contacto tiene un límite.** Está impreso en la carcasa; lo típico es 10 A a 250 V. Un motor arranca con 5 a 10
veces su corriente normal, y una lámpara incandescente, con 10 a 15
([Omron](https://www.ia.omron.com/support/faq/answer/36/faq02165/index.html)). Si te pasás del límite, o conmutás
más seguido de lo que el relé admite, el contacto se puede **soldar**: queda cerrado aunque la bobina se apague
([Omron](https://www.ia.omron.com/support/faq/answer/29/faq02182/index.html)). Por eso un relé no es una barrera de
seguridad.

**Cargas de continua.** Una bomba o una válvula de 12 o 24 V llevan un diodo en paralelo con la carga, con la banda (el cátodo) del lado del +
([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

## Práctica: COM, NA y NC, y qué pasa al soltar

**Necesitás:** un módulo de relés suelto (sin ESP32 y sin nada en los bornes de carga), un tester en continuidad
(con pitido), una fuente cerrada de 5 V (como la de banco de [Armar el tablero](../guias/armar-el-tablero.md#3-etapas-de-armado)) y cables Dupont hembra-hembra, comprados hechos.

**Hacés:**

1. Con el módulo sin alimentar, poné el tester entre COM y cada uno de los otros dos bornes del canal 1.
2. Para esta prueba, poné el jumper JD-VCC y alimentá el módulo con 5 V entre VCC y GND (la tira de los IN).
   Hacé un puente de IN1 a GND y repetí el paso 1.
3. Con el puente puesto, desenchufá la fuente y repetí el paso 1.
4. **Volvé a sacar el jumper JD-VCC.** En la Potencia y en el Riego va sacado.

**Tenés que ver:**

- **Paso 1:** pita **un solo** par. Ese es COM–NC y el otro borne es NA. Anotalo, aunque lo digan las letras impresas en la placa (la serigrafía).
- **Paso 2:** el LED del canal prende, se oye el clic y ahora pita **COM–NA**, no COM–NC. Si con el puente no cambia
  nada, puede ser un módulo de disparo en alto: seguí con
  [PUESTA-EN-MARCHA §1.0b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) antes de grabar.
- **Paso 3:** sin fuente, vuelve a pitar COM–NC aunque el puente siga puesto. Eso es «relé suelto», lo mismo que
  pasa en un reinicio.

## Errores típicos

- **Dejar el jumper JD-VCC puesto con VCC a 3,3 V.** Con el jumper, el alto de 3,3 V puede no soltar el relé
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).
- **Elegir NA o NC por costumbre.** Preguntate qué tiene que pasar con el relé suelto: en el [Riego](../Nodos/Riego/README.md#qué-hace-cada-salida), la
  columna «Sin 5 V o durante un reinicio» lo dice salida por salida; en la [Potencia](../Nodos/Potencia/README.md#salidas-configurables),
  lo decidís con el contacto de cada canal.
- **Un calefactor más grande que el relé.** Es carga continua y el relé está en una caja cerrada: se usa hasta el 80 %, con margen para cuando la red sube. En uno de 10 A, hasta ~1500 W; más, [contactor](16-cargas-grandes-contactor.md) (un relé grande, para cargas pesadas)
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Arrancar un compresor seguido.** Cada arranque lo desgasta: dejalo apagado su mínimo antes de volver a prenderlo
  ([Qué comprar › Deshumidificador](../guias/que-comprar.md#deshumidificador)).
- **Cortar el neutro en vez de la fase.** Ver [00 · Seguridad](00-seguridad.md#errores-típicos).
- **Usar cualquier GPIO para un relé.** Los de strap (0, 2, 5, 12 y 15) y GPIO14, que oscila al arrancar, no van
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).
- **Confiar sólo en el relé de la válvula para cortar el CO₂.** Si el contacto se suelda, la válvula queda con tensión. Por eso se
  recomienda la alarma independiente en serie, que corta aunque falle el software
  ([guía de la alarma](../guias/alarma-co2.md)).
- **Una carga de continua sin diodo.** Al soltar el relé, la bobina de la carga da un pico de tensión que desgasta el
  contacto. El diodo va en paralelo con la carga, con la banda (el cátodo) del lado del +.

## Seguí en

- [PUESTA-EN-MARCHA §1.0 a §1.2 y §1.5](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): armar, polaridad, arranque en frío y reinicio.
- [Riego](../Nodos/Riego/README.md).
- [03 · 5 V y 3,3 V](03-5v-y-3v3.md) y [06 · GPIO](06-gpio-pull-ups.md): VCC, JD-VCC y pines que se mueven al arrancar.
- [16 · Cargas grandes: el contactor](16-cargas-grandes-contactor.md): lo que no entra en el relé.
- [Todas las lecciones](README.md).
