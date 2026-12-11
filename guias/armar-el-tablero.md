**Español** · [English](armar-el-tablero.en.md)

# Armar el tablero

El tablero es la caja de la **Potencia**. Adentro van:

- el ESP32 WROOM;
- los módulos de relés: uno de 8 (CH1-CH8) y, si hacen falta más salidas, uno de 4 (CH9-CH12);
- la fuente central de 5 V;
- el dim por PWM;
- las borneras y las protecciones.

**Con una placa Waveshare** (la ESP32-S3-ETH-8DI-8RO, la recomendada, o la ESP32-S3-Relay-6CH), las etapas 2 a 4
cambian: seguí [§5](#5-con-una-placa-waveshare), que trae su banco completo. La distribución en la caja y el lado de
220 V son iguales.

Es la parte más grande del armado y la que más 220 V lleva (el Riego también puede llevarlo). Esta guía ordena el trabajo en etapas. Los pasos de banco ya
están en [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.md): acá se manda a ellos, no se repiten.

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md), [04 · Multímetro](../aprender/04-multimetro.md) y
[07 · Relés](../aprender/07-reles.md). Si nunca cableaste 220 V, la parte de 220 V de la etapa 6 la hace un
electricista matriculado.

## 1. Lista de materiales

De [HARDWARE](../docs/HARDWARE.md), el [PINOUT](../Nodos/Potencia/PINOUT.md) y el [README](../Nodos/Potencia/README.md)
de la Potencia, y la lista de su web.

### Electrónica (baja tensión)

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1 (+1 de repuesto) | Devkit ESP32-WROOM-32, de 38 o 30 pines | el nodo | HARDWARE §1 |
| Según las salidas usadas | Módulos de 4 u 8 relés, disparo en bajo, con jumper JD-VCC; contactos de 10 A a 250 V (mirá la carcasa) | cada relé al GPIO de su canal; CH1-CH4 son lámparas | PINOUT, web |
| 1 | Capacitor electrolítico de 1000 µF, de 10 V o más: el riel es de 5 V, como en Clima | entre VIN y GND del nodo | HARDWARE §3 |
| 1 | Transistor 2N2222 (TO-92), con una de 1 kΩ (base) y una de 10 kΩ (base-emisor) | el dim por PWM, en GPIO32 | PINOUT › Dim por PWM |
| 1 | Switch de puerta de microondas, NA (normal abierto; en el switch dice NO), 16 A | la puerta de la sala | README › La puerta |
| — | Cable de 2 hilos con faston hembra del ancho de las patas del switch (medilas) | del switch al nodo | README › La puerta |
| 1 | Resistencia de 1 kΩ, de GPIO35 a 3V3, **obligatoria** | pull-up de la puerta | README › La puerta |
| 1 (opcional) | Capacitor de 100 nF, de GPIO35 a GND | si el cable de la puerta corre al lado de 220 V | README › La puerta |
| — | Placa perforada para el 2N2222 y las resistencias | | PINOUT; el tamaño, a elección |
| — | Hilos sueltos de cable UTP | puentes y conexiones cortas | PINOUT |
| — | Bornera de tornillo para placa, soldada a la placa perforada: 5 V, puerta, DIM | | una posición por cable ([14 · Unir cables](../aprender/14-unir-cables.md)) |
| — | Ficha RJ45 hembra para placa, para el DIM: pines 3 (`DIM+`) y 5 (`DIM−`) | | PUESTA §1.7b |

### Alimentación

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V. Con tiradas de más de 10 m, de 12 V y 3 A, y un buck por nodo (el de la Potencia, en esta caja) | todos los nodos; esta caja lleva las bobinas, ~1 A con los 12 relés prendidos | HARDWARE §3, PINOUT; con 5 V, en esta caja |
| — | Salidas de 5 V hacia los nodos: un cable de dos polos a cada uno, de 0,5 mm² por polo (1 mm² al riego). Con la fuente en esta caja, la Potencia se alimenta adentro con cable corto | | HARDWARE §3; se unen con Wago ([14 · Unir cables](../aprender/14-unir-cables.md)) |
| 1 (para el banco) | Fuente cerrada de 5 V y 2 A o más | las etapas 2 a 5, sin la fuente central | criterio de esta guía |

