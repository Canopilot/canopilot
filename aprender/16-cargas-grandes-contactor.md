**Español** · [English](16-cargas-grandes-contactor.en.md)

# 16 · Cargas grandes: el contactor

Antes, [00 · Seguridad](00-seguridad.md) y [07 · Relés](07-reles.md). Esta práctica va **sin 220 V**: cuentas con
las etiquetas y, si ya tenés el contactor, el tester con el contactor suelto.

## Para qué te sirve en Canopilot

- **Cada salida es un relé con un límite.** En las placas Waveshare, 10 A
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare)); en los módulos, el que dice la carcasa, típico
  10 A a 250 V ([07](07-reles.md#teoría-mínima)).
- **Para cargas pesadas o con fuente, mejor no usar el relé.** Un calefactor grande calienta el relé por horas, y un motor
  o un equipo con fuente (como los drivers de las lámparas) arranca con un pico que gasta o suelda el contacto. Mejor un
  contactor o un SSR (relé de estado sólido), y el relé del canal sólo los prende.
- **Lo que no entra, siempre con contactor o SSR:** un calefactor de más de ~1500 W, o un extractor, una lámpara o una
  bomba más grandes que su relé; con motor, contactor AC-3 ([Qué comprar](../guias/que-comprar.md#calefactor)).
- **Es 220 V.** Se cablea con las térmicas bajas y comprobado con el tester ([00](00-seguridad.md#teoría-mínima)). Si
  nunca lo hiciste, lo hace un electricista matriculado ([Qué pedirle al electricista](../guias/que-pedirle-al-electricista.md)).

## Teoría mínima

**De watts a amperes.** Potencia es tensión por corriente, P = V × I ([02](02-tension-corriente-gnd.md#teoría-mínima)).
Al revés, I = P ÷ V: los watts de la etiqueta divididos por los 220 V de la red. 2000 W son ~9 A y 500 W, ~2,3 A
([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)). Si la etiqueta trae los amperes, usá ese número.
Con motor o compresor, usá siempre los A de la etiqueta. Si sólo trae W, la cuenta W ÷ 220 da de menos: no la uses
para decidir.

**Cuándo no alcanza el relé del módulo.** Depende de la carga:

- **Un calefactor** tira lo que da la cuenta, sin parar: es carga continua y el relé está en una caja cerrada. Por
  eso el relé se usa hasta el 80 %: 8 A en uno de 10 A, que a 220 V son 1760 W. Con ~1500 W queda un margen de ~15 %
  para cuando la red sube. Chequealo contra la hoja de datos de tu relé: sus 10 A valen para la tensión y el tipo de
  carga que dice ahí. Más, contactor o SSR
  ([07](07-reles.md#errores-típicos)).
- **Un motor o un compresor** (extractor, ventilador, deshumidificador, bomba) arranca con 5 a 10 veces su corriente
  normal ([07](07-reles.md#teoría-mínima)). El relé se elige por lo que su ficha dice para motores, no por los 10 A de
  la carcasa ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)). Si la ficha no habla de motores, va
  con un contactor AC-3, el de motores.
- **Las lámparas**, mejor con un contactor o un SSR cada una, que prende su relé
  ([Qué comprar › Lámparas](../guias/que-comprar.md#lámparas)). En la instalación de referencia, las 4 suman ~18 A
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)): ~4,5 A cada una. Directo al relé
  van una por relé, si entra su corriente y también el pico que tira el driver al prender: mirá la corriente de
  arranque (inrush) en la hoja del driver, multiplicala por los drivers de ese relé y comparala con lo que admite el
  relé. Si no entra, o si la ficha del relé no da la corriente de arranque, contactor o SSR.
- **Dos equipos en un mismo relé** suman sus corrientes. Mejor dos salidas con la misma Función, que se prenden juntas
  ([Qué comprar › Equipos de clima](../guias/que-comprar.md#equipos-de-clima)).

Si te pasás, el contacto se puede **soldar** y queda cerrado aunque el relé se apague ([07](07-reles.md#teoría-mínima)).

**El contactor** es un relé grande, para cargas pesadas: una bobina que mueve contactos que aguantan mucha más
corriente. La bobina tiene dos bornes, **A1** y **A2**, y su tensión viene impresa en la bobina, a veces en código
([Schneider](https://www.se.com/us/en/faqs/FA110040/), [Schneider](https://www.se.com/us/en/faqs/FA103983/)). No va
a un GPIO: la prende el relé del canal.

**El SSR** (relé de estado sólido) conmuta sin contacto que se gaste. Su entrada (INPUT) casi siempre es de continua
y baja tensión, por ejemplo 3-32 V DC: el relé del canal le pasa el + de la fuente de la placa (5, 12 o 24 V) a su
borne + de entrada, y el − de esa fuente va a su −. **Nunca 220 V en una entrada de continua: lo quema.** Si su
etiqueta dice entrada de alterna (por ejemplo 80-250 V AC), se cablea como la bobina del contactor. Para 220 V de
alterna, la salida (OUTPUT) tiene que ser de alterna, con el disipador que pida su hoja, porque se calienta con la
corriente.

**Su límite depende de la carga.** El fabricante da uno por tipo: **AC-1** para cargas resistivas, como un calefactor,
y **AC-3** para motores. Un LC1D18 de Schneider, por ejemplo, aguanta 18 A con un motor y 32 A con un calefactor
([Schneider](https://www.se.com/uk/en/faqs/FA23926/)). Los modulares (del ancho de una térmica) traen otros
tipos: **AC-7a** para cargas casi resistivas y **AC-7b** para motores domésticos.

**Cómo se conecta su bobina a un canal.** El relé del canal deja de prender la carga y prende la bobina; la carga
pasa a los contactos del contactor.

![La fase pasa por un fusible chico al COM del relé y del NA a A1 del contactor; A2 va al neutro. La carga toma la fase por su fusible, entra por 1/L1 y sale por 2/T1; neutro y tierra van directo](img/16-contactor.svg)

- **La bobina, de 220 V de alterna:** la fase, con un fusible chico antes (recomendado), al COM del relé; el NA (o el NC: el que
  habría llevado la carga) a **A1**; **A2** al neutro del mismo circuito que la fase del COM. Ese fusible es aparte del
  de la carga: el que diga la hoja del contactor.
- **La bobina de alterna va sin diodo:** ahí un diodo hace un corto. Para cuidar el contacto del relé, en A1-A2 va el
  supresor RC o el varistor que vende el fabricante para esa bobina.
- **La carga, en los contactos grandes del contactor:** cortan la fase. Entra por **1/L1** y sale por **2/T1**; **13-14**
  es un contacto auxiliar, no para la carga. Antes de 1/L1, el fusible de la carga: ese fusible y el cable de esa rama
  van para la corriente de la carga. El neutro y la tierra van directos a la carga
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder),
  [Qué pedirle al electricista §2](../guias/que-pedirle-al-electricista.md#2-qué-le-pedís)).
- **Con más de 10 A, ni ficha ni tomacorriente de 10 A:** uno de 20 A, o la carga cableada directo a borneras de esa
  corriente.
- **En la web no cambia nada.** El contactor copia lo que hace el relé. En Equipos, **Configurar CHN** →
  **Normalmente abierto (NA)** o **cerrado (NC)** sigue diciendo cómo cableaste el relé
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)), y los mínimos de un compresor siguen igual.

## Qué pedirle al electricista

Sumalo a tu lista de cargas ([Qué pedirle al electricista §1](../guias/que-pedirle-al-electricista.md#1-antes-de-llamarlo)),
con el contactor al final: «Salida N · calefactor · NA · 220 V · 3000 W · con contactor». Y pedile:

- el contactor en la caja, con bobina de 220 o 230 V y 50 Hz (o 50/60), y para la corriente de tu carga en su tipo:
  AC-1 un calefactor, AC-3 un motor (en uno modular, AC-7a y AC-7b);
- la bobina en el canal y la carga en el contactor, como arriba;
- el fusible de la rama del contactor, con su cable, para la corriente de la carga; y, recomendado, uno chico aparte
  para la bobina, el que diga la hoja del contactor;
- con un motor sin protección térmica propia, un guardamotor o relé térmico regulado a la corriente de su etiqueta;
- el cable y la térmica de la sala para la suma de todas las cargas
  ([§2](../guias/que-pedirle-al-electricista.md#2-qué-le-pedís)).

## Práctica: ¿entra en el relé?

**Necesitás:** las etiquetas de los equipos que van a la Potencia o al Riego y la calculadora del celular. Si ya tenés
el contactor: suelto, sin ningún cable, y el tester ([04 · Multímetro](04-multimetro.md)).

**Hacés:**

1. Por cada equipo, anotá los A de la etiqueta (o los W, si no trae los A) y si tiene motor o compresor.
2. Si sólo tenés los W, dividilos por 220. Con motor o compresor, esa cuenta da de menos: no la uses para decidir.
3. Compará cada resultado con el límite del relé de su canal.
4. En el contactor, leé la tensión de la bobina: está impresa en la bobina, a veces en código.
5. Con el tester en resistencia, medí entre A1 y A2. Si la bobina dice AC/DC o un rango amplio, esta medición no aplica.

**Tenés que ver:**

- **Paso 2:** 2000 W dan ~9 A; 500 W, ~2,3 A.
- **Paso 3:** un calefactor, hasta ~1500 W en un relé de 10 A; más, contactor o SSR: el de 2000 W ya va con
  contactor. Con motor, manda lo que dicen para motores la ficha del equipo y la del relé; si la del relé no habla de
  motores, contactor AC-3.
- **Paso 4:** 220 o 230 V y 50 Hz (o 50/60), o un rango que incluya 220. Ui, Ue, 400 o 690 V son de los contactos, no
  de la bobina. Si dice otra tensión, esa bobina no va a la fase: consultalo con el electricista.
- **Paso 5:** un valor, ni 0 ni lo que marca el tester con las puntas al aire. 0 sería un corto; lo de las puntas al
  aire, la bobina cortada.

## Errores típicos

- **Mirar sólo los watts de un motor.** Arranca con 5 a 10 veces su corriente ([07](07-reles.md#teoría-mínima)).
- **Elegir el contactor por su número más grande.** Con un motor vale el de AC-3, no el de AC-1 (en uno
  modular, el de AC-7b) ([Schneider](https://www.se.com/uk/en/faqs/FA23926/)).
- **Una bobina de otra tensión.** Con la fase de la sala, tiene que decir 220 o 230 V y 50 Hz (o 50/60). Ui, Ue, 400 o
  690 V son de los contactos, no de la bobina.
- **El contactor en el neutro.** Igual que el relé, corta la fase ([00](00-seguridad.md#errores-típicos)).
- **Dos equipos en un mismo relé.** Suman sus corrientes: van en dos salidas.
- **Creer que el contactor protege.** La sobrecorriente la corta la térmica ([00 · Seguridad](00-seguridad.md#teoría-mínima)),
  y la térmica y el cable de la sala tienen que bancar todo junto
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Confiar el calefactor sólo al contactor o al SSR.** Los dos se pueden pegar: el calefactor tiene que tener su
  propio termostato o corte térmico ([Qué comprar › Calefactor](../guias/que-comprar.md#calefactor)).
- **Un motor sin protección térmica propia, cuidado sólo por la térmica.** La térmica de la sala protege el cable, no
  el motor: lleva guardamotor o relé térmico regulado a la corriente de su etiqueta.
- **Tocar el contacto en la web por poner un contactor.** Sigue siendo el del relé.

## Seguí en

- [Qué pedirle al electricista](../guias/que-pedirle-al-electricista.md).
- [Armar el tablero › Lado de 220 V](../guias/armar-el-tablero.md#lado-de-220-v).
- [Qué comprar › Equipos de clima](../guias/que-comprar.md#equipos-de-clima).
- [HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder): las trampas de 220 V.
- [Todas las lecciones](README.md).
