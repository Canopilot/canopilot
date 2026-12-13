**Español** · [English](armar-el-tablero.en.md)

# Armar el tablero

El tablero es la caja de la **Potencia**. La placa va de una de estas dos formas:

- **Una placa Waveshare, con el ESP32 y los relés juntos.** La recomendada es la ESP32-S3-ETH-8DI-8RO: va por cable
  de red y sus entradas están aisladas. La ESP32-S3-Relay-6CH va por WiFi, con 6 relés. Su banco: [§5](#5-con-una-placa-waveshare).
- **Un devkit ESP32 WROOM con módulos de relés:** uno de 8 (CH1-CH8) y, si hacen falta más salidas, uno de 4 para
  las lámparas (CH1-CH4), y entonces el de 8 pasa a CH5-CH12. Su banco: [§6](#6-con-un-devkit-wroom-y-módulos-de-relés).

Con cualquiera de las dos van, además, la fuente central de 5 V de los nodos, el dim por PWM, la puerta, las borneras y
las protecciones. La caja (§2) y las etapas (§3) son las mismas: sólo cambia la etapa 2, el banco de la placa.

Es la parte más grande del armado y la que más 220 V lleva (el Riego también puede llevarlo). Los pasos de banco del
devkit ya están en [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): acá se manda a ellos, no se repiten.

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md), [04 · Multímetro](../aprender/04-multimetro.md) y
[07 · Relés](../aprender/07-reles.md). Si nunca cableaste 220 V, la parte de 220 V de la etapa 4 la hace un
electricista matriculado.

## 1. Lista de materiales

De [HARDWARE](../docs/HARDWARE.md), el [PINOUT](../Nodos/Potencia/PINOUT.md) y el [README](../Nodos/Potencia/README.md)
de la Potencia, y la lista de su web.

### Electrónica (baja tensión)

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1 (+1 de repuesto) | La placa: Waveshare ESP32-S3-ETH-8DI-8RO (la recomendada) o ESP32-S3-Relay-6CH; o un devkit ESP32-WROOM-32, de 38 o 30 pines | el nodo | §5; HARDWARE §1 |
| Con el devkit, según las salidas usadas | Módulos de 4 u 8 relés, disparo en bajo, con jumper JD-VCC; contactos de 10 A a 250 V (mirá la carcasa) | cada relé al GPIO de su canal; CH1-CH4 son lámparas (con 8 + 4, van en el módulo de 4) | PINOUT, web |
| 1, con el devkit | Capacitor electrolítico de 1000 µF, de 10 V o más: el riel es de 5 V, como en Clima | entre VIN y GND del nodo | HARDWARE §3 |
| 1 | Transistor 2N2222 (TO-92), con una de 1 kΩ (base) y una de 10 kΩ (base-emisor) | el dim por PWM (GPIO32 en el devkit; en la Waveshare, §5) | PINOUT › Dim por PWM |
| 1 | Switch de puerta de microondas, NA (normal abierto; en el switch dice NO), 16 A | la puerta de la sala | README › La puerta |
| — | Cable de 2 hilos con faston hembra del ancho de las patas del switch (medilas) | del switch al nodo | README › La puerta |
| 1, con el devkit | Resistencia de 1 kΩ, de GPIO35 a 3V3, **obligatoria** con el devkit (la 8DI-8RO no la lleva; la Relay-6CH, sólo con cable largo) | pull-up de la puerta | README › La puerta |
| 1 (opcional, con el devkit) | Capacitor de 100 nF, de GPIO35 a GND | si el cable de la puerta corre al lado de 220 V | README › La puerta |
| — | Placa perforada para el 2N2222 y las resistencias | | PINOUT; el tamaño, a elección |
| — | Hilos sueltos de cable UTP | puentes y conexiones cortas | PINOUT |
| — | Bornera de tornillo para placa, soldada a la placa perforada: 5 V, puerta, DIM | | una posición por cable ([14 · Unir cables](../aprender/14-unir-cables.md)) |
| — | Ficha RJ45 hembra para placa, para el DIM: pines 3 (`DIM+`) y 5 (`DIM−`) | | PUESTA §1.7 |

### Alimentación

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1, con la Waveshare | Fuente de 12 o 24 V y 1 A o más, a la bornera de la placa (acepta de 7 a 36 V) | la placa | [Qué comprar](que-comprar.md#fuente-de-12-o-24-v-de-la-potencia-waveshare) |
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V. Con tiradas de más de 10 m, de 12 V y 3 A, y un buck por nodo (el de la Potencia, en esta caja) | todos los nodos; con el devkit, esta caja lleva además las bobinas, ~1 A con los 12 relés prendidos | HARDWARE §3, PINOUT; con 5 V, en esta caja |
| — | Salidas de 5 V hacia los nodos: un cable de dos polos a cada uno, de 0,5 mm² por polo (1 mm² al riego). Con la fuente en esta caja, la Potencia se alimenta adentro con cable corto | | HARDWARE §3; se unen con Wago ([14 · Unir cables](../aprender/14-unir-cables.md)) |
| 1 (para el banco, con el devkit) | Fuente cerrada de 5 V y 2 A o más | las etapas 2 y 3, sin la fuente central | criterio de esta guía |

### Lado de 220 V

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1 | Caja IP65, con prensacables | todo | HARDWARE §5, web |
| 1 | Diferencial de 30 mA, arriba del tablero | personas | HARDWARE §5, web |
| — | Térmica | cables y cargas: con el DIM abierto, las lámparas van al 100 % ([cuánto suma](que-pedirle-al-electricista.md#2-qué-le-pedís)) | PUESTA §1.7; cantidad y calibre, los decide quien instala ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)) |
| — | Fusibles cerámicos, antes de cada carga | | HARDWARE §5, web; el calibre, según cada carga (HARDWARE §6) |
| — | Borneras de 220 V, para fase, neutro y tierra de cada carga | | una por cable; el tipo lo elige quien instala (HARDWARE §6) |
| — | Para un equipo que viene con ficha (deshumidificador, calefactor): un tomacorriente por salida, cableado a sus borneras, o se corta la ficha y sus tres cables van a las borneras | la fase pasa por el relé (COM–NA o COM–NC); el neutro y la tierra van directos. Las fichas no fijan cuál es la fase: se busca con un buscapolo. Con más de 10 A, ni ficha ni tomacorriente de 10 A: uno de 20 A, o la carga cableada directo a borneras de esa corriente | cuál de las dos, lo decide quien instala (HARDWARE §6) |
| — | Cable de 220 V | | la sección, según la corriente de cada carga (HARDWARE §6) |
| 1 (si hace falta) | Contactor | una carga que no entra en el relé. Un calefactor, hasta el 80 % del relé: en uno de 10 A, hasta ~1500 W | README › Qué hace cada salida |
| 1 (recomendada) | Alarma de CO₂ independiente, con contacto | en serie con la válvula, en su salida (CH7 de fábrica); sin alarma, la salida va directo a la válvula | [La alarma de CO₂](alarma-co2.md) |
| — | Válvula de CO₂: solenoide normal cerrada, de resorte, rosca NPT (no BSP). Una con capacitor de cierre no sirve | CH7 de fábrica (CH6 en la Relay-6CH), o la que elijas en Equipos | de 220 V o de 12 V DC ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)); la de 12 V DC lleva su fuente, diodo y fusible ([Qué comprar](que-comprar.md#electroválvula-de-co₂)); la corriente, la de su hoja |

## 2. Distribución en la caja

**Dos zonas que no se mezclan:**

- **Baja tensión:** el ESP32, la placa perforada (2N2222 y resistencias), el capacitor, la fuente del lado de
  5 V, la tira de los IN de los módulos y la bornera de baja tensión.
- **220 V:** la entrada de la fuente, las protecciones, los bornes de contacto de los relés (COM, NA y NC) y las borneras
  de las cargas.

![Las dos zonas del tablero: baja tensión y 220 V, con los módulos a caballo y las entradas separadas](img/tablero-zonas.svg)

Entre las dos zonas, una separación física: un tabique, un canal de cables o, como mínimo, un espacio que ningún
cable cruce. Es un criterio de esta guía; la distancia la decide quien instala
([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).

**En cada módulo de relés,** las bobinas y los contactos ya están en lados distintos: los IN de un lado, los bornes de
carga del otro. Los cables de 5 V salen por el lado de los IN, y los de 220 V, por el de los bornes. Ninguno cruza por
encima del módulo.

**El DIM y la puerta** son baja tensión al lado de bornes de 220 V: sin pelos sueltos
([por qué](que-pedirle-al-electricista.md#3-qué-le-mostrás)). Con el devkit, si el cable de la puerta corre al lado de
los de 220 V, sumá los 100 nF ([README › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

**Por dónde entran los cables:** cada cable, por su prensacables
([Montaje en una sala húmeda](montaje-sala-humeda.md)). Los de baja tensión (5 V a los nodos, DIM y
puerta) por un lado, y los de 220 V por otro: es un criterio de esta guía, para que no se crucen al abrir la caja.

**Acceso sin desarmar** al USB y a los botones de la placa (BOOT y EN en el devkit)
([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales): es el mismo criterio).

**Cómo se rotula:**

- **Cada salida, en su bornera:** canal, equipo asignado en Equipos y contacto. Por ejemplo, «CH6 · Salida 6 · equipo asignado
  · NA» o «CH8 · Salida 8 · equipo asignado · **NC**» (CH8 tiene contacto NC; elegí ahí un equipo que convenga que siga andando sin 5 V). Los nombres y las Funciones, como en
  [PUESTA §1.4b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas).
- **Cada cable, en los dos extremos,** con lo mismo.
- **Las protecciones:** a qué carga va cada térmica o fusible.
- **La bornera de baja tensión:** 5 V, GND, DIM+, DIM−, puerta.
- **CH1 y CH2 son Lámparas de fábrica** (con el devkit, CH1 a CH4): con [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos), el master las prende todas, una tras otra, con el horario. Antes de cablear
  en una de ellas algo que no sea una lámpara, en la web del nodo desmarcá **Salida N en Lámparas** (por ejemplo,
  **Salida 3 en Lámparas**).
- **En la tapa:** el nombre del nodo en Canopilot, la fecha y qué salidas están ocupadas.

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** Hasta la etapa 4, todo va
**sin 220 V**: la Waveshare, con su fuente de 12 o 24 V; el devkit, por USB o con una fuente de 5 V aparte que dé las
bobinas (~1 A con los 12 relés) más el ESP32. Una fuente cerrada de 5 V y 2 A o más sirve; la central, con sus bornes de 220 V al aire, no
va al banco. Con fuente aparte, GND común; y el devkit, por USB o por VIN, nunca por los dos a la vez
([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**Banco y definitivo:** en la mesa, los IN de los módulos y la placa perforada se prueban con Dupont. Para la caja,
el 2N2222 y sus resistencias van soldados en la placa perforada, con la bornera de tornillo soldada. Pasalo pin por
pin, de a uno, con el esquema al lado, y repetí la prueba de la etapa
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)).

**Si una prueba no da,** no pasás a la siguiente: [14 · Unir cables › Si una prueba no da](../aprender/14-unir-cables.md#si-una-prueba-no-da).

### Etapa 1 · La caja, sin electrónica

- **Qué se hace:** fijar los módulos, el devkit, la placa perforada y la fuente en su lugar según §2. Agujeros y
  prensacables.
- **Prueba:** sin nada conectado, el devkit entra con el cable USB puesto y la tapa cierra sin apretar cables.

### Etapa 2 · La placa y su banco, sin cargas

- **Con la Waveshare:** el banco de [§5.1](#51-esp32-s3-eth-8di-8ro) (8DI-8RO) o de [§5.2](#52-esp32-s3-relay-6ch)
  (Relay-6CH), entero: grabar, salidas, válvula, puerta, alta y Lámparas.
- **Con el devkit:** [§6.1 a §6.3](#6-con-un-devkit-wroom-y-módulos-de-relés): los módulos cableados, el grabado con el
  banco de relés, y la placa del dim y la puerta.

### Etapa 3 · La salida de 5 V a los nodos

- **Qué se hace:** las salidas de 5 V y GND de la fuente central hacia los nodos, con un Wago para el +5 V y otro para
  el GND, con alivio de tracción y rotuladas.
- **Prueba:** sin energía y sin nodos conectados, el multímetro en continuidad **no pita** entre +5 V y GND en ninguna
  salida, y pita entre el +5 V de cada salida y el + de la fuente.

![Fuente central de 5 V y 5 A en la caja de la Potencia, Wago +5 V y Wago GND, y un cable a cada nodo con 1000 µF; a más de 10 m, fuente de 12 V y un buck LM2596 por nodo](img/alimentacion-5v.svg)

### Etapa 4 · 220 V (al final, con las térmicas bajas)

Si nunca cableaste 220 V, la parte de 220 V la hace un electricista matriculado
([qué pedirle](que-pedirle-al-electricista.md)). Lo demás lo hacés vos.

**Antes del electricista (vos):**

1. [§1.4](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): el deshumidificador, **antes** de cablearlo.
2. Con el devkit, además, [§6.4](#64-antes-del-electricista-con-el-devkit): el alta, el reinicio, el escalonado y la
   carga máxima. Con la Waveshare ya están en su banco.

**220 V (el electricista):**

1. Las protecciones, la entrada de la fuente y la tierra, con lo que mide antes de energizar
   ([Qué pedirle al electricista](que-pedirle-al-electricista.md#4-qué-tiene-que-medir)).
2. [§1.7](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): las cargas (con la Waveshare, en los canales de [§5.1](#51-esp32-s3-eth-8di-8ro)).
   CH8 en **COM–NC**, y la válvula, con el contacto de la alarma en serie si la tenés.

**Después (vos):**

1. [§1.7b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): el dim, con un solo driver primero.
2. [§1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): antes de conectar la garrafa.
3. [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos): las Lámparas en el master y, con el sensor de luz y el DIM, sus dos reglas.

**Pruebas que se miden:**

- Con todo apagado, la tierra tiene continuidad hasta cada carga y cada parte metálica.
- Al energizar, la fuente central da 5,1-5,2 V en sus bornes. Si no, se ajusta
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- Lo que dice «Bien» en cada paso de PUESTA.

## 4. Fotos de control

Una carpeta por tablero, con las fotos nombradas por etapa (por ejemplo `E2-in-modulo8.jpg`). Son para revisar
después lo que la caja cerrada ya no deja ver.

| Etapa | Qué fotografiar |
|---|---|
| 1 | La caja con todo fijado, antes de cablear. Las dos zonas marcadas. |
| 2 | La tarjeta de la Potencia en Más → Equipos, donde se lea la IP. La placa perforada de los dos lados, componentes y soldaduras: que se lea el 2N2222 y las resistencias. Con la Waveshare, la placa de frente, donde se lean los canales. Con el devkit, además: cada módulo de frente, con la serigrafía y la carcasa de un relé donde se lea la corriente; el jumper JD-VCC **sacado**; la tira de los IN de cada módulo, con los cables y su GPIO; VCC y JD-VCC; el capacitor, donde se vea la polaridad; los pines del devkit, del lado de la serigrafía. |
| 3 | Las salidas de 5 V rotuladas, con su alivio de tracción. |
| 4 | Con el devkit, el multímetro en VIN con los 12 relés prendidos, antes del electricista. Cada bornera de carga, con su rótulo. CH8 en NC. El contacto de la alarma en serie con la salida de la válvula, si la tenés. Las protecciones, con el calibre a la vista. La tierra. Los prensacables. La caja cerrada. |
| Cada prueba | El multímetro en el punto medido, con el número legible: VIN, los 5,1-5,2 V de la fuente, el DIM. |

## 5. Con una placa Waveshare

Traen el ESP32 y los relés (COM, NA y NC, de 10 A) en una placa: no llevan devkit, módulos de relés, capacitor ni la
fuente de 5 V del tablero ([PINOUT › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)). La caja (§2),
la salida de 5 V a los otros nodos (etapa 3) y el lado de 220 V (etapa 4) son iguales. El banco de cada placa es su
etapa 2 y reemplaza a PUESTA §1.0 a §1.3b, §1.4b, §1.5 y §1.6, que son del devkit. Todo va sin 220 V y sin cargas, con
el tester en continuidad entre COM y NA del canal que se indica.

### 5.1 ESP32-S3-ETH-8DI-8RO

La recomendada: va por cable de red y sus 8 entradas están aisladas.

- **Materiales:** la placa; una fuente de 12 o 24 V y 1 A o más, que entra por la bornera de la placa (acepta de 7 a
  36 V; [Qué comprar › Fuente de la Potencia Waveshare](que-comprar.md#fuente-de-12-o-24-v-de-la-potencia-waveshare));
  un cable de red hasta el router; el 2N2222 con sus dos resistencias y el switch de la puerta, como en §1. La puerta
  no lleva resistencia.
- **Canales de fábrica:** CH1 y CH2, **Lámparas** (CH3 y CH4 se suman marcando **Salida N en Lámparas** en la web
  del nodo); CH7, la válvula de CO₂; CH8, contacto NC; los demás, libres.

**Banco:**

1. **Grabar.** En [canopilot.com](https://canopilot.com), tarjeta de la Potencia, **Grabar**, placa «Waveshare
   ESP32-S3-ETH-8DI-8RO (o POE-ETH)». Enchufá la placa por USB, tocá **Conectar**, elegí su puerto e **Install**. No
   pide WiFi. Después, el cable de red al router y la fuente en la bornera. Comprobá: en **Más → Equipos** aparece
   `cp-potencia` como **Nuevo**, con su IP: anotala.
2. **Arranque en frío.** Cortá la fuente de la placa, esperá 10 s y volvé. Bien:
   - CH1 a CH7, con COM–NA abierto: la receta arranca con todos los relés apagados y **Lámparas** no se prende sola;
   - CH8, con COM–NC cerrado mientras la placa está sin energía y **abierto** apenas arranca la receta: con la
     **Salida 8** apagada, su bobina queda energizada.
3. **Salidas.** En `http://<IP>/`, prendé y apagá **Salida 3**, **Salida 4**, **Salida 5** y **Salida 6**: el canal pita
   al prender y deja de pitar al apagar. **Salida 8** va al revés: entre COM y NA pita con la salida apagada.
4. **Válvula (CH7).** Prendé **Valvula CO2**: CH7 cierra COM–NA y, sin tocar nada, **abre solo a los 30 s**.
5. **Puerta.** Antes de cablearlo, el switch con el tester, como en [PUESTA §1.3b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas). Va
   entre DI1 y su GND, sin resistencia. Bien: en la web del nodo, **Puerta** dice cerrada con la puerta cerrada,
   abierta al abrirla 1-2 cm y abierta con un faston suelto. Si lee al revés, tildá **Invertir puerta** en la web del nodo;
   invertida, un faston suelto se lee cerrada.
6. **Alta y Lámparas.** Dala de alta como en [PUESTA §1.4b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas), con los canales de la tabla de
   abajo. Antes del alta, **Lámparas** no prende desde la web del nodo: el master le da permiso sólo a un equipo
   dado de alta. Después, en `http://<IP>/`, apagá **Lámparas**: CH1 y CH2 abren juntos. Prendela: CH1 cierra y, 2 s
   después, CH2 (**Espera entre lámparas**: 2 s de fábrica en esta placa). **Escalonar lámparas** viene tildado:
   dejalo así.
7. **Reinicio.** Con **Lámparas** prendida y el tester en COM–NA de CH1, tocá **Reiniciar** en la web del nodo. Bien:
   cuando vuelve la receta, CH1 a CH7 quedan abiertos y **Lámparas** queda apagada hasta que la prendas vos o el
   master. Después, prendé **Valvula CO2** y reiniciá igual: CH7 queda abierto y no vuelve a cerrar solo; como el
   pulso quedó cortado, **Valvula CO2** no vuelve a abrir hasta 15 min después. *(Lo que hace la receta; sin medir
   en banco.)*

**Dim:** el 2N2222 como en el devkit, con la base (por su 1 kΩ) a GPIO1, pin 23 del conector 2x14, y el emisor al GND
de ese conector. Se prueba en la etapa 4, en [PUESTA §1.7b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas), con GPIO1 en lugar de
GPIO32.

**Canales:** en el alta (paso 6) y al cablear (etapa 4, PUESTA §1.7) van estos, que repiten los del devkit donde se
puede; la Función se cambia en Equipos:

| Canal | Carga | Contacto |
|---|---|---|
| CH1 y CH2 | lámparas 1 y 2 | COM–NA |
| CH3 y CH4 | lámparas 3 y 4 (marcando **Salida 3 en Lámparas** y **Salida 4 en Lámparas**), o la Función que les elijas | COM–NA |
| CH5 y CH6 | la Función que les elijas | COM–NA |
| CH7 | válvula de CO₂ (de fábrica); con alarma, su contacto en serie | COM–NA |
| CH8 | la Función que le elijas, para algo que tenga que seguir andando con el relé suelto | **COM–NC** |

### 5.2 ESP32-S3-Relay-6CH

Va por WiFi, con 6 relés y sin entradas propias: la puerta y el dim van a su conector de expansión H1. Para una
Potencia que no se puede caer conviene la 8DI-8RO: va por cable y sus entradas están aisladas.

- **Materiales:** la placa; la misma fuente de 12 o 24 V que la 8DI-8RO, por su bornera (acepta de 7 a 36 V); el
  2N2222 con sus dos resistencias y el switch de la puerta, como en §1; una resistencia de 1 kΩ, sólo si el cable de
  la puerta es largo.
- **Canales de fábrica:** CH1 y CH2, **Lámparas** (CH3 y CH4 se suman marcando **Salida N en Lámparas**); CH6, la
  válvula de CO₂ (no hay CH7); todos con contacto NA. Para un equipo en NC, como la ventilación, cablealo en COM–NC y
  tildá **Salida N NC** en la web del nodo (por ejemplo, **Salida 5 NC**).
- **No uses** GPIO21 (es el buzzer) ni GPIO38 (el LED).

**Banco:** los mismos pasos que en la 8DI-8RO, con estas diferencias:

1. **Grabar:** placa «Waveshare ESP32-S3-Relay-6CH». Al final le pasás la WiFi
   ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Comprobá: en **Más → Equipos** aparece
   `cp-potencia` como **Nuevo**, con su IP: anotala.
2. **Arranque en frío:** CH1 a CH6, con COM–NA abierto. No tiene canal NC de fábrica.
3. **Salidas:** **Salida 3**, **Salida 4** y **Salida 5**.
4. **Válvula:** en CH6.
5. **Puerta:** el switch entre GPIO4 del conector H1 y GND de H1. Usa la resistencia interna del ESP32-S3; con un
   cable largo, sumá la de 1 kΩ entre GPIO4 y 3V3. Lo que se comprueba es igual.
6. **Alta y Lámparas:** CH2 cierra 60 s después de CH1 (la espera de fábrica en esta placa).
7. **Reinicio:** igual; en la válvula, CH6 en lugar de CH7.

**Dim:** la base del 2N2222 (por su 1 kΩ) a GPIO5 del conector H1, y el emisor al GND de H1.

**Canales:** CH1 y CH2, lámparas; CH3 y CH4, lámparas 3 y 4 o dos equipos; CH5, otro equipo; CH6, la
válvula de CO₂, con el contacto de la alarma en serie si la tenés.

## 6. Con un devkit WROOM y módulos de relés

El ESP32 en un devkit, con un módulo de 8 relés (CH1-CH8) y, si hacen falta más salidas, uno de 4 para las lámparas
(CH1-CH4); con los dos, el de 8 pasa a CH5-CH12. Es la
etapa 2 con el devkit, más lo que va antes del electricista; cada paso de banco está en
[PUESTA §1](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas).

### 6.1 El ESP32 y los módulos, cableados

- **Qué se hace** ([PUESTA §1.0](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas),
  [PINOUT › Módulos](../Nodos/Potencia/PINOUT.md#módulo-de-8-relés-disparo-en-bajo)):
  - sacar los jumpers JD-VCC;
  - los IN al GPIO de cada canal. **Con un solo módulo:** el de 8 en CH1-CH8 (IN1 a IN8 a GPIO16, 17, 18, 19, 21, 22, 23
    y 25) y el de 4 solo, en CH1-CH4 (IN1 a IN4 a GPIO16, 17, 18 y 19). **Con 8 + 4:** el de 4 a CH1-CH4 (las lámparas,
    GPIO16 a 19) y el de 8 a CH5-CH12 (IN1 a IN8 a GPIO21, 22, 23, 25, 13, 33, 4 y 27), así que la válvula de CO₂ (CH7)
    queda en el IN3 del de 8 y CH8 (COM-NC) en su IN4. Si empezás con un solo módulo de 8 y después sumás el de 4, los
    cables del de 8 se corren a CH5-CH12;
  - VCC a 3V3 y JD-VCC a 5 V;
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad.
- **Prueba:** [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) en cada módulo, antes de grabar. Anotá «disparo en bajo» o
  «en alto», y la corriente impresa en la carcasa de los relés.
- **Si dispara en alto:** el grabado del navegador no sirve. Cambiá `reles_invertidos` a `"false"` (línea 9 de
  `Nodos/Potencia/potencia.yaml`) y grabá con ESPHome
  ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)). En bajo, lo común, seguí con el navegador.

### 6.2 Grabar y el banco de relés

- **Qué se hace:** grabar la receta y pasar el banco de los relés, todavía sin cargas.
- **Prueba:**
  1. Grabar: en [canopilot.com](https://canopilot.com), tarjeta de la Potencia, **Grabar**, placa «DevKit ESP32, de
     38 o 30 pines». Enchufá el devkit por USB, tocá **Conectar**, elegí su puerto e **Install**; al final le
     pasás la WiFi ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Comprobá: en
     **Más → Equipos** aparece `cp-potencia` como **Nuevo**, y su tarjeta muestra la IP: anotala.
  2. Después, [§1.2](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) (arranque en frío). Lo que prende **Lámparas** (§1.5, §1.6 y la
     medición con todo prendido) va en §6.4, después del alta: antes, el master no le da permiso a Lámparas.

### 6.3 La placa de baja tensión: dim y puerta

- **Qué se hace** ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)):
  - el 2N2222 con sus dos resistencias. Sus patas cambian según el fabricante: seguí la hoja de datos del que tenés;
  - el pull-up de 1 kΩ de la puerta, y los 100 nF si van.
- **Prueba:**
  - [§1.3](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas), la válvula, con «Valvula CO2» ON desde la web del nodo (se corta sola a los 30 s).
  - [§1.3b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas), la puerta.
  - El dim no se puede probar sin un driver de las lámparas: queda para la etapa 4.

### 6.4 Antes del electricista, con el devkit

1. [§1.4b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): el alta de la Potencia en **Más → Equipos**.
2. [§1.5](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) (reinicio) y [§1.6](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) (escalonado).
3. La carga máxima, todavía sin 220 V: con el devkit por VIN, sin USB, y las bobinas de la misma fuente. En la web del
   nodo, `http://<IP>/`: destildá **Escalonar lámparas** y prendé **Lámparas**. Las **Salida 5, 6, 9, 10, 11 y 12**, desde
   Estado → Salidas del master con **ON** (desde la web del nodo, el master apaga en segundos las que tienen Función:
   quedan prendidas sin dueño; un compresor puede tardar hasta 5 min, su mínimo apagado); las que no aparecen ahí,
   desde la web del nodo. **Salida 8** apagada (CH8 es NC: con la salida apagada, su bobina está energizada; si el
   master la prende, **OFF** en Estado). Por último prendé **Valvula CO2** en la web del nodo, que se apaga sola a los
   30 s. Dentro de esos 30 s, medí entre VIN y GND del devkit. Con la fuente en 5,1-5,2 V tiene que dar 4,8 V o más
   (criterio de esta guía): menos dice que un cable o un borne no da. El regulador pide ~4,3 V
   ([02](../aprender/02-tension-corriente-gnd.md)); lo demás es margen. Después, **AUTO** en las que manejaste desde
   Estado y volvé a tildar **Escalonar lámparas**.

## Seguí en

- [Checklist de puesta en marcha](checklist-puesta-en-marcha.md): para imprimir y marcar cada paso.
- [PINOUT de Potencia](../Nodos/Potencia/PINOUT.md) y [README de Potencia](../Nodos/Potencia/README.md).
- [Todas las guías](README.md).
