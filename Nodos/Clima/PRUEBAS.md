**Español** · [English](PRUEBAS.en.md)

# Pruebas de Clima

## Verificación en PC

Firmware sobre ESPHome **2026.8.2**, `esp32dev`, ESP-IDF. Las evidencias locales están en `.build/clima/` y no incluyen prueba física.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 validar
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 compilar
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\tests\probar.ps1
```

El último comando requiere g++ (MinGW) en el PATH o pasar `-Cxx` con otra ruta. Espera `CLIMA_PROBE passed=48 failed=0`, `CO2_PROBE passed=30 failed=0`, `CO2_CALIB passed=41 failed=0`, `CO2_ALARM passed=4 failed=0` y `CLIMA_CODEGEN passed=13 failed=0`.

Las 48 comprobaciones de protocolo y presencia cubren conectores vacíos, ACK sin identidad, SHT3x/SHT4x por protocolo y CRC (incluido un SHT3x que también contesta el comando de serie del SHT4x), combinación SHT45 + SHT30 + BH1750, BME280 frente a BMP280, BH1750 en oscuridad, HT21 y CRC, AHT calibrado/ocupado, direcciones ajenas, DHT11 y DHT22 con igual lectura en sus respectivos formatos, temperatura negativa, checksum erróneo, línea trabada y recuperación/vencimiento incluido el desborde de `millis()`.

El chequeo del código C++ generado confirma que sólo WiFi está registrada de entrada, existe capacidad para 28 canales opcionales, cada uno tiene filtro de presencia y están incluidos ambos BH1750 y los pines elegidos. Es una comprobación de la generación, no una simulación de los sensores eléctricos.

Regresión del master:

```powershell
Set-Location '<carpeta del repo>'
& '<ruta a bash.exe de Git for Windows>' tools/test.sh
```

Las seis pruebas `adaptive clima` cubren sensores simultáneos, alta única de placa, nuevos sensores, fallo/recuperación, unidades inferidas cuando SSE no las trae, respeto por vínculos manuales y colisiones, catálogo acotado y persistencia después de reiniciar el master. La regresión completa dio **703/703**, incluyendo las seis de Clima (`.build/clima/host-green.log`). Las **14 recetas existentes** también validaron sin fallas (`.build/clima/recipes.log`), además de la receta Clima.

La compilación genera `firmware.factory.bin` y `firmware.ota.bin` bajo `Nodos/Clima/.esphome/build/cp-clima/build/`. `clima.ps1` comprueba que sean nuevos y no estén vacíos, guarda tamaños/hashes y verifica cambios de fuentes antes de permitir cargar. Los binarios contienen las claves de la instalación: son privados. El repositorio contiene fuentes, no estos binarios.

## Primera prueba con una placa

Hechos en placa: la detección de SHT31 en 0x44, SHT30 en 0x45 y BH1750 en 0x5C (paso 5 con esos sensores) y el
alta con sensores I²C (paso 6), y la actualización OTA con el mismo binario (paso 9): el log serie muestra
`Update complete`, reinicio por software y los tres sensores detectados de nuevo. También las lecturas de los DHT por el BSS138. El resto sigue **pendiente**. Es la prueba física mínima antes de repetir el nodo:

1. Sin alimentación, revisar el pinout de la placa WROOM-32 y armar según [PINOUT](PINOUT.md). Dejar fuera las cargas de otros nodos. Cargar por USB con la fuente externa desconectada.
2. Con el firmware único, iniciar sin sensores: WiFi y la web deben responder; no debe haber entidades de temperatura/humedad/luz ficticias ni drivers opcionales fallidos.
3. Apagar y conectar un SHT30 en 0x45 + un DHT22 en GPIO4 a través del BSS138, con VCC a 5 V. Encender: deben aparecer dos pares independientes. Medir DATA del lado ESP32: nivel alto de 3,3 V, nunca 5 V.
4. Cambiar por DHT11 y probar cada puerto, sin recompilar. Con un DHT11 el primer dato puede demorar dos ciclos mientras prueba el pulso de arranque adecuado. Probar los otros modelos del catálogo que efectivamente se compren; todavía no hay validación de cada módulo comercial.
5. Agregar SHT45 en 0x44 y BH1750 en 0x23, reiniciar sin recompilar y comprobar que se sumen. Tapar el BH1750: cero o muy poca luz es una medida válida, no ausencia.
6. Adoptar una sola vez en Canopilot. Mantener abierto el stream `/events` desde antes de la primera lectura DHT: verificar que la entidad nueva llegue y se incorpore sin reconectar ni asignar manualmente cada señal. Confirmar que la web del nodo también la muestre; recargarla si la página estaba abierta antes de la detección.
7. Interrumpir un sensor que ya publicaba manteniendo encendido el nodo: tras 15 s I2C / 30 s DHT (más hasta 1 s del chequeo) queda sin dato, sin perder el resto. Reponer y comprobar recuperación. Si el controlador quedó en fallo durante su propio arranque, reiniciar el nodo.
8. Reiniciar sin uno de los sensores conocidos: el nodo omite esa entidad; el master mantiene el vínculo y su dato anterior vence a los 180 s. Reiniciar el master y verificar que conserve los vínculos automáticos.
9. Probar encendido desde la fuente de 5 V y desde un cargador de celular, caída de tensión con WiFi activo, reconexión WiFi, AP de rescate y una actualización OTA con el mismo binario. Recién entonces repetir el montaje en los otros Clima.

## Límites conocidos

- Las lecturas reales verificadas en banco son las de SHT31, SHT30, BH1750 y los DHT por el BSS138.
- El salto del setup de drivers ausentes se apoya en el código de ESPHome 2026.8.2: `disable_loop()` pasa a `COMPONENT_STATE_LOOP_DONE` y `Component::call()` sólo invoca setup en `COMPONENT_STATE_CONSTRUCTION`. Confirmado en placa: los drivers ausentes no corren su setup. El volcado de configuración igual lista los SHT4x deshabilitados con `Get serial number failed`, y eso no es una falla.
- El registro diferido reserva capacidad en `CORE` y agrega la entidad con `App.register_sensor()` al recibir su primer dato. El SSE de esta versión usa nombres con `/` que el master ya parsea. La entrega incluye pruebas del parser/gateway, pero la llegada con el stream abierto requiere la prueba 6.
- El master conserva como inventario esperado sus vínculos persistentes. No se agregó otro inventario NVS ni un botón de borrado al nodo. Una pérdida desde el arranque se refleja por vencimiento del master, no por una entidad ficticia nueva.
- Los nombres y hostname son los de esta versión. La migración es explícita en el README; no se promete compatibilidad automática de vínculos antiguos.
- Este componente sólo prueba los puertos de **Clima**, que no tiene relés ni cargas; el buzzer es su única salida. No instalarlo en potencia/riego para “detectar todo”: sus GPIO tienen otra función. RS485 no forma parte de este código.
- Los controladores I2C de medida son los de ESPHome. El sondeo valida protocolo/CRC donde se dispone, pero no se afirma que todos esos controladores validen CRC en cada lectura ni que distingan el fabricante de cada clon.