### Lado de 220 V

| Cant. | Qué | Para qué | De dónde |
|---|---|---|---|
| 1 | Caja IP65, con prensacables | todo | HARDWARE §5, web |
| 1 | Diferencial de 30 mA, arriba del tablero | personas | HARDWARE §5, web |
| — | Térmica | cables y cargas: con el DIM abierto, las lámparas van al 100 %: sumá la corriente de las etiquetas de las tuyas (en la instalación de referencia, ~18 A las 4), más el deshumidificador y el aire | PUESTA §1.7; cantidad y calibre, los decide quien instala ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)) |
| — | Fusibles cerámicos, antes de cada carga | | HARDWARE §5, web; el calibre, según cada carga (HARDWARE §6) |
| — | Borneras de 220 V, para fase, neutro y tierra de cada carga | | una por cable; el tipo lo elige quien instala (HARDWARE §6) |
| — | Para un equipo que viene con ficha (deshumidificador, calefactor): un tomacorriente por salida, cableado a sus borneras, o se corta la ficha y sus tres cables van a las borneras | la fase pasa por el relé (COM–NA o COM–NC); el neutro y la tierra van directos. Las fichas no fijan cuál es la fase: se busca con un buscapolo | cuál de las dos, lo decide quien instala (HARDWARE §6) |
| — | Cable de 220 V | | la sección, según la corriente de cada carga (HARDWARE §6) |
| 1 (si hace falta) | Contactor | una carga que no entra en el relé: 2000 W a 220 V son ~9 A, al límite de un relé de 10 A | README › Qué hace cada salida |
| 1 (recomendada) | Alarma de CO₂ independiente, con contacto | en serie con la válvula, en CH7; sin alarma, CH7 va directo a la válvula | [La alarma de CO₂](alarma-co2.md) |
| — | Válvula de CO₂: solenoide normal cerrada, de resorte, rosca NPT (no BSP). Una con capacitor de cierre no sirve | CH7 | conviene de 220 V ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)); la corriente, la de su hoja |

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

