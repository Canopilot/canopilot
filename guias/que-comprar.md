**Español** · [English](que-comprar.en.md)

# Qué comprar y qué evitar

Canopilot no vende hardware: cada pieza se compra suelta. Este es el catálogo: de cada pieza, para qué sirve, qué
buscar para que sirva otra marca y con qué se reemplaza. Qué piezas lleva lo que querés hacer lo dice la
[portada](../sitio/inicio.html#lograr), en «¿Qué querés lograr?», y el «Qué necesitás» de cada recorrido. Sin
precios ni tiendas: cambian. Lo que compres, **probalo en el banco antes de montarlo**.

## Placas

### Devkit ESP32-WROOM-32

- **Para qué:** es el ESP32 de Clima y Riego, y de la Potencia si no usás la Waveshare de abajo.
- **Qué buscar:** el módulo ESP32-WROOM-32 (lo dice la chapa del módulo), en un devkit de 38 o de 30 pines, con USB,
  regulador y 5V/VIN accesibles ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)). Los dos
  llevan el mismo firmware. El orden de los pines cambia entre clones: guiate por la serigrafía de tu placa. El chip
  USB (CP2102, CH340 u otro) define qué driver instalás ([10 · Grabar](../aprender/10-grabar-y-logs.md)).
- **Evitá:** un **WROVER** para Clima o Potencia. En el WROVER, GPIO16 y 17 son de la PSRAM, y las recetas los
  usan ([PINOUT de Clima](../Nodos/Clima/PINOUT.md)).
- **Se reemplaza con:** el ESP32-C3 SuperMini, sólo si lo necesitás. Clima y Riego tienen receta para él, pero la
  antena es lotería de lote: −62 dBm contra −33 dBm de otra placa en el mismo lugar
  ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)). La Potencia no entra en un C3, y la receta de Riego
  para el C3 no tiene las zonas 3 a 6 ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#otras-placas)).
- **Además:** una placa de repuesto. La instalación de referencia lo recomienda
  ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)).

### Placa de la Potencia: Waveshare ESP32-S3-ETH-8DI-8RO

- **Para qué:** la Potencia en una sola placa: el ESP32, 8 relés de 10 A y 8 entradas aisladas, por cable de red.
  Se alimenta de 7 a 36 V por bornera: una fuente de 12 o 24 V y 1 A o más, aparte de la de 5 V de los otros nodos
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare)).
- **Qué buscar:** ESP32-S3-ETH-8DI-8RO, o la POE-ETH-8DI-8RO, que es la misma placa con PoE. La -C (con CAN) también
  sirve.
- **Se reemplaza con:** la ESP32-S3-Relay-6CH (6 relés, por WiFi), o un devkit WROOM con módulos de relés, hasta 12
  salidas ([README de Potencia](../Nodos/Potencia/README.md)).

### El master: una PC o un ESP32-S3

- **Para qué:** decide por el cuarto: junta las lecturas, corre fases, controladores y reglas, guarda los datos y
  manda los avisos. Hay uno por cuarto ([Armar el master](armar-el-master.md)).
