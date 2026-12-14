**Español** · [English](02-tension-corriente-gnd.en.md)

# 02 · Tensión, corriente y GND común

Antes, [01 · Leer un esquema](01-leer-un-esquema.md). Todo lo de esta lección es baja tensión: los 5 V de los nodos.

## Para qué te sirve en Canopilot

- Cada nodo recibe **+5 V y GND** en VIN (el pin por donde entran los 5 V a la placa) y GND. Qué fuente, qué cable y
  qué capacitor: [Qué comprar › Fuentes](../guias/que-comprar.md#fuentes).
- El devkit baja esos 5 V a 3,3 V con un regulador AMS1117, que necesita **~4,3 V** a la entrada. Un Clima publica
  `Riel 5V` para que veas cuánto le llega ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#medición-del-riel-de-5-v)).
- Un Clima consume ~0,25 A promedio y ~0,6 A en los picos de WiFi (típicos, no medidos). Las bobinas de la
  Potencia suman ~1 A ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo),
  [PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).
- En un nodo, todo comparte la misma masa, y con la fuente central las de todos los nodos quedan unidas por los cables de la fuente.
- Las **Waveshare** (Potencia y Riego) se alimentan de 7 a 36 V por bornera, sin los 5 V de la fuente central
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare), [PINOUT de Riego](../Nodos/Riego/PINOUT.md#placas-waveshare)).
  VIN, el regulador y la práctica de esta lección son para los nodos con devkit.

## Teoría mínima

**Tensión** (voltios, V): es una diferencia entre dos puntos. «5 V» quiere decir 5 V medidos contra GND. Por eso el
tester siempre mide entre dos puntas.

**Corriente** (amperes, A): lo que circula por el cable. La pide la carga; la fuente la da hasta su límite.

**Resistencia** (ohmios, Ω) y **ley de Ohm**: V = I × R. Dos ejemplos del repo:

- El divisor del riel de un Clima son dos resistencias de 10 kΩ en serie, de 5 V a GND. Circulan 5 V ÷ 20 kΩ =
  0,25 mA, y en el medio (GPIO35) queda la mitad: 2,5 V
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#medición-del-riel-de-5-v)).
- La puerta de la Potencia tiene un pull-up de 1 kΩ: con la puerta cerrada pasan 3,3 V ÷ 1 kΩ = 3,3 mA
  ([Potencia](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

![El divisor del riel: 10 kΩ y 10 kΩ de VIN a GND, 2,5 V en GPIO35 y 0,25 mA](img/02-divisor.svg)

**Potencia** (watts, W): P = V × I. Un Clima con 0,25 A a 5 V usa ~1,3 W.

**Caída en el cable.** El cable también tiene resistencia, así que a la punta llega menos tensión que la que sale
de la fuente, y cae más cuanto más corriente pasa. En los picos de WiFi, un cable largo o fino puede dejar al
regulador por debajo de ~4,3 V. El capacitor de 1000 µF cubre esos picos de milisegundos
([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo)).

![La caída en el cable: la fuente da 5,1-5,2 V y a VIN llegan 4,8 V o más, por el hilo de +5 V y el de GND, con el capacitor de 1000 µF](img/02-caida-cable.svg)

**Si el cable es largo, se manda más tensión.** Con tiradas de más de 10 m, la fuente central es de 12 V y en cada
nodo un **buck**, un regulador chico, los baja a 5 V. Se ajusta con su preset antes de conectar ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Mientras le lleguen unos volts de más, el buck entrega 5 V
parejos: la caída del cable deja de importar ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**GND común.** Para que una señal signifique algo, las dos placas tienen que medir contra la misma masa. Por eso el
GND del nodo de Potencia se une con el `DIM−` (el cable del dim, con su negativo) de las lámparas ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)).
Cuando las masas no se pueden unir, la señal cruza con luz, por un optoacoplador.

## Práctica: cuánto le llega a tu nodo

**Necesitás:** un nodo armado y andando (mejor un Clima, que tiene el divisor del riel) y un tester en tensión
continua ([04 · Multímetro](04-multimetro.md)).

**Hacés:**

1. Con el nodo andando y conectado a la WiFi, medí entre los bornes **+5 V y GND de la fuente**.
2. Medí entre **VIN y GND del nodo**.
3. En un Clima, medí entre **GPIO35 y GND** y mirá `Riel 5V` en la web del nodo (la página que abre su IP; ver [10](10-grabar-y-logs.md)).

**Tenés que ver:**

- **Paso 1:** lo que ajustaste en la fuente. En la instalación de referencia, 5,1-5,2 V.
- **Paso 2:** un poco menos que en el paso 1. La diferencia es la caída del cable, y lo que queda tiene que estar
  holgado por encima de 4,3 V. Las guías piden 4,8 V o más con la fuente en 5,1-5,2 V
  ([Armar el tablero](../guias/armar-el-tablero.md)).
- **Con fuente de 12 V y buck:** el paso 1 da unos 12 V, y el paso 2, lo que ajustaste en el buck (5,1-5,2 V),
  aunque el cable sea largo.
- **Paso 3:** GPIO35 marca casi exactamente la mitad de VIN (por ejemplo, 2,55 V con 5,10 V).
  `Riel 5V` da algo parecido a VIN, no igual: el ADC del ESP32 (la parte que mide tensiones en un pin) sirve para ver la tendencia, y la medida que vale
  es la del tester.

## Errores típicos

- **Medir «en un punto».** La tensión siempre es entre dos: la punta negra va a GND.
- **Medir en la fuente y creer que eso llega al nodo.** Se mide en el nodo, con WiFi andando
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo)).
- **Un cable largo o fino para los 5 V.** La caída se nota en los picos, no en reposo. Hasta 10 m, 0,5 mm² de cobre por polo
  como mínimo, y 1 mm² al Riego por las bobinas ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)); más lejos, 12 V y buck.
- **Conectar el buck sin ajustarlo.** Puede venir dando los 12 V de entrada: se mide la salida antes de conectar el
  nodo.
- **Olvidarse el capacitor de 1000 µF, o ponerlo al revés.** Es electrolítico, de 10 V o más, y tiene polaridad
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#alimentación)).

## Seguí en

- [HARDWARE §3](../docs/HARDWARE.md#3-alimentación): la alimentación de la instalación de referencia.
- [PINOUT de Clima](../Nodos/Clima/PINOUT.md): alimentación, medición del riel y consumo.
- [Clima › Qué pasa ante fallas](../Nodos/Clima/README.md#qué-pasa-ante-fallas): riel bajo.
- [03 · 5 V y 3,3 V](03-5v-y-3v3.md).
- [04 · Multímetro](04-multimetro.md): cómo medir.
- [12 · Diagnosticar](12-diagnosticar.md): un riel bajo da fallas raras.
- [Todas las lecciones](README.md).
