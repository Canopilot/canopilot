**Español** · [English](10-grabar-y-logs.en.md)

# 10 · Grabar y leer logs

Antes, [03 · 5 V y 3,3 V](03-5v-y-3v3.md): para grabar por USB, la fuente de 5 V va desconectada.

## Para qué te sirve en Canopilot

- **La primera vez, cada nodo se graba por USB:** desde el navegador en [canopilot.com](https://canopilot.com) (Clima, Potencia, Riego y Aire, sin instalar nada) o con `tools/flash.ps1`; las siguientes, por WiFi (OTA) a su IP
  ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)). Clima tiene su propio script, `clima.ps1`, con `validar`,
  `compilar`, `flashear` y `logs` ([Clima › Grabar](../Nodos/Clima/README.md#grabar)).
- **Las placas de referencia traen un chip CP2102** y no entran solas en modo descarga: hay que **mantener BOOT
  apretado** mientras esptool conecta ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)).
- **El log** dice si el nodo arrancó, con qué IP y qué sensores encontró.
- **Versión fijada:** ESPHome 2026.11.3. Cambiar de versión obliga a repetir las pruebas
  ([Clima › Grabar](../Nodos/Clima/README.md#grabar)).

## Teoría mínima

**Grabar** es copiar el firmware a la memoria flash del ESP32. La PC habla con la placa por un **puerto serie** que
llega por el USB. En la placa, un chip puente convierte USB a serie (CP2102, CH340 u otros), y Windows necesita su
driver. Espressif enlaza el de los [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) y dice
que mires en la guía de tu placa cuál chip lleva
([Espressif](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/establish-serial-connection.html)).
El de los CH340 lo da su fabricante, WCH ([CH341SER](https://www.wch-ic.com/downloads/CH341SER_EXE.html)).

**Modo descarga.** Para grabarlo, el ESP32 tiene que arrancar en modo descarga. Muchas placas lo hacen solas; si la
tuya no, se mantiene **BOOT** apretado y se aprieta **RESET** una vez (Espressif). En las placas de referencia alcanza
con BOOT apretado mientras conecta.

![La PC se conecta por un cable USB de datos al chip puente del devkit y de ahí al ESP32; BOOT y EN al lado del USB, VIN y 3V3 en las puntas de las tiras](img/10-devkit.svg)

**OTA.** Con el primer firmware puesto, el nodo ya está en la WiFi y las siguientes grabaciones van a su IP, sin cable.

**El log** es lo que el firmware va contando. En ESPHome tiene niveles: ERROR (algo impide que ande), WARN (problemas
recuperables, como una lectura inválida), INFO y DEBUG, que es el de fábrica
([ESPHome, logger](https://esphome.io/components/logger/)). Se lee por USB o por WiFi.

**Un programa a la vez.** Si tenés un monitor serie abierto, el puerto queda ocupado y no se puede grabar: cerralo
antes (Espressif).

**El binario lleva tu WiFi.** No lo publiques ni lo subas a Git ([Clima › Grabar](../Nodos/Clima/README.md#grabar)).

## `secrets.yaml` y puerto

Con ESPHome instalado ([Instalar › Sin navegador](../guias/instalar.md#sin-navegador-grabar-con-esphome)), para
grabar hacen falta dos cosas:

1. **`recipes/secrets.yaml`, una sola vez:** en PowerShell, en la carpeta del repo:

   ```powershell
   copy recipes\secrets.example.yaml recipes\secrets.yaml
   notepad recipes\secrets.yaml
   ```

   Completá la WiFi de 2,4 GHz, las dos claves (8 caracteres o más) y la IP del master
   ([09 · Redes en casa](09-redes-en-casa.md)), y guardá. Con un valor de
   ejemplo, `flash.ps1` no graba.
2. **El puerto de la placa:** en PowerShell, con la placa desenchufada, escribí
   `[System.IO.Ports.SerialPort]::GetPortNames()`; enchufala y escribilo de nuevo: el que aparece de más es el de la
   placa. También se ve en el Administrador de dispositivos, en **Puertos (COM y LPT)**.

## Práctica: grabar un nodo y leer su IP

**Necesitás:** un nodo sin cables de carga, un cable USB de datos ([Herramientas mínimas](../guias/herramientas.md)), la PC con
ESPHome instalado y `recipes/secrets.yaml` completo (arriba).

**Hacés:**

1. Sin la placa enchufada, corré en PowerShell `[System.IO.Ports.SerialPort]::GetPortNames()`. Enchufala y correlo de
   nuevo.
2. Grabala con `tools/flash.ps1` y ese COM, con BOOT apretado mientras conecta. Dejá correr el log.
3. Abrí `http://<IP>/` desde el celular.
4. Grabá el mismo nodo otra vez, ahora por OTA, con la IP en lugar del COM.

**Tenés que ver:**

- **Paso 1:** aparece **un** COM nuevo. Ese es el de la placa. Si no aparece ninguno, mirá el cable y el driver.
- **Paso 2:** compila, graba y el log muestra la IP. Anotala.
- **Paso 3:** abre la web del nodo.
- **Paso 4:** el log muestra `Update complete` y el nodo vuelve a arrancar
  ([PRUEBAS de Clima](../Nodos/Clima/PRUEBAS.md#primera-prueba-con-una-placa)).

## Errores típicos

- **Un cable que sólo carga.** La PC no ve ningún puerto.
- **La fuente de 5 V conectada mientras grabás por USB.** Se unen dos fuentes a ciegas.
- **No apretar BOOT.** esptool no conecta. Si molesta mucho, el arreglo de siempre es un capacitor de 10 µF entre EN y
  GND ([HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware)).
- **El monitor serie abierto.** El puerto queda ocupado.
- **Grabar al COM equivocado.** Se mira cuál aparece al enchufar; no se adivina.
- **Una red de 5 GHz.** El ESP32 no la ve: hace falta la de 2,4 GHz ([09 · Redes en casa](09-redes-en-casa.md#teoría-mínima)).
- **Dejar la WiFi o las claves de ejemplo.** `flash.ps1` no graba mientras quede algún valor de ejemplo: WiFi, claves
  o la IP del master.
- **Otra versión de ESPHome.** Cambia lo que se probó.
- **Compartir el binario.** Lleva tu WiFi.

## Seguí en

- [PUESTA-EN-MARCHA §0 y §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos): secretos, puertos y grabado de cada nodo.
- [HARDWARE §1](../docs/HARDWARE.md#1-decisiones-de-hardware): las placas y el modo descarga.
- La sección «Grabar» del README de cada nodo, por ejemplo [Clima](../Nodos/Clima/README.md#grabar).
- [11 · Sensores: qué miden de verdad](11-sensores.md).
- [12 · Diagnosticar](12-diagnosticar.md).
- [Todas las lecciones](README.md).
