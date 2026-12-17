**Español** · [English](que-comprar.en.md)

# Qué comprar y qué evitar

Canopilot no vende hardware: cada pieza se compra suelta. Este es el catálogo: de cada pieza, para qué sirve, qué
buscar para que sirva otra marca y con qué se reemplaza. Qué piezas lleva lo que querés hacer lo dice la
[portada](../sitio/inicio.html#lograr), en «¿Qué querés lograr?», y el «Qué necesitás» de cada recorrido. Sin
precios ni tiendas: cambian. Lo que compres, **probalo en el banco antes de montarlo**.

**Índice:** [Placas](#placas) · [Sensores de clima](#sensores-de-clima) · [Sensor de CO₂](#sensor-de-co₂) · [Relés](#relés) · [Equipos de clima](#equipos-de-clima) · [Aire por IR](#aire-por-ir) · [Luces y DIM](#luces-y-dim) · [Armado](#armado-protoboard-cables-y-resistencias) · [Fuentes](#fuentes) · [Cajas](#cajas) · [Gas, riego y puerta](#gas-riego-y-puerta) · [Cámara](#cámara).

## Placas

### Devkit ESP32-WROOM-32

- **Para qué:** es el ESP32 de Clima, Riego y Aire, y de la Potencia si no usás la Waveshare de abajo.
- **Qué buscar:** el módulo ESP32-WROOM-32 (lo dice la chapa del módulo), en un devkit de 38 o de 30 pines, con USB,
  regulador y 5V/VIN accesibles ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)). Los dos
  llevan el mismo firmware. El orden de los pines cambia entre clones: guiate por la serigrafía de tu placa. El chip
  USB (CP2102, CH340 u otro) define qué driver instalás ([10 · Grabar y leer logs](../aprender/10-grabar-y-logs.md)).
- **Evitá:** un **WROVER** para Clima, Potencia o Riego. En el WROVER, GPIO16 y 17 son de la PSRAM, y las recetas los
  usan ([PINOUT de Clima](../Nodos/Clima/PINOUT.md)).
- **Se reemplaza con:** el ESP32-C3 SuperMini, sólo si lo necesitás. Clima, Riego y Aire tienen receta para él, pero la
  antena varía mucho de un lote a otro ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)). La Potencia no entra en un C3, y la receta de Riego
  para el C3 no tiene las zonas 3 a 6 ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#otras-placas)).
- **Además:** una placa de repuesto. La instalación de referencia lo recomienda
  ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)).

### Placa de la Potencia: Waveshare ESP32-S3-ETH-8DI-8RO

- **Para qué:** la Potencia en una sola placa, la recomendada: el ESP32, 8 relés de 10 A y 8 entradas aisladas. Va
  por WiFi o, si querés, por cable de red al router. Por WiFi, la antena es obligatoria: va enroscada en su conector SMA.
  Se alimenta de 7 a 36 V por bornera: una fuente de 12 o 24 V y 1 A o más, aparte de la de 5 V de los otros nodos
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare)).
- **Qué buscar:** ESP32-S3-ETH-8DI-8RO, o la ESP32-S3-POE-ETH-8DI-8RO, que es la misma placa con PoE. La -C (con CAN) también
  sirve.
- **Se reemplaza con:** la [ESP32-S3-Relay-6CH](#placa-del-riego-o-la-potencia-por-wifi-waveshare-esp32-s3-relay-6ch) (6 relés,
  por WiFi), o un devkit WROOM con módulos de relés, hasta 12 salidas ([Nodo Potencia](../Nodos/Potencia/README.md)).
- **Además:** sirve también para el Riego, con la receta `riego-s3.yaml`: la bomba en CH1 y seis zonas en CH2-CH7, y los
  flotantes sin resistencias ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#placas-waveshare)). Es una placa por nodo: para la
  Potencia y el Riego, dos.

### Placa del Riego o la Potencia por WiFi: Waveshare ESP32-S3-Relay-6CH

