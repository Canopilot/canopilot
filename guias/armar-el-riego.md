**Español** · [English](armar-el-riego.en.md)

# Armar el nodo de riego

El nodo de riego maneja, con un módulo de relés de 4 u 8 canales:

- la bomba de riego;
- hasta seis zonas, una válvula por zona (en un ESP32-C3 SuperMini, hasta dos).

Y lee los dos flotantes del tanque de solución: con el tanque vacío, el riego se traba solo en el nodo, sin pasar por
WiFi. **Todo es opcional:** cableá sólo lo que uses. Lo mínimo es la bomba; con bomba de demanda o gravedad, sólo zonas
([README](../Nodos/Riego/README.md#qué-hace-cada-salida)).

El desagote lo resolvés vos: desagüe directo o tu bomba, aparte del sistema.

Bomba o válvulas pueden ser de 220 V. Esa parte va al final, con las térmicas bajas, y si nunca cableaste
220 V la hace un electricista matriculado.

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md), [04 · Multímetro](../aprender/04-multimetro.md),
[06 · GPIO y pull-ups](../aprender/06-gpio-pull-ups.md) y [07 · Relés](../aprender/07-reles.md).

## 1. Lista de materiales

Están en el [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales), que viaja con la carpeta del nodo. Las
herramientas, en [Herramientas](herramientas.md).

## 2. Distribución

- **El tanque de solución**, a pocos metros del nodo: los flotantes se leen por cable. Sus alturas:
  [README › Flotantes](../Nodos/Riego/README.md#flotantes-del-tanque-de-solución).
- **El módulo de relés:** las cargas en **NA** (normal abierto; en la placa dice NO), entre COM y NO. Sin 5 V o durante un reinicio, el relé
  suelta y todo queda apagado, con las válvulas cerradas. Con el nodo colgado, el pin queda como estaba hasta que el
  watchdog reinicia la placa. Si una carga es de 220 V y el resto de baja tensión, dejá un
  canal libre entre unas y otras
  ([PINOUT › Módulo de relés](../Nodos/Riego/PINOUT.md#módulo-de-relés-4-u-8-canales)).
- **Con 220 V**, la caja con dos zonas, como el tablero: baja tensión de un lado, 220 V del otro, y el módulo a
  caballo (criterio de esta guía, como en [Armar el tablero](armar-el-tablero.md)).

### Hidráulica

El nodo prende la bomba y abre las válvulas; el resto del agua es de tu instalación. Se arma antes de las cargas y se
prueba con agua en la etapa 5.

- **Tanque y bomba:** la toma de la bomba, siempre bajo el agua: una bomba que aspira aire trabaja en seco, y para eso
  está CORTE, 3-5 cm arriba de la toma (etapa 2). La bomba no arranca contra todas las válvulas cerradas: espera
  «Bomba demora apertura» (10 s de fábrica) desde que se abre una zona. Corta tras «Bomba max» de marcha (600 s de
  fábrica) y descansa «Bomba descanso» (24 min)
  ([README › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
- **Válvulas por zona:** una por zona, todas conectadas al mismo caño que sale de la bomba, cada una con su rama. Las
  motorizadas necesitan unos 30 s abiertas para cargar el capacitor que las cierra: el nodo las deja abiertas al menos
  «Zona min abierta» (30 s de fábrica)
  ([README › Qué hace cada salida](../Nodos/Riego/README.md#qué-hace-cada-salida)).
- **Mangueras y conexiones:** que el caño entre la bomba y las válvulas no se angoste en el medio, porque el tramo más
  angosto manda el caudal. Cada unión, con su abrazadera (manguera) o con cinta de teflón (rosca). NPT y BSP se
  parecen pero no son la misma rosca: una unión mezclada pierde, así que mirá la rosca de cada pieza y usá el
  adaptador. Si la solución lleva sedimento, un filtro de malla antes de las válvulas evita que se tapen los goteros.
- **Cebado:** al abrir una zona hay aire en la manguera hasta que sale agua por los goteros. Ese tiempo se mide por
  zona y se carga en «Cebado (s)» ([Regar › 5](recorrido-riego.md#5-configurarlo-en-el-master)). Una zona más lejos o
  más arriba tarda más.
- **Pérdidas:**
  - De presión: cuanto más larga es la zona y más goteros tiene, menos sale por cada uno. Medí con el vaso, 1 minuto,
    el primer gotero y el último ([Regar › 5](recorrido-riego.md#5-configurarlo-en-el-master)); si el último da bastante
    menos, partí la zona en dos, cada una con su válvula, antes de sumar goteros.
  - De agua: con la bomba andando y la zona abierta, pasá la mano seca por cada unión. La que gotea se ajusta con la
    bomba parada.

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** Hasta la etapa 3, sin cargas
conectadas y sin 220 V: el devkit por USB, o con una fuente de 5 V aparte que dé las bobinas, con GND común. USB y
fuente nunca a la vez ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**Banco y definitivo:** en la mesa, todo con Dupont sobre la protoboard, por USB. Para la caja, soldado en placa
perforada (la fuente entra por una bornera de tornillo soldada) o en un shield de borneras. Pasalo pin por pin, de a
uno, con el esquema al lado, y repetí la prueba de la etapa
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)).

**Si una prueba no da:** apagá y desenchufá, revisá la polaridad y cada cable contra el PINOUT, probá otro cable USB
y, si sigue sin dar, abrí un issue con la foto de esa etapa ([CONTRIBUTING](../CONTRIBUTING.md)).

### Etapa 1 · El módulo de relés y el grabado

- **Qué se hace** ([PINOUT › Módulo de relés](../Nodos/Riego/PINOUT.md#módulo-de-relés-4-u-8-canales)):
  - sacar el jumper JD-VCC;
  - IN1 a GPIO16 (bomba), IN2 a GPIO17 (zona 1), IN3 a GPIO18 (zona 2) y el resto según la tabla del PINOUT. En el
    C3 SuperMini: bomba a GPIO4, zona 1 a GPIO5 y zona 2 a GPIO6, y no hay más zonas;
  - VCC a 3V3, JD-VCC a +5 V y GND a GND;
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad.
- **Prueba:**
  1. Antes de grabar, [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md) en el módulo: anotá si dispara en bajo o en alto.
     **Si dispara en alto,** el grabado del navegador no sirve: cambiá `reles_invertidos` a `"false"` (línea 38 de
     `Nodos/Riego/riego.yaml`) y grabá con ESPHome
     ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)). En bajo, lo común, seguí con el paso 2.
  2. Grabar: en [canopilot.com](https://canopilot.com), tarjeta del Riego, **Grabar**. Elegí tu placa, enchufala por
     USB, tocá **Conectar**, elegí su puerto e **Install**; al final le pasás la WiFi
     ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Comprobá: en **Más → Equipos** aparece
     **Riego 1** (el segundo, **Riego 2**) como **Nuevo**, y su tarjeta muestra la IP.
  3. Desde la web del nodo, `http://<IP>/`, cada canal que uses hace clic al prender **y al apagar**
     ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). Con el nodo apagado y durante un
     reinicio, ningún relé queda prendido.

### Etapa 2 · Los flotantes del tanque de solución

- **Qué se hace** ([PINOUT › Flotantes](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)):
  - probar los dos reed con el tester antes de instalarlos. Son de rosca M16 (agujero de 16 mm) y se invierten dando
    vuelta el flotante en su vástago: montalos para que **con agua el contacto cierre** y en seco abra, cada uno a su
    altura (CORTE, 3-5 cm arriba de la toma de la bomba de riego);
  - por cada uno, en la placa del nodo: 10 kΩ del GPIO a 3V3, 100 nF del GPIO a GND y 1 kΩ en serie hacia el cable;
  - BAJO a GPIO27 y CORTE a GPIO32 (C3: GPIO10 y GPIO20); el otro cable de cada flotante, a GND;
  - en la web del master, **Más → Equipos** › el equipo de riego › **Editar equipo** › **Avanzado**, tildá «Flotantes instalados» y Guardar. Queda
    guardado en el nodo.
- **Prueba** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.md), fila «Riego (tanque de solución)»):
  - mojando y secando cada uno, el sensor en Equipos y el log del nodo siguen el cambio;
  - con CORTE seco la bomba no arranca, y el log dice «bomba: trabada por tanque de solución vacío» una sola vez;
  - con BAJO seco se prende «Tanque de riego bajo» y el riego anda;
  - un cable cortado se lee seco: es la falla segura.

### Etapa 3 · La fuente central

- **Qué se hace:** desenchufar el USB. Un cable de 1 mm² por polo desde la fuente hasta la bornera del nodo, que va a
  VIN (+5 V) y GND, y JD-VCC de esos mismos 5 V
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Prueba:** con el WiFi activo y todos los relés que uses prendidos, medí entre VIN y GND **en el nodo**. Con la
  fuente en 5,1-5,2 V tiene que dar 4,8 V o más (el criterio de [Armar el tablero](armar-el-tablero.md)).

### Etapa 4 · Las cargas (al final, con las térmicas bajas)

Si nunca cableaste 220 V, esta etapa la hace un electricista matriculado
([qué pedirle](que-pedirle-al-electricista.md)).

**Qué se hace, en orden** ([PINOUT › Alimentación](../Nodos/Riego/PINOUT.md#alimentación)):

1. Cada válvula, en el banco antes de instalarla: alimentada unos 30 s con la tensión de su etiqueta y después sin
   tensión, tiene que quedar **cerrada** ([README](../Nodos/Riego/README.md#qué-hace-cada-salida)): soplá por ella o
   pasale agua, y no pasa nada. Si es de 220 V, esta prueba también la hace el electricista.
2. Por cada carga, un cable de su alimentación (la fase si es de 220 V, el + si es de continua) al COM de su relé, con
   el fusible antes; el NA, a la carga. Una carga de continua tiene su propia fuente, de la tensión de su etiqueta,
   aparte de la de 5 V del nodo.
3. El otro cable (neutro o −), directo a la carga. Con 220 V, la tierra también directa; si es de continua, el diodo
   en paralelo con la carga, con la banda (el cátodo) del lado del +.
4. Antes de energizar: caja cerrada, prensacables y continuidad de tierra
   ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).

**Prueba:** cada salida prende la carga que dice su nombre, y al apagarla la carga se detiene y la válvula cierra.

### Etapa 5 · Alta en Canopilot y el primer riego

- **Qué se hace:** en **Más → Equipos**, Bomba con rol **Bomba** y cada zona cableada con su rol, de **Zona 1** a **Zona 6** (en el C3, hasta **Zona 2**).
  Las tres señales que salen de los dos flotantes («Tanque de riego bajo», «Riego trabado por tanque vacío» y «Flotantes incoherentes»), con rol **Falla**
  ([PUESTA §3](../docs/PUESTA-EN-MARCHA.md)). En la misma tarjeta, **Editar equipo** › **Avanzado**, poné «Zona max abierta» más largo
  que el riego más largo que vayas a dar (para la prueba de 1 minuto, 120 s) y **Guardar**: en 0, que es el valor de
  fábrica, ninguna zona abre ([README › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
- **Prueba:** con agua en el tanque, **Más → Operar → Riego**: elegí una zona, 1 minuto, y tocá **Regar**. Riega la
  zona correcta, se ve la secuencia y para sola ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md)).

## 4. Fotos de control

Una carpeta por nodo, con las fotos nombradas por etapa (por ejemplo `E2-flotantes.jpg`).

| Etapa | Qué fotografiar |
|---|---|
| 1 | El módulo de frente, con el jumper JD-VCC **sacado** y la corriente impresa en un relé. La tira de los IN con su GPIO. La tarjeta **Nuevo** del riego en Más → Equipos, donde se lea la IP. |
| 2 | Cada flotante montado, y sus tres componentes en la placa. |
| 3 | El multímetro en VIN con los relés prendidos, con el número legible. |
| 4 | Cada bornera de carga rotulada. Los fusibles. La tierra. Los diodos de las cargas de continua. La caja cerrada. |

## Seguí en

- [PINOUT del nodo de riego](../Nodos/Riego/PINOUT.md) y su [README](../Nodos/Riego/README.md).
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.md): §2, §3 y §4.
- [Dónde va cada sensor](donde-va-cada-sensor.md#riego).
- [Montaje en una sala húmeda](montaje-sala-humeda.md).
- [Todas las guías](README.md).
