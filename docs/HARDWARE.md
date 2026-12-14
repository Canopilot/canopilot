**Español** · [English](HARDWARE.en.md)

# Hardware de la instalación de referencia

El hardware de la sala donde se prueba Canopilot: qué placa lleva cada nodo, qué tiene conectado, en qué pin y cómo
se alimenta. Sirve de punto de partida para armar la tuya. Si este archivo y la receta de un nodo no coinciden,
manda la receta. Precios y links de compra no van acá: cambian.

## 1. Decisiones de hardware

- **Los nodos, en devkit ESP32-WROOM-32** (`board: esp32dev`), salvo la Cámara (ESP32-CAM) y las placas Waveshare de la
  Potencia y del Riego (abajo). El C3 SuperMini tiene receta propia
  (`<nodo>-c3.yaml`), pero acá se descartó: la antena es lotería de lote (−62 dBm contra −33 dBm de una antena de PCB
  en el mismo lugar). Conviene tener una placa de repuesto.
- **Las placas que se usaron (CP2102):** ESP32-D0WD-V3 rev v3.1, 4 MB de flash
  (fabricante 0xC4), VRef del ADC calibrada de fábrica, eFuses vírgenes (sin cifrado ni secure boot, descarga por
  UART y JTAG habilitados) y firmware AT 2.4.0 de fábrica. **El auto-reset no las deja en modo descarga** (esptool:
  `Wrong boot mode detected (0x13)`, también con reset lento): para grabar por USB, **mantener BOOT apretado** mientras
  conecta. Arreglo de siempre si molesta: 10 µF entre EN y GND. Las grabaciones siguientes van por OTA.
  El voltaje de la flash no está fijado por eFuse: lo decide GPIO12 al arrancar, y en alto la placa no bootea.
  Ninguna receta usa GPIO12.
- **Potencia en WROOM + módulo de 8 relés y uno de 4 (12 salidas)** (`Nodos/Potencia/potencia.yaml`). Mismo firmware en placas Waveshare
  con relés incluidos: ESP32-S3-ETH-8DI-8RO (`potencia-s3.yaml`, con `pca9554_caliente`) y ESP32-S3-Relay-6CH (`potencia-s3-6ch.yaml`).
- **Riego, igual:** el mismo firmware en la ESP32-S3-ETH-8DI-8RO (`riego-s3.yaml`) y en la ESP32-S3-Relay-6CH
  (`riego-s3-6ch.yaml`, hasta cinco zonas).
- **Una fuente central de 5 V para todos los nodos** (§3); con tiradas de más de 10 m, 12 V y un buck por nodo.
- **Ningún nodo lleva relé salvo la Potencia y el Riego.** La válvula de CO₂ va a un relé de la Potencia; el sensor de CO₂ va en el Clima.

## 2. Nodos

