**Español** · [English](PINOUT.en.md)

# Nodo Clima — pinout y conexiones

Placa: devkit ESP32-WROOM-32 de 38 o 30 pines (el dibujo es el de 30, tipo DOIT DevKit V1), con USB, regulador de 3,3 V y entrada 5V/VIN. **El
orden de los pines cambia entre clones y entre placas de 38 y 30 pines: guiate por la serigrafía de tu placa, no por
el dibujo.** No usar este mapa para S3, C3 ni WROVER. El módulo WROOM suelto no tiene entrada de 5 V. En placa se
probaron el I²C (SHT31, SHT30 y BH1750), los DHT por el BSS138 y la OTA ([PRUEBAS](PRUEBAS.md)).

```
                                antena
                          ┌──────────────────┐
                       EN ┤                  ├── D23
                  VP (36) ┤                  ├── D22  → SCL de todos los I²C
                  VN (39) ┤                  ├── TX0
                      D34 ┤                  ├── RX0
   D35 ← divisor del riel ┤                  ├── D21  → SDA de todos los I²C
             D32 → RX CO₂ ┤                  ├── D19
             D33 ← TX CO₂ ┤                  ├── D18 → buzzer
                          ┤                  ├── D5
                          ┤                  ├── TX2 (17) → LV3 BSS138 → DHT 3
                          ┤                  ├── RX2 (16) → LV2 BSS138 → DHT 2
                          ┤                  ├── D4       → LV1 BSS138 → DHT 1
                          ┤                  ├── D2
                          ┤                  ├── D15
                      GND ┤                  ├── GND
                5 V → VIN ┤                  ├── 3V3  → VCC de los I²C y LV del BSS138
                          └───────┬──┬───────┘
                                 USB
```

![Esquema del Clima: SHT31, SHT30 y BH1750 por I²C en GPIO21/22, tres DHT por el BSS138, divisor del riel en GPIO35 y cooler a 5 V](diagramas/esquema.png)

![Esquema del CO₂: SCD por I²C a 3V3, MH-Z19 o S8 por UART en GPIO32/33 con +5 V, y buzzer en GPIO18](diagramas/esquema-co2.png)

Libres de strap (0, 2, 5, 12, 15) y de flash (6-11). GPIO16/17 sirven en WROOM-32; en un WROVER son de la PSRAM.
Los DHT usan 16 y 17, así que la placa tiene que ser WROOM-32.

## Alimentación