**El DIM y la puerta** son baja tensión, pero en la bornera quedan al lado de bornes de 220 V: sin pelos sueltos
([PUESTA §1.7](../docs/PUESTA-EN-MARCHA.md)). Si el cable de la puerta corre al lado de los de 220 V, sumá los 100 nF
([README › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

**Por dónde entran los cables:** cada cable, por su prensacables
([Montaje en una sala húmeda](montaje-sala-humeda.md)). Los de baja tensión (5 V a los nodos, DIM y
puerta) por un lado, y los de 220 V por otro: es un criterio de esta guía, para que no se crucen al abrir la caja.

**Acceso sin desarmar** al USB y a los botones BOOT y EN del devkit
([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales): es el mismo criterio).

**Cómo se rotula:**

- **Cada salida, en su bornera:** canal, equipo asignado en Equipos y contacto. Por ejemplo, «CH6 · Salida 6 · deshumidificador
  · NA» o «CH8 · Salida 8 · equipo asignado · **NC**» (CH8 tiene contacto NC; elegí ahí un equipo que convenga que siga andando sin 5 V). Los nombres y los roles, como en
  [PUESTA §1.6b](../docs/PUESTA-EN-MARCHA.md).
- **Cada cable, en los dos extremos,** con lo mismo.
- **Las protecciones:** a qué carga va cada térmica o fusible.
- **La bornera de baja tensión:** 5 V, GND, DIM+, DIM−, puerta.
- **CH1 a CH4 son Lámparas de fábrica** (en la Waveshare, CH1 y CH2): el master las prende todas, una tras otra, con el horario. Antes de cablear
  en una de ellas algo que no sea una lámpara, en la web del nodo desmarcá **Salida N en Lámparas** (por ejemplo,
  **Salida 3 en Lámparas**).
- **En la tapa:** el nombre del nodo en Canopilot, la fecha y qué salidas están ocupadas.

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** Hasta la etapa 6, todo va
**sin 220 V**: el ESP32 se alimenta por USB, o con una fuente de 5 V aparte que dé las bobinas (~1 A con los 12
relés) más el ESP32. Una fuente cerrada de 5 V y 2 A o más sirve; la central, con sus bornes de 220 V al aire, no
va al banco. Con fuente aparte, GND común; y el devkit, por USB o por VIN, nunca por los dos a la vez
([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**Banco y definitivo:** en la mesa, los IN de los módulos y la placa perforada se prueban con Dupont. Para la caja,
el 2N2222 y sus resistencias van soldados en la placa perforada, con la bornera de tornillo soldada. Pasalo pin por
pin, de a uno, con el esquema al lado, y repetí la prueba de la etapa
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)).

**Si una prueba no da:** apagá y desenchufá, revisá la polaridad y cada cable contra el PINOUT, probá otro cable USB
y, si sigue sin dar, abrí un issue con la foto de esa etapa ([CONTRIBUTING](../CONTRIBUTING.md)).

### Etapa 1 · La caja, sin electrónica

- **Qué se hace:** fijar los módulos, el devkit, la placa perforada y la fuente en su lugar según §2. Agujeros y
  prensacables.
- **Prueba:** sin nada conectado, el devkit entra con el cable USB puesto y la tapa cierra sin apretar cables.

### Etapa 2 · El ESP32 y los módulos, cableados

- **Qué se hace** ([PUESTA §1.0](../docs/PUESTA-EN-MARCHA.md),
  [PINOUT › Módulos](../Nodos/Potencia/PINOUT.md#módulo-de-8-relés-disparo-en-bajo)):
  - sacar los jumpers JD-VCC;
  - los IN al GPIO de cada canal;
  - VCC a 3V3 y JD-VCC a 5 V;
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad.
- **Prueba:** [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md) en cada módulo, antes de grabar. Anotá «disparo en bajo» o
  «en alto», y la corriente impresa en la carcasa de los relés.
- **Si dispara en alto:** el grabado del navegador no sirve. Cambiá `reles_invertidos` a `"false"` (línea 9 de
  `Nodos/Potencia/potencia.yaml`) y grabá con ESPHome
  ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)). En bajo, lo común, seguí con el navegador.

### Etapa 3 · Grabar y el banco de relés

- **Qué se hace:** grabar la receta y pasar el banco de los relés, todavía sin cargas.
- **Prueba:**
  1. Grabar: en [canopilot.com](https://canopilot.com), tarjeta de la Potencia, **Grabar**, placa «DevKit ESP32, de
     38 o 30 pines». Enchufá el devkit por USB, tocá **Conectar**, elegí su puerto e **Install**; al final le
     pasás la WiFi ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Comprobá: en
     **Más → Equipos** aparece `cp-potencia` como **Nuevo**, y su tarjeta muestra la IP: anotala.
  2. Después, [§1.2](../docs/PUESTA-EN-MARCHA.md) (arranque en frío). Lo que prende **Lámparas** (§1.3, §1.4 y la
     medición con todo prendido) va en la etapa 6, después del alta: antes, el master no le da permiso a Lámparas.

### Etapa 4 · La placa de baja tensión: dim y puerta

- **Qué se hace** ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)):
  - el 2N2222 con sus dos resistencias. Sus patas cambian según el fabricante: seguí la hoja de datos del que tenés;
  - el pull-up de 1 kΩ de la puerta, y los 100 nF si van.
- **Prueba:**
  - [§1.5](../docs/PUESTA-EN-MARCHA.md), la válvula, con «Valvula CO2» ON (pide segundos: 60 y **OK**; se corta sola a los 30 s).
  - [§1.5b](../docs/PUESTA-EN-MARCHA.md), la puerta.
  - El dim no se puede probar sin un driver de las lámparas: queda para la etapa 6.

### Etapa 5 · La salida de 5 V a los nodos

- **Qué se hace:** las salidas de 5 V y GND de la fuente central hacia los nodos, con un Wago para el +5 V y otro para
  el GND, con alivio de tracción y rotuladas.
- **Prueba:** sin energía y sin nodos conectados, el multímetro en continuidad **no pita** entre +5 V y GND en ninguna
  salida, y pita entre el +5 V de cada salida y el + de la fuente.

### Etapa 6 · 220 V (al final, con las térmicas bajas)

Si nunca cableaste 220 V, la parte de 220 V la hace un electricista matriculado
([qué pedirle](que-pedirle-al-electricista.md)). Lo demás lo hacés vos.

**Antes del electricista (vos):**

1. [§1.6](../docs/PUESTA-EN-MARCHA.md): el deshumidificador, **antes** de cablearlo.
2. [§1.6b](../docs/PUESTA-EN-MARCHA.md): el alta de la Potencia en **Más → Equipos**.
3. [§1.3](../docs/PUESTA-EN-MARCHA.md) (reinicio) y [§1.4](../docs/PUESTA-EN-MARCHA.md) (escalonado). En §1.3, en
   lugar de la OTA, apretá el botón **EN** del devkit: también suelta los relés.
4. La carga máxima, todavía sin 220 V: con el devkit por VIN, sin USB, y las bobinas de la misma fuente. En la web del
   nodo, `http://<IP>/`: destildá **Escalonar lámparas**, prendé **Lámparas** y las **Salida 5, 6, 9, 10, 11 y 12**,
   dejá **Salida 8** apagada (CH8 es NC: con la salida apagada, su bobina está energizada) y por último prendé
   **Valvula CO2**, que se apaga sola a los 30 s. Dentro de esos 30 s, medí entre VIN y GND del devkit. Con la fuente
   en 5,1-5,2 V tiene que dar 4,8 V o más (criterio de esta guía): menos dice que un cable o un borne no da. El
   regulador pide ~4,3 V ([02](../aprender/02-tension-corriente-gnd.md)); lo demás es margen. Después, volvé a tildar
   **Escalonar lámparas**.

**220 V (el electricista):**

1. Las protecciones, la entrada de la fuente y la tierra. Antes de energizar: caja cerrada, prensacables, continuidad de
   tierra, fusibles, y una prueba con una lámpara común en lugar del deshumidificador
   ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).
