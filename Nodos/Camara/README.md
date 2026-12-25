**Español** · [English](README.en.md)

# Nodo Cámara

**Qué te deja hacer:** ver la planta con una foto a pedido o programada, desde la web del master. Guía:
[Armar la Cámara](https://canopilot.com/guias/armar-la-camara.html). Recorrido: [Ver la sala con la cámara](https://canopilot.com/guias/recorrido-camara.html).

**Qué necesitás:** una de las placas de [Placa](#placa) (con la AI-Thinker, también la base ESP32-CAM-MB para
grabarla), un cable USB de datos y una caja con la lente libre. Con la fuente central, además, un capacitor de 1000 µF y el cable de 5 V. Además, un master que la admita
([cuál](#qué-master-la-admite)); qué buscar de cada pieza, en [Qué comprar y qué evitar](https://canopilot.com/guias/que-comprar.html).

Placa ESP32 con cámara para ver la planta. Sólo entrega una foto JPEG por pedido: no hay video, timelapse ni tarjeta,
y **no le habla al master** (sin `cp_node`): es el master el que le pide las fotos, a pedido o programadas (hasta 48
por día, `components/cp_core/camera.h`). Los pines de la cámara son fijos de cada placa: no hay cableado más allá
de la alimentación.

Estado: **sin grabar.** `camara.yaml` valida con `esphome config` con cada uno de los modelos; no se compiló para
ninguna placa ni se probó con una cámara real.

- **Web del nodo:** [web.html](web.html), pinout interactivo, cableado, grabado y banco. Se abre sola, sin internet.
- Receta: [`camara.yaml`](camara.yaml) (esta carpeta).
- Compilar: las claves van en `recipes/secrets.yaml`: copiar `recipes/secrets.example.yaml` y completar WiFi, clave de rescate y clave OTA (la `master_ip` no la usa la cámara). `Nodos/Camara/secrets.yaml` es un enlace que genera `tools/sincronizar_nodos.py`; no copiarlo a mano. Después, grabar como en [Grabar](#grabar) (ESPHome 2026.11.3).

## Placa

La elige la substitution `modelo` de `camara.yaml`, que apunta a un archivo de [`modelos/`](modelos/) con la placa,
la PSRAM y los pines de la cámara:

| `modelo` | Placa |
|---|---|
| `modelos/ai-thinker.yaml` (de fábrica) | AI-Thinker ESP32-CAM y sus clones |
| `modelos/wrover-kit.yaml` | ESP-WROVER-KIT y las placas con su pinout de cámara |
| `modelos/m5stack-timer-x.yaml` | M5Stack Timer Camera X o F |
| `modelos/esp-eye.yaml` | ESP-EYE de Espressif |
| `modelos/xiao-esp32s3-sense.yaml` | Seeed Studio XIAO ESP32S3 Sense |

Los pines salen de los ejemplos de la documentación de ESPHome (componente `esp32_camera`).
Otra placa: copiar uno de esos archivos, poner sus pines y apuntar `modelo` a la copia.

Las placas traen sensor OV2640 u OV3660 (la Timer Camera X y las XIAO más nuevas, OV3660). La receta no nombra el
sensor: el componente lo detecta solo.

## Qué master la admite

El master en **PC con Windows** o en **Raspberry Pi** (Linux): es el mismo programa
([Armar el master](https://canopilot.com/guias/armar-el-master.html)); la Pi todavía no se probó. El master en **ESP32-S3** no admite
cámaras y no muestra la entrada Cámara.

## Qué hace

El master toma las capturas y lleva su programación. Al dar de alta la cámara prueba el JPEG antes de guardarla: ante
un error de formato o un timeout se corrige y se reintenta, sin que quede una ficha. El transporte es HTTP a `/`, sin
HTTPS, RTSP ni rutas personalizadas.

`GET http://<ip-del-nodo>:8080/` devuelve un JPEG (UXGA, 1600×1200, calidad 10). Fuera de un pedido la cámara no saca fotos (`idle_framerate: 0`).

Cobertura con una lente de A° en diagonal y cuadro 4:3: a una distancia `h` del lente, el cuadro cubre
2·tan(A/2) × 0,8 × h de ancho por × 0,6 × h de alto. Con la lente común de 66°: ≈ 1,04 × h por 0,78 × h. La web del
nodo lo calcula para otro ángulo.

## Conexiones

| Desde | A | Nota |
|---|---|---|
| +5 V y GND de la fuente | pin 5V y GND de la placa | la placa regula a 3,3 V |

Una placa con USB también se alimenta por ahí, con un cargador de 5 V.

Con la fuente central, como en los otros nodos, con 1000 µF entre 5V y GND en la placa: cable y fuente en
[Qué comprar › Fuentes](https://canopilot.com/guias/que-comprar.html#fuentes).

Flash y LEDs: la receta no los usa.

Pines internos de la AI-Thinker (en `modelos/ai-thinker.yaml`): reloj GPIO0, SCCB 26/27, datos
5/18/19/21/36/39/34/35, VSYNC 25, HREF 23, PCLK 22, PWDN 32. Los de las otras placas, en su archivo.

## Qué pasa ante fallas

- **Sin WiFi:** levanta su propio AP de rescate con la clave de `fallback_password`, pero no tiene página para cargar la WiFi: para cambiarla, regrabarla por USB con la clave buena.
- **Nodo caído:** no hay foto; nada más del sistema depende de él.

## Grabar

Por USB, con ESPHome: qué instalar antes, en
[Instalar › Sin navegador](https://canopilot.com/guias/instalar.html#sin-navegador-grabar-con-esphome). La AI-Thinker no tiene USB: se
encaja en la base **ESP32-CAM-MB**, y en la sala va sin la base. Las otras placas traen USB.

![La ESP32-CAM AI-Thinker, encajada en la base ESP32-CAM-MB, se conecta a la PC por un cable USB de datos de la base; las siguientes veces se graba por WiFi](https://canopilot.com/guias/img/camara-grabar.svg)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Camara/camara.yaml COMn
```

Después, por OTA cambiando `COMn` por la IP del nodo.

## Compra

- Una de las placas de la tabla de arriba.
- Con la AI-Thinker, la base de programación ESP32-CAM-MB (USB).

Precios y disponibilidad: pendientes, no verificados.

## Pendiente

- Altura y lugar de montaje según la cobertura de arriba: *(depende de cada instalación)*.
