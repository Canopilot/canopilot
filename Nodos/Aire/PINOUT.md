**Español** · [English](PINOUT.en.md)

# Nodo Aire — pinout y conexiones

ESP32-WROOM-32 (`esp32dev`), devkit de 30 o 38 pines. **GPIO25 / IO25 / D25** es la señal, no la pata física número 25. El armado habitual queda afuera del split.

![Esquema del Aire: VIN con 100 Ω al LED IR y el LED al colector de un NPN; GPIO25 con 1 kΩ a la base y 10 kΩ a masa; el DS18B20 opcional en GPIO26 con 4,7 kΩ a 3V3](diagramas/esquema.png)

## LED IR con transistor (fábrica)

```text
VIN 5 V ----[100 Ω, ¼ W]---- ánodo LED IR 940 nm
                              cátodo ---- colector NPN
GPIO25 --------[1 kΩ]--------------------- base
GND ESP32 ------------------------------- emisor
                           base --[10 kΩ]-- emisor
```

- Alimentá el devkit por USB; la rama del LED toma esos 5 V del pin **VIN** (en algunas placas dice **5V**), nunca de 3V3 ni de un GPIO.
- NPN, por ejemplo 2N2222: confirmá base/colector/emisor en la hoja de datos del componente exacto; no deduzcas el orden por su cara plana.
- Ánodo del LED: suele ser la pata larga; cátodo: lado plano. Confirmá si no hay marcas o está recortado.
- 100 Ω limita a unos 36 mA por marca, según caídas reales. Usá un LED que admita esa corriente; no lo conectes directo al GPIO.
- 10 kΩ mantiene apagado el transistor durante el arranque.
- LED, transistor y ESP32 comparten GND. **Ningún cable se conecta al interior ni a la masa del split.**

`ir_portadora: "50%"`, salida no invertida y `eot_level: false`. GPIO alto enciende el NPN; al terminar, LED apagado. La portadora suele ser 38 kHz y la fija cada protocolo. Empezá a 1-3 cm de la ventana del receptor, orientá y fijá el LED sin tapar ventilaciones. El control original sigue funcionando.

GPIO27 queda libre; el nodo no usa `remote_receiver`. El IR no confirma el estado físico del split.

## Sensor opcional de salida (DS18B20)

Conectá **un solo DS18B20** en la rejilla: VDD a **3,3 V**, GND a GND del ESP32 y DATA a **GPIO26 / IO26 / D26**. Poné una resistencia de **4,7 kΩ entre DATA y 3,3 V**, o usá un módulo que ya la traiga. Confirmá el pinout de la sonda; el color de los cables no es una garantía. Usá alimentación de tres hilos, sin modo parásito.

GPIO26 no comparte señal con el IR de GPIO25 ni ocupa GPIO27. Se descubre automáticamente al arrancar, sin dirección fija ni ajuste. Si no hay sensor, `sensor/Salida del aire` queda sin dato y el nodo sigue funcionando.

`ir_portadora: "100%"` existe para instalaciones dentro del equipo; queda fuera de esta guía.

## ESP32-C3 SuperMini

`aire-c3.yaml` es el mismo firmware con el emisor IR en **GPIO4** y el DS18B20 opcional en **GPIO5**; el cableado es el de arriba. No se usan los pines de strap (2, 8, 9) ni los de USB (18, 19). Se graba desde el navegador, eligiendo la placa ESP32-C3 SuperMini, o [con ESPHome](https://canopilot.com/guias/instalar.html#sin-navegador-grabar-con-esphome). Sin probar todavía en una placa.