| Desde | A | Nota |
|---|---|---|
| +5 V y GND de la fuente | VIN y GND | consumo: ver [Consumo](#consumo) |
| Cargador de celular, 5 V y 1 A o más | USB del devkit | si el Clima va solo, en lugar de la fuente: nunca los dos a la vez |
| — | VIN–GND | 1000 µF / 10 V o más, respetando la polaridad |
| 5 V (VIN) | VCC de los DHT, HV del BSS138 y el cooler | |
| 3V3 del devkit | VCC de los I²C y LV del BSS138 | |
| GND | todo | masa común |

**No conectar 5 V a 3V3 ni a los GPIO.** Para grabar por USB, desconectar la fuente de 5 V del nodo: así no se unen
dos fuentes a ciegas.

**Consejo:** para los puentes y las conexiones cortas (sensores y eso) sirven los hilos sueltos de un cable UTP: son
rígidos y se sueldan fácil. Se cortan al largo justo y, al acercarles el soldador con estaño, la cubierta se retrae
sola: no hace falta pelarlos. Usar sólo los hilos que hacen falta: para llevar 5 V y GND a un sensor alcanzan dos.

### Medición del riel de 5 V

El nodo publica `Riel 5V` (V, 2 decimales, cada 60 s, mediana de 5 lecturas) con un divisor de dos resistencias de
**10 kΩ, 1 %** en el devkit (en el C3, 15 kΩ arriba: [Otras placas](#otras-placas)):

| Resistencia | De | A |
|---|---|---|
| 10 kΩ | 5V/VIN | GPIO35 |
| 10 kΩ | GPIO35 | GND |

El pin ve 2,5 V con el riel en 5 V, dentro del rango de 12 dB; el firmware multiplica por 2. Consume unos 0,25 mA.
**No conectar GPIO35 directo al riel.** Sin el divisor el pin queda al aire y la lectura no sirve.

`Riel 5V` mide la tensión del pin 5V/VIN, llegue por la fuente o por el USB. Por USB puede dar algo menos de 5 V;
cuánto es lo normal, sin medir. Ningún aviso de fábrica la vigila: el nodo no compara `Riel 5V` con ningún umbral.

## I²C · todos los sensores a 3V3

| Pata del módulo | Va a |
|---|---|
| VCC / VDD | 3V3 |
| GND | GND |
| SDA | GPIO21 |
| SCL | GPIO22 |

Todos en paralelo, bus a 50 kHz. Aunque un módulo diga que admite 5 V, acá va a **3,3 V** y sus pull-ups también. El
bus queda local al nodo: cables de hasta unos 30 cm como punto de partida.

Dirección y patas extra de cada familia:

- **SHT30/31/35:** ADDR a GND = 0x44; ADDR a 3V3 = 0x45. ALERT no se usa. Si el módulo expone nRESET, respetar su
  pull-up y no forzarlo a GND. Un SHT30 y un SHT31 en paralelo van uno en 0x44 y otro en 0x45.
- **SHT40/41/45:** dirección de fábrica según variante (0x44, 0x45 o 0x46), sin ADDR. Verificar la referencia antes
  de comprar dos iguales.
- **AHT10/AHT20:** 0x38. Uno solo por bus.
- **HTU21D / Si7021 / SHT21:** 0x40. Uno solo entre estos.
- **BME280:** SDO a GND = 0x76, a 3V3 = 0x77; CSB/CS a 3V3 para modo I²C. En módulos con etiquetas SPI, SDI es SDA y
  SCK es SCL. El **BMP280** no mide humedad y no se acepta como BME280.
- **BH1750:** ADDR a GND = 0x23, a 3V3 = 0x5C. Publica lux; no lo convierte a PPFD.
- **SCD30 y SCD40/41**: direcciones fijas, 0x61 el SCD30 y 0x62 el SCD40/41. Van en el mismo bus.

Pull-ups: si los módulos ya traen las de SDA/SCL a 3V3, no agregar una pareja por sensor. Si no hay ninguna, una de
**4,7 kΩ de SDA a 3V3 y otra de SCL a 3V3**. Muchos módulos en paralelo suman demasiadas: revisar el equivalente.

Cada dirección es única en el bus: dos SHT30 en 0x44 y 0x45 andan; dos AHT20 en 0x38 chocan. No hay multiplexor: la
salida es otra dirección soportada o un segundo nodo.

## DHT · 5 V con BSS138

DHT11, DHT22 y AM2302: **5 V, DATA y GND**, un sensor por puerto. DATA pasa por un módulo **BSS138 bidireccional de
4 canales** con pull-ups a ambos lados.

| BSS138 | Va a |
|---|---|
| LV | 3V3 del ESP32 |
| HV | 5 V |
| GND (los dos, si tiene dos) | GND |
| LV1 / HV1 | GPIO4 / DATA del DHT 1 |
| LV2 / HV2 | GPIO16 / DATA del DHT 2 |
| LV3 / HV3 | GPIO17 / DATA del DHT 3 |
| LV4 / HV4 | libres |

VCC de cada DHT a 5 V y GND a la masa común.

El módulo BSS138 normalmente ya trae las resistencias. Armado con MOSFETs sueltos, cada línea lleva pull-up a 3V3 del
lado LV y a 5 V del lado HV, 4,7-10 kΩ por lado (Nexperia AN10441). Un divisor resistivo no sirve: DATA va en los dos
sentidos.

DHT de **cuatro patas**, mirando la rejilla de frente con las patas hacia abajo: **1 VCC, 2 DATA, 3 NC, 4 GND**. En
módulos de tres pines y AM2302 cableados, seguir su serigrafía: no adivinar por color u orden.

## UART · sensores de CO₂
MH-Z19B/C y SenseAir S8 hablan UART a 9600 baudios, con el sensor alimentado a 5 V. Los SCD30/40/41 no usan UART: van por I²C.

| Pata del sensor | Va a (devkit) | Va a (C3) |
|---|---|---|
| 5 V | 5 V | 5 V |
| GND | GND | GND |
| TX del sensor | GPIO33 (RX del ESP32) | GPIO1 |
| RX del sensor | GPIO32 (TX del ESP32) | GPIO0 |

Nivel lógico del sensor: 3,3 V según la hoja de datos de MH-Z19B y S8. Medí el TX con el tester antes de conectarlo: nunca 5 V en un GPIO.

## Buzzer · alarma de CO₂
Módulo activo de 3 pines (VCC, GND, I/O), de disparo en alto (suena con el I/O en alto), con transistor propio: el I/O va directo a **GPIO18** del devkit o **GPIO20** del C3. VCC y GND, según la serigrafía del módulo. Uno de disparo en bajo suena siempre y calla en la alarma.

## Tubo aspirado

Así lo armé yo: todo el nodo dentro de un tubo vertical de PVC de 40 mm (cada uno es libre de inventar el suyo). De abajo hacia arriba:

1. **SHT** (o SHT30 + SHT31 en paralelo, 0x44 y 0x45) en la boca de abajo, primero en el camino del aire. Colgado de
   su cable 3-5 cm por debajo de la placa, no pegado a ella: la placa también calienta por conducción.
2. **SCD30/40/41**, aguas abajo del SHT: el CO₂ se mide con el aire que ya pasó por el SHT.
3. **ESP32**, aguas abajo del sensor: su calor (~0,5 W con WiFi) sale por el escape. Al revés, con un caudal de
   ~1 CFM el SHT mediría ~0,9 °C de más *(estimado, no medido)*.
4. **Cooler** de 5 V arriba, chupando hacia arriba: el aire entra por abajo. El flujo buscado es mínimo; con 0,5 m/s
   ya se saca la mayor parte del error por radiación. Rojo a 5 V, negro a GND.
5. **BH1750** arriba del cooler, separado unos milímetros para que el escape salga de costado. Tiene que ver la luz:
   **nunca adentro del tubo**. El aire caliente no le cambia la medición.

Medidas: los 40 mm son exteriores; adentro quedan 34-36 mm según la pared. Un devkit con Dupont entra justo:
medir antes de cortar. El cooler de 30×30 tiene 42 mm de diagonal: cortale las cuatro esquinas del marco, donde
van los tornillos, y entra justo en la boca de arriba. Las aspas no se tocan.

Tubo blanco, o gris forrado con cinta de aluminio, para que el sol de las lámparas no lo caliente. Mantener la
electrónica seca y el sensor lejos del regulador del devkit.

## Consumo

Por Clima: ~0,25 A promedio (~1,3 W) y ~0,6 A en los picos de WiFi *(típicos, no medidos)*: ESP32 0,10-0,13 A, cooler
0,06-0,15 A según modelo, sensores menos de 1 mA. La fuente de 5 V, o el cargador de celular de 1 A o más, tiene que dar esos picos con margen.

El AMS1117 del devkit necesita ~4,3 V a la entrada; los picos duran milisegundos y los absorbe el capacitor de 1000 µF.
Medir los 5 V **en el nodo** con la WiFi activa: con un cable largo o fino, la caída en los picos deja al regulador sin
margen.

## Materiales

- Devkit ESP32-WROOM-32 con USB, regulador y 5V/VIN accesibles; no WROVER: los DHT usan GPIO16 y 17.
- Capacitor de 1000 µF / 10 V o más.
- Sensores del catálogo que se consigan ([README › Qué mide](README.md#qué-mide)): no hay combinación mínima
  obligatoria. La instalación de referencia lleva un SHT30 y un SHT31 en paralelo (0x44 y 0x45) y un BH1750.
- Hasta 3 DHT11, DHT22 o AM2302 y, si va alguno, un BSS138 de 4 canales con pull-ups.
- Dos resistencias de 4,7 kΩ para SDA y SCL, sólo si ningún módulo las trae.
- 10 kΩ + 10 kΩ (devkit) o 15 kΩ + 10 kΩ (C3), 1 % para el divisor del riel.
- Para CO₂: un SCD30, SCD40/41, MH-Z19B/C o S8, y un buzzer activo de 3 pines. Cableado: secciones «UART» y «Buzzer» de este archivo.
- Tubo de PVC de 40 mm, blanco o gris forrado con cinta de aluminio, y un cooler de 5 V de 30×30×10 mm, mejor de
  rulemán (*ball bearing*).
- Conectores distintos para **PWR (5V/GND)**, **I²C (3V3/GND/SDA/SCL)** y **DHT1/2/3 (5V/DATA/GND)**, con ese orden
  escrito en la caja y en ambos extremos: no intercambiar I²C y DHT por usar la misma ficha.
- Hilos sueltos de cable UTP para los puentes y las conexiones cortas (ver [Alimentación](#alimentación)).
- Alimentación, una de dos: cable de 5 V hasta la fuente central ([Qué comprar › Fuentes](https://canopilot.com/guias/que-comprar.html#fuentes)),
  o un cargador de celular de 5 V y 1 A o más con su cable USB.
- Alivio de tracción, acceso al USB y a BOOT/EN, antena lejos del metal. Etiqueta con `cp-clima-...`, su nombre en
  Canopilot, fecha y puertos ocupados.

## Fuentes

- [Espressif: ESP32 DevKitC](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html) y [ESP32-WROOM-32](https://documentation.espressif.com/esp32_wroom-32_datasheet_en.pdf): alimentación, GPIO y variante de módulo.
- [Sensirion: SHT3x](https://sensirion.com/media/documents/213E6A3B/63A5A569/Datasheet_SHT3x_DIS.pdf) y [SHT4x](https://sensirion.com/resource/datasheet/sht4x): tensión y direcciones.
- [Bosch: BME280](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf): pines I²C, direcciones e identificador.
- [Silicon Labs: Si7021](https://www.silabs.com/documents/public/data-sheets/Si7021-A20.pdf), [ASAIR: AHT20](https://www.aosong.com/userfiles/files/media/AHT20%20%E8%8B%B1%E6%96%87%E7%89%88%E8%AF%B4%E6%98%8E%E4%B9%A6%20A0%2020201222.pdf) y [ESPHome: HTU21D/Si7021/SHT21](https://esphome.io/components/sensor/htu21d/): familias y bus.
- ROHM: BH1750 (datasheet): alimentación, direcciones y lux.
- [ASAIR: DHT11](https://www.aosong.com/en/Products/info.aspx?itemid=2257), manual DHT11 V1.3 y manual AM2302: alimentación, trama y patillaje.
- [Nexperia AN10441](https://assets.nexperia.com/documents/application-note/AN10441.pdf): conversión bidireccional con MOSFET. Usarla en el DATA del DHT es elección de este nodo.

Los diagramas describen conexiones por **nombre de pin**: no son fotos ni reemplazan la serigrafía de un módulo
distinto.

## Otras placas

- **DevKitC de 38 pines:** el mismo firmware y la misma receta (`clima.yaml`); sólo cambia dónde está cada pin en la placa.
- **ESP32-C3 SuperMini:** `clima-c3.yaml`, el mismo firmware con otros pines. Con `clima.ps1`, agregá `-C3`. En la instalación de referencia se descartó por la antena: en el mismo lugar dio −62 dBm contra −33 dBm de una antena de PCB ([HARDWARE §1](comun/docs/HARDWARE.md)). El orden de los pines cambia entre
  fabricantes: guiate por la serigrafía. Quedan sin usar 2, 8 y 9 (strap) y 18 y 19 (USB).

| Función | Devkit (38 o 30) | C3 SuperMini |
|---|---|---|
| DHT 1 / 2 / 3 | 4 / 16 / 17 | 4 / 5 / 10 |
| SDA / SCL | 21 / 22 | 6 / 7 |
| Riel 5 V (ADC1) | 35 | 3 |
| UART CO₂: TX del sensor / RX del sensor | 33 / 32 | 1 / 0 |
| Buzzer activo | 18 | 20 |

El ADC del C3 satura cerca de 2,5 V: el divisor del riel pasa a **15 kΩ arriba y 10 kΩ abajo** (5 V → 2,0 V) y
`clima-c3.yaml` ya multiplica por 2,5.