- **Para qué:** el Riego (la recomendada) o la Potencia en una sola placa: el ESP32 y 6
  relés de 10 A, por la WiFi de 2,4 GHz. Se alimenta de 7 a 36 V por bornera, con la misma fuente de 12 o 24 V que la
  8DI-8RO ([Fuente de la Potencia y el Riego Waveshare](#fuente-de-12-o-24-v-de-la-potencia-y-el-riego-waveshare)).
- **Qué buscar:** ESP32-S3-Relay-6CH, de Waveshare.
- **Evitá:** usarla en una Potencia que no se puede caer: la 8DI-8RO puede ir por cable y sus entradas están aisladas.
- **Se reemplaza con:** la 8DI-8RO, o un devkit WROOM con módulos de relés.
- **Además:** no trae entradas: la puerta y el dim van a su conector de expansión H1
  ([Armar el tablero §5.2](armar-el-tablero.md#52-esp32-s3-relay-6ch)). Sirve también para el Riego, con
  `riego-s3-6ch.yaml`: la bomba en CH1 y cinco zonas en CH2-CH6, y los flotantes con sus resistencias
  ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#placas-waveshare)).

### El master: una PC o un ESP32-S3

- **Para qué:** decide por la sala: junta las lecturas, corre fases, controladores y reglas, guarda los datos y
  manda los avisos. Hay uno por sala ([Armar el master](armar-el-master.md)).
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
  - **Hay SHT3x falsos.** Al conectarlo, Estado tiene que mostrar temperatura y humedad razonables. Cómo los detecta
    el firmware: [Clima › Cómo se comporta](../Nodos/Clima/README.md#cómo-se-comporta).
  - **SHT4x:** la dirección depende de la variante (0x44, 0x45 o 0x46). Antes de comprar dos iguales, mirá la
    referencia ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- **Se reemplaza con:** otro del catálogo de Clima.
  - **BME280, no BMP280.** El BMP280 no mide humedad, y Clima no lo acepta como BME280
    ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
  - **AHT10/20:** uno solo por bus (0x38).
  - **DHT de cuatro patas:** 1 VCC, 2 DATA, 3 NC, 4 GND, mirando la rejilla con las patas para abajo. En módulos de
    tres pines, seguí la serigrafía ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#dht--5-v-con-bss138)).
- **Además, si querés:** un segundo sensor en el mismo Clima, como respaldo, o un segundo Clima.

### Adaptador de nivel BSS138 (sólo con DHT)

- **Para qué:** los DHT11, DHT22 y AM2302 van a 5 V y el ESP32 lee a 3,3 V: el BSS138 pasa el DATA de uno al otro.
  Sin él, un DHT no se conecta ([Armar el Clima, etapa 4](armar-el-clima.md#etapa-4--los-dht-por-el-bss138-si-van)).
- **Qué buscar:** un módulo BSS138 bidireccional de 4 canales, con pull-ups de los dos lados. Uno por Clima alcanza
  para los tres DHT ([PINOUT de Clima › DHT](../Nodos/Clima/PINOUT.md#dht--5-v-con-bss138)).
- **Se reemplaza con:** nada. Con un SHT3x o un SHT4x no hace falta.

### Cooler y tubo del Clima

- **Para qué:** el tubo de PVC es la caja del Clima, y el cooler lo aspira: el aire de la sala pasa por el sensor
  ([PINOUT de Clima › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)).
- **Qué buscar:** un cooler de 5 V de 30×30×10 mm, **mejor de rulemán** (*ball bearing*), y un tubo de PVC de 40 mm,
  blanco o gris forrado con cinta de aluminio ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Se reemplaza con:** la caja que inventes, siempre que el aire pase por el sensor
  ([Nodo Clima](../Nodos/Clima/README.md)). Con el cooler parado no hay aviso: el sensor empieza a medir el calor del
  ESP32.

### Sensor de luz BH1750

- **Para qué:** que el master sepa si las luces están prendidas, y que el CO₂ y las luces sigan lo medido.
- **Qué buscar:** un módulo BH1750 por I²C. ADDR a GND es 0x23; a 3V3, 0x5C. Publica lux, no PPFD
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)). Va arriba del cooler, viendo la luz.
- **Se reemplaza con:** nada: sin él, el master sigue el horario de la fase y de noche corta las «Lámparas» de la
  Potencia con el relé.

## Sensor de CO₂

### Sensor SCD41

- **Para qué:** mide el CO₂ en el Clima. Con eso el master dosifica, y el Clima hace sonar el
  buzzer ([Clima](armar-el-clima.md#etapa-8--co₂-y-buzzer-si-van)).
- **Qué buscar:** **SCD41.** El firmware lo detecta solo, por I²C.
- **Se reemplaza con:** otro de los que levanta el firmware.
  - **SCD30, SCD40 o S8.** El SCD40 está especificado sólo hasta 2000 ppm ([Sensirion, hoja de datos del SCD4x](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf)).
  - **MH-Z19:** leé la variante impresa. La receta pide la de **0-10000**; la de 0-5000 satura justo en el umbral de
    evacuación ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
  - **Hay MH-Z19 truchos** (placa negra en vez de verde, lecturas que saltan): cómo reconocerlos, en
    [Revspace](https://www.revspace.nl/MH-Z19B).

### Buzzer de evacuación

- **Para qué:** suena al llegar a 5000 ppm y se apaga por debajo de 4000 ppm
  ([Clima](armar-el-clima.md#etapa-8--co₂-y-buzzer-si-van)).
- **Qué buscar:** un módulo **activo** de 3 pines (VCC, GND, I/O), de disparo en alto (suena con el I/O en alto), con transistor propio: el GPIO va directo a su I/O
  ([armar el Clima](armar-el-clima.md#etapa-8--co₂-y-buzzer-si-van)). Que se oiga con los ventiladores andando.
- **Se reemplaza con:** uno sin transistor propio, con un transistor aparte: el GPIO no lo mueve directo.

## Relés

### Módulos de 8 y de 4 relés

- **Para qué:** prenden las cargas de 220 V. En la Potencia, elegí módulos según las salidas que uses: para una sala chica, uno de 4 puede llevar dos lámparas (CH1-CH2) y dos salidas libres; agregá otro módulo sólo si te faltan salidas (con uno de 8 y uno de 4, el de 4 lleva las lámparas y el de 8, CH5-CH12). El Riego usa uno de 4 o de 8, o ninguno si va en una placa Waveshare, que ya los trae ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Qué buscar:** **disparo en bajo, con un optoacoplador por canal y el jumper JD-VCC.** Contactos de 10 A a 250 V:
  mirá la carcasa ([07 · Relés](../aprender/07-reles.md)).
- **Evitá:**
  - **los módulos sin jumper JD-VCC.** Sin poder separar VCC (3,3 V) de JD-VCC (5 V), el alto de 3,3 V del ESP32
    puede no soltar el relé ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md));
  - **los módulos sin optoacoplador.** Se reconocen por un chip chico de 4 patas al lado de cada entrada, casi siempre
    un PC817 o un EL817. Sin él no hay jumper JD-VCC, y la entrada queda atada a los 5 V de las bobinas.
- **Se reemplaza con:** un [contactor](../aprender/16-cargas-grandes-contactor.md) o un SSR, para una carga que no entra en el relé; con motor, un contactor AC-3. Un calefactor, hasta el 80 % del relé:
  en uno de 10 A, hasta ~1500 W ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)). Con menos relés, se cablean sólo las
  salidas que se usan.

## Equipos de clima

Van en las salidas libres de la Potencia (CH1-CH4 son de lámparas). Qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo. En Equipos les asignás el equipo y su Función; varias salidas con la misma Función se prenden juntas
([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).

![Los relés de la Potencia en la 8DI-8RO, la Relay-6CH y el devkit WROOM con un módulo de 4 relés y uno de 8: en las tres, las lámparas van en CH1-CH4](img/salidas-por-placa.svg)

Un humidificador o un ventilador chico también puede ir en un enchufe WiFi, sin gastar una salida
([Enchufes WiFi: Shelly y Tasmota](enchufes-wifi.md)).

### Deshumidificador

- **Para qué:** baja la humedad.
- **Qué buscar:** que **vuelva a arrancar solo** cuando vuelve la tensión. Si queda apagado, la salida no lo puede
  manejar ([PUESTA-EN-MARCHA §1.4](../docs/PUESTA-EN-MARCHA.md#paso-1-4)).
- **Mínimos del compresor:** a un compresor no le sirve arrancar seguido; mirá qué pide el manual de tu equipo.
  Canopilot impone los suyos: de fábrica, la salida lo deja 5 min prendido y 5 min apagado como mínimo, y la web del
  master no deja bajar el apagado de 3 min (180 s). Si tu equipo pide más, subilo en Más → Equipos, en
  **Configurar salidas** de la Potencia, en **Configurar CH…** de esa salida: **Mínimo apagado**.
- **Se reemplaza con:** dos deshumidificadores en dos salidas con la misma Función.

### Humidificador

- **Para qué:** sube la humedad cuando baja.
- **Qué buscar:** que su corriente entre en el relé.
- **Se reemplaza con:** nada: es opcional. Sin él, el control de humedad sólo la baja.

### Calefactor

- **Para qué:** sube la temperatura. Como criterio, elegí NA (normal abierto; en la placa dice NO) para que sin 5 V se apague.
- **Qué buscar:** que su corriente entre en el relé y que tenga **su propio termostato o corte térmico**
  ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Se reemplaza con:** uno más grande, con un [contactor](../aprender/16-cargas-grandes-contactor.md) o un SSR.

### Extractor

- **Para qué:** saca el aire de la sala.
- **Qué buscar:** que su corriente entre en el relé.
- **Se reemplaza con:** uno más grande, con un contactor AC-3, el de motores.

## Aire por IR

### LED IR de 940 nm y transistor NPN

- **Para qué:** mandar la consigna al aire acondicionado por IR, como un control remoto. No lleva relés ni 220 V.
- **Qué buscar:** un LED IR de 940 nm (su luz no se ve), un transistor NPN como el 2N2222 (TO-92) y resistencias de ¼ W:
  100 Ω en serie con el LED, 1 kΩ en la base y 10 kΩ entre base y emisor. Confirmá base, colector y emisor en la hoja
  de datos del componente exacto, no por la cara plana ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#led-ir-con-transistor-fábrica)).
- **Se reemplaza con:** otro LED de 940 nm, o un NPN con sus pines confirmados.

### Sensor de salida del aire (DS18B20, opcional)

- **Para qué:** medir la temperatura de la rejilla de salida del aire.
- **Qué buscar:** un DS18B20 con una resistencia de 4,7 kΩ entre DATA y 3,3 V, o un módulo que ya la traiga
  ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#sensor-opcional-de-salida-ds18b20)).
- **Se reemplaza con:** no hace falta: es opcional, y el nodo funciona sin él.

## Luces y DIM

### Lámparas

- **Para qué:** la luz de la sala, con el horario de la fase. CH1-CH4, una lámpara por canal; en las Waveshare, CH1
  y CH2 de fábrica, y CH3 y CH4 se suman ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)).
- **Qué buscar:** mejor un contactor o un SSR por lámpara, que prende su relé; directo al relé, sólo si el pico de arranque
  (inrush) de sus drivers entra ([16 · Cargas grandes](../aprender/16-cargas-grandes-contactor.md#teoría-mínima)). Para regular el brillo, drivers
  que acepten PWM por su entrada DIM. Con el DIM abierto, las lámparas van al 100 %: la térmica la decide quien
  instala ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **Se reemplaza con:** menos lámparas: de 1 a 4.

### DIM

- **Para qué:** regular el brillo de las lámparas desde el master, con rampa.
- **Qué buscar:** un transistor 2N2222 (TO-92) con una resistencia de 1 kΩ (base) y una de 10 kΩ (base-emisor)
  ([PINOUT de Potencia › Dim por PWM](../Nodos/Potencia/PINOUT.md#dim-por-pwm-2n2222)).
- **Se reemplaza con:** un módulo MOSFET doble «15 A 400 W» (2× D4184). Sin DIM, las lámparas sólo prenden y apagan.
- **Además:** si tus drivers toman el DIM por una ficha RJ45, como los de la instalación de referencia, una ficha RJ45
  hembra para placa, en el tablero: se usan el pin 3 (`DIM+`) y el 5 (`DIM−`)
  ([PUESTA §1.7b](../docs/PUESTA-EN-MARCHA.md#paso-1-7b)).

## Armado: protoboard, cables y resistencias

### Protoboard y cables Dupont

- **Para qué:** armar y probar el nodo en la mesa, sin soldar. No queda en la sala.
- **Qué buscar:** una protoboard común y un kit de cables Dupont: cuáles, en
  [Herramientas › En la mesa](herramientas.md#en-la-mesa-el-primer-clima-sin-soldar).
- **Se reemplaza con:** nada: sin esto hay que soldar desde el primer día.

### Shield de borneras o placa perforada

- **Para qué:** llevar a la sala lo que anduvo en la mesa: la placa se enchufa en el shield y cada cable queda
  atornillado, sin soldar ([14 · Unir cables](../aprender/14-unir-cables.md)).
- **Qué buscar:** un shield de borneras para tu devkit, con la misma cantidad de pines (38 o 30).
- **Se reemplaza con:** una placa perforada, soldando.

### Resistencias

- **Para qué:** dos por Clima, para que mida su riel de 5 V: 10 kΩ y 10 kΩ, o 15 kΩ y 10 kΩ en el C3 ([Armar el Clima](armar-el-clima.md#etapa-2--el-capacitor-y-el-divisor-del-riel)). En la
  Potencia con devkit WROOM, una de 1 kΩ para la puerta y, con el DIM por transistor, una de 1 kΩ y una de 10 kΩ más
  ([Armar el tablero](armar-el-tablero.md)). En el Riego, por cada flotante, una de 10 kΩ, una de 1 kΩ y un capacitor
  de 100 nF; con la 8DI-8RO, ninguno ([Armar el Riego](armar-el-riego.md)).
- **Qué buscar:** de ¼ W; las del divisor del Clima, al 1 %; el capacitor, cerámico (dice 104).
- **Se reemplaza con:** nada.

### Cable de red de la Potencia y el Riego Waveshare

- **Para qué:** opcional: une la 8DI-8RO (Potencia o Riego) al router. Con el cable enchufado, su WiFi se apaga.
- **Qué buscar:** un cable de red armado, del largo que necesites.
- **Se reemplaza con:** la WiFi de la propia placa, con su antena ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare)).

## Fuentes

### Fuente central de 5 V

![Fuente central de 5 V y 5 A en la caja de la Potencia, Wago +5 V y Wago GND, y un cable a cada nodo con 1000 µF; a más de 10 m, fuente de 12 V y un buck LM2596 por nodo](img/alimentacion-5v.svg)

- **Para qué:** alimenta todos los nodos: el +5 V va al pin 5V/VIN de cada uno y el GND, a su pin GND. Un Clima tira
  ~0,6 A en los picos de WiFi y las bobinas de la Potencia ~1 A
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo), [PINOUT de Potencia](../Nodos/Potencia/PINOUT.md)). La Potencia
  con devkit WROOM lleva su fuente adentro de la caja, con cable corto: a 10 m no le alcanza ni 1 mm² para ese amper.
- **Qué buscar:**
  - **5 V y la corriente de lo que alimenta, sobredimensionada un poquito** para ir seguro. La instalación de
    referencia usa una central de 5 V y 5 A ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación));
  - **que se pueda ajustar** a 5,1-5,2 V, como en la instalación de referencia.
- **Evitá:** la fuente y el USB conectados a la vez al mismo nodo. Para grabar por USB, desenchufá del nodo el cable de
  la fuente ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Se reemplaza con:** para tiradas de más de 10 m, una fuente central de 12 V y 3 A y un buck LM2596 (3 A) en cada
  nodo, también en los cercanos, con preset para ajustar la salida. El buck baja los 12 V a 5 V en el nodo: aunque en
  el cable caigan unos volts, al 5V/VIN le llegan 5 V parejos, y con 0,5 mm² por polo llega a unos 50 m. Su salida va
  al 5V/VIN, con el capacitor de 1000 µF ahí, y su entrada y su salida comparten GND
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). **Ajustá el buck antes de conectar el nodo:** de fábrica puede
  dar hasta los 12 V de la entrada, y eso quema el ESP32. Con 12 V en la entrada y nada en la salida, medí la salida con
  el tester y girá el tornillo del preset hasta 5,1-5,2 V (suele ser de muchas vueltas).

### Cargador de celular de 5 V, para un Clima solo

- **Para qué:** alimenta un Clima por su USB cuando va solo, en lugar de la fuente central y del cable de 5 V
  ([Armar el Clima, etapa 6](armar-el-clima.md#etapa-6--la-alimentación-en-la-sala)).
- **Qué buscar:** de 5 V y 1 A o más, y un cable USB que entre en tu placa: un Clima tira ~0,6 A en los
  picos de WiFi ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#consumo)). Su entrada es de 220 V: enchufalo fuera de la
  sala húmeda y llevá hasta el nodo sólo el cable USB ([Montaje en una sala húmeda](montaje-sala-humeda.md)).
- **Evitá:** el cargador y la fuente central en el mismo nodo ([Fuente central de 5 V](#fuente-central-de-5-v)).
- **Se reemplaza con:** la [fuente central de 5 V](#fuente-central-de-5-v), si el Clima va con los demás nodos.

### Fuente de 12 o 24 V de la Potencia y el Riego Waveshare

- **Para qué:** alimenta la placa Waveshare de la Potencia o del Riego (la 8DI-8RO o la Relay-6CH) por su bornera, que
  acepta de 7 a 36 V. Va aparte de la fuente central de 5 V, que sigue alimentando a los otros nodos
  ([PINOUT de Potencia › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare), [PINOUT de Riego](../Nodos/Riego/PINOUT.md#placas-waveshare)).
- **Qué buscar:** de 12 o 24 V y 1 A o más, sobredimensionada un poquito. Su entrada es de 220 V: va en la zona de 220 V del tablero
  y la conecta quien hace esa parte ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **Además:** si la bomba y las válvulas de CO₂ y del riego son de **continua** (DC) y del **mismo voltaje** que ella,
  la misma fuente las alimenta y no sumás otra. Muchas válvulas de riego son de 24 V de alterna (VAC) y no se alimentan
  de esta fuente. Sumale a ese 1 A la corriente de la etiqueta de la bomba y de cada válvula que pueda estar abierta a
  la vez, y sobredimensioná un poquito.
- **Se reemplaza con:** la central de 12 V, si usás esa (tiradas de más de 10 m) y le sobra 1 A. Con el devkit WROOM
  no hace falta: va con la central de 5 V.

### Capacitor de 1000 µF

- **Para qué:** sostiene el riel de 5 V en la entrada de cada nodo: va entre VIN y GND
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Respetá la polaridad: la franja del capacitor marca el −, que va
  a GND.
- **Qué buscar:** electrolítico, de 1000 µF y de 10 V o más.
- **Se reemplaza con:** uno de más tensión.

### Cable de 5 V a los nodos

- **Para qué:** lleva los 5 V de la fuente al 5V/VIN de cada nodo, y el GND de la fuente a su GND.
- **Qué buscar:** **cobre, de dos polos, de 0,5 mm² por polo como mínimo** (por ejemplo, el paralelo de 2 × 0,5 mm²),
  para cada nodo hasta 10 m; **1 mm²** para el riego con devkit ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Una placa Waveshare no lleva este cable.
- **Se reemplaza con:** otro cable de cobre de dos polos de esa sección, no «CCA» (aluminio cobreado): tiene cerca de
  1,5 veces más resistencia y no llega.\*

### Conectores de palanca

- **Para qué:** unir los cables de la fuente sin soldar.
- **Qué buscar:** tipo Wago: los 221 toman de 0,14 a 4 mm²
  ([element14](https://my.element14.com/wago/221-412/terminal-block-pluggable-2pos/dp/2534732)).
- **Se reemplaza con:** otra unión de las de [14 · Unir cables](../aprender/14-unir-cables.md).

## Cajas

### Caja IP65 del tablero y del riego

- **Para qué:** lleva la Potencia, o el nodo de riego, con su lado de 220 V: baja tensión de un lado y 220 V del otro.
- **Qué buscar:** **IP65 cerrada, con prensacables.** Qué quiere decir el IP65, y que cada agujero sin su prensacables
  le saca el IP: [Montaje en una sala húmeda](montaje-sala-humeda.md#la-caja-de-220-v). A la entrada, un diferencial de
  30 mA; la térmica y los fusibles los decide quien instala
  ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **Se reemplaza con:** nada: en una sala húmeda, lo de 220 V va cerrado.

### Caja de los nodos de la sala

- **Para qué:** proteger el nodo que va adentro de la sala. El Clima va en su tubo; la Cámara, en una caja con la
  lente libre.
- **Qué buscar:** lo que dice [Montaje › Los nodos en la sala](montaje-sala-humeda.md#los-nodos-en-la-sala).
- **Se reemplaza con:** la que inventes, con lo que pide esa guía.

## Gas, riego y puerta

### Electroválvula de CO₂

- **Para qué:** deja pasar el gas, en el puerto que elijas en «Puerto de la válvula CO2».
- **Qué buscar:** **solenoide normal cerrada, de resorte, rosca NPT, no BSP,** de 220 V o de continua (DC):
  la tensión está en su etiqueta ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Verificá en el
  banco que sin tensión queda **cerrada**.
- **Si es de continua** (la opción de baja tensión: sin 220 V en la válvula):
  - su fuente, del voltaje de la válvula, que dé la corriente de su etiqueta y un poco más; con una Waveshare, la de
    la placa, si la válvula es de su voltaje ([Fuente de 12 o 24 V](#fuente-de-12-o-24-v-de-la-potencia-y-el-riego-waveshare));
  - un diodo en paralelo con la bobina, con la banda (el cátodo) del lado del +;
  - el relé corta el + de esa fuente, con un fusible antes de su COM (recomendado), y su hoja tiene que admitir en continua la
    corriente de la válvula ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
- **Evitá:** una con capacitor de cierre: necesita unos 30 s prendida para cargarlo y los pulsos de CO₂ son de 5 s
  de fábrica, así que uno corto la deja abierta ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Se reemplaza con:** nada que no cumpla lo de arriba.

### Garrafa y regulador de CO₂

- **Para qué:** la garrafa, con su llave de mano, guarda el gas; el regulador baja la presión a la de trabajo
  ([lección 15](../aprender/15-garrafa-regulador-caudal.md)).
- **Qué buscar:** un **regulador con caudalímetro (L/min).** Con lo que marca se calcula el tope por hora.
- **Se reemplaza con:** nada: sin caudalímetro no hay tope por hora.

### Manguera y abrazaderas de CO₂

- **Para qué:** del regulador a la válvula, y de la válvula a la sala.
- **Qué buscar:** la que entre en la salida del regulador que compraste y en la espiga de la válvula (rosca NPT de un
  lado, púa del otro; mirá si la rosca de tu válvula es hembra o macho), con abrazaderas.
- **Se reemplaza con:** —

### Alarma de CO₂ independiente

- **Para qué:** corta el gas aunque Canopilot falle: va en serie con la válvula ([La alarma de CO₂ independiente](alarma-co2.md)).
- **Qué buscar:** contacto fail-safe y lo demás de
  [La alarma de CO₂ › Qué tiene que cumplir](alarma-co2.md#qué-tiene-que-cumplir).
- **Se reemplaza con:** nada. Es recomendada: sin ella, su salida alimenta la válvula directo y, si el relé se suelda, el
  gas queda abierto hasta que cierres la llave de la garrafa.

### Bomba de riego

- **Para qué:** riega; el nodo de riego la prende en la salida de la bomba.
- **Qué buscar:** que su corriente entre en el relé. Se recomienda un fusible antes del COM de su relé. Si es de
  continua, un diodo en paralelo con la bobina, con la banda (el cátodo) del lado del +
  ([PINOUT de Riego › Materiales](../Nodos/Riego/PINOUT.md#materiales)).
- **Se reemplaza con:** una más grande, con un contactor.

### Válvulas de riego

- **Para qué:** una por zona: abren el agua de esa zona.
- **Qué buscar:** **que cierren solas sin tensión:** solenoide normal cerrada o motorizada con retorno
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)). Mirá la tensión en la etiqueta y la rosca: NPT o BSP. Con una
  Waveshare, las de continua (DC) del voltaje de su fuente ([Fuente de 12 o 24 V](#fuente-de-12-o-24-v-de-la-potencia-y-el-riego-waveshare))
  van con un diodo en la bobina y, recomendado, un fusible antes del COM, como la [bomba](#bomba-de-riego); las de 24 V de alterna (VAC),
  con su transformador y sin diodo. Las de
  capacitor de retorno van acá, porque el nodo espera la carga
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Se reemplaza con:** nada que quede abierta sin tensión.

### Flotantes del tanque

- **Para qué:** que no riegue con el tanque de solución vacío.
- **Qué buscar:** **flotantes reed** con rosca M16, 0,5 A máx. Probalos con el tester antes de instalarlos
  ([PINOUT de Riego](../Nodos/Riego/PINOUT.md#flotantes-del-tanque-de-solución)).
- **Se reemplaza con:** nada: son opcionales.

### Switch de puerta

- **Para qué:** que la Potencia sepa si la puerta de la sala está abierta, para reglas y avisos.
- **Qué buscar:** **switch de puerta de microondas, NA** (normal abierto; en el switch dice NO): cierra con el émbolo
  apretado
  ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).
- **Se reemplaza con:** un reed NA. Uno NC sirve tildando «Invertir puerta», pero un cable cortado se lee «cerrada».

## Cámara

### Placa de cámara

- **Para qué:** una foto JPEG a pedido o programada para ver la planta.
- **Qué buscar:** una de las placas de la tabla de [Cámara](../Nodos/Camara/README.md#placa). Con la AI-Thinker,
  también la base ESP32-CAM-MB para grabarla: no trae USB.
- **Se reemplaza con:** otra placa, copiando un modelo con sus pines ([Cámara](../Nodos/Camara/README.md#placa)).

## Seguí en

- [08 · Buses: I²C, DHT y UART](../aprender/08-buses.md): direcciones y por qué dos sensores iguales chocan.
- [Todas las guías](README.md).

\* También sirve un cable de red (UTP) de cobre, con los 4 pares: 4 hilos a +5 V y 4 a GND; con un solo par no alcanza.
Alcanza para todos los nodos menos el riego (1 mm²).
