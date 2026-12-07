**Español** · [English](README.en.md)

# Nodo CÁMARA

**Qué te deja hacer:** ver la planta con una foto a pedido o programada, desde la web del master. Guía:
[Armar la Cámara](../../guias/armar-la-camara.md).

**Qué necesitás:** una de las placas de [Placa](#placa) (con la AI-Thinker, también la base ESP32-CAM-MB para
grabarla), un capacitor de 1000 µF, el cable de 5 V y una caja con la lente libre. Además, el master;
qué buscar de cada pieza, en [Qué comprar](../../guias/que-comprar.md).

Placa ESP32 con cámara para ver la planta. Sólo entrega una foto JPEG por pedido: no hay video, timelapse ni tarjeta,
y **no le habla al master** (sin `cp_node`): es el master el que le pide las fotos, a pedido o programadas (hasta 48
por día, `components/cp_core/camera.h`). Los pines de la cámara son fijos de cada placa: no hay cableado más allá
de la alimentación.

Estado: **sin flashear.** `camara.yaml` valida con `esphome config` con cada uno de los modelos; no se compiló para
ninguna placa ni se probó con una cámara real.

- **Web del nodo:** [web.html](web.html), pinout interactivo, cableado, grabado y banco. Se abre sola, sin internet.
- Receta: [`camara.yaml`](camara.yaml) (esta carpeta).
- Compilar: copiar [`secrets.example.yaml`](secrets.example.yaml) como `secrets.yaml`, completarlo y correr `esphome run camara.yaml` (ESPHome 2026.8.2).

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

Los pines salen de los ejemplos de la documentación de ESPHome (componente `esp32_camera`) y no se probaron en placa.
Otra placa: copiar uno de esos archivos, poner sus pines y apuntar `modelo` a la copia.

Las placas traen sensor OV2640 u OV3660 (la Timer Camera X y las XIAO más nuevas, OV3660). La receta no nombra el
sensor; con la OV3660, *(sin probar)*.

## Qué hace

Las capturas y su programación están implementadas en el **master PC**. El master ESP32 conserva la ruta Cámara con una explicación de que no dispone de esa capacidad. En el alta del master PC se prueba el JPEG antes de guardar la cámara; un error de formato o timeout permite corregir y reintentar sin incorporar una ficha. El transporte actual usa HTTP a `/`, sin HTTPS, RTSP ni rutas personalizadas.

`GET http://<ip-del-nodo>:8080/` devuelve un JPEG (UXGA, 1600×1200, calidad 10). Fuera de un pedido la cámara no saca fotos (`idle_framerate: 0`).

Cobertura con una lente de A° en diagonal y cuadro 4:3: a una distancia `h` del lente, el cuadro cubre
2·tan(A/2) × 0,8 × h de ancho por × 0,6 × h de alto. Con la lente común de 66°: ≈ 1,04 × h por 0,78 × h. La web del
nodo lo calcula para otro ángulo.

## Conexiones

| Desde | A | Nota |
|---|---|---|
| +5 V y GND de la fuente | pin 5V y GND de la placa | la placa regula a 3,3 V |

Una placa con USB también se alimenta por ahí, con un cargador de 5 V.

Como los otros nodos: cable de cobre de 0,5 mm² por polo hasta 10 m y 1000 µF entre 5V y GND en la placa
([HARDWARE §3](../../docs/HARDWARE.md#3-alimentación)).

Flash y LEDs: la receta no los usa.

Pines internos de la AI-Thinker (en `modelos/ai-thinker.yaml`): reloj GPIO0, SCCB 26/27, datos
5/18/19/21/36/39/34/35, VSYNC 25, HREF 23, PCLK 22, PWDN 32. Los de las otras placas, en su archivo.

## Qué pasa ante fallas

- **Sin WiFi:** levanta su propio AP de rescate con la clave de `fallback_password`.
- **Nodo caído:** no hay foto; nada más del sistema depende de él.

## Grabar

Por USB. La AI-Thinker no tiene USB: se encaja en la base **ESP32-CAM-MB**, y en la sala va sin la base. Las otras
placas traen USB.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Camara/camara.yaml COMn
```

Después, por OTA cambiando `COMn` por la IP del nodo.

## Compra

- Una de las placas de la tabla de arriba.
- Con la AI-Thinker, la base de programación ESP32-CAM-MB (USB).

Precios y disponibilidad: pendientes, no verificados.

## Pendiente

- Compilar y flashear en una placa real, y los pines de cada modelo: *(sin hacer)*.
- Que `flash.ps1` sirva para la cámara (sin `cp_node`): *(sin probar)*.
- Sensor OV3660: *(sin probar)*.
- Consumo real con WiFi y cámara, y si la fuente de 5 V alcanza sin cortes: *(sin medir)*.
- Altura y lugar de montaje según la cobertura de arriba: *(depende de cada instalación)*.
