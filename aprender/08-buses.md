**Español** · [English](08-buses.en.md)

# 08 · Buses: I²C, DHT y UART

Antes, [03 · 5 V y 3,3 V](03-5v-y-3v3.md) y [06 · GPIO, pull-up y pull-down](06-gpio-pull-ups.md).

## Para qué te sirve en Canopilot

- **I²C en Clima:** todos los sensores en paralelo, SDA en GPIO21 y SCL en GPIO22, bus a 50 kHz. Cada familia tiene
  su dirección: SHT3x en 0x44 o 0x45 según ADDR, SHT4x en 0x44, 0x45 o 0x46 según variante, AHT10/20 en 0x38, HTU21D en 0x40, BME280 y BMP280 en 0x76 o 0x77, BH1750 en 0x23 o 0x5C
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- **I²C en el sensor de CO₂ del Clima:** SCD40/41 en 0x62 y SCD30 en 0x61, en los mismos pines
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md)).
- **DHT en Clima:** un sensor por puerto (GPIO4, 16 y 17), a 5 V y con el DATA por el BSS138. Se leen cada 5 s
  ([Clima](../Nodos/Clima/README.md#cómo-se-comporta)).
- **1-Wire en el Aire:** el DS18B20 opcional de la rejilla de salida: DATA en GPIO26, con 4,7 kΩ a 3V3
  ([PINOUT del Aire](../Nodos/Aire/PINOUT.md#sensor-opcional-de-salida-ds18b20)).
- **UART en Clima,** para un MH-Z19 o un SenseAir S8, a 9600: el TX del sensor va a GPIO33 y el RX a GPIO32
  ([HARDWARE §2](../docs/HARDWARE.md#2-nodos), [PINOUT de Clima](../Nodos/Clima/PINOUT.md)).
- **La detección es al arrancar:** el nodo prueba el catálogo y habilita lo que contesta. Para cambiar un sensor:
  apagar, conectar y reiniciar ([Clima](../Nodos/Clima/README.md#cómo-se-comporta)).

## Teoría mínima

Un **bus** son pocos cables que comparten varios dispositivos o que llevan datos ida y vuelta.

**I²C:** dos líneas, **SDA** (datos) y **SCL** (reloj), más 3,3 V y GND. Ningún chip pone las líneas en alto: sólo
las bajan a GND, y las **resistencias de pull-up** las suben ([TI, SLVA689](https://www.ti.com/lit/an/slva689/slva689.pdf)).
Por eso los pull-ups son obligatorios y van a 3,3 V. Si los módulos ya los traen, no se agregan más; muchos módulos en
paralelo pueden sumar demasiados ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).

![Bus I²C de Clima: SDA en GPIO21, SCL en GPIO22, pull-ups de 4,7 kΩ a 3V3 y tres sensores con su dirección](img/08-bus-i2c.svg)

Cada chip responde a una **dirección**. Dos chips con la misma dirección chocan: dos AHT20 no van en el mismo bus. Dos
SHT30 sí, uno con ADDR a GND (0x44: se escriben en hexadecimal, con 0x adelante; para vos es sólo un nombre) y otro a 3V3 (0x45).

**El largo.** Cuanto más largo el cable, más le cuesta a la señal subir
([TI, SLVA689](https://www.ti.com/lit/an/slva689/slva689.pdf)). Por eso, si hay errores, se baja la frecuencia
([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). En Clima el bus queda en el nodo,
con cables de hasta unos 30 cm.

**DHT:** un solo cable de datos que va y viene. El ESP32 pide una lectura y el sensor contesta con una trama que trae
su checksum, un número de control para saber si llegó bien ([Clima](../Nodos/Clima/README.md#cómo-se-comporta)).

**1-Wire:** un solo cable de datos que va y viene, como el DHT, más 3,3 V y GND. Necesita un pull-up de 4,7 kΩ entre DATA y 3,3 V (o un módulo que ya lo traiga). El Aire lleva un solo DS18B20, así que no hace falta ninguna dirección: el nodo lo encuentra al arrancar ([Aire](../Nodos/Aire/README.md#sensor-opcional-de-salida)).

**UART:** dos líneas que **se cruzan**: el TX de uno va al RX del otro. Los dos lados tienen que hablar a la misma
velocidad (9600 baudios: bits por segundo; para el MH-Z19 y el S8). El MH-Z19 se alimenta con 4,5 a 5,5 V, pero sus líneas son de
3,3 V ([Winsen, hoja del MH-Z19B](https://www.winsen-sensor.com/d/files/manual/mh-z19b.pdf)).

![El TX del sensor de CO₂ va a GPIO33 y su RX a GPIO32, cruzados; el sensor se alimenta con 5 V desde VIN](img/08-uart.svg)

## Práctica: dos SHT3x en el mismo bus

**Necesitás:** un Clima andando y dos módulos SHT30, SHT31 o SHT35.

**Hacés:**

1. Con el nodo apagado, conectá los dos al bus. En uno, el pin ADDR a GND con un Dupont; en el otro, el pin ADDR a 3V3.
2. Prendé el nodo y mirá la web del nodo y, en la web del master (la PC, la Raspberry Pi o el ESP32-S3 que decide por la sala), la pantalla Equipos.
3. Con el nodo andando, desconectá el SCL de los dos sensores y esperá medio minuto.
4. Reconectalo.

**Tenés que ver:**

- **Paso 2:** dos pares de lecturas, uno por dirección; en el master, claves como `clima1/sht3x_44/temp` y
  `clima1/sht3x_45/temp` ([Clima](../Nodos/Clima/README.md#qué-mide)).
- **Paso 3:** a los 15 s, los dos quedan sin dato (`NA`), y el resto del nodo sigue andando
  ([Clima › Qué pasa ante fallas](../Nodos/Clima/README.md#qué-pasa-ante-fallas)).
- **Paso 4:** vuelven las lecturas en las mismas entidades: el nodo ya las había detectado al arrancar.

## Errores típicos

- **Dos sensores con la misma dirección.** No hay multiplexor: la salida es otra dirección o un segundo nodo.
- **Un pull-up o un módulo a 5 V en el I²C.** Ver [03](03-5v-y-3v3.md).
- **TX con TX.** En UART se cruzan.
- **Agregar o cambiar un sensor con el nodo andando** y esperar que aparezca. Se detecta sólo al arrancar: apagá, conectá y reiniciá.
- **Usar la misma ficha para I²C y para DHT.** Conectores distintos, con el orden escrito en la caja
  ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Comprar un BMP280 creyendo que es un BME280.** El BMP280 no mide humedad.
- **Un MH-Z19 de 0-5000.** Satura justo en el umbral de evacuación: la receta (el archivo de configuración del nodo) pide el de 0-10000
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).

## Seguí en

- [PINOUT de Clima](../Nodos/Clima/PINOUT.md): I²C, direcciones y DHT.
- [Qué comprar y qué evitar](../guias/que-comprar.md).
- [Todas las lecciones](README.md).
