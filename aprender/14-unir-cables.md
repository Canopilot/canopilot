**Español** · [English](14-unir-cables.en.md)

# 14 · Unir cables

Antes, [05 · Soldar](05-soldar.md). Es corta: lo justo para pasar del banco a la caja.

## Para qué te sirve en Canopilot

- **Primero probás todo con Dupont sobre una protoboard,** con el devkit por USB. Si algo está mal, se cambia en un
  segundo.
- **Para instalar, eso pasa a algo que no se suelte:** soldado en una placa perforada, o atornillado en un shield de
  borneras para el devkit.
- **Los cables de la fuente se unen con conectores de palanca tipo Wago.** A cada nodo llegan +5 V y GND al pin
  5V/VIN; qué cable y qué capacitor van: [Qué comprar › Fuentes](../guias/que-comprar.md#fuentes).

## Teoría mínima

**Protoboard.** Por dentro, cada grupo de cinco agujeros en línea está unido, y cada riel largo de los costados
también. Es para probar: un Dupont se sale con un tirón.

**Dupont.** Se compran hechos. Sirven para señales y para el banco; la fuente no va por Dupont.

**Placa perforada.** Es la protoboard, pero soldada ([05](05-soldar.md)). El devkit va enchufado en dos tiras de pines
hembra soldadas, así se saca para cambiarlo. El cable de la fuente entra en una bornera de tornillo soldada a la placa,
y el tirón lo aguanta la caja ([Montaje en una sala húmeda](../guias/montaje-sala-humeda.md)).

**Shield de borneras.** Una placa donde se enchufa el devkit, con una bornera de tornillo por pin: no se suelda. Tiene
que ser para tu devkit, porque cambian los pines y el ancho entre filas; el de CZH-Labs, por ejemplo, sólo garantiza la
DevKitC de Espressif ([hoja D-1356](https://www.czh-labs.com/tmp/madeimg/datasheet/d-1356.pdf)). En un tornillo, el
cable de hilos va retorcido y sin estañar: el estaño cede con el apriete y la unión se afloja
([RepRap](https://reprap.org/wiki/Wire_termination_for_screw_terminals)).

**Conector de palanca (Wago).** Levantás la palanca, metés el cable pelado hasta el fondo y la bajás. Los Wago 221 se
pelan 11 mm
([WAGO 221-415](https://www.wago.com/global/installation-terminal-blocks-and-connectors/splicing-connector-with-levers/p/221-415)).
Entran los de 0,5 y 1 mm² de la fuente; un Dupont es más fino que su mínimo.

![La protoboard por dentro, con cada grupo de 5 agujeros unido y los rieles largos; la placa perforada con pads sueltos, el devkit que se enchufa en dos tiras hembra soldadas y la bornera de la fuente; y el Wago 221: se pela 11 mm, palanca arriba, cable hasta el fondo, palanca abajo, uno para +5 V y otro para GND](img/14-protoboard-wago.svg)

**Faston.** Terminal plano que se enchufa a presión en la pata de un switch, sin soldar. El faston hembra se crimpa en la punta del cable con una crimpadora, y tiene que ser del ancho de la pata: medila antes de comprarlo. Es el de la puerta de la Potencia: si se suelta, la puerta se lee abierta, a propósito, para que la falla quede a la vista ([06](06-gpio-pull-ups.md)).

## Qué entra en cada uno

AWG pasado a mm², con la [tabla AWG](https://en.wikipedia.org/wiki/American_wire_gauge).

| Dónde | Para qué | Sección | Fuente |
|---|---|---|---|
| Protoboard | probar en el banco, por USB | cable rígido de 20 a 29 AWG (≈ 0,5 a 0,06 mm²) y Dupont | [SparkFun](https://www.sparkfun.com/breadboard-full-size-bare.html) |
| Dupont | señales y banco | 26 AWG (≈ 0,13 mm²) | [SparkFun](https://www.sparkfun.com/jumper-wires-premium-6-m-m-pack-of-10.html) |
| Placa perforada | lo definitivo, soldado | componentes y tiras de pines; la fuente, por una bornera | [05](05-soldar.md) |
| Shield de borneras | lo definitivo, sin soldar | la que diga su bornera: cada shield trae la suya | la hoja de tu shield |
| WAGO 221 | unir los cables de la fuente | 0,2 a 4 mm² (0,14 a 4 si es de hilos finos) | [WAGO](https://www.wago.com/global/installation-terminal-blocks-and-connectors/splicing-connector-with-levers/p/221-415) |

## Práctica: probar las uniones con el tester

**Necesitás:** el tester en continuidad, una protoboard, dos Dupont macho-macho, dos conectores Wago 221 de tres o
más entradas, seis pedazos cortos de cable de cobre de 0,5 mm² y el pelacables. Nada enchufado.

**Hacés:**

1. **Protoboard.** Pinchá un Dupont en un agujero y el otro en otro del mismo grupo de cinco. Tocá las puntas libres
   con el tester. Después pasá un Dupont al grupo de al lado y repetí.
2. **Wago.** Pelá 11 mm las puntas. En un Wago uní tres cables: uno es la entrada y dos las salidas, como el +5 V que
   sale a dos nodos. En el otro Wago, lo mismo con los otros tres, como el GND.
3. Tester entre la entrada y cada salida del mismo Wago. Después, entre un cable de un Wago y uno del otro.
4. Tirá suave de cada cable.

**Tenés que ver:**

- **Paso 1:** pita en el mismo grupo; en grupos distintos, no.
- **Paso 3:** pita entre la entrada y cada salida del mismo Wago; entre los dos Wago, **no pita**. Si pitara con la
  fuente, sería un corto entre +5 V y GND.
- **Paso 4:** ningún cable sale, y por la ventanita del Wago se ve el cobre hasta el fondo, sin cobre afuera.

## Del banco a la caja

1. Todo anda en la protoboard, con el devkit por USB.
2. Elegís: placa perforada, si soldás, o shield, si atornillás.
3. Pasás cada cable al mismo pin, de a uno, con el esquema del nodo al lado.
4. La fuente: un Wago para el +5 V y otro para el GND, de ahí a la bornera de cada nodo, y el capacitor de 1000 µF
   entre 5V/VIN y GND en el nodo, respetando la polaridad.
5. Repetís la prueba de la guía de ese nodo, por ejemplo [Armar el Clima](../guias/armar-el-clima.md).

## Si una prueba no da

Cada etapa de una guía de armado termina con una prueba que se mide, y **si no da, no pasás a la siguiente.** Apagá y
desenchufá, revisá la polaridad y cada cable contra el esquema del nodo, probá otro cable USB y, si sigue sin dar,
abrí un issue con la foto de esa etapa ([CONTRIBUTING](../CONTRIBUTING.md)).

## Fotos a sacar

| Qué | Qué tiene que verse |
|---|---|
| La protoboard andando, antes de desarmarla | cada Dupont y el pin del devkit al que va |
| La placa perforada | los dos lados: los componentes y las soldaduras |
| El shield | cada bornera con su cable y su rótulo |
| Cada Wago | el cobre adentro, por la ventanita, y el rótulo +5 V o GND |

## Errores típicos

- **Dejar la protoboard en la sala.** Un Dupont se afloja y el nodo falla a veces sí y a veces no.
- **Pasar la fuente por la protoboard o por un Dupont.** Son para señales y para el banco.
- **Un Dupont en un Wago.** Es más fino que el mínimo del conector.
- **Pelar de menos o de más.** De menos, la palanca muerde el aislante; de más, queda cobre al aire.
- **+5 V y GND en el mismo Wago.** Es un corto de la fuente. Uno por polo, rotulado.
- **Estañar la punta que va a un tornillo.** Se afloja con el tiempo.
- **Un shield que no es para tu devkit.** Medí tu placa antes de comprarlo.
- **El tirón en la soldadura o en la bornera.** Lo aguanta la caja, con un prensacables
  ([Montaje en una sala húmeda](../guias/montaje-sala-humeda.md)).

## Seguí en

- [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md): cajas, prensacables y alivio de tracción.
- [Herramientas mínimas](../guias/herramientas.md).
- La guía de armado de cada nodo, desde [Guías prácticas](../guias/README.md).
- [Todas las lecciones](README.md).
