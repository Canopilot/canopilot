**Español** · [English](armar-el-riego.en.md)

# Armar el Riego

El nodo de riego maneja, con un módulo de relés de 4 u 8 canales (o una placa Waveshare que ya los trae: [§5](#5-con-una-placa-waveshare)):

- la bomba de riego;
- hasta seis zonas, una válvula por zona (en un ESP32-C3 SuperMini, hasta dos; en la Waveshare Relay-6CH, hasta cinco).

Y lee los dos flotantes del tanque de solución: con el tanque vacío, el riego se traba solo en el nodo, sin pasar por
WiFi. **Todo es opcional:** cableá sólo lo que uses. Lo mínimo es la bomba, con `bomba_sin_valvulas: "true"` en la receta (eso se graba con ESPHome: el binario del navegador trae `"false"` y no se cambia sin recompilar); con bomba de demanda o gravedad, sólo zonas
([README](../Nodos/Riego/README.md#qué-hace-cada-salida)).

El desagote lo resolvés vos: desagüe directo o tu bomba, aparte del sistema.

Bomba o válvulas pueden ser de 220 V: esa parte va al final, con las térmicas bajas
([etapa 4](#etapa-4--las-cargas-al-final-con-las-térmicas-bajas)).

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md), [04 · Multímetro](../aprender/04-multimetro.md),
[06 · GPIO, pull-up y pull-down](../aprender/06-gpio-pull-ups.md) y [07 · Relés](../aprender/07-reles.md).

## 1. Lista de materiales

Están en el [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales), que viaja con la carpeta del nodo. Las
herramientas, en [Herramientas mínimas](herramientas.md).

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
prueba con agua en el primer riego ([Regar › 6](recorrido-riego.md#6-comprobar-que-anda)).

![Tanque de solución en corte con la toma de la bomba, el flotante CORTE 3-5 cm arriba de la toma y el BAJO 2 dm más arriba en el ejemplo; la bomba, el caño común, el filtro de malla y una válvula por zona hasta los goteros](img/riego-tanque.svg)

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

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente**
([qué hacer](../aprender/14-unir-cables.md#si-una-prueba-no-da)). Primero en la mesa, con Dupont sobre la protoboard;
para la caja, en placa perforada o en un shield de borneras
([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)). Hasta la etapa 3, sin
cargas conectadas y sin 220 V. En las etapas 1 y 2, el devkit por USB, con JD-VCC desde el 5V/VIN del devkit; si las bobinas piden más, una fuente de 5 V aparte sólo a JD-VCC, con GND común; al 5V/VIN nunca USB y fuente a la vez ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

### Etapa 1 · El módulo de relés y el grabado

- **Qué se hace** ([PINOUT › Módulo de relés](../Nodos/Riego/PINOUT.md#módulo-de-relés-4-u-8-canales)):
  - sacar el jumper JD-VCC;
  - VCC a 3V3, JD-VCC a +5 V y GND a GND;
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad;
  - después de la prueba 1, IN1 a GPIO16 (bomba), IN2 a GPIO17 (zona 1), IN3 a GPIO18 (zona 2) y el resto según la tabla del PINOUT. En el
    C3 SuperMini: bomba a GPIO4, zona 1 a GPIO5 y zona 2 a GPIO6, y no hay más zonas.
- **Prueba:**
  1. Antes de grabar, [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md#paso-1-0b) en el módulo: anotá si dispara en bajo o en alto.
     **Si dispara en alto, o si vas con la bomba sola,** el grabado del navegador no sirve: cambiá `reles_invertidos` a `"false"` o `bomba_sin_valvulas` a `"true"` (las líneas con esos nombres, entre las substitutions) de
     `Nodos/Riego/riego.yaml` y grabá con ESPHome
     ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)). Si no, seguí con el paso 2.
  2. Grabá el Riego ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)). Comprobá: en
     **Más → Equipos** aparece **Riego 1** (el segundo, **Riego 2**) como **Nuevo**, y su tarjeta muestra la IP.
  3. Desde la web del nodo, `http://<IP>/`, poné «Zona max abierta» en 60 por ahora: en 0, lo de fábrica, no abre
     ninguna zona (el valor de verdad va en el [recorrido](recorrido-riego.md)). Cada zona que uses hace clic al prender
     **y al apagar**; la bomba, con una zona prendida y 10 s después («Bomba demora apertura»), o sola si pusiste
     `bomba_sin_valvulas: "true"` ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). Con
     el nodo apagado y durante un reinicio, ningún relé queda prendido.

### Etapa 2 · Los flotantes del tanque de solución

- **Qué se hace** ([PINOUT › Flotantes](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)):
  - probar los dos reed con el tester antes de instalarlos. Son de rosca M16 (agujero de 16 mm) y se invierten dando
    vuelta el flotante en su vástago: montalos para que **con agua el contacto cierre** y en seco abra, cada uno a su
    altura (CORTE, 3-5 cm arriba de la toma de la bomba de riego);
  - por cada uno, en la placa del nodo: 10 kΩ del GPIO a 3V3, 100 nF del GPIO a GND y 1 kΩ en serie hacia el cable;
  - BAJO a GPIO27 y CORTE a GPIO32 (C3: GPIO10 y GPIO20); el otro cable de cada flotante, a GND;
  - en la web del master, **Más → Equipos** › la tarjeta del riego, todavía **Nuevo** › el desplegable **Dar de alta** › **Avanzado** › «Otros», tildá «Flotantes instalados»
    y tocá el **Guardar** de ese grupo (no el botón **Dar de alta** del pie: el alta es [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego)). Queda guardado en el nodo; después del alta, el mismo ajuste está en **Editar equipo** › **Avanzado**.
- **Prueba** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos), fila «Riego (tanque de solución)»):
  - mojando y secando cada uno, el sensor en Equipos y el log del nodo siguen el cambio;
  - con CORTE seco la bomba no arranca, y el log dice «bomba: trabada por tanque de solución vacío» una sola vez;
  - con BAJO seco se prende «Tanque de riego bajo» y el riego anda;
  - un cable cortado se lee seco: es la falla segura.

### Etapa 3 · La fuente central

- **Qué se hace:** desenchufar el USB. Un cable desde la fuente hasta la bornera del nodo, que va a VIN (+5 V) y GND,
  y JD-VCC de esos mismos 5 V ([qué cable y qué fuente](que-comprar.md#fuentes)).
- **Prueba:** con la WiFi activa y todos los relés que uses prendidos, medí entre VIN y GND **en el nodo**. Con la
  fuente en 5,1-5,2 V tiene que dar 4,8 V o más (el criterio de [Armar el tablero](armar-el-tablero.md)).

### Etapa 4 · Las cargas (al final, con las térmicas bajas)

Si nunca cableaste 220 V, esta etapa la hace un electricista matriculado
([Qué pedirle al electricista](que-pedirle-al-electricista.md)).

**Qué se hace, en orden** ([PINOUT › Alimentación](../Nodos/Riego/PINOUT.md#alimentación)):

1. Cada válvula, en el banco antes de instalarla: alimentada unos 30 s con la tensión de su etiqueta y después sin
   tensión, tiene que quedar **cerrada** ([README](../Nodos/Riego/README.md#qué-hace-cada-salida)): soplá por ella o
   pasale agua, y no pasa nada. Si es de 220 V, esta prueba también la hace el electricista.
2. Por cada carga, un cable de su alimentación (la fase si es de 220 V, el + si es de continua) al COM de su relé, con
   un fusible antes (recomendado); el NA, a la carga. Una carga de continua tiene su propia fuente, de la tensión de su etiqueta,
   aparte de la de 5 V del nodo. Con una válvula de 24 VAC, al COM va uno de los dos cables del secundario (el lado
   de 24 V) de su transformador, y el transformador queda siempre alimentado. Una carga que no entra en el relé va con contactor: [16 · Cargas grandes: el contactor](../aprender/16-cargas-grandes-contactor.md).
3. El otro cable (neutro o −), directo a la carga. Con 220 V, la tierra también directa; si es de continua, el diodo
   en paralelo con la carga, con la banda (el cátodo) del lado del +. Una válvula de 24 VAC es de alterna: va sin
   diodo, con su transformador.
4. Antes de energizar: caja cerrada, prensacables y continuidad de tierra
   ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).

![La fase (o el +) pasa por el fusible al COM y del NA a la carga; neutro, tierra y − van directo; en continua, un diodo en los bornes de la carga con la banda del lado del +; en alterna, sin diodo](img/carga-en-rele.svg)

**Prueba:** cada salida prende la carga que dice su nombre, y al apagarla la carga se detiene y la válvula cierra.

## 4. Fotos de control

Una carpeta por nodo, con las fotos nombradas por etapa (por ejemplo `E2-flotantes.jpg`).

| Etapa | Qué fotografiar |
|---|---|
| 1 | El módulo de frente, con el jumper JD-VCC **sacado** y la corriente impresa en un relé. La tira de los IN con su GPIO. La tarjeta **Nuevo** del riego en Más → Equipos, donde se lea la IP. |
| 2 | Cada flotante montado, y sus tres componentes en la placa. |
| 3 | El tester en VIN con los relés prendidos, con el número legible. |
| 4 | Cada bornera de carga rotulada. Los fusibles. La tierra. Los diodos de las cargas de continua. La caja cerrada. |

## 5. Con una placa Waveshare

Traen el ESP32 y los relés (COM, NO y NC, de 10 A) en una placa y se alimentan por su bornera, con una fuente de 7 a 36 V
([Qué comprar › Fuente de la Potencia y el Riego Waveshare](que-comprar.md#fuente-de-12-o-24-v-de-la-potencia-y-el-riego-waveshare)): no llevan módulo de
relés, jumper JD-VCC, capacitor de 1000 µF ni cable de 5 V a la fuente central. Por eso no hay etapa 3, y en la etapa 1
no hay módulo que cablear ni polaridad que anotar: la prueba, antes de grabar y con la placa sin alimentar, es el tester en
continuidad en cada relé que uses. COM–NC pita y COM–NO no; si COM–NO pita, ese relé está pegado. La distribución (§2) y las cargas (etapa 4) son iguales: bomba y
válvulas, en COM y NO de su relé ([PINOUT › Placas Waveshare](../Nodos/Riego/PINOUT.md#placas-waveshare)). En la
etapa 4, una bomba o una válvula de continua del voltaje de esa fuente no lleva otra: su + y su − salen de la misma
fuente, con el fusible antes del COM (recomendado), si esa fuente da también su corriente.

Si vas con la bomba sola, grabá con ESPHome y cambiá `bomba_sin_valvulas` a `"true"` en la línea `bomba_sin_valvulas:` de
`Nodos/Riego/riego.yaml`, que las dos recetas Waveshare incluyen.

### 5.1 ESP32-S3-ETH-8DI-8RO

Va por WiFi o, si querés, por cable de red, y sus entradas están aisladas. Por WiFi, la antena es obligatoria: va enroscada en su conector SMA. Receta `riego-s3.yaml`: la bomba en CH1 y
las zonas 1 a 6 en CH2-CH7; CH8 queda libre.

![Esquema del Riego en la 8DI-8RO: la bomba y las zonas en sus relés, y los flotantes entre DI1, DI2 y DGND](../Nodos/Riego/diagramas/esquema-s3w.png)

- **Etapa 1:** la prueba de §5 en lugar del paso 1, y los pasos 2 y 3. Enroscá la antena y dejá el cable de red desenchufado ([por qué](../Nodos/Riego/PINOUT.md#placas-waveshare)).
  Al grabar, placa «Waveshare ESP32-S3-ETH-8DI-8RO (o ESP32-S3-POE-ETH-8DI-8RO)»: cargale la WiFi o, si vas por cable, salteala.
  Después, el cable de red al router (si vas por cable) y la fuente en la bornera.
- **Etapa 2:** BAJO entre **DI1** y **DGND**, y CORTE entre **DI2** y **DGND**, sin resistencias ni capacitor: las
  entradas están aisladas por optoacoplador. Lo demás es igual: probarlos con el tester, montarlos para que con agua
  cierren y tildar «Flotantes instalados». Con agua la placa lee mojado; abierto o con el cable cortado lee seco y traba
  la bomba.

### 5.2 ESP32-S3-Relay-6CH

La recomendada: va por WiFi, con 6 relés. Receta `riego-s3-6ch.yaml`: la bomba en CH1 y las zonas 1 a 5 en CH2-CH6; no hay zona 6. Para
un riego que no dependa de la WiFi conviene la 8DI-8RO.

![Esquema del Riego en la Relay-6CH: la bomba y las zonas en sus relés, y los flotantes en IO4 e IO5 con sus resistencias](../Nodos/Riego/diagramas/esquema-s3w6.png)

- **Etapa 1:** la prueba de §5 en lugar del paso 1, y los pasos 2 y 3. Al grabar, placa «Waveshare ESP32-S3-Relay-6CH»; al final le pasás la WiFi
  ([Instalar › 3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).
- **Etapa 2:** BAJO a **IO4** (GPIO4) y CORTE a **IO5** (GPIO5) del conector H1, y el otro cable de cada flotante, a GND
  de H1. Por cada uno, las mismas piezas que en el devkit: 10 kΩ del GPIO a 3V3, 100 nF del GPIO a GND y 1 kΩ en serie
  hacia el cable. No uses GPIO21 (es el buzzer) ni GPIO38 (el LED).

## Seguí en

- [¿Cómo riego una zona?](recorrido-riego.md): el alta en el master, el cebado y el primer riego.
- [Dónde va cada sensor](donde-va-cada-sensor.md#riego).
- [Montaje en una sala húmeda](montaje-sala-humeda.md).
- [Todas las guías](README.md).