2. [§1.7](../docs/PUESTA-EN-MARCHA.md): las cargas. CH8 en **COM–NC**, y CH7 a la válvula, con el contacto de la alarma en serie si la tenés.

**Después (vos):**

1. [§1.7b](../docs/PUESTA-EN-MARCHA.md): el dim, con un solo driver primero.
2. [§1.7c](../docs/PUESTA-EN-MARCHA.md): las reglas de fuga de luz.
3. [§1.8](../docs/PUESTA-EN-MARCHA.md): antes de conectar la garrafa.

**Pruebas que se miden:**

- Con todo apagado, la tierra tiene continuidad hasta cada carga y cada parte metálica.
- Al energizar, la fuente central da 5,1-5,2 V en sus bornes. Si no, se ajusta
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- Lo que dice «Bien» en cada paso de PUESTA.

## 4. Fotos de control

Una carpeta por tablero, con las fotos nombradas por etapa (por ejemplo `E3-in-modulo8.jpg`). Son para revisar
después lo que la caja cerrada ya no deja ver.

| Etapa | Qué fotografiar |
|---|---|
| 1 | La caja con todo fijado, antes de cablear. Las dos zonas marcadas. |
| 2 | Cada módulo de frente: la serigrafía y la carcasa de un relé, donde se lea la corriente. El jumper JD-VCC **sacado**. La tira de los IN de cada módulo, con los cables y su GPIO. VCC y JD-VCC. El capacitor, donde se vea la polaridad. Los pines del devkit, del lado de la serigrafía. |
| 3 | La tarjeta de la Potencia en Más → Equipos, donde se lea la IP. |
| 4 | La placa perforada de los dos lados, componentes y soldaduras. Que se lea el 2N2222 y las resistencias. |
| 5 | Las salidas de 5 V rotuladas, con su alivio de tracción. |
| 6 | El multímetro en VIN con los 12 relés prendidos, antes del electricista. Cada bornera de carga, con su rótulo. CH8 en NC. El contacto de la alarma en serie con CH7, si la tenés. Las protecciones, con el calibre a la vista. La tierra. Los prensacables. La caja cerrada. |
| Cada prueba | El multímetro en el punto medido, con el número legible: VIN, los 5,1-5,2 V de la fuente, el DIM. |

