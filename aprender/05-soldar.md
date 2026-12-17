**Español** · [English](05-soldar.en.md)

# 05 · Soldar

Antes, [04 · Multímetro](04-multimetro.md): con él vas a comprobar cada soldadura.

## Para qué te sirve en Canopilot

Casi todo lo que va en la caja de un nodo se suelda:

- el divisor del riel y el capacitor de 1000 µF de Clima, y los puentes con hilos de UTP
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#alimentación));
- el 2N2222 del dim y el pull-up de 1 kΩ de la puerta, en la Potencia
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md));
- las resistencias y el capacitor de cada flotante del Riego
  ([PINOUT de Riego](../Nodos/Riego/PINOUT.md)).

El consejo de las guías: los hilos sueltos de un cable UTP son rígidos y se sueldan fácil. Al acercarles el soldador
con estaño, la cubierta se retrae sola y no hace falta pelarlos.

## Teoría mínima

Soldar es unir dos metales con estaño fundido. La soldadura está bien cuando el estaño **moja** las dos partes: el pad
de la placa y la pata o el cable.

**El estaño.** El de estaño y plomo funde a 183 °C; el sin plomo SAC305, entre 217 y 220 °C
([Indium](https://www.indium.com/wp-content/uploads/2025/03/Indalloy256-for-Preforms-PDS-100346-R0-1.pdf)), así que
pide más temperatura. El de electrónica trae **flux** adentro, que limpia el óxido para que el estaño moje.

**La temperatura.** Más calor no mejora la soldadura, puede despegar el pad y saca más humo: entre 250 y 400 °C el
humo se puede triplicar ([HSE, INDG249](https://www.hse.gov.uk/PUBNS/indg249.pdf)). Empezá por unos 330 °C con estaño con
plomo y 370 °C sin plomo, dentro de los rangos de [LCSC](https://www.lcsc.com/blog/solder-melting-point-guide/), y subí de a
10 °C sólo si el estaño tarda en correr.

**Cómo se hace:**

Antes de empezar, limpiá la punta caliente con la esponja húmeda o la virulana de bronce y dale una capa de estaño.

1. Apoyá la punta para que toque **a la vez** el pad y la pata.
2. Arrimá el estaño a la unión, no a la punta. Se tiene que derretir solo y correr.
3. Retirá el estaño y después la punta. No muevas nada hasta que se enfríe.

Una buena soldadura queda lisa, cubre el pad y sube por la pata. Si queda como una bolita encima o se ve granulada,
es una **soldadura fría**: anda a veces sí y a veces no.

![La punta del soldador toca a la vez el pad y la pata y el estaño se arrima a la unión desde el otro lado; abajo, una soldadura buena, lisa y cóncava, una fría en bolita granulada y un puente de estaño entre dos pads](img/05-soldadura.svg)

**Cuidado con:**

- **El humo del flux,** que puede dar asma. Trabajá ventilado y con la cara fuera del humo
  ([HSE, INDG249](https://www.hse.gov.uk/PUBNS/indg249.pdf)).
- **El plomo.** No comas ni tomes donde soldás, y lavate las manos con agua y jabón al terminar
  ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)).
- **El estaño, que salta,** y el soldador, que quema: anteojos, y el soldador siempre en su soporte (Stony Brook EHS).

## Práctica: un puente en la perfboard

**Necesitás:** un pedazo de perfboard (placa perforada, con un pad de cobre en cada agujero), un hilo de cable UTP, el soldador, estaño y el tester en continuidad.

**Hacés:**

1. Cortá el hilo para unir dos agujeros separados por tres. Pasalo por los agujeros y soldá los dos extremos, sin
   pelarlo (la cubierta se retrae).
2. Con el tester, medí entre los dos extremos del puente.
3. Medí entre cada pad soldado y el pad de al lado, que no tiene nada.
4. Tirá suave del hilo.

**Tenés que ver:**

- **Paso 2:** pita.
- **Paso 3:** **no** pita. Si pita, hay estaño de más uniendo los dos pads: sacalo con malla desoldante ([Herramientas mínimas](../guias/herramientas.md)) y volvé a medir.
- **Paso 4:** el hilo no se mueve y la soldadura no se agrieta.

## Errores típicos

- **Calentar sólo el estaño y dejarlo caer en la unión.** Queda una bolita que no mojó el pad: soldadura fría.
- **Mover la pieza mientras se enfría.** La soldadura queda granulada y falla con la vibración.
- **Estaño de más,** que une pads vecinos. Se ve con el tester, no siempre a ojo.
- **Dejar la punta demasiado tiempo.** El pad se despega de la perfboard.
- **Soldar el capacitor de 1000 µF al revés.** Tiene polaridad ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#alimentación)).
- **Soldar con la placa alimentada.** Siempre sin los 5 V y sin el USB.
- **Cables sin alivio de tracción.** El tirón lo tiene que soportar la caja, no la soldadura
  ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Comer o tomar mate al lado del soldador.**

## Seguí en

- [PINOUT de Clima](../Nodos/Clima/PINOUT.md), [de Potencia](../Nodos/Potencia/PINOUT.md) y
  [de Riego](../Nodos/Riego/PINOUT.md): qué se suelda en cada nodo.
- [Herramientas mínimas](../guias/herramientas.md): el soldador, el estaño y lo demás.
- [06 · GPIO, pull-up y pull-down](06-gpio-pull-ups.md).
- [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md): barniz y cajas.
- [Todas las lecciones](README.md).
