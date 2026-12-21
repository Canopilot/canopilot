**Español** · [English](PRUEBAS.en.md)

# Pruebas del Aire

## Verificación en PC

Firmware sobre ESPHome **2026.11.3**. Desde la carpeta del repo, en PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/compile_all.ps1 Nodos/Aire/aire.yaml Nodos/Aire/aire-c3.yaml
powershell -NoProfile -ExecutionPolicy Bypass -File test/aire-outlet-recipe.ps1
```

El primero compila el devkit y la C3; el segundo comprueba que el DS18B20 opcional se detecte al arrancar, en GPIO26, sin
lectura inventada y sin pisar el GPIO25 del IR. La regresión del master (`tools/test.sh`) suma las pruebas
`test/test_aire_*.cpp`. El binario de fábrica de cada placa lo compila `tools/fabrica.py`.

Ninguna de estas pruebas manda IR a un equipo: no dicen si un protocolo le sirve a tu split.

## Primera prueba con una placa

Probado en placa: un split real, con su protocolo. Lo demás está **sin medir**: los otros candidatos del catálogo, la C3
y el binario de fábrica grabado desde el sitio. La prueba física mínima, en el orden de
[Armar el Aire](https://canopilot.com/guias/armar-el-aire.html):

1. Grabá el nodo solo, sin LED ni sensor. En el master, **Más → Equipos** muestra `cp-aire` como **Nuevo**, con su IP, y
   `http://<IP>/` muestra **Prender**, **Apagar** y **Buscar**.
2. Con el nodo apagado, armá el LED y el transistor según el [PINOUT](PINOUT.md#led-ir-con-transistor-fábrica).
   Encendido y en reposo, el tester en DC sobre la resistencia de 100 Ω lee cerca de **0 V**.
3. Apuntá el LED a la cámara del celular y tocá **Buscar**: un destello cada 8 s. Tocá **Cancelar**.
4. Con el DS18B20, «Salida del aire» se actualiza cada 30 s. Sin el cable de DATA y reiniciado, queda sin dato.
5. Con el LED a 1-3 cm de la ventana del receptor, elegí el [protocolo](README.md#protocolo) o buscalo, y probá
   **Prender**, **Apagar**, **Mínima** y **Máxima** mirando el display del equipo.
6. Dalo de alta en el master y comprobá que anda, como en
   [Controlar el aire acondicionado](https://canopilot.com/guias/recorrido-aire.html).
7. Con la C3, lo mismo con `aire-c3.yaml`: el IR en GPIO4 y el DS18B20 en GPIO5.

## Límites conocidos

- El nodo manda las órdenes sin confirmar que lleguen: `switch/Aire` es el último comando enviado, no el estado del
  equipo. El control original puede dejarlo desfasado.
- Un nombre de marca no asegura un protocolo: de los 82 candidatos, sólo se probó el del split propio.
- El master maneja un solo aire.