## 5. Con una placa Waveshare

Traen el ESP32 y los relés (COM, NA y NC, de 10 A) en una placa: no llevan devkit, módulos de relés, capacitor ni la
fuente de 5 V del tablero ([PINOUT › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)). La caja (§2),
la salida de 5 V a los otros nodos (etapa 5) y el lado de 220 V (etapa 6) son iguales. El banco de cada placa está
acá y reemplaza a las etapas 2 a 4 y a PUESTA §1.0 a §1.5b, que son de la WROOM. Todo va sin 220 V y sin cargas, con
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
5. **Puerta.** Antes de cablearlo, el switch con el tester, como en [PUESTA §1.5b](../docs/PUESTA-EN-MARCHA.md). Va
   entre DI1 y su GND, sin resistencia. Bien: en la web del nodo, **Puerta** dice cerrada con la puerta cerrada,
   abierta al abrirla 1-2 cm y abierta con un faston suelto. Si lee al revés, tildá **Invertir puerta** (Avanzado);
   invertida, un faston suelto se lee cerrada.
6. **Alta y Lámparas.** Dala de alta como en [PUESTA §1.6b](../docs/PUESTA-EN-MARCHA.md), con los canales de la tabla de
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
de ese conector. Se prueba en la etapa 6, en [PUESTA §1.7b](../docs/PUESTA-EN-MARCHA.md), con GPIO1 en lugar de
GPIO32.

**Etapa 6 con esta placa:** igual que con la WROOM, pero de «Antes del electricista» sólo va el paso 1: el alta y las
pruebas de Lámparas ya están en el banco de arriba. En el alta (paso 6) y al cablear (PUESTA §1.7) van estos canales, que repiten los de la WROOM donde se puede; los roles se cambian en Equipos:

| Canal | Carga | Contacto |
|---|---|---|
| CH1 y CH2 | lámparas 1 y 2 | COM–NA |
| CH3 y CH4 | lámparas 3 y 4 (marcando **Salida 3 en Lámparas** y **Salida 4 en Lámparas**), o calefactor y humidificador | COM–NA |
| CH5 | extractor | COM–NA |
| CH6 | deshumidificador | COM–NA |
| CH7 | válvula de CO₂; con alarma, su contacto en serie | COM–NA |
| CH8 | ventilación | **COM–NC** |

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

**Etapa 6 con esta placa:** como en la 8DI-8RO, de «Antes del electricista» sólo va el paso 1. CH1 y CH2, lámparas; CH3 y CH4, lámparas 3 y 4 o dos equipos; CH5, otro equipo; CH6, la
válvula de CO₂, con el contacto de la alarma en serie si la tenés.

## Seguí en

- [PUESTA-EN-MARCHA §1](../docs/PUESTA-EN-MARCHA.md): cada paso de banco.
- [PINOUT de Potencia](../Nodos/Potencia/PINOUT.md) y [README de Potencia](../Nodos/Potencia/README.md).
- [Montaje en una sala húmeda](montaje-sala-humeda.md).
- [La alarma de CO₂ independiente](alarma-co2.md).
- [Checklist de puesta en marcha](checklist-puesta-en-marcha.md).
- [Todas las guías](README.md).
