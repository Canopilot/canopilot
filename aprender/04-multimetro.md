**Español** · [English](04-multimetro.en.md)

# 04 · Multímetro

Antes, [00 · Seguridad](00-seguridad.md). Esta práctica va con 5 V, nunca con 220 V.

## Para qué te sirve en Canopilot

El banco (las pruebas en la mesa, antes de instalar) de cada nodo se hace con el multímetro (el «tester» de las guías):

- **Continuidad:** la polaridad del módulo de relés y el arranque en frío de la Potencia, el switch de la puerta y los
  flotantes del Riego, antes de instalarlos ([PUESTA-EN-MARCHA §1.0b, §1.2 y §1.3b](../docs/PUESTA-EN-MARCHA.md#paso-1-0b),
  [PINOUT de Riego](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)).
- **Tensión:** el dim de las luces (9,7 V o más al 100 %, menos de 0,3 V apagado; el paso, en
  [PUESTA-EN-MARCHA §1.7b](../docs/PUESTA-EN-MARCHA.md#paso-1-7b), y las cifras, en
  [DESARROLLO › Banco del autor](../docs/DESARROLLO.md#banco-del-autor)) y, si tenés alarma de
  CO₂, sus tres pruebas en los bornes de la válvula ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#paso-1-8)).
- **Resistencia:** las resistencias de 10 kΩ al 1 % del divisor del riel, antes de soldarlas
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#medición-del-riel-de-5-v)).
- **Con una Waveshare** no hay módulo de relés: los relés vienen en la placa. El switch de la puerta y los flotantes van
  entre una entrada y su masa, y se prueban con continuidad antes de instalarlos
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare), [PINOUT de Riego](../Nodos/Riego/PINOUT.md#placas-waveshare)).

## Teoría mínima

Vas a usar tres modos. La punta negra va siempre en **COM**. El modo se elige con la perilla. Si tu multímetro no es autorrango, poné el rango justo por encima de lo que esperás.

- **Tensión continua** (V con una raya recta, o «DC»): punta roja en el borne **V**. Las puntas van **en paralelo**:
  una en cada punto que querés comparar. Si las ponés al revés, marca el mismo número con signo menos.
- **Continuidad** (el símbolo del parlante): pita cuando hay un camino de muy poca resistencia entre las puntas. Es
  la forma rápida de saber si un contacto está cerrado o si dos puntos están unidos.
- **Resistencia** (Ω): mide cuánto se opone algo al paso de la corriente.

Continuidad y resistencia van **siempre sin tensión en el circuito**: el multímetro pone su propia pila para medir.

**Corriente, casi nunca.** Para medir corriente, el multímetro va **en serie**, con la punta roja en otro borne (A o
mA). Si en ese modo lo ponés en paralelo, hacés un corto y se quema el fusible del multímetro
([Randolph College](https://physics.randolphcollege.edu/psheldon/classes/p3331/multimeter.html)). Después de medir
corriente, devolvé la punta roja a V.

![El multímetro en paralelo para medir tensión y en serie para medir corriente](img/04-multimetro.svg)

**Categoría (CAT).** Para medir 220 V, el multímetro tiene que estar hecho para eso. Fluke ubica las cargas enchufadas
en CAT II y lo que sale del tablero en CAT III, y recomienda un multímetro de la categoría más alta en la que lo
vayas a usar, con una tensión igual o mayor. La categoría está impresa cerca de los bornes
([Fluke](https://www.fluke.com/en-us/learn/blog/safety/multimeter-guide)). Antes de usarlo, revisá que las puntas no
estén dañadas (Fluke).

## Práctica: los tres modos

**Necesitás:** el multímetro, una fuente cerrada de 5 V, como la del banco
([Armar el tablero](../guias/armar-el-tablero.md#3-etapas-de-armado)), una de las resistencias de 10 kΩ al 1 % del divisor y
dos cables sueltos.

**Hacés:**

1. **Resistencia.** Medí la resistencia suelta, sin tocar las puntas con los dedos.
2. **Continuidad.** Tocá punta con punta. Después, los dos extremos de un mismo cable. Por último, un extremo de cada
   cable.
3. **Tensión.** Medí entre +5 V y GND de la fuente. Después, con las puntas al revés.

**Tenés que ver:**

- **Paso 1:** entre 9,90 y 10,10 kΩ, que es el 1 % de la resistencia, más el error de tu multímetro.
- **Paso 2:** pita punta con punta y en un mismo cable. Entre dos cables distintos, no pita.
- **Paso 3:** cerca de 5 V; si tu fuente se ajusta, lo que ajustaste (5,1-5,2 V en la instalación de referencia,
  [HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Con las puntas al revés, el mismo número negativo.

## Errores típicos

- **Medir continuidad o resistencia con el circuito alimentado.** La medición no sirve.
- **Dejar la punta roja en A o mA** y después medir tensión. Es un corto.
- **Agarrar la resistencia con los dedos mientras la medís.** Tu cuerpo queda en paralelo y la lectura baja.
- **Medir tensión en el modo de alterna** (V con una onda) en un circuito de continua, o al revés.
- **Medir 220 V con un multímetro sin categoría o con las puntas peladas.**
- **Medir resistencias soldadas en la placa.** Lo que está en paralelo cambia la lectura: medilas antes de soldar.
- **La pila baja.** Muchos multímetros marcan cualquier cosa sin avisar. Si el tuyo no muestra la pila
  baja, ante una medida rara cambiala primero.

## Seguí en

- [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): el banco de la Potencia, casi todo con el multímetro.
- [PINOUT de Riego › Flotantes](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución): probarlos antes de
  instalarlos.
- [02 · Tensión, corriente y GND común](02-tension-corriente-gnd.md) y [Herramientas mínimas](../guias/herramientas.md).
- [12 · Diagnosticar](12-diagnosticar.md).
- [Todas las lecciones](README.md).
