**Español** · [English](checklist-puesta-en-marcha.en.md)

# Checklist de puesta en marcha (para imprimir)

Instalación: ______________________ Fecha: ____ / ____ / ______ Quién: ______________________

Resumen de [PUESTA-EN-MARCHA.md](../docs/PUESTA-EN-MARCHA.md): el cómo está ahí, paso por paso. **Si algo no da lo
que dice «Bien si», pará ahí** y seguí con [12 · Diagnosticar](../aprender/12-diagnosticar.md). ⚡ El paso 1 va
**sin 220 V** hasta el 1.7. La garrafa, desconectada hasta el 1.8.

**Qué hojas te tocan:**

- **Sólo Clima** (con o sin Telegram): la 0, la 2, la 3 y la 4. Salteá la 1.
- **Potencia Waveshare:** la 1W (ESP32-S3-ETH-8DI-8RO, la recomendada) o la 1R (ESP32-S3-Relay-6CH); de la hoja 1,
  sólo el 1.4, el 1.7, el 1.7b y el 1.8, con los canales de
  [Armar el tablero §5](armar-el-tablero.md#5-con-una-placa-waveshare). Las demás, todas.
- **Potencia con devkit ESP32-WROOM-32 y módulos de relés:** todas menos la 1W y la 1R.
- **Riego en una placa Waveshare:** no tiene hoja de banco propia: sus pasos, en
  [Armar el Riego §5](armar-el-riego.md#5-con-una-placa-waveshare), y después la fila Riego de la hoja 2.
- Los renglones de `secrets.yaml`, puerto COM y `bringup.ps1` son sólo para quien graba con ESPHome
  ([Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).

## 0. Antes de empezar

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Web del master | abre `http://<ip-del-master>:8080/cp/` (ESP32-S3: sin `:8080`) desde la PC y el celular |
| ☐ | IP fija de la PC reservada en el router | IP: ____________________ |
| ☐ | Sólo con ESPHome: `recipes/secrets.yaml` completo (WiFi de 2,4 GHz) | `flash.ps1` no dice «sigue con un valor de ejemplo» |
| ☐ | Sólo con ESPHome: puerto COM de cada placa anotado | COM: ______ ______ ______ ______ |

## 1W. Banco de la Waveshare 8DI-8RO, sin cargas

Los pasos, en [Armar el tablero §5.1](armar-el-tablero.md#51-esp32-s3-eth-8di-8ro).

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Grabar desde el navegador | aparece `cp-potencia` en **Nuevo**. IP: ____________________ |
| ☐ | Arranque en frío | todos los canales abiertos (COM–NA), salvo los que estén en NC |
| ☐ | Salida 3, 4, 5, 6 y 8 | cada canal pita al prender y deja de pitar al apagar |
| ☐ | Válvula | «Valvula CO2» ON: su canal (el de «Puerto de la válvula CO2») cierra y **abre sola a los 30 s** |
| ☐ | Puerta, en DI1 | cerrada = «cerrada»; abierta 1-2 cm = «abierta»; faston suelto = «abierta» |
| ☐ | Alta en Equipos (1.4b) y Lámparas | CH1 y, 2 s después, CH2; apagada, abren juntas; «Escalonar» queda **tildado** |
| ☐ | Reinicio con Lámparas prendida | al volver, Lámparas apagada |
| ☐ | Reinicio con la válvula prendida | su canal queda abierto y no vuelve a cerrar sola |

Después, de la hoja 1, el 1.4, el 1.7, el 1.7b y el 1.8: lo demás ya está en esta hoja.

## 1R. Banco de la Waveshare Relay-6CH, sin cargas

Los pasos, en [Armar el tablero §5.2](armar-el-tablero.md#52-esp32-s3-relay-6ch).

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Grabar desde el navegador, con la WiFi | aparece `cp-potencia` en **Nuevo**. IP: ____________________ |
| ☐ | Arranque en frío | CH1-CH6 abiertos |
| ☐ | Salida 3, 4 y 5 | cada canal pita al prender y deja de pitar al apagar |
| ☐ | Válvula | «Valvula CO2» ON: su canal (el de «Puerto de la válvula CO2») cierra y **abre sola a los 30 s** |
| ☐ | Puerta, en GPIO4 de H1 | cerrada = «cerrada»; abierta 1-2 cm = «abierta»; faston suelto = «abierta» |
| ☐ | Alta en Equipos (1.4b) y Lámparas | CH1 y, 60 s después, CH2; apagada, abren juntas; «Escalonar» queda **tildado** |
| ☐ | Reinicio con Lámparas prendida | al volver, CH1-CH6 abiertos y Lámparas apagada |
| ☐ | Reinicio con la válvula prendida | su canal queda abierto y no vuelve a cerrar sola |

Después, de la hoja 1, el 1.4, el 1.7, el 1.7b y el 1.8: lo demás ya está en esta hoja.

## 1. Banco de la Potencia, sin cargas

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | 1.0 Módulos armados, ESP32 sin energía | jumper JD-VCC **sacado**, VCC a 3,3 V, JD-VCC a 5 V |
| ☐ | 1.0b Polaridad (IN a GND) | el canal cierra COM–NA (NA: normal abierto; en la placa dice NO). Disparo: ☐ bajo ☐ alto (`reles_invertidos: "false"`) |
| ☐ | 1.1 Grabar | el log muestra la IP: ____________________ |
| ☐ | 1.2 Arranque en frío | los canales abiertos (COM–NA), salvo los que estén en NC; antes del alta, Lámparas no prende |
| ☐ | 1.3 Válvula | «Valvula CO2» ON: su canal (el de «Puerto de la válvula CO2») cierra y **abre sola a los 30 s** |
| ☐ | 1.3 Reinicio con la válvula prendida | su canal queda abierto y no vuelve a cerrar sola |
| ☐ | 1.3 Válvula sin energía, en el regulador | no pasa gas |
| ☐ | 1.3b Puerta | cerrada = «cerrada»; abierta 1-2 cm = «abierta»; faston suelto = «abierta» |
| ☐ | 1.4 Deshumidificador, sin la placa | desenchufado andando y vuelto a enchufar, arranca solo |
| ☐ | 1.4b Alta de la Potencia en Equipos | Estado → Salidas lista las salidas con su Función |
| ☐ | 1.5 Reinicio («Reiniciar»), ya con el alta y Lámparas prendida | el pitido de CH1 se corta y no vuelve: Lámparas queda apagada |
| ☐ | 1.6 Escalonado, ya con el alta | Lámparas prende de a una y apaga junta; «Escalonar» queda **tildado** |
| ☐ | 1.7 Cablear, **térmicas bajas** | cada lámpara, por un contactor o un SSR, o directo si el pico de arranque (inrush) de sus drivers entra en su relé ([16](../aprender/16-cargas-grandes-contactor.md#teoría-mínima)); al energizar, las lámparas no prenden |
| ☐ | 1.7b Dim (Lámparas prendida, «Luces dim» desde Estado) | conectan sin prender; ON prende en 5 s, el Nivel las baja, OFF apaga del todo |

### 1.8 Antes de conectar la garrafa: la llave y el caudal, o la garrafa queda desconectada

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Llave manual en la garrafa | cierra con la mano y está al alcance |
| ☐ | Caudal, en el caudalímetro del regulador, y tope elegido con [la cuenta de la lección 15](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope), cargado en «CO2 tope por hora» (Equipos, «Avanzado» de la Potencia) | caudal: ________ · tope: ________ s |
| ☐ | Si tenés alarma: alimentada y sin disparo | la válvula **recibe tensión** (si no, la prueba no vale) |
| ☐ | Si tenés alarma: disparada (botón de prueba) | la válvula **no recibe tensión** |
| ☐ | Si tenés alarma: desenchufada | la válvula **no recibe tensión** |

## 2. Los otros nodos

| ☐ | Nodo | IP | Bien si |
|---|---|---|---|
| ☐ | Si un Clima lleva dos SHT3x: el segundo con ADDR en alto | | responde en `0x45` (el primero, en `0x44`) |
| ☐ | Clima 1 | ____________ | cada sensor conectado muestra lo suyo, el de CO₂ en ppm; ninguno ficticio |
| ☐ | Clima 2 | ____________ | ídem |
| ☐ | Clima 3 | ____________ | ídem |
| ☐ | Riego | ____________ | Bomba y las zonas que cableaste (en la Waveshare, la bomba en CH1 y las zonas desde CH2: hasta la 6 en la 8DI-8RO y hasta la 5 en la Relay-6CH); «Zona max abierta» en más de 0 (de fábrica es 0 y no abre); con flotantes, «Flotantes instalados» tildado en Equipos |
| ☐ | Aire | ____________ | `cp-aire` en **Nuevo**; alta con la Función «Aire» y el protocolo ([recorrido del aire](recorrido-aire.md#5-darlo-de-alta-en-el-master)) |
| ☐ | Cámara | ____________ | en **Nuevo**; **Sacar foto** muestra la sala ([recorrido de la cámara](recorrido-camara.md)) |
| ☐ | Sólo con ESPHome: `bringup.ps1 -Nodo <IP>` en cada uno | | no queda ninguno en Nuevo |

## 3. Alta en Equipos

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Cada nodo dado de alta, con Nombre y Función | ninguna tarjeta en **Nuevo** |
| ☐ | Lámparas: **Guardar salidas** de la Potencia; con el sensor de luz y el DIM, las reglas «Lámparas antes del día» y «Fuga de luz» activas; sin alguno de los dos, nada más: «Alimentación» en **Automática** usa el grupo (Más → Cultivo → Luces) | la sección dice «Lámparas · N salidas»; las dos reglas, activas en Control › Reglas, o «Alimentación» dice «Automática:» con el grupo |
| ☐ | Válvula de CO₂ en su CH, después del sensor | la salida muestra la lectura y el borne confirmado |
| ☐ | Calefactor en su CH, ya cableado | Estado → Salidas lo lista |
| ☐ | «Luces dim» con la tilde «Regulable» | viene puesta: confirmala |

## 4. Primeras comprobaciones, desde el celular

| ☐ | Caso | Bien si |
|---|---|---|
| ☐ | Clave de fábrica cambiada (Más → Sistema → Ajustes → Acceso) | la web pide la clave nueva |
| ☐ | Telegram (si lo usás) | llegó el aviso de prueba al celular |
| ☐ | Fases: el horario de luces es el tuyo (Más → Cultivo → Fases) | no queda el de ejemplo: los valores de fábrica son de ejemplo |
| ☐ | «Zona max abierta» configurada (Riego › Instalación), antes del primer riego | ya no es 0 |
| ☐ | Cada objetivo que armaste: el «Comprobar que anda» de su recorrido ([ver temperatura y humedad](recorrido-clima-y-avisos.md#6-comprobar-que-anda), [humedad](recorrido-humedad.md#6-comprobar-que-anda), [temperatura](recorrido-temperatura.md#6-comprobar-que-anda), [riego](recorrido-riego.md#6-comprobar-que-anda), [CO₂](recorrido-co2.md#6-comprobar-que-anda) y [luces](recorrido-luces.md#7-comprobar-que-anda)) | lo que dice cada recorrido |
| ☐ | Orden manual a una salida con Función (ON, OFF y AUTO) | prende, apaga y vuelve al automático; se ve quién la manda |
| ☐ | Reinicio de la Potencia, con cargas | las lámparas vuelven escalonadas y en oscuro |
| ☐ | Estoy en la sala + reinicio del master | la válvula sigue inhibida |
| ☐ | Reiniciar la PC | la automatización vuelve sola |
| ☐ | Descargar el respaldo | baja el JSON. **Tiene credenciales: guardalo privado** |

Zigbee (opcional, sólo con el master de PC): [Zigbee](../docs/ZIGBEE.md).

Notas: ______________________________________________________________________________________________

______________________________________________________________________________________________________
