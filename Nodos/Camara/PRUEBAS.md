**Español** · [English](PRUEBAS.en.md)

# Pruebas de la Cámara

## Verificación en PC

Receta sobre ESPHome **2026.11.3**. Desde la carpeta del repo:

```bash
bash tools/validar_recetas.sh Nodos/Camara/camara.yaml
```

Valida `camara.yaml` con `esphome config`, sin compilar: con la placa de fábrica (`modelos/ai-thinker.yaml`) y con cada
uno de los otros archivos de [`modelos/`](modelos/). Espera una línea `ok` por placa y `recetas: 0 con fallas`. El CI
corre la misma validación con todas las recetas.

No se compiló para ninguna placa.

## Primera prueba con una placa

**Sin probar** con una cámara real. La prueba física mínima:

1. Grabala por USB como en [Grabar](README.md#grabar) y anotá la IP del log.
2. `http://<IP>:8080/` devuelve un JPEG.
3. Alimentala como va a quedar, por 5V y GND o por USB con un cargador: arranca, conecta y saca fotos sin cortarse.
4. Grabala con una clave de WiFi mala: levanta su propia red.
5. En el master, agregala con su IP y el puerto 8080, y pedí una foto.

## Límites conocidos

- Los pines de cada placa salen de los ejemplos de la documentación de ESPHome. El orden de los pines del dibujo de la
  AI-Thinker sale de sus diagramas publicados, y los clones lo cambian.
- Sin video, timelapse ni tarjeta. La receta no usa el flash ni los LEDs.
- El master de ESP32-S3 no admite cámaras.
