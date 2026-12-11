**Español** · [English](checklist-puesta-en-marcha.en.md)

# Checklist de puesta en marcha (para imprimir)

Instalación: ______________________ Fecha: ____ / ____ / ______ Quién: ______________________

Resumen de [PUESTA-EN-MARCHA.md](../docs/PUESTA-EN-MARCHA.md): el cómo está ahí, paso por paso. **Si algo no da lo
que dice «Bien si», pará ahí** y seguí con [12 · Diagnosticar](../aprender/12-diagnosticar.md). ⚡ El paso 1 va
**sin 220 V** hasta el 1.7. La garrafa, desconectada hasta el 1.8.

**Qué hojas te tocan:**

- **Sólo Clima** (con o sin Telegram): la 0, la 2, la 3 y la 4. Salteá la 1.
- **Potencia con devkit WROOM y módulos de relés:** todas.
- **Potencia Waveshare (ESP32-S3-ETH-8DI-8RO), la recomendada:** la hoja 1 está escrita para la WROOM. Salteá 1.0,
  1.0b y 1.1 (no lleva módulos y se graba desde el navegador) y, en el resto, sus canales son otros: los del
  [PINOUT › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare). La 1.8 vale igual.
- Los renglones de `secrets.yaml`, puerto COM y `bringup.ps1` son sólo para quien graba con ESPHome
  ([Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).

## 0. Antes de empezar

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Web del master | abre `http://<ip-del-master>:8080` desde la PC y el celular |
| ☐ | IP fija de la PC reservada en el router | IP: ____________________ |
| ☐ | Sólo con ESPHome: `recipes/secrets.yaml` completo (WiFi de 2,4 GHz) | `flash.ps1` no dice «sigue con un valor de ejemplo» |
| ☐ | Sólo con ESPHome: puerto COM de cada placa anotado | COM: ______ ______ ______ ______ |

## 1. Banco de la Potencia, sin cargas

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | 1.0 Módulos armados, ESP32 sin energía | jumper JD-VCC **sacado**, VCC a 3,3 V, JD-VCC a 5 V |
| ☐ | 1.0b Polaridad (IN a GND) | el canal cierra COM–NA (NA: normal abierto; en la placa dice NO). Disparo: ☐ bajo ☐ alto (`reles_invertidos: "false"`) |
| ☐ | 1.1 Grabar | el log muestra la IP: ____________________ |
| ☐ | 1.2 Arranque en frío | CH1-CH4 vuelven de a una; CH5-CH7 y CH9-CH12 abiertos; CH8 COM–NC abre al arrancar |
| ☐ | 1.3 Reinicio por OTA | el pitido de CH1 se corta y CH1-CH4 vuelven de a una |
| ☐ | 1.4 Escalonado | Lámparas abren juntas y vuelven de a una; «Escalonar» queda **tildado** |
| ☐ | 1.5 Válvula | «Valvula CO2» ON: CH7 cierra y **abre sola a los 30 s** |
| ☐ | 1.5 Reinicio con la válvula prendida | CH7 queda abierta y no vuelve a cerrar sola |
| ☐ | 1.5 Válvula sin energía, en el regulador | no pasa gas |
| ☐ | 1.5b Puerta | cerrada = «cerrada»; abierta 1-2 cm = «abierta»; faston suelto = «abierta» |
| ☐ | 1.6 Deshumidificador, sin la placa | desenchufado andando y vuelto a enchufar, arranca solo |
| ☐ | 1.6b Alta de la Potencia en Equipos | Estado → Salidas lista las salidas con rol |
| ☐ | 1.7 Cablear, **térmicas bajas** | las lámparas conectan sin prender; «Luces dim» prende en 5 s y apaga del todo |
| ☐ | 1.7b Dim | las luces bajan con DIM; con «Luces dim» apagada, oscuras |
| ☐ | 1.7c Reglas «Fuga de luz» y «Lámparas antes del día» | las dos, activas en Control › Reglas |

### 1.8 Antes de conectar la garrafa: los tres, o la garrafa queda desconectada

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Llave manual en la garrafa | cierra con la mano y está al alcance |
| ☐ | Caudal, en el caudalímetro del regulador, y tope elegido con [la cuenta de la lección 15](../aprender/15-garrafa-regulador-caudal.md#teoría-mínima), cargado en «CO2 tope por hora» (Equipos, «Avanzado» de la potencia; 120 s de fábrica) | caudal: ________ · tope: ________ s |
| ☐ | Alarma alimentada y sin disparo | la válvula **recibe tensión** (si no, la prueba no vale) |
| ☐ | Alarma disparada (botón de prueba) | la válvula **no recibe tensión** |
| ☐ | Alarma desenchufada | la válvula **no recibe tensión** |

## 2. Los otros nodos

| ☐ | Nodo | IP | Bien si |
|---|---|---|---|
| ☐ | Si un Clima lleva dos SHT3x: el segundo con ADDR en alto | | responde en `0x45` (el primero, en `0x44`) |
| ☐ | Clima 1 | ____________ | cada sensor conectado muestra lo suyo; ninguno ficticio |
| ☐ | Clima 2 | ____________ | ídem |
| ☐ | Clima 3 | ____________ | ídem |
| ☐ | Riego | ____________ | Bomba y las zonas que cableaste; con flotantes, «Flotantes instalados» tildado en Equipos |
| ☐ | CO₂ | ____________ | CO₂ en ppm; el valor aparece en el Clima |
| ☐ | Sólo con ESPHome: `bringup.ps1 -Nodo <IP>` en cada uno | | no queda ninguno en Nuevo |

## 3. Alta en Equipos

| ☐ | Paso | Bien si |
|---|---|---|
| ☐ | Cada nodo dado de alta, con nombre y rol | ninguna tarjeta en **Nuevo** |
| ☐ | Cada CH con una lámpara en la sección **Lámparas** (Equipos → potencia → Configurar salidas → Luz), **antes del primer reinicio** con lámparas | después de Guardar, la sección dice «Lámparas · N salidas» y los lista |
| ☐ | «Luces dim» con la tilde «Regulable» | viene puesta: confirmala |

## 4. Primeras comprobaciones, desde el celular

| ☐ | Caso | Bien si |
|---|---|---|
| ☐ | Clave de fábrica cambiada (Más → Sistema → Ajustes → Acceso) | la web pide la clave nueva |
| ☐ | Telegram (si lo usás) | llegó el aviso de prueba al celu |
| ☐ | Fases: el horario de luces es el tuyo (Más → Cultivo → Fases) | no queda el de ejemplo: los valores de fábrica son de ejemplo |
| ☐ | «Zona max abierta» configurada, antes del primer riego | ya no es 0 |
| ☐ | Cada objetivo que armaste: el «Comprobar que anda» de su recorrido ([ver temperatura y humedad](recorrido-clima-y-avisos.md#6-comprobar-que-anda), [humedad](recorrido-humedad.md#6-comprobar-que-anda), [temperatura](recorrido-temperatura.md#6-comprobar-que-anda), [riego](recorrido-riego.md#6-comprobar-que-anda), [CO₂](recorrido-co2.md#6-comprobar-que-anda) y [luces](recorrido-luces.md#6-comprobar-que-anda)) | lo que dice cada recorrido |
| ☐ | Orden manual a Lámparas | prende y apaga; se ve quién la manda y cuándo vence |
| ☐ | Reinicio de la Potencia, con cargas | las lámparas vuelven escalonadas y en oscuro |
| ☐ | Estoy en la sala + reinicio del master | la válvula sigue inhibida |
| ☐ | Reiniciar la PC | la automatización vuelve sola |
| ☐ | Descargar el respaldo | baja el JSON. **Tiene credenciales: guardalo privado** |

Zigbee (opcional, sólo con el master de PC): [Zigbee](../docs/ZIGBEE.md).

Notas: ______________________________________________________________________________________________

______________________________________________________________________________________________________
