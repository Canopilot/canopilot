**Español** · [English](armar-el-riego.en.md)

# Armar el nodo de riego

El nodo de riego maneja, con un módulo de relés de 4 u 8 canales:

- la bomba de riego;
- hasta seis zonas, una válvula por zona.

Y lee los dos flotantes del tanque de solución: con el tanque vacío, el riego se traba solo en el nodo, sin pasar por
WiFi. **Todo es opcional:** cableá sólo lo que uses. Lo mínimo es la bomba; con bomba de demanda o gravedad, sólo zonas
([README](../Nodos/Riego/README.md#qué-hace-cada-salida)).

El desagote lo resolvés vos: desagüe directo o tu bomba, aparte del sistema.

Bomba o válvulas pueden ser de 220 V. Esa parte va al final, con las térmicas bajas, y si nunca cableaste
220 V la hace un electricista matriculado.

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md), [06 · GPIO y pull-ups](../aprender/06-gpio-pull-ups.md)
y [07 · Relés](../aprender/07-reles.md).

## 1. Lista de materiales

Están en el [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales), que viaja con la carpeta del nodo. Las
herramientas, en [Herramientas](herramientas.md).

## 2. Distribución

- **El tanque de solución**, a pocos metros del nodo: los flotantes se leen por cable. Sus alturas:
  [README › Flotantes](../Nodos/Riego/README.md#flotantes-del-tanque-de-solución).
- **El módulo de relés:** las cargas en **NA** (COM–NO). Sin 5 V o durante un reinicio, el relé
  suelta y todo queda apagado, con las válvulas cerradas. Con el nodo colgado, el pin queda como estaba hasta que el
  watchdog reinicia la placa, y ese tiempo está *(sin medir)*
  ([DESARROLLO › Banco del autor](../docs/DESARROLLO.md#banco-del-autor)). Si una carga es de 220 V y el resto de baja tensión, dejá un
  canal libre entre unas y otras
  ([PINOUT › Módulo de relés](../Nodos/Riego/PINOUT.md#módulo-de-relés-4-u-8-canales)).
- **Con 220 V**, la caja con dos zonas, como el tablero: baja tensión de un lado, 220 V del otro, y el módulo a
  caballo (criterio de esta guía, como en [Armar el tablero](armar-el-tablero.md)).

## 3. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** Hasta la etapa 3, sin cargas
conectadas y sin 220 V: el devkit por USB, o con una fuente de 5 V aparte que dé las bobinas, con GND común. USB y
fuente nunca a la vez ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

### Etapa 1 · El módulo de relés y el grabado

- **Qué se hace** ([PINOUT › Módulo de relés](../Nodos/Riego/PINOUT.md#módulo-de-relés-4-u-8-canales)):
  - sacar el jumper JD-VCC;
  - IN1 a GPIO16 (bomba), IN2 a GPIO17 (zona 1), IN3 a GPIO18 (zona 2) y el resto según la tabla del PINOUT;
  - VCC a 3V3, JD-VCC a +5 V y GND a GND;
  - el capacitor de 1000 µF entre VIN y GND, respetando la polaridad.
- **Prueba:**
  1. Antes de grabar, [PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md) en el módulo: anotá si dispara en bajo o en alto. En
     alto, abrí `Nodos/Riego/riego.yaml` con el Bloc de notas y poné `reles_invertidos: "false"`.
  2. Grabar `riego.yaml` por USB, con **BOOT apretado** mientras conecta
     ([README › Grabar](../Nodos/Riego/README.md#grabar)).
  3. Desde la web del nodo, cada canal que uses hace clic al prender **y al apagar**
     ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). Con el nodo apagado y durante un
     reinicio, ningún relé queda prendido.

### Etapa 2 · Los flotantes del tanque de solución

- **Qué se hace** ([PINOUT › Flotantes](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)):
  - probar los dos reed con el tester antes de instalarlos, y montarlos para que **con agua cierren**, cada uno a
    su altura;
  - por cada uno, en la placa del nodo: 10 kΩ del GPIO a 3V3, 100 nF del GPIO a GND y 1 kΩ en serie hacia el cable;
  - BAJO a GPIO27 y CORTE a GPIO32; el otro cable de cada flotante, a GND;
  - en la web del master, Equipos › el equipo de riego › Avanzado, tildá «Flotantes instalados» y Guardar. Queda
    guardado en el nodo.
- **Prueba** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.md), fila «Riego (tanque de solución)»):
  - mojando y secando cada uno, el sensor en Equipos y el log del nodo siguen el cambio;
  - con CORTE seco la bomba no arranca, y el log dice «bomba: trabada por tanque de solución vacío» una sola vez;
  - con BAJO seco se prende «Tanque de riego bajo» y el riego anda;
  - un cable cortado se lee seco: es la falla segura.

### Etapa 3 · La fuente central

- **Qué se hace:** desenchufar el USB. El cable de la fuente a VIN (+5 V) y GND, de 1 mm² por polo, y JD-VCC de esos mismos 5 V
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Prueba:** con el WiFi activo y todos los relés que uses prendidos, medí entre VIN y GND **en el nodo**. Con la
  fuente en 5,1-5,2 V tiene que dar 4,8 V o más (el criterio de [Armar el tablero](armar-el-tablero.md)).

### Etapa 4 · Las cargas (al final, con las térmicas bajas)

Si nunca cableaste 220 V, esta etapa la hace un electricista matriculado
([qué pedirle](que-pedirle-al-electricista.md)).

**Qué se hace, en orden** ([PINOUT › Alimentación](../Nodos/Riego/PINOUT.md#alimentación)):

1. Cada válvula, en el banco antes de instalarla: alimentada unos 30 s y después sin tensión, tiene que quedar
   **cerrada** ([README](../Nodos/Riego/README.md#qué-hace-cada-salida)).
2. Por cada carga, un cable de su alimentación (la fase si es de 220 V, el + si es de continua) al COM de su relé, con
   el fusible antes; el NA, a la carga.
3. El otro cable (neutro o −), directo a la carga. Con 220 V, la tierra también directa; si es de continua, el diodo
   en paralelo con la carga.
4. Antes de energizar: caja cerrada, prensacables y continuidad de tierra
   ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).

**Prueba:** cada salida prende la carga que dice su nombre, y al apagarla la carga se detiene y la válvula cierra.

### Etapa 5 · Alta en Canopilot y el primer riego

- **Qué se hace:** en Equipos, Bomba con rol **Bomba** y cada zona cableada con su rol, de **Zona 1** a **Zona 6**.
  Los tres sensores de los flotantes, con rol **Falla**
  ([PUESTA §3](../docs/PUESTA-EN-MARCHA.md)). Configurá «Zona max abierta»: en 0, que es el valor de fábrica, ninguna
  zona abre ([README › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
- **Prueba:** Estado → Riego, con agua: una zona y unos minutos, **Regar**. Riega la zona correcta, se ve la secuencia
  y para sola ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md)).

## 4. Fotos de control

Una carpeta por nodo, con las fotos nombradas por etapa (por ejemplo `E2-flotantes.jpg`).

| Etapa | Qué fotografiar |
|---|---|
| 1 | El módulo de frente, con el jumper JD-VCC **sacado** y la corriente impresa en un relé. La tira de los IN con su GPIO. La pantalla con el log de grabado, donde se lea la IP. |
| 2 | Cada flotante montado, y sus tres componentes en la placa. |
| 3 | El multímetro en VIN con los relés prendidos, con el número legible. |
| 4 | Cada bornera de carga rotulada. Los fusibles. La tierra. Los diodos de las cargas de continua. La caja cerrada. |

## Seguí en

- [PINOUT del nodo de riego](../Nodos/Riego/PINOUT.md) y su [README](../Nodos/Riego/README.md).
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.md): §2, §3 y §4.
- [Dónde va cada sensor](donde-va-cada-sensor.md#riego).
- [Montaje en un cuarto húmedo](montaje-cuarto-humedo.md).
- [Todas las guías](README.md).