| Nodo | Receta | Qué tiene | Pines |
|---|---|---|---|
| Clima 1, 2 y 3 | [`Nodos/Clima/clima.yaml`](../Nodos/Clima/clima.yaml), la misma para todos | Sensores presentes del catálogo, incluido CO₂ (SCD30/40/41, MH-Z19, S8); BH1750 opcional; buzzer | Entrada 5 V; I²C 3V3 SDA 21/SCL 22; DHT a 5 V vía BSS138, GPIO4/16/17; riel 5 V GPIO35; CO₂ UART TX→33, RX→32; buzzer GPIO18 |
| Potencia | `Nodos/Potencia/potencia.yaml` | módulos de 8 y 4 relés + entrada de puerta | ver §2.1 |
| Riego | `Nodos/Riego/riego.yaml` | módulo de 4 u 8 relés del mismo tipo que el de la Potencia (bomba de riego y hasta 6 zonas, todo opcional) + 2 flotantes de contacto a GND en el tanque de solución, opcionales. El desagote no es parte del sistema | bomba 16 · zonas 1 a 6: 17, 18, 21, 22, 23, 13 · BAJO de solución 27 · CORTE de solución 32 |
| Aire | `Nodos/Aire/aire.yaml` | LED IR de 940 nm con transistor NPN 2N2222; DS18B20 opcional | GPIO25 (IR), GPIO26 (DS18B20, opcional) |
| Cámara | [`Nodos/Camara/camara.yaml`](../Nodos/Camara/camara.yaml) | ESP32 con cámara (AI-Thinker ESP32-CAM de fábrica, u otra de las placas de su README); entrega una foto JPEG por pedido. Sólo con el master en PC o Raspberry Pi | los de cada placa, en [`Nodos/Camara/modelos/`](../Nodos/Camara/modelos/) |
| Potencia y Riego en placa Waveshare | `potencia-s3.yaml`, `potencia-s3-6ch.yaml`, `riego-s3.yaml` y `riego-s3-6ch.yaml`, cada una en la carpeta de su nodo | ESP32-S3 con los relés incluidos: ESP32-S3-ETH-8DI-8RO (8 relés, por WiFi o cable de red) o ESP32-S3-Relay-6CH (6 relés, por WiFi); alimentación de 7 a 36 V por bornera | [Potencia › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare) y [Riego › Placas Waveshare](../Nodos/Riego/PINOUT.md#placas-waveshare) |

Clima usa un único firmware adaptativo: no se editan bloques según qué sensor haya.
Conexiones, catálogo, 5 V, imágenes y carga: [`Nodos/Clima/README.md`](../Nodos/Clima/README.md).
Temperatura/humedad van juntas en el escudo ventilado para comparar; el BH1750 debe quedar expuesto a la luz.
El SCD de CO₂ va en el tubo, después del SHT; para CO₂ se recomienda el SCD41.
El master conserva cada sensor por separado; elegir SHT45 como principal se hace en el controlador, no en el firmware.
La detección de pérdida de datos está implementada; comparar deriva o decidir cuál de dos sensores tiene razón sigue pendiente.
Los tres nodos usan `Nodos/Clima/clima.yaml`.

### 2.1 Potencia: mapa de canales

Con qué contacto va cada canal y qué hace sin 5 V:
[Potencia › Salidas configurables](../Nodos/Potencia/README.md#salidas-configurables). Qué cable va a qué pin:
[PINOUT de la Potencia](../Nodos/Potencia/PINOUT.md). Lo que decide el diseño:

- **La salida de la válvula de CO₂** va directo a la válvula o, si tenés la alarma de CO₂ (recomendada), en serie con su contacto (§4).
- **El dim** va por PWM a 500 Hz, con un 2N2222: su emisor une el GND del ESP32 con el `DIM−` de los drivers. Sirve
  también el módulo MOSFET doble «15 A 400 W».

Con el devkit y dos módulos (8 + 4), el de 4 lleva las lámparas (CH1-CH4) y el de 8, CH5-CH12; con un solo módulo, el de 8 va en CH1-CH8 y el de 4, en CH1-CH4.

Módulo de disparo en bajo: **sin el jumper JD-VCC**, VCC del módulo a 3,3 V y JD-VCC a los 5 V centrales. Si
dispara en alto, `reles_invertidos: "false"`. El riego usa un módulo de 4 u 8 canales del mismo tipo,
con el mismo cableado y `reles_invertidos: "true"`. Si en el módulo conviven cargas de 220 V y de baja tensión,
queda un canal sin cablear entre unas y otras. Con los flotantes instalados y el tanque de solución vacío, el nodo no deja regar.
La receta de la Potencia **no** tiene arranque en caliente: un OTA o un reset sueltan los 12 relés unos segundos y las lámparas quedan apagadas hasta que el master las pide.

Qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo. Una salida en NC es para lo que conviene que siga andando,
como la ventilación: la bobina sólo se energiza para pararla (por ejemplo, con un atajo, `ATAJOS.md`). Sin 5 V o en un
reinicio, la carga sigue. Con el ESP32 colgado, el pin queda como estaba hasta que el watchdog reinicia la placa: si la
carga estaba parada, sigue parada hasta ese reinicio. Con el nodo arrancado y sin orden del master, queda parada, igual
que una salida NA, hasta que el master la mande (un Ventilador, por ejemplo, prende en cuanto el master habla).
500 W a 220 V son ~2,3 A. Un ventilador es un motor: el relé se elige por lo que su ficha dice para motores (carga
inductiva y corriente de arranque), no por los 10 A de la carcasa ([Omron](https://www.ia.omron.com/support/faq/answer/36/faq02771/)).

**Dim por PWM.** Los MOSO X6E-240M343 aceptan PWM por el mismo `DIM`
(hoja de MOSO 1022400827: alto 9,7-10,3 V, bajo 0-0,3 V, 300 Hz-2 kHz, 10-100 % de Iset; prenden con 7-10 % de ciclo
y apagan con 4-7 %). El alto lo ponen sus propias fuentes de 200-400 µA, así que el módulo sólo absorbe hasta 6,4 mA
con los 16 drivers: no hace falta DAC ni 12 V. El módulo doble de 15 A/400 W
mueve los gates directo desde TRIG y su GND es VIN−, así que no necesita VIN; un NPN chico hace lo mismo. El
oscuro es el dim en 0. Si el módulo o su cable quedan abiertos de noche (luz plena), el master corta CH1-CH4 (GPIO16,
17, 18 y 19) con la regla de fuga de luz, una vez activada (PUESTA §3), hasta el próximo día.
El `DIM` va en anillo: un corte en un punto lo sigue alimentando el otro lado.
Une el GND del nodo con el `DIM−` de la sala; los MOSO aíslan el `DIM` de la red (3750 Vac). La hoja avisa de
resplandor residual con el dim apagado: mirarlo con la sala a oscuras.

**Rampa.** «Luces dim» nunca corta de golpe: al prender sube desde el 10 % hasta el último
brillo; al apagar baja hasta el 10 % y corta. En horario (master o respaldo) dura lo que diga el ajuste «Rampa luces»
del nodo (Equipos → Avanzado → Luces; 5-3600 s, 60 de fábrica); a mano o con un atajo, 5 s. El
respaldo la maneja con el switch «Luces», interno: el master no lo ve.

## 3. Alimentación

- **Fuente central de 5 V, 5 A, ajustada a 5,1-5,2 V.** Consumo estimado ~2 A sostenidos y ~3 A de pico.
- **A cada nodo, +5 V y GND al pin 5V/VIN, con cable de cobre de 0,5 mm² por polo como mínimo, hasta 10 m\***;
  **1 mm² al riego**, por las bobinas. Sirve cualquier cable de dos polos de esa sección, como el paralelo de
  2 × 0,5 mm². **1000 µF** en cada nodo.
- **La Potencia, con la fuente en su caja.** Sus bobinas suman ~1 A y a 10 m no le alcanza ni 1 mm²: con 5 V, la
  Potencia se alimenta adentro con cable corto y los cables a los demás nodos salen de ahí
  ([Armar el tablero](../guias/armar-el-tablero.md)). Con la fuente lejos, 12 V y buck.
- **Tiradas de más de 10 m: fuente central de 12 V y un buck en cada nodo.** El buck es un regulador chico que baja
  los 12 V a 5 V en el nodo: aunque en el cable caigan unos volts, al 5V/VIN le llegan 5 V parejos, y por el mismo
  cable pasa cerca de la mitad de la corriente; con 0,5 mm² por polo llega a unos 50 m. Fuente de 12 V y 3 A; buck
  LM2596 (3 A) en cada nodo, también en los cercanos, con la salida al 5V/VIN y el 1000 µF ahí. Su entrada y su
  salida comparten GND: las masas siguen unidas por los cables.
- **El buck se ajusta antes de conectar el nodo.** De fábrica puede dar cualquier tensión, hasta los 12 V de entrada,
  y eso quema el ESP32. Con 12 V en la entrada y nada en la salida, medí la salida y girá el tornillo del preset hasta
  5,1-5,2 V; suele ser de muchas vueltas.
- Para grabar por USB, desenchufar del nodo el cable de la fuente.
- **Válvula de cada zona**, que cierre sola sin tensión (solenoide normal cerrada o motorizada con retorno).
- **Bomba y válvulas**, de 220 V o de una fuente aparte: el relé corta la fase o el +, con fusible antes (recomendado); con
  220 V, la tierra directa a la carga, y si es de continua, diodo en paralelo, con la banda (cátodo) del lado del +.

\* También sirve un cable de red (UTP) de cobre, no «CCA» (aluminio cobreado, con cerca de 1,5 veces más
resistencia), con los 4 pares: 4 hilos a +5 V y 4 a GND. Alcanza para todos los nodos menos el riego.

## 4. Buzzer y alarma independiente

- **Buzzer de evacuación.** Módulo activo de 3 pines con transistor propio; I/O directo a GPIO18 del Clima. Suena con 5000 ppm y calla bajo 4000. Probarlo con los ventiladores andando.
- **Alarma de CO₂ independiente, recomendada, armada por quien lo instala.** Es lo único que corta la válvula si falla el software o se pega el relé, y suena con su propio sensor si la válvula se traba abierta. Sin alarma, la válvula va directo a su salida. Con alarma, va en serie con el relé de la válvula: entre la salida y la válvula, el contacto de la alarma. Cierra sólo con la alarma alimentada y sin disparo: sin tensión o disparada, abre y la válvula no recibe tensión, aunque el master mande ON. No pasa por el software. Sin verificar en banco; el cableado y la prueba antes de la garrafa están en `PUESTA-EN-MARCHA.md` §1.8.

## 5. Trampas que ya mordieron o pueden morder

- **Relés con 3,3 V:** probar cada canal que haga clic **al prender y al apagar** antes de cablear cargas.
- **Deshumidificador de 220 V:** el relé corta la fase; las fichas argentinas no fijan fase y neutro (buscapolo); fusible
  cerámico (recomendado), caja IP65 cerrada y prensacables; diferencial de 30 mA a la entrada del tablero. El deshumidificador tiene que volver a arrancar solo
  cuando vuelve la tensión: si no, ninguna salida lo puede manejar.
- **DIM abierto = lámparas al 100 %:** ~18 A las 4, más deshumidificador y aire. La térmica y el cable de la sala tienen que
  bancarlo. La corta la térmica física, nunca un ESP32.
- **Drivers de las lámparas en el relé:** al prender tiran un pico de arranque (inrush) que gasta o suelda el contacto.
  Mejor un contactor o un SSR que prende el relé del canal; directo al relé, sólo si ese pico entra
  ([16 · Cargas grandes](../aprender/16-cargas-grandes-contactor.md#teoría-mínima)).
- **MH-Z19 (si se usara):** leer la variante impresa (0-2000, 0-5000 o 0-10000); con 0-5000 satura justo en el umbral de
  evacuación. El nodo le apaga la autocalibración.
- **Válvula de CO₂: solenoide NC, de resorte.** Verificar en banco que sin tensión queda **cerrada**. Rosca NPT, no BSP.
  Una con capacitor de cierre no sirve acá: necesita unos 30 s prendida para cargarlo, y los pulsos de CO₂ son de 5 s de fábrica (el nodo corta cada apertura a los 30 s, «CO2 pulso máximo»); uno corto la deja abierta. Las de capacitor van en el riego, donde el nodo espera la carga.
- **I²C del Clima:** hasta ~2 m con UTP de a pares; si hay errores, `frequency: 10kHz` en
  `Nodos/Clima/clima.yaml`, que hoy usa los 50 kHz de ESPHome. Los sensores del Clima van en el tubo, con cables de hasta
  unos 30 cm.

## 6. Lo que decide quien lo instala antes de energizar

- **Energizar la caja de 220 V:** caja cerrada, prensacables, continuidad de tierra, fusible (recomendado) y una prueba con
  lámpara común en lugar del deshumidificador.
- **Abrir la garrafa:** buzzer probado, SCD instalado (o variante del MH-Z19 leída), el caudal que marca el caudalímetro del
  regulador y el tope por hora elegido con ese caudal ([la cuenta, en la lección 15](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope)).
- **Alarma de CO₂ independiente para personas, recomendada: armada por quien lo instala, en serie con el relé de la válvula
  (§4).** Sin verificar: si la tenés, la prueba de `PUESTA-EN-MARCHA.md` §1.8 es la que la acepta.
El orden del día del hardware está en [PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.md).
