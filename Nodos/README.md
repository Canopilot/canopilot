**Español** · [English](README.en.md)

# Nodos

Firmware y conexiones reproducibles por tipo de nodo. Todos los nodos de un mismo tipo usan el mismo firmware; los
sensores instalados no crean variantes. Cada carpeta tiene `README.md` (qué hace, fallas, cómo grabar, pendientes),
`PINOUT.md` (pin por pin; la cámara no tiene) y `diagramas/` con el esquema eléctrico (`esquema.png`; la Potencia tiene `esquema-reles.png` y `esquema-dim-puerta.png`, el Clima también `esquema-co2.png`, y la Potencia y el Riego, `esquema-s3w.png` y `esquema-s3w6.png` para las Waveshare; la cámara no tiene `diagramas/`).

La placa sí cambia la receta: el devkit de 38 o de 30 pines usa `<nodo>.yaml`, y el ESP32-C3 SuperMini,
`<nodo>-c3.yaml` (Aire, Clima y Riego; Potencia no entra). Potencia y Riego tienen además `<nodo>-s3.yaml` para la
Waveshare ESP32-S3-ETH-8DI-8RO y `<nodo>-s3-6ch.yaml` para la ESP32-S3-Relay-6CH. Pin por pin, en «Otras placas» de cada PINOUT.

- **[Nodo Clima](Clima/README.md)**: temperatura, humedad, presión y luz según los sensores presentes (SHT3x/4x,
  AHT10/20, BME280, BH1750, DHT11/22…; CO₂ y buzzer). I²C en GPIO21/22, tres puertos DHT en GPIO4/16/17, yo lo armé
  dentro de un tubo de PVC aspirado.
- **[Nodo Potencia](Potencia/README.md):** 12 relés en el devkit (8 en la Waveshare 8DI-8RO, 6 en la Relay-6CH); cada salida, con la Función que elijas en el master;
  dim de luces por PWM y puerta.
- **[Nodo Riego](Riego/README.md):** bomba y zonas (4 u 8 relés; en las Waveshare, los de la placa) y flotantes del tanque de solución.
- **[Nodo Aire](Aire/README.md)** *(beta)*: manda la consigna por IR (LED 940 nm) al aire acondicionado. Todavía sin `web.html`.
- **[Nodo Cámara](Camara/README.md):** ESP32-CAM, una foto JPEG por pedido. No lleva `cp_node`: el master le pide las fotos. Sólo con el master de PC.

Los esquemas salen de [`tools/diagramas/`](../tools/diagramas/) (`<nodo>-esquema*.mjs`): si cambia un pin, se corrige
ahí y se regeneran con `node tools/diagramas/todos.mjs <nodo>-esquema`, no se editan las imágenes
([cómo](../docs/DESARROLLO.md#los-diagramas)).

Cada nodo tiene su web en `web.html` (pinout interactivo con selector de placa, cableado, grabado y banco): un solo
archivo con todo adentro, que se abre con doble clic y sin internet. La fuente está en `artifacts/<nodo>/fuente.html`
y `artifacts/_base/`; se arma con `python tools/webs.py`, que falla si la web lleva una IP, un puerto COM fijo, una
ruta de una PC o una referencia a otro archivo.

Cada carpeta funciona sola, tal cual. Para eso trae en `comun/` una copia de lo que comparten los
nodos: los componentes de `components/`, los paquetes de `recipes/packages/` y los docs generales que nombra. La copia
la escribe `python tools/sincronizar_nodos.py` (también `compile_all.ps1` y `validar_recetas.sh` antes de empezar):
lo común se edita en la raíz, nunca en `comun/`; `--check` avisa si alguna copia quedó vieja. Los builds van a
`.build/esphome/<receta>` (`ESPHOME_DATA_DIR`), no a la carpeta del nodo, porque el binario lleva la WiFi. El
`secrets.yaml` de cada carpeta sólo apunta a `recipes/secrets.yaml`; quien la descarga usa `secrets.example.yaml`.
