**Español** · [English](README.en.md)

# Nodo Clima

**Qué te deja hacer:** ver la temperatura y la humedad a la altura de las plantas, con avisos al celular; con la
Potencia, controlar la humedad y la temperatura; con un BH1750, que el master sepa si las luces están prendidas. El CO₂ de la sala con alarma está compilado.
Recorridos: [Ver temperatura y humedad](https://canopilot.com/guias/recorrido-clima-y-avisos.html),
[Controlar la humedad](https://canopilot.com/guias/recorrido-humedad.html) y [Controlar la temperatura](https://canopilot.com/guias/recorrido-temperatura.html).
Guía de armado: [Armar el Clima](https://canopilot.com/guias/armar-el-clima.html).

**Qué necesitás:** un devkit ESP32-WROOM-32, un sensor de clima SHT3x o SHT4x, un tubo de PVC de 40 mm con un cooler
de 5 V, un capacitor de 1000 µF y la alimentación de 5 V: el cable hasta la fuente central o, si va solo, un cargador
de celular de 5 V y 1 A o más por USB. Además, el master. La lista completa, en
[PINOUT › Materiales](PINOUT.md#materiales);
qué buscar de cada pieza, en [Qué comprar y qué evitar](https://canopilot.com/guias/que-comprar.html).

ESP32-WROOM-32 (devkit de 38 o 30 pines, `esp32dev`) que mide el clima a la altura de las plantas. Un mismo firmware para
los tres Clima: conectás sensores del catálogo, encendés el nodo y publica cada lectura por separado. SHT30 y DHT22
juntos dan dos temperaturas y dos humedades; con un BH1750, además luz. Los puertos vacíos no generan entidades. No
lleva relés ni maneja cargas: sólo mide (y, con sensor de CO₂, avisa con buzzer).

Yo lo armé dentro de un tubo de PVC aspirado por un cooler, y cada uno es libre de inventar el suyo: sensor abajo, ESP32, cooler y BH1750 arriba (ver
[PINOUT.md](PINOUT.md#tubo-aspirado)).

Estado: **firmware probado en una placa con SHT31 (0x44), SHT30 (0x45) y BH1750 (0x5C):** detecta los tres,
publica y se da de alta solo en el master.

- **Web del nodo:** [web.html](web.html), pinout interactivo, cableado, grabado y banco. Se abre sola, sin internet.
- Receta: [`clima.yaml`](clima.yaml) (esta carpeta), la misma para los tres. No copiarla por nodo.
- Compilar: las claves van en `recipes/secrets.yaml`: copiar `recipes/secrets.example.yaml` y completar WiFi, clave OTA y la IP del master. `Nodos/Clima/secrets.yaml` es un enlace que genera `tools/sincronizar_nodos.py`; no copiarlo a mano. Después, compilar y grabar como en [Grabar](#grabar) (ESPHome 2026.11.3). Lo común que usa (componentes, paquetes y docs generales) viene en `comun/`.
- Cableado pin por pin, tubo, consumo y cable: [PINOUT.md](PINOUT.md). Esquema:
  [diagramas/esquema.png](diagramas/esquema.png).
- Pruebas en PC y primer chequeo en banco: [PRUEBAS.md](PRUEBAS.md).
- Por qué está así: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.md) §2 y §3.

## Qué mide

| Sensor / familia compatible | Datos | Conexión | Dirección / puerto |
|---|---|---|---|
| SHT30/31/35 | temperatura y humedad | I²C, 3V3 | 0x44 / 0x45 |
| SHT40/41/45 | temperatura y humedad | I²C, 3V3 | 0x44 / 0x45 / 0x46 según variante |
| AHT10/20 | temperatura y humedad | I²C, 3V3 | 0x38 |
| HTU21D/Si7021/SHT21 | temperatura y humedad | I²C, 3V3 | 0x40 |
| BME280 / BMP280 | temperatura, humedad y presión (humedad sólo en BME280) | I²C, 3V3 | 0x76 / 0x77 |
| BH1750 | luz en lux | I²C, 3V3 | 0x23 / 0x5C |
| DHT11/22 (AM2302) | temperatura y humedad | 5 V + BSS138 | GPIO4, GPIO16, GPIO17 |
| SCD30 | CO₂ | I²C, 3V3 | 0x61 |
| SCD40 / SCD41 | CO₂ | I²C, 3V3 | 0x62 |
| MH-Z19B / MH-Z19C | CO₂ | UART 9600, 5 V | TX del sensor → GPIO33 · RX del sensor → GPIO32 |
| SenseAir S8 | CO₂ | UART 9600, 5 V | TX del sensor → GPIO33 · RX del sensor → GPIO32 |
| Buzzer activo de 3 pines | alarma de CO₂ | I/O, 3 pines | GPIO18 |
| Divisor del riel (siempre) | `Riel 5V`, cada 60 s | 10 kΩ / 10 kΩ desde 5 V | GPIO35 |

Todos los I²C van a SDA = GPIO21 y SCL = GPIO22. Se pueden mezclar familias; cada dirección admite un solo
dispositivo (por ejemplo SHT31 en 0x44 y SHT30 en 0x45). Un DHT por puerto, sin obligación de llenar los tres. Sin el
divisor, `Riel 5V` no sirve.

Pines del C3: ver [PINOUT › Otras placas](PINOUT.md#otras-placas). En la instalación de referencia se descartó por la antena: en el mismo lugar dio −62 dBm contra −33 dBm de una antena de PCB ([HARDWARE §1](comun/docs/HARDWARE.md)).

Fuera de esta versión: RS485, multiplexores I²C y sensores analógicos. Un sensor fuera del catálogo requiere
agregarlo una vez al firmware común. El nombre comercial no prueba que un clon sea compatible.

Ejemplos de claves en el master: `clima1/sht3x_45/temp`, `clima1/sht3x_45/rh`, `clima1/dht_1/temp`,
`clima1/bh1750_23/lux`, `clima1/bme280_76/pressure`: modelo o familia, dirección o puerto, y dato.

## Cómo se comporta

- **Al arrancar** prueba el catálogo I²C y habilita lo que contesta. Un SHT se valida por sus respuestas y CRC, no
  sólo porque una dirección conteste. El BH1750 no tiene identificador: se comprueba una transacción compatible.
  AHT y HTU21D se publican como familia.
- **Publica** cada canal recién después de su primera lectura finita. No promedia ni reemplaza valores entre sensores.
- **Lee** el I²C cada 2 s (el BMP280, cada 10 s), los sensores de CO₂ y los DHT cada 5 s; DHT11 o DHT22 se decide por la trama y su checksum.
- **I²C se detecta sólo al iniciar:** para agregar o cambiar un sensor, apagar, conectar y reiniciar. No hay
  conexión en caliente. El de CO₂ se busca durante los primeros 3 s, porque tras un corte de luz puede tardar en contestar. Un sensor ya detectado que se desconecta y vuelve retoma la misma entidad (ver Qué pasa ante fallas).
- **CO₂ y buzzer:** compilados. Cada sensor de CO₂ da su entidad («CO2 clima_scd4x_62», «CO2 clima_scd30_61», «CO2 clima_mhz19_uart» o «CO2 clima_s8_uart»; SCD4x y SCD30 pueden convivir) y «Alarma CO2» (ON con ≥5000 ppm en cualquiera, OFF con todas <4000), que hace sonar el buzzer. «Calibrar CO2» y «Calibracion CO2» acompañan al sensor de CO₂. Las entidades aparecen sólo si se detecta un CO₂.

## Qué pasa ante fallas

- **Un sensor deja de contestar:** publica `NA` a los 15 s (I²C) o 30 s (DHT). No sostiene el último valor como si
  fuera actual. Si vuelve, actualiza la misma entidad.
- **Sensor ausente desde el arranque:** el nodo no lo vuelve a crear. El master conserva el vínculo histórico: la
  lectura vence a los 180 s y queda sin dato. Se retira desde Equipos si la baja es definitiva.
- **Nodo sin energía o colgado:** todas sus lecturas vencen en el master a los 180 s.
- **Cooler parado:** **no hay aviso** (2 cables, sin tacómetro). El SHT empieza a medir el calor del ESP32 y se ve
  como «la sala subió 1-2 °C». Se detecta comparando contra los otros Clima. Un cooler de buje con eje vertical y
  24/7 dura 1-2 años.
- **Riel bajo:** `Riel 5V` lo muestra, pero ningún aviso de fábrica lo vigila: se mira en la web del nodo. Bajo ~4,3 V el
  regulador del devkit deja de regular (ver [PINOUT.md](PINOUT.md#consumo)).
- **Dos sensores que discrepan:** el nodo publica los dos; cuál tiene razón lo dice la prueba de la sal (abajo).

## Calibrar humedad: prueba de la sal

Recomendada al instalar los sensores y cuando dos discrepan. Frasco hermético con sal fina apenas humedecida (pasta, no agua): se estabiliza en **75,3 % HR** entre 20 y 25 °C.
Sensores adentro 8-12 h; la diferencia contra 75,3 es el error de cada uno. En temperatura los SHT casi no derivan:
si dos coinciden dentro de ±0,3 °C, confiar.

## Grabar

**Desde el navegador, sin compilar:** en [canopilot.com](https://canopilot.com), tarjeta del Clima, **Grabar**,
con Chrome o Edge en una compu y la placa sola por USB; al final te pide la WiFi. Lo que sigue es para
cambiar la receta o grabar sin navegador.

Requiere el `.venv` del repo con **ESPHome 2026.11.3**
([cómo se instala](https://canopilot.com/guias/instalar.html#sin-navegador-grabar-con-esphome)): el componente usa una interfaz
interna de ESPHome, y cambiar de versión obliga a repetir las pruebas.

Desde la carpeta del repo:

```powershell
# Validar sin mostrar las claves:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 validar

# Compilar una vez para todos los Clima:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 compilar

# Primera carga por USB (cambiar COMn por el puerto de la placa):
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 flashear -Dispositivo COMn

# Actualización OTA (IP o nombre del nodo):
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 flashear -Dispositivo <IP del nodo>

# Ver las lecturas:
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 logs -Dispositivo COMn
```

Por USB, con la fuente de 5 V desconectada y **BOOT apretado** mientras conecta: muchas placas devkit no entran
solas en modo descarga (`docs/HARDWARE.md` §1). Las siguientes, por OTA.

`flashear` carga la compilación existente: no cambia pines, nombre ni catálogo. El nombre de red es
`cp-clima-<sufijo MAC>`, calculado en el ESP32, así que un binario sirve para todas las placas WROOM (el C3 tiene su propia compilación). WiFi, OTA y AP de
rescate salen de `recipes/secrets.yaml` (el `secrets.yaml` de esta carpeta es un enlace generado, sin copia de las
claves). **Los binarios llevan las credenciales de la instalación: no publicarlos ni subirlos a Git.**

## Alta en Canopilot

1. Encender el nodo y esperar la WiFi. En Equipos aparece como **Clima 1** (el segundo, **Clima 2**): tocá
   **Registrar las 2 marcadas** (con más sensores, el número es otro).
2. El master agrega solo las señales observadas, también las de sensores agregados después. No asigna funciones ni cambia
   fuentes de control.
3. Qué señal usa cada controlador lo decide la sala; las demás quedan como datos.

Hace falta el master con el soporte de Clima: grabar el nodo no lo actualiza. Con un master anterior, las
entidades se vinculan a mano. Si un vínculo usa nombres de recetas anteriores,
retirarlo y confirmar las señales nuevas.

## Pendiente

- Medir el tubo por dentro antes de cortar: que entre el devkit con los Dupont.
- Comparación entre sensores: el par principal/respaldo de un mismo tubo la hace el master (fuente «Principal con
  respaldo», aviso si difieren de más); entre climas distintos, a ojo en Gráficos (sin aviso).