- **Qué buscar:** una PC con Windows, o una Raspberry Pi 3 o más nueva con un pendrive para los datos, que quede siempre
  prendida, en la misma red que los nodos. O un ESP32-S3 N16R8
  (16 MB de flash, 8 MB de PSRAM octal) en una placa tipo DevKitC-1, un módulo microSD por SPI con su tarjeta y una
  fuente de 5 V por USB ([receta del master › Piezas](../recipes/master/README.md#piezas)). Sin microSD quedan sólo
  las últimas horas en la web, y la web lo avisa.
- **Se reemplaza con:** uno por el otro: la tabla de
  [Armar el master › PC o ESP32-S3](armar-el-master.md#1-pc-raspberry-pi-o-esp32-s3) los compara. Con cualquiera de los dos, el
  router tiene que dejarte reservar una IP.

## Sensores de clima

### Sensor de clima del Clima

- **Para qué:** la temperatura y la humedad a la altura de las plantas. Con eso decide el master.
- **Qué buscar:** un SHT3x o un SHT4x. Clima detecta solo los sensores de su catálogo
  ([Clima › Qué mide](../Nodos/Clima/README.md#qué-mide)), pero «el nombre comercial no prueba que un clon sea
  compatible». Comprá donde puedas devolverlo, y probalo antes de montarlo ([PRUEBAS](../Nodos/Clima/PRUEBAS.md)).
  - **SHT3x: ojo con los falsos.** En el banco de la instalación de referencia apareció un SHT30 que se identifica
    como otro: contestaba el pedido de número de serie de los SHT4x (0x89), y el detector lo tomaba por uno de ésos.
    Clima valida cada SHT por sus respuestas y su CRC, no sólo porque conteste la dirección
    ([Clima](../Nodos/Clima/README.md#cómo-se-comporta)). Cada SHT3x original trae un número de serie único que se
    lee por I²C ([Sensirion](https://sensirion.com/en/media/documents/E5762713/63D103C2/Sensirion_electronic_identification_code_SHT3x.pdf)).
    Leerlo no prueba que sea original: el clon de arriba también contestaba un pedido de número de serie.
  - **SHT4x:** la dirección depende de la variante (0x44, 0x45 o 0x46). Antes de comprar dos iguales, mirá la
    referencia ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- **Se reemplaza con:** otro del catálogo de Clima.
  - **BME280, no BMP280.** El BMP280 no mide humedad, y Clima no lo acepta como BME280
    ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
  - **AHT10/20:** uno solo por bus (0x38).
  - **DHT de cuatro patas:** 1 VCC, 2 DATA, 3 NC, 4 GND, mirando la rejilla con las patas para abajo. En módulos de
    tres pines, seguí la serigrafía ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#dht--5-v-con-bss138)).
- **Además, si querés:** un segundo sensor en el mismo Clima, como respaldo, o un segundo Clima.

### Cooler y tubo del Clima

- **Para qué:** el tubo de PVC es la caja del Clima, y el cooler lo aspira: el aire del cuarto pasa por el sensor
  ([PINOUT de Clima › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)).
- **Qué buscar:** un cooler de 5 V de 30×30×10 mm, **mejor de rulemán** (*ball bearing*), y un tubo de PVC de 40 mm,
  blanco o gris forrado con cinta de aluminio ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Se reemplaza con:** la caja que inventes, siempre que el aire pase por el sensor
  ([Clima](../Nodos/Clima/README.md)). Con el cooler parado no hay aviso: el sensor empieza a medir el calor del
  ESP32.

### Sensor de luz BH1750

- **Para qué:** que el master sepa si las luces están prendidas, y que el CO₂ y las luces sigan lo medido.
- **Qué buscar:** un módulo BH1750 por I²C. ADDR a GND es 0x23; a 3V3, 0x5C. Publica lux, no PPFD
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)). Va arriba del cooler, viendo la luz.
- **Se reemplaza con:** nada: sin él, el master sigue el horario de la fase.

## Sensor de CO₂

### Sensor SCD41

- **Para qué:** mide el CO₂ en el Clima. Con eso el master dosifica, y el Clima hace sonar el
  buzzer ([Clima](armar-el-clima.md)).
- **Qué buscar:** **SCD41.** El firmware lo detecta solo, por I²C.
- **Se reemplaza con:** otro de los que levanta el firmware.
  - **SCD30, SCD40 o S8.** El SCD40 está especificado sólo hasta 2000 ppm ([Clima](armar-el-clima.md)).
  - **MH-Z19:** leé la variante impresa. La receta pide la de **0-10000**; la de 0-5000 satura justo en el umbral de
    evacuación ([Clima](armar-el-clima.md)).
  - **MH-Z19 truchos.** Revspace documenta un MH-Z19B falso
    ([Revspace](https://www.revspace.nl/MH-Z19B)):
    - placa **negra** en lugar de verde, y la serigrafía dice `Hd/Txd/Rxd/V-/V+` en vez de `HD/Tx/Rx/GND/Vin`;
    - la carcasa no tiene el bulto redondo sobre la lámpara y es más amarillenta;
    - sellador negro en lugar de transparente;
    - las lecturas saltan hasta 50 ppm pico a pico y la autocalibración no anda bien;
    - el firmware responde versión 0436.

### Buzzer de evacuación

- **Para qué:** suena al llegar a 5000 ppm y se apaga por debajo de 4000 ppm
  ([Clima](armar-el-clima.md)).
- **Qué buscar:** un módulo **activo** de 3 pines (VCC, GND, I/O) con transistor propio: el GPIO va directo a su I/O
  ([armar el Clima](armar-el-clima.md)). Que se oiga con los ventiladores andando.
- **Se reemplaza con:** uno sin transistor propio, con un transistor aparte: el GPIO no lo mueve directo.

## Relés

### Módulos de 8 y de 4 relés

- **Para qué:** prenden las cargas de 220 V. En la Potencia, elegí módulos según las salidas que uses: para un cuarto chico, uno de 4 puede llevar dos lámparas (CH1-CH2) y dos salidas libres; agregá otro módulo sólo si te faltan salidas. El Riego usa uno de 4 o de 8 ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Qué buscar:** **disparo en bajo, con un optoacoplador por canal y el jumper JD-VCC.** Contactos de 10 A a 250 V:
  mirá la carcasa ([07 · Relés](../aprender/07-reles.md)).
- **Evitá:**
  - **los módulos sin jumper JD-VCC.** Sin poder separar VCC (3,3 V) de JD-VCC (5 V), el alto de 3,3 V del ESP32
    puede no soltar el relé ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md));
  - **los módulos sin optoacoplador.** Se reconocen por un chip chico de 4 patas al lado de cada entrada, casi siempre
    un PC817 o un EL817. Sin él no hay jumper JD-VCC, y la entrada queda atada a los 5 V de las bobinas.
- **Se reemplaza con:** un contactor, para una carga que no entra en el relé: 2000 W a 220 V son ~9 A, al límite de
  un relé de 10 A ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)). Con menos relés, se cablean sólo las
  salidas que se usan.

## Equipos de clima

Van en las salidas libres de la Potencia (CH5, CH6, CH8 y CH9 a CH12). En Equipos les asignás el equipo y su rol; varias
salidas con el mismo rol se prenden juntas ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).

### Deshumidificador

- **Para qué:** baja la humedad. En el ejemplo, en la Salida 6.
- **Qué buscar:** que **vuelva a arrancar solo** cuando vuelve la tensión. Si queda apagado, la salida no lo puede
  manejar ([PUESTA-EN-MARCHA §1.6](../docs/PUESTA-EN-MARCHA.md)). Es un compresor: de fábrica, 5 min prendido y 5 min
  apagado como mínimo.
- **Se reemplaza con:** dos deshumidificadores en dos salidas con el mismo rol.

### Humidificador

- **Para qué:** sube la humedad cuando baja. En el ejemplo, en una salida libre (por ejemplo, la Salida 10).
- **Qué buscar:** que su corriente entre en el relé.
- **Se reemplaza con:** nada: es opcional. Sin él, el control de humedad sólo la baja.

### Calefactor

- **Para qué:** sube la temperatura. En el ejemplo, en una salida libre (por ejemplo, la Salida 9). Como criterio, elegí NA para que sin 5 V se apague.
- **Qué buscar:** que su corriente entre en el relé y que tenga **su propio termostato o corte térmico**
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Se reemplaza con:** uno más grande, con un contactor.

### Extractor

- **Para qué:** saca el aire del cuarto. En el ejemplo, en una salida libre (por ejemplo, la Salida 5).
- **Qué buscar:** que su corriente entre en el relé.
- **Se reemplaza con:** uno más grande, con un contactor.

## Aire por IR

### LED IR de 940 nm y transistor NPN

- **Para qué:** mandar la consigna al aire acondicionado por IR, como un control remoto. No lleva relés ni 220 V.
- **Qué buscar:** un LED IR de 940 nm (su luz no se ve), un transistor NPN como el 2N2222 (TO-92) y resistencias de ¼ W:
  100 Ω en serie con el LED, 1 kΩ en la base y 10 kΩ entre base y emisor. Confirmá base, colector y emisor en la hoja
  de datos del componente exacto, no por la cara plana ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica)).
- **Se reemplaza con:** otro LED de 940 nm, o un NPN con sus pines confirmados *(sin verificar)*.

### Sensor de salida del Aire (DS18B20, opcional)

- **Para qué:** medir la temperatura de la rejilla de salida del aire.
- **Qué buscar:** un DS18B20 con una resistencia de 4,7 kΩ entre DATA y 3,3 V, o un módulo que ya la traiga
  ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#sensor-opcional-de-salida-ds18b20)).
- **Se reemplaza con:** no hace falta: es opcional, y el nodo funciona sin él.

## Luces y DIM

### Lámparas

- **Para qué:** la luz del cuarto, con el horario de la fase. CH1 a CH4, una lámpara por canal
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Qué buscar:** que la corriente de cada una entre en su relé; si no, un contactor. Para regular el brillo, drivers
  que acepten PWM por su entrada DIM. Con el DIM abierto, las 4 lámparas tiran ~18 A: la térmica la decide quien
  instala ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).
- **Se reemplaza con:** menos lámparas: de 1 a 4.

### DIM

- **Para qué:** regular el brillo de las lámparas desde el master, con rampa.
- **Qué buscar:** un transistor 2N2222 (TO-92) con una resistencia de 1 kΩ (base) y una de 10 kΩ (base-emisor)
  ([PINOUT de Potencia › Dim por PWM](../Nodos/Potencia/PINOUT.md#dim-por-pwm-2n2222)).
- **Se reemplaza con:** un módulo MOSFET doble «15A 400W» (2× D4184). Sin DIM, las lámparas sólo prenden y apagan.

## Fuentes

### Fuente central de 5 V

- **Para qué:** alimenta todos los nodos. Un Clima tira ~0,6 A en los picos de WiFi y las bobinas de la Potencia ~1 A
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo), [PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)).
- **Qué buscar:**
  - **que dé la corriente con margen.** La instalación de referencia usa una central de 5 V y 5 A
    ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación));
  - **que se pueda ajustar** a 5,1-5,2 V, como en la instalación de referencia;
  - **que tenga marca.** En Argentina, desde la Resolución 16/2025, el fabricante o el importador responde por la
    seguridad del equipamiento eléctrico con una declaración jurada de conformidad; derogó la 169/2018
    ([Boletín Oficial](https://www.boletinoficial.gob.ar/detalleAviso/primera/321814/20250225)). Una sin marca no
    tiene a nadie que responda.
- **Se reemplaza con:** para tiradas de más de 10 m, una fuente de 12 V y 3 A y un buck LM2596 por nodo, con preset
  para ajustar la salida ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

### Capacitor de 1000 µF

- **Para qué:** sostiene el riel de 5 V en la entrada de cada nodo: va entre VIN y GND
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Qué buscar:** electrolítico, de 1000 µF y de 10 V o más.
- **Se reemplaza con:** uno de más tensión.

### Cable de 5 V a los nodos

- **Para qué:** lleva los 5 V de la fuente a cada nodo.
- **Qué buscar:** **cobre, de dos polos, de 0,5 mm² por polo** (por ejemplo, el paralelo de 2 × 0,5 mm²), para cada
  nodo hasta 10 m; **1 mm²** para el riego ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Se reemplaza con:** cable de red (UTP), si es de cobre: el «CCA» (aluminio cobreado) tiene cerca de 1,5 veces más
  resistencia y no llega.

### Conectores de palanca

- **Para qué:** unir los cables de la fuente sin soldar.
- **Qué buscar:** tipo Wago: los 221 toman de 0,14 a 4 mm²
  ([element14](https://my.element14.com/wago/221-412/terminal-block-pluggable-2pos/dp/2534732)).
- **Se reemplaza con:** otra unión de las de [14 · Unir cables](../aprender/14-unir-cables.md).

## Cajas

### Caja IP65 del tablero y del riego

- **Para qué:** lleva la Potencia, o el nodo de riego, con su lado de 220 V: baja tensión de un lado y 220 V del otro.
- **Qué buscar:** **IP65 cerrada, con prensacables.** El 6, hermética al polvo; el 5, aguanta chorros de agua a baja
  presión. Cada agujero que le hacés sin su prensacables le saca el IP
  ([Montaje en un cuarto húmedo](montaje-cuarto-humedo.md#la-caja-de-220-v)). Arriba, un diferencial de 30 mA; la
  térmica y los fusibles los decide quien instala ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **Se reemplaza con:** nada: en un cuarto húmedo, lo de 220 V va cerrado.

### Caja de los nodos del cuarto

- **Para qué:** proteger el nodo que va adentro del cuarto. El Clima va en su tubo; la Cámara, en una caja con la
  lente libre.
- **Qué buscar:** lo que dice [Montaje › Los nodos en el cuarto](montaje-cuarto-humedo.md#los-nodos-en-el-cuarto).
- **Se reemplaza con:** la que inventes, con lo que pide esa guía.

## Gas, riego y puerta

### Electroválvula de CO₂

- **Para qué:** deja pasar el gas, en la Salida CH7 de la Potencia.
- **Qué buscar:** **solenoide normal cerrada, de resorte, rosca NPT, no BSP.** Conviene de 220 V
  ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)). Verificá en el banco que sin tensión queda
  **cerrada**.
- **Evitá:** una con capacitor de cierre: necesita unos 30 s prendida para cargarlo y los pulsos de CO₂ son de 5 s,
  así que uno corto la deja abierta ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Se reemplaza con:** nada que no cumpla lo de arriba.

### Garrafa y regulador de CO₂

- **Para qué:** la garrafa, con su llave de mano, guarda el gas; el regulador baja la presión a la de trabajo
  ([lección 15](../aprender/15-garrafa-regulador-caudal.md)).
- **Qué buscar:** un **regulador con caudalímetro (L/min).** Con lo que marca se calcula el tope por hora.
- **Se reemplaza con:** nada: sin caudalímetro no hay tope por hora.

### Manguera y abrazaderas de CO₂

- **Para qué:** del regulador a la válvula, y de la válvula al cuarto.
- **Qué buscar:** la que entre en la espiga del regulador que compraste.
- **Se reemplaza con:** —

### Alarma de CO₂ independiente

- **Para qué:** corta el gas aunque Canopilot falle: va en serie con la válvula ([La alarma de CO₂](alarma-co2.md)).
- **Qué buscar:** contacto fail-safe y lo demás de
  [La alarma de CO₂ › Qué tiene que cumplir](alarma-co2.md#qué-tiene-que-cumplir).
- **Se reemplaza con:** nada: con CO₂, es obligatoria.

### Bomba de riego

- **Para qué:** riega; el nodo de riego la prende en la salida de la bomba.
- **Qué buscar:** que su corriente entre en el relé. Por carga, un fusible antes del COM de su relé; si es de
  continua, además, un diodo en paralelo con la carga ([PINOUT de Riego › Materiales](../Nodos/Riego/PINOUT.md#materiales)).
- **Se reemplaza con:** una más grande, con un contactor.

### Válvulas de riego

- **Para qué:** una por zona: abren el agua de esa zona.
- **Qué buscar:** **que cierren solas sin tensión:** solenoide normal cerrada o motorizada con retorno
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Mirá la tensión en la etiqueta y la rosca: NPT o BSP. Las de
  capacitor de retorno van acá, porque el nodo espera la carga
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Se reemplaza con:** nada que quede abierta sin tensión.

### Flotantes del tanque

- **Para qué:** que no riegue con el tanque de solución vacío.
- **Qué buscar:** **flotantes reed** con rosca M16, 0,5 A máx. Probalos con el multímetro antes de instalarlos
  ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)).
- **Se reemplaza con:** nada: son opcionales.

### Switch de puerta

- **Para qué:** que la Potencia sepa si la puerta del cuarto está abierta, para reglas y avisos.
- **Qué buscar:** **switch de puerta de microondas, NO** (cierra con el émbolo apretado)
  ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).
- **Se reemplaza con:** un reed NA. Uno NC sirve tildando «Invertir puerta», pero un cable cortado se lee «cerrada».

## Cámara

### Placa de cámara

- **Para qué:** una foto JPEG a pedido o programada para ver la planta.
- **Qué buscar:** una de las placas de la tabla de [Cámara](../Nodos/Camara/README.md#placa). Con la AI-Thinker,
  también la base ESP32-CAM-MB para grabarla: no trae USB.
- **Se reemplaza con:** otra placa, copiando un modelo con sus pines ([Cámara](../Nodos/Camara/README.md#placa)).

## Seguí en

- [Herramientas](herramientas.md).
- [08 · Buses](../aprender/08-buses.md): direcciones y por qué dos sensores iguales chocan.
- [Todas las guías](README.md).
