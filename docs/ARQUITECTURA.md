**Español** · [English](ARQUITECTURA.en.md)

# Canopilot — arquitectura

Cómo está construido lo que describe [SISTEMA.md](SISTEMA.md).

**Base técnica verificada.** Cada afirmación sobre ESPHome, Shelly, Tasmota o ESP-IDF sale de
[referencias/verificacion-esphome-2026-09-13.md](referencias/verificacion-esphome-2026-09-13.md) (grupos G1-G5,
contra código y docs oficiales); las referencias `Gx.y` de este archivo apuntan ahí.

**Versión fijada: ESPHome 2026.11.3**, framework ESP-IDF. Actualizar exige re-verificar §9.

---

## 1. Mapa

```
 celular ──HTTP──▶ MASTER (ESPHome + cp_master)
                     │  ├─ SSE /events + REST POST ──▶ nodos ESPHome (con o sin cp_node)
                     │  ├─ HTTP RPC (poll) ─────────▶ Shelly Gen2/Gen3
                     │  ├─ HTTP /cm (poll) ─────────▶ Tasmota
                     │  ├─ POST /cp/hb ─────────────▶ nodos con cp_node (latido)
                     │  ├─ UDP/123 SNTP ◀─────────── nodos (hora)
                     │  ├─ microSD (CSV)
                     │  └─ HTTPS ───────────────────▶ Telegram
```

## 2. Qué pone ESPHome y qué ponemos nosotros

| De ESPHome (no se reescribe) | Nuestro |
|---|---|
| WiFi, OTA, logger, mDNS, NVS/preferences, servidor HTTP base, PSRAM | `cp_core`: lógica pura C++17, testeada en la PC |
| Drivers: `sht4x`, `sht3xd`, `scd4x`, `mhz19`, `senseair`, `pzemac`, `gp8403`, `ledc`, `remote_transmitter`, `climate_ir`/`heatpumpir`, `pulse_meter`, `ufire_ise`/`ufire_ec`/`ezo`/`ads1115`, `bh1750`, `aht10`, `htu21d`, `bme280_i2c`/`bme280_base`, `bmp280_i2c`/`bmp280_base`, `scd30`, `gpio` | `cp_master`: wrapper fino del master (red, web, SD, NVS, SNTP) que delega en `cp_core` |
| `web_server` de los nodos: REST + SSE | `cp_node`: wrapper fino del nodo (latido, respaldo de 48 h) |
| — | recetas YAML, web SPA del master, simulador |

**Regla:** si algo existe en ESPHome, se usa; `cp_*` sólo cubre lo que no existe.

## 3. Estructura del repo

```text
canopilot/
  README.md
  docs/                    SISTEMA · ARQUITECTURA · HARDWARE · PUESTA-EN-MARCHA · PRUEBA-LARGA · API · ATAJOS · DESARROLLO · ZIGBEE · PLANTILLAS-CICLO · referencias/
  components/
    cp_core/               lógica pura, PLANA (ver trampa T-plano), sin headers de ESPHome/IDF
    cp_master/             __init__.py + .h/.cpp planos; AUTO_LOAD: cp_core
    cp_node/               __init__.py + .h/.cpp planos; AUTO_LOAD: cp_core
    pca9554_caliente/      PCA9554 de ESPHome con arranque en caliente (variante S3 de la Potencia)
  Nodos/                   un nodo por carpeta: receta, README, PINOUT, esquema y web de banco
  recipes/                 master.yaml, master/, packages/, secrets.example.yaml
  test/                    tests host de cp_core (fuera de components/: nunca entran al firmware)
  web/                     fuente de la SPA del master; el build la embebe gzip en cp_master
  sim/                     dispositivos falsos y el master compilado para la PC
  artifacts/               fuentes de las webs de banco de los nodos (tools/webs.py)
  tools/                   test.sh, compile_all, flash.ps1, diagramas/, sincronizar_nodos.py, build_web.mjs…
  third_party/             ArduinoJson y cpp-httplib, sólo para host
```

- **T-plano (verificado, G4.11):** ESPHome copia al build **sólo los fuentes de la raíz** de cada
  componente; las subcarpetas se ignoran en silencio. `cp_core` va plano, con prefijos de módulo
  (`rules.h`, `phase.cpp`…).
- `cp_core` como componente sin config, auto-cargado por los otros dos: patrón usado por
  componentes utilitarios del core de ESPHome.

---

## 4. Master — `cp_master`

### 4.1 Hardware

- **ESP32-S3 N16R8** (16 MB flash, 8 MB PSRAM) + módulo microSD por SPI.
- Con PSRAM octal quedan tomados **GPIO26-37** (G1.21): no usarlos.
- La PSRAM entra sólo por capabilities: `new`/`std::vector` **no** la usan (G1.20). Buffers grandes
  (ring del gráfico corto) con `heap_caps_malloc(n, MALLOC_CAP_SPIRAM)`.
- Un ESP32 clásico sirve con menos memoria; el diseño no depende del S3.

### 4.2 Hilos

| Dónde corre | Qué |
|---|---|
| **main loop** de ESPHome | toda la lógica de `cp_core`, NVS, SD |
| **tarea `cp_net`** (FreeRTOS propia) | `esp_http_client`: SSE a nodos, comandos REST, sondeo de Shelly/Tasmota, Telegram |
| **tarea httpd** de ESPHome | handlers de la web del master |

- La tarea `cp_net` y la httpd hablan con el loop **sólo por colas**, o con `defer()` desde httpd
  (G1.5). Un handler HTTP nunca toca el motor, NVS ni la SD directo.
- **No usar el componente `http_request`**: es síncrono en el main loop y puede congelarlo segundos
  (G1.17, G2.20). Como sin él ESPHome saca `esp_http_client` del build, `cp_master` lo incluye a mano
  (T23).
- Declarar sockets con `socket.consume_sockets(n, "canopilot")` en la validación del componente
  (G1.18).

### 4.3 Descubrimiento y alta

- `mdns_query_async_new` + `mdns_query_async_get_results` en `loop()`, sin bloquear (G1.13). Busca:
  - `_esphomelib._tcp` (ESPHome con `api:`);
  - `_http._tcp` con TXT de ESPHome (sin `api:`);
  - `_shelly._tcp` (Gen2+).
- **Tasmota no aparece por mDNS** (viene apagado, G1.14/G2.19) → alta manual por IP. En Tasmota
  ≥15.5, además, la web del master muestra la instrucción `SetOption128 1` (G2.17).
- Un dispositivo descubierto queda **«nuevo»** hasta que el usuario lo confirma y le asigna
  **sala, rol y qué entidad es cada cosa**. Sólo los confirmados reciben órdenes y latido.
- **Un «nuevo» se lee, pero no se manda:** se sondea en sólo lectura para que la tarjeta de alta muestre sus
  entidades, con menos prioridad que los confirmados y como mucho cada 60 s (de fábrica).
- **Puerto de un ESPHome:** con `api:`, el nodo anuncia `_esphomelib._tcp` en el puerto de la API (6053,
  `mdns_component.cpp:96`), que no habla HTTP. Se usa el puerto de `_http._tcp` del mismo host; si no
  apareció, 80. El puerto del SRV de `_esphomelib` se ignora.

### 4.4 Drivers de dispositivo

Interfaz `DeviceIo` en `cp_core`; ESPHome, Shelly y Tasmota en ambos masters; Zigbee2MQTT en host:

- **EsphomeDriver**
  - **Estados:** **una** conexión SSE `/events` por nodo; el volcado inicial sirve de resync.
  - **Nodo muerto:** ~30 s sin `ping` (llega cada 10 s). Reconectar solo, porque el LRU del httpd
    del nodo puede cortar la SSE (G2.4, G2.5).
  - **Comandos:** sólo POST, con `Content-Length` (411 si falta):
    - `/switch/<Nombre>/turn_on|turn_off`;
    - `/number/<Nombre>/set?value=`;
    - **Ajustes del nodo** (`GET /cp/api/devices` → `settings[]`, `POST /cp/api/devices/setting {device, entity, value}`):
      un `number/*` o un `switch/*` con `entity_category` config (el volcado inicial la trae). Cada ajuste
      dice `kind` (`number` | `switch` | `button`) además de los campos de siempre (`entity`, `name`, `value`, `unit`, `min`,
      `max`, `step`, `config`). Un switch config vale 1 (ON) o 0 (OFF), sin límites, y se cambia con `value` 1 o 0
      (otro número da 400) → `POST /switch/<Nombre>/turn_on|turn_off`. **Nunca es una salida**: no entra en
      `seen` (lo que se ofrece para atar en Equipos) y `output_link` lo rechaza. Un switch común, sin categoría
      config, sigue siendo una salida y no es un ajuste. Un `button/*` config (ej. Calibrar CO2) es un ajuste sin
      valor: `value` se ignora → `POST /button/<Nombre>/press`; tampoco entra en `seen`; Un `text_sensor/*` con `entity_category` 2 (diagnóstico, ej. Calibracion CO2) no es un ajuste: va a `diagnostics[]` de `GET /cp/api/devices` (`entity`, `name`, `value` = último estado de texto), como mucho 8 por equipo. Sin categoría y no conocido, no es diagnóstico; un renombre del equipo lo conserva.
    - `/light/<Nombre>/turn_on?brightness=0..255`;
    - `/climate/<Nombre>/set?mode=COOL|HEAT|OFF&target_temperature=X` (`web_server.cpp:1496-1545`,
      modo sin distinguir mayúsculas). El aire de la página Aire (rol `aire`) va siempre con `mode=COOL` y su consigna,
      en una sola orden. Un pedido de controlador sobre una entidad climate: prender con
      salida LOWERS → `mode=COOL`, con RAISES → `mode=HEAT`, las dos con `target_temperature` = objetivo
      redondeado al `step` del equipo y dentro de su rango. `step`, `min_temp` y `max_temp` salen del
      **volcado inicial del stream** (`list_entities.cpp:81` manda `state_detail_all`, que
      `web_server_idf.cpp:1094-1107` emite como `state`) y se refrescan en cada reconexión. Si no llegaron:
      paso 1 °C y sin recorte. Si cambia el objetivo con el aire prendido, se reenvía la consigna. **Al abrirse el stream de un nodo** (llega el volcado inicial de un climate), el master olvida lo mandado a esa salida y reenvía modo y consigna en el tick siguiente: `climate_ir` restaura el modo guardado al arrancar sin transmitir (`climate_ir.cpp:52-56`), así que después de un reinicio sólo del nodo el estado publicado coincide con lo mandado, pero el aire físico quedó apagado y la reafirmación por diferencia no lo ve. Costo: un IR redundante por reconexión. Apagar → `mode=OFF`.
  - **Un aire no se prende sin modo:** un manual o una regla on/off sobre un climate no se manda; queda
    `orden no enviada … (un aire se prende con modo)`. La web ofrece frío / calor / apagado.
  - **Orden que no se puede armar** (rol atado a una entidad de otro tipo): no se registra como
    acción; queda un evento `orden no enviada: <salida> <motivo>` y un aviso.
  - **URLs:** `<Nombre>` es el **nombre** de la entidad, case-sensitive y URL-encoded. El JSON de
    2026.8 trae `id` con la forma `dominio/Nombre` (G2.1-3, G2.7).
  - **Auth:** opcional; fijar `type` explícito, porque el default cambia en 2027.1 (G2.6).
- **ShellyDriver**
  - **Estados:** sondeo de `GET /rpc/Shelly.GetStatus`, que trae todos los `switch:N` en un solo pedido
    (`output`, `apower`, `aenergy.total`). Así aparecen también los canales sin atar, como el `switch:1` de
    un Plus 2PM. La energía se toma de `aenergy.total`, no de `by_minute` (G2.12).
  - **Comandos:** `GET /rpc/Switch.Set?id=N&on=true` (G2.11). Un ON a bomba, válvula de zona o válvula de CO₂ con
    tiempo conocido agrega `&toggle_after=<s>` (segundos restantes + margen): el equipo se apaga solo si el master
    falta. El OFF no lo lleva.
  - **Auth:** digest SHA-256 si está activa (G2.13).
- **TasmotaDriver**
  - **Estados:** sondeo de `/cm?cmnd=Status%2010` (sensores) y `Status%2011` (relés).
  - **Comandos:** `/cm?cmnd=Power%20On`.
  - **Auth:** basic, si hay WebPassword.
  - **Claves de sensores:** no hardcodear; dependen del driver (G2.16-18).
  - **IR (`IRHVAC`) de Tasmota:** con firmware tasmota-ir (`Status 2` dice «(ir)»), el master suma la entidad `IRHVAC`
    al inventario. Admite el rol Aire; la orden lleva marca (elegida en la página Aire), encendido, modo, consigna y
    `FanSpeed` Auto. No informa estado: vale la última orden con su 200 (estado asumido).
- **Latido a nodos `cp_node`:** `POST /cp/hb` cada **30 s** (de fábrica). `calef` nombra las salidas con Función
  Calefactor: 6 letras hexadecimales por salida, el hash de su nombre, y va vacío si no hay ninguna. Hasta 13: el cuerpo
  tiene que entrar en los 192 B que lee un nodo ya grabado. Los que no entran, y otra salida con el mismo hash, van al
  historial.

#### Zigbee2MQTT nativo (master host)

`sim/master_host/main.cpp` es el master de producción para esta integración. Habla MQTT 3.1.1
por TCP con el broker local (por ejemplo Mosquitto en la PC); Zigbee2MQTT conecta ese broker con
el coordinador USB y la red Zigbee. No requiere Home Assistant. El adaptador ESP32
`components/cp_master` se construye sin transporte Zigbee y declara `supported:false`; no se
agregan dependencias IDF ni cambios a `recipes/master.yaml`. Su compilación ESPHome queda sin
verificar en este trabajo, por restricción explícita del usuario.

Contrato de `GET/POST /cp/api/settings` (campos adicionales, POST parcial):

| Campo | Default | Contrato |
|---|---|---|
| `mqtt_host` | `""` | Host/IP del broker; vacío deshabilita el transporte. |
| `mqtt_port` | `1883` | Entero 1..65535. |
| `mqtt_user` | `""` | Usuario MQTT; hasta 256 bytes. |
| `mqtt_password` | `""` | Hasta 256 bytes, requiere usuario; GET devuelve `"***"` si existe. POST `"***"` conserva, `""` borra. |
| `mqtt_base_topic` | `"zigbee2mqtt"` | Hasta 128 bytes, sin `+`/`#`, sin `/` inicial/final. |
| `mqtt` | estado volátil | Sólo GET: `{supported, connected, last_error, devices_seen}`. También en `/cp/api/state`. |

Los ajustes se guardan con el mismo mecanismo de settings. El respaldo JSON de configuración
incluye credenciales completas como Telegram; la API normal las mascara. `last_error` contiene
etiquetas de transporte locales sin payloads ni credenciales. `devices_seen` cuenta dispositivos
válidos no Coordinator del último catálogo recibido (no significa que estén vivos).

El core recibe `Master::on_mqtt_message(topic,payload,wall,now_ms)` y estado de transporte por
`on_mqtt_status`; produce `MqttPublish{topic,payload,output,energizes}` mediante
`take_mqtt_outbox()`, separado de los pedidos HTTP. Ningún socket o header de plataforma entra
en `cp_core`. El host tiene un trabajador MQTT dedicado: CONNECT clean session con auth opcional,
SUBSCRIBE `<base>/#` QoS0, PUBLISH QoS0 no retained, keepalive 30 s (PINGREQ tras 15 s sin enviar,
timeout PINGRESP 10 s), reconnect con espera 1/2/4/8/16/30 s. Verifica CONNACK y SUBACK antes
de anunciar conectado. Usa el soporte de sockets ya incluido por cpp-httplib; sin dependencias nuevas.
DNS, conexión y handshake corren fuera del mutex del tick; publicaciones no bloqueantes se
serializan con la API para respetar pausas. No hay cola de órdenes durante desconexión.

| Topic | Comportamiento |
|---|---|
| `<base>/bridge/devices` retained | Lista: omite Coordinator, crea NEW por `ieee_address` (guardado en `host`), conserva alta/links si cambia `friendly_name` (guardado en `name`). Puerto del registro 1883 identifica este driver; el puerto efectivo del broker es el ajuste global. |
| `<base>/<friendly_name>` | JSON parcial: sólo los links confirmados reciben sensores/observaciones; los NEW sólo se ven en el alta. Admite `/` dentro de friendly_name. |
| `<base>/<friendly_name>/availability` | JSON `{"state":"online/offline"}` o texto legacy. Online marca vivo; offline invalida señales/observaciones y marca silencio inmediatamente. Un estado retained posterior no revierte offline explícito. |
| `<base>/<friendly_name>/set` | JSON de propiedad con su `value_on`/`value_off` original, conservando strings, booleanos o números. El envío no cuenta como observación. |

`definition.exposes` recorre `features` hasta profundidad 8. Binary con `access & 2` es salida;
numeric es sensor con unidad, aunque sea settable (no se ofrece como ajuste). Wrappers switch/light
usan propiedades planas; composite usa rutas con puntos y JSON anidado. No se incluyen enum/text/list
ni binary de sólo lectura. `GET /cp/api/devices` devuelve `seen`, `exposes` normalizados
(`property,type,output,unit,value_on,value_off`) y `alive` para Zigbee. Metadata y links persisten
para reconstruir salidas al reiniciar; el catálogo no inventa vida ni estado físico. Límite 64
equipos y 64 entidades/equipo; la lista retained no usa el límite mDNS de 8 altas/minuto.
Mensajes MQTT hasta 1 MiB; JSON inválido o ajeno se ignora. Los sensores conservan el vencimiento
existente de 180 s. Cambiar broker/credenciales/base corta la conexión y descarta órdenes pendientes.

Alta: descubrir, `POST /devices/confirm` con las propiedades de `exposes` como `entity`, asignar
keys/roles de la sala. Participan del mismo arbitraje, controladores, reglas y `<salida>_duty`.
No tienen `cp_node`, latido ni respaldo autónomo. Desconectar el broker invalida datos y observación;
QoS0 y ausencia de protección local no garantizan que un OFF llegue a una carga real.
TCP no tiene TLS: configuración destinada al broker de la red local; no implementa QoS1/2 ni MQTT5.

Fuentes del contrato: [topics Z2M](https://www.zigbee2mqtt.io/guide/usage/mqtt_topics_and_messages.html),
[exposes](https://www.zigbee2mqtt.io/information/exposes.html),
[availability](https://www.zigbee2mqtt.io/guide/configuration/device-availability.html),
[MQTT 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html).
Plan y límites de la implementación local: ZIGBEE-IMPLEMENTACION.
Pruebas: `test/test_zigbee.cpp`, mini broker + plug/power, temperatura/HR y suelo en
`sim/devices/zigbee.h`, recorrido de alta/ON/estado/OFF/reconnect/keepalive en `sim/e2e.sh`.

### 4.5 Motor

- Evalúa en `cp_core` con tick de **1 s**. Modelo en §6.
- **Cada acción sale con su causa:** regla N, controlador X, manual, respaldo.

### 4.6 Configuración persistente

- NVS directo con **namespace propio `canopilot`** (G1.9): un blob por sección (dispositivos,
  salas/fases, controladores, reglas, ajustes), con byte de versión y largo.
- No usar `make_preference`: exige largo fijo y difiere a NVS hasta 60 s (G1.6-7).
- Escritura desde el loop, con commit explícito.

### 4.7 Datos en SD

- **Montaje:** `esp_vfs_fat_sdspi_mount`. En `to_code`: `include_builtin_idf_component` para
  `fatfs`, `wear_levelling`, `sdmmc` y `esp_driver_sdspi`, más `require_fatfs()` y
  `require_vfs_dir()` (G1.11).
- **Archivo:** un CSV por día, `/sd/cp/AAAA-MM-DD.csv`, con columnas
  `ts,room,kind,id,value,cause,min,max,n` (`kind` = sensor|state|event|action). `ts` va con el offset de la hora
  local.
- **Muestreo:** cada sensor, una fila por minuto con la media en `value` y `min`, `max` y `n` (las recepciones);
  estados, eventos y acciones al ocurrir. Una fila que la SD o el disco no acepta espera en memoria y se reintenta en
  orden; en el ESP32, cada 30 s y de a 8 filas, para no frenar el loop. Un reinicio pierde las que esperaban. Un binario (`binary_sensor`) publica sólo al cambiar: deja fila nada más
  en los minutos con cambios, con causa `binary`, y su silencio no es hueco.
- **Huecos y arranques:** si un sensor deja de llegar o manda NaN queda el evento `sensor:<clave>,gap` (causa
  `expired`, `nan` o `unavailable`), y `recovered` cuando vuelve. Con la primera hora válida de cada arranque, `master,arranque`
  con la versión como causa. De ahí sale el informe de una prueba larga:
  `python tools/informe_prueba.py <carpeta de los CSV>` (arranques, silencios, cobertura de cada sensor, órdenes
  sin confirmar, intervenciones y avisos).
- **Export:** `GET /cp/api/export?date=AAAA-MM-DD`.
- **Sin SD:** se registra sólo en un ring de RAM/PSRAM para el gráfico corto, y la web avisa. No es
  un error que frene nada.

### 4.8 Hora

- **Fuentes del master, en orden:**
  1. SNTP de internet;
  2. RTC (upgrade);
  3. **el celular**: la web manda la hora del browser al abrirla.
- **Sin hora válida:** las reglas por hora y las transiciones programadas de fase quedan en pausa.
  En modo horario, las luces encendidas completan la franja en curso con el tiempo monotónico desde la
  última hora válida. Al llegar al fin de la franja quedan apagadas hasta que vuelva la hora.
  Después de reiniciar sin hora válida, o con una fase de luz continua sin hora de apagado, el master
  deja las luces apagadas. La referencia estimada tras un reinicio tampoco habilita las luces.
  Estado muestra cuánto falta para ese corte. Las reglas de luz usan esa misma franja,
  incluida la transición de apagado y los plazos relativos a ese apagado.
  Si al recuperar la hora corresponde prenderlas, el master vuelve a mandar el DIM.
- **Responder SNTP UDP/123 para los nodos:**
  - 48 bytes, modo 4, stratum ≠ 0 (G5.14);
  - **sólo responde con hora válida**;
  - ni ESPHome ni lwIP traen uno.
- **Zona horaria fija** en el YAML (`America/Argentina/Buenos_Aires`). Si no se fija, toma la de la
  PC que compila (G3.31).

### 4.9 Telegram

- Cola de avisos; `esp_http_client` HTTPS desde `cp_net`. El bundle de certificados de IDF cubre
  `api.telegram.org` (G1.15).
- Token y chat en ajustes (NVS).
- El mismo aviso sale como máximo **1 vez cada 10 min** (de fábrica).

### 4.10 Web del master

- **SPA liviana:** vanilla JS + CSS, sin framework. `tools/embed_web.mjs` la comprime con gzip a un
  header, servido desde flash con `beginResponse(...)` + `Content-Encoding: gzip` (G1.3).
- **API JSON** bajo `/cp/api/…`, con prefijo propio porque `web_server` se queda con `/` (G1.1):
  - sólo **GET y POST** (G1.4);
  - los JSON entran por `handleBody` en trozos;
  - usar `url_to(buf)`, no `url()` (G1.2).
  - **Controladores:** `GET /cp/api/controllers` devuelve `{controllers: [...]}`;
    `POST /cp/api/controllers` valida, reemplaza y guarda esa lista. Cada controlador tiene
    `id` estable y `name` opcional (default `""`). Se recortan espacios al principio y al final;
    el máximo es **40 caracteres UTF-8**, y excederlo responde **400** con un mensaje en español
    sin modificar la configuración. Vacío significa que la web deriva el nombre. El GET y la
    configuración persistida incluyen `name`; los archivos anteriores sin ese campo cargan
    con nombre vacío. Los avisos usan el nombre si está definido, o el `id` como alternativa.
    Las causas conservan `controlador:<id> (<motivo>)` y agregan el nombre después, si existe;
    las claves de alertas y los reclamantes siguen usando el `id`.
  - **Historia para P4:** `GET /cp/api/history?keys=clima1/temp,clima1/rh,clima1/vpd&hours=24`.
    `hours` es obligatorio en esta modalidad y acepta sólo `6`, `24` o `168`; otro valor
    responde **400**. Sin hora válida responde **409**. `keys` es una lista de claves
    separadas por coma (hasta 16 distintas, 128 bytes por clave; repetidas se deduplican).
    Una clave desconocida devuelve `[]`; sin claves se consultan sólo eventos.
    Respuesta: `{hours, from, to, bucket_s, sample_s, series: {"clima1/temp": [[epoch, promedio], ...]},
    events: [[epoch, id, value, cause], ...]}`. `from` y `to` son epoch UTC del rango
    inclusivo que termina en la hora del pedido. Cada serie tiene hasta **360** puntos:
    buckets de **60 / 240 / 1680 s** para 6 h / 24 h / 7 d, anclados en `from`.
    `sample_s` es cada cuánto se guarda una muestra en el historial (60 s), no el bucket.
    El epoch del punto es el inicio del bucket; el último incluye `to`. Se promedian las
    muestras numéricas finitas, se omiten buckets vacíos y se ordenan los puntos por tiempo.
    `events` incluye registros `event` y `action` de todas las salidas, sin filtrar por
    las claves de sensores; conserva valor y causa (no representa confirmación física).
    El orden de los eventos no está garantizado; el consumidor puede ordenarlos por epoch.
    El ring tiene prioridad sobre el CSV para muestras de la misma clave y timestamp;
    acciones/eventos presentes en RAM y disco se devuelven una sola vez.
    `DataLog::read_day(day, callback)` permite leer cada archivo local día por día;
    por defecto devuelve `false` (no disponible). PC usa el directorio de datos (`datos/`)
    y ESP32 `/sd/cp/`. El lector retiene sólo un registro CSV (máximo **4096 bytes**) y
    los acumuladores; no carga los archivos completos. La respuesta sí ocupa memoria
    proporcional a los puntos y eventos devueltos. Tolera campos CSV entre comillas,
    descarta registros inválidos, timestamps vacíos y la última fila sin newline.
    Convierte el timestamp local usando el offset de `WallTime` del pedido: requiere
    mantener la misma zona fija del master (§4.8; el CSV no guarda offsets históricos).
    Días ausentes o lectura no disponible dejan huecos; sin almacenamiento sobreviven
    sólo las muestras del ring y las últimas 256 acciones / 256 eventos en RAM.
    **Compatibilidad:** sin parámetros `keys` ni `hours`, `/cp/api/history` conserva el
    historial corto de acciones con `key`, `since`, `limit`, `actions` y `starts`.
- **Proxy:** el browser nunca le pega directo a un nodo, porque ESPHome ≥2026.7 responde 403 a
  cross-origin (G2.8). Todo pasa por el master.
- **Contraseña:** en una instalación nueva (sin configuración guardada) `cp_core` activa el usuario `admin` y la
  contraseña `canopilot`, y la guarda. El master ESP32 registra la web con `add_handler` y la cola httpd → loop
  le pasa el header `Authorization` a la API.
- **WiFi desde la web:** `save_wifi_sta` no reconecta si ya hay conexión (`wifi_component.cpp:1275-1288`).
  Guardar responde «el master se reinicia en la red nueva» y reinicia desde el loop 2 s después
  (`App.safe_reboot`). `master.yaml` lleva `wifi: ap:` con contraseña desde `secrets` + `captive_portal:`:
  si la red nueva no conecta, levanta su propia red para corregir la clave.
- **Textos:** en español, en una tabla aparte.

---

## 5. Nodo — `cp_node` y recetas

### 5.1 Base común de toda receta (`recipes/packages/cp-node-base.yaml`)

- **Red:** `wifi:` con `reboot_timeout: 0s`.
- **HA opcional:** si hay `api:`, también `reboot_timeout: 0s`. El master habla REST, así que sin
  esto el nodo se reinicia cada 15 min (G5.5).
- **Web:** `web_server:` (REST + SSE).
- **Hora:** `time: sntp`, con la **IP del master primero** y `pool.ntp.org` después, y
  `sdkconfig_options: CONFIG_LWIP_SNTP_MAX_SERVERS: "2"`. Con el default de IDF sólo cuenta el
  primer server (G5.12-13).
- **Zona horaria** fija.
- **Salidas:** `restore_mode: ALWAYS_OFF`, que igual es el default (G3.29).
- **Sensores:** `filter: timeout`. `sht4x`, `sht3xd` y `pzemac` **no publican NaN** cuando fallan y
  el master vería valores viejos (G3.27-28, G3.12).
- **Componente:** `cp_node` con la lista de salidas que respalda.

### 5.2 `cp_node`

- **Latido:** handler `POST /cp/hb` sobre `web_server_base`. Guarda `millis()` del último latido. `calef` va a NVS
  sólo si cambió, y vacío borra lo guardado. Un latido sin `calef` (el de un master anterior), con uno dañado o con el
  cuerpo ilegible no lo toca.
- **Estado:** `GET /cp/node` devuelve `mode`, `outputs` y `project` (el proyecto del firmware: el alta por IP nombra al
  equipo por su tipo). Un firmware anterior no trae `project`.
- **Grabador:** `add_on_state_callback` sobre cada salida listada (G5.9). Mientras el master está
  vivo, graba el tiempo prendido por **franja de 15 min** (96 por día) de los **últimos 2 días**.
  - No graba lo que él mismo repite en respaldo: usa un flag de origen. Tras un reinicio no graba hasta el primer
    latido: esas salidas apagadas no son historia.
  - Persiste **cada hora** en NVS propio, con clave versionada. El desgaste es despreciable (G5.18).
- **Respaldo:**
  - **Entra:** sin latido por **180 s** (de fábrica), con o sin hora.
  - **Qué hace:** en cada franja prende la salida por su fracción de la franja, al inicio de la
    franja. Usa el promedio de los 2 días anteriores; si no hay ninguno (desde el tercer día sin master), el
    último día grabado de esa franja, sin límite. Una franja vista a medias (menos del 95 %) no cuenta, y nunca pisa la
    última completa. Una salida nombrada en `calef` queda apagada siempre.
  - **Con hora estimada tras reiniciar:** las salidas listadas como luz y riego siguen el perfil. Si
    tampoco hay hora estimada, quedan apagadas. En ambos casos las salidas de CO₂ quedan cerradas y
    las de tipo `otra` repiten su fracción media de encendido.
  - **Potencia:** el grupo Lámparas queda fuera del perfil en ambas placas y no restaura su
    encendido al arrancar: arranca apagado. El dimmer del Potencia clásico participa del perfil como luz.
  - **Vuelve el latido:** sale del respaldo y el master reafirma lo suyo.
- **Alcance v1:** sólo salidas on/off. Dim, IR y números **no se repiten**: quedan en su último
  estado.

### 5.3 Recetas

| Receta | Componentes ESPHome |
|---|---|
| `recipes/master.yaml` | `cp_master`, `psram`, `web_server_base` |
| `Nodos/<Nodo>/<nodo>.yaml` | `cp_node` más lo propio de cada nodo (ver su README) |

**Potencia: tres placas.** La de referencia es un ESP32-WROOM-32 con un módulo de 8 relés y uno de 4
(`Nodos/Potencia/potencia.yaml`; canales en su README). La variante `potencia-s3.yaml` es para una Waveshare
ESP32-S3-ETH-8DI-8RO: relés de 10 A con NA/NC por un TCA9554 en 0x20 (I²C SDA 42, SCL 41), Ethernet W5500,
8 entradas aisladas en GPIO4-11 y RS485 en 17/18. Diferencias de la WROOM:
- sin expansor no hay arranque en caliente: un OTA o un reinicio sueltan los relés unos segundos. En las dos placas
  las lámparas se apagan a propósito en cada arranque (nunca restauran un ON) y vuelven escalonadas cuando el master
  las pide;
- la polaridad del módulo de relés es una substitution, y hay que probarla en banco antes de cablear.

`potencia-s3-6ch.yaml` es para la Waveshare ESP32-S3-Relay-6CH: 6 relés por GPIO directo, WiFi, y la puerta (GPIO4) y el dim (GPIO5) en su conector H1.

Numeración de la variante S3, la 8DI-8RO de `potencia-s3.yaml`. Todos los canales son `cp-salida`
y el rol lo asigna el master. Las lámparas de fábrica son CH1-CH4 en el devkit y CH1-CH2 en las Waveshare (CH3-CH4 se suman en «Lámparas»), con el relé en NA: sin energía, apagadas. Qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo; el «Puerto de la válvula CO2» admite cualquier canal.

- **Luces:** día y noche van por el `DIM` de los drivers; los de la instalación de referencia (MOSO) apagan con
  0,4-0,7 V. En la WROOM el nivel lo da un PWM sobre el mismo `DIM` con un NPN a colector abierto («Luces dim»;
  HARDWARE §2.1), que también hace el oscuro, con rampa ajustable en horario (60 s de fábrica) y de 5 s a mano.
  Una fuga de luz de noche la corta el master con la regla «Fuga de luz» sobre los canales de las lámparas; las dos reglas de fábrica
  («Fuga de luz» y «Lámparas antes del día») vienen pausadas (PUESTA-EN-MARCHA §3). Sin sus equipos confirmados esperan sin avisos; cada una entra al motor al existir
  sus salidas y, si usa uno, su sensor. Las reglas guardadas por el usuario mantienen la validación de referencias.
  En las Waveshare, «Luces dim» es el mismo PWM: por GPIO1 en la 8DI-8RO y por GPIO5 en la Relay-6CH.
- **Arranque:** `DIM` en oscuro, lámparas escalonadas con «Espera entre lámparas» (de fábrica 60 s; 2 s en la 8DI-8RO) y, si es de
  día, se abre el `DIM`.
- **Escalonado configurable:** el nodo expone «Escalonar lámparas» (sí/no, de fábrica sí) y «Espera entre
  lámparas» (0,5-120 s, de fábrica 60 s), guardados en flash: sobreviven a un reinicio. Rige en
  cada paso de apagadas a prendidas, no sólo en el arranque. Sin tildar, prenden todas juntas. En la web van en
  el Avanzado de la Potencia (Equipos).
- **Trampa (ESPHome 2026.11.3, `pca9554.cpp` `setup()`):** cada arranque pone el expansor como entrada con salida
  0, así que en la S3 un OTA o un reinicio cortan las lámparas. `components/pca9554_caliente` es una copia que, en
  arranque en caliente (CONFIG_REG ≠ 0xFF), adopta OUTPUT y CONFIG en vez de escribir 0. En frío el TCA9554
  arranca con la salida en 0xFF. Eso no conserva las lámparas: `cp_relay` precarga OFF en su setup y el arranque corre
  `lamparas.turn_off()`, en frío y en caliente; quedan apagadas y vuelven escalonadas cuando el master las pide.
- **CO₂:** el sensor y el buzzer van en el Clima; la válvula va en un relé de la Potencia. La Potencia sólo prende o apaga la válvula, con un
  tope de apertura en el nodo por si el master se cae con la válvula abierta.
- **RS485 de la S3 (GPIO17/18):** libre. Ahí irían un medidor PZEM-016 (la versión Modbus del PZEM-004T) y un
  módulo de salida 0-10 V por Modbus. Las 8 DI son entradas aisladas por opto (sólo sí/no): no sirven para UART
  ni para sacar tensión.

**Para elegir hardware:**

- **pH/EC:** `ufire_ise`/`ufire_ec` (I²C, calibración por acción), EZO (la calibración va por lambda, y la doc
  tiene métodos que no existen, G3.4) o analógico + `ads1115`.
- **Dim de drivers que entregan corriente por `DIM`:** los MOSO **entregan** 200-400 µA por driver (16 en
  paralelo, 3,2-6,4 mA), así que la salida que los maneja tiene que **absorber**. Piden alto 9,7-10,3 V (lo pone
  el propio driver), bajo ≤ 0,3 V y PWM de 300 Hz a 2 kHz. Alcanza con un NPN chico (BC337/2N2222) a colector
  abierto sobre `DIM` —`ledc` a 1 kHz, `inverted`, `min_power` ~0,12, `zero_means_zero`—: sin DAC, sin
  conversor y sin 12 V, absorbiendo mucho más que 6,4 mA con Vce(sat) < 0,1 V. `DIM−` comparte GND con el ESP32
  sólo si el dim del driver está aislado de la red (en los MOSO, 3750 Vac según su hoja). La hoja del GP8403
  sólo caracteriza *entregar* corriente: no sirve sin probarlo con 1,0 V sobre una lámpara y midiendo `DIM+`.
- **Calibración analógica:** `calibrate_linear` queda fija al compilar. Para calibrar desde la web,
  usar `number` + lambda (G3.11).

---

## 6. `cp_core` — el modelo

**Reglas de código:**

- C++17 sin headers de ESPHome, IDF ni Arduino.
- **Tipos de ancho fijo**: el host es x86_64 y el target Xtensa/RISC-V (G4.14).
- El mundo entra por interfaces: `Clock` (millis y epoch con validez), `DeviceIo`, `Store`,
  `DataLog`, `Notifier`.

| Módulo | Qué resuelve |
|---|---|
| `devices_*` | registro: id, driver, dirección, sala, rol, mapeo de entidades; estado «nuevo» o confirmado |
| `signal_*` | valor + timestamp + válido; vencido pasados N s sin dato (de fábrica 180 s). Lectura fuera de rango plausible = sin dato: CO₂ fuera de 20 a 10000 ppm (`kCo2MinPpm`, `kCo2MaxPpm` en `signal_table.h`) |
| `phase_*` | fases por sala con presets (`SISTEMA.md` §5.2) y edición; fase activa |
| `light_*` | modo horario (de la fase) o modo sensor (umbral con histéresis); eventos on/off; **próximo evento previsto**. En modo sensor se predice con el último ciclo observado + 24 h |
| `ctrl_*` | higrostato, termostato, VPD, CO₂. Variable T/HR/VPD/CO₂; **fuente**: sensor A, sensor B, promedio, mínimo, máximo o diferencia A−B (de fábrica promedio); objetivo día/noche por fase; banda; salidas por rol. CO₂: sólo con luces prendidas y nunca con el extractor corriendo |
| `vpd_*` | presión de vapor saturada (Magnus-Tetens); VPD del aire y de hoja. El offset de hoja es uno de la sala (`RoomSettings::leaf_offset_c`, de fábrica 0) y vale con luz (`Room::leaf_offset_now`) |
| `rules_*` | Cuando / Si / Hacer con el catálogo de `SISTEMA.md` §5.5; disparo por flanco; «sostenido N min»; offsets de luz ±; acciones con duración. Un disparador por sensor **fija su base en la primera evaluación** y no dispara sin un cruce real; reconfigurar conserva el estado de los disparadores cuya regla no cambió (mismo id y mismo Cuando). Sin esto, guardar la config vuelve a regar: el patrón de los 31 L |
| `irrigation_*` | «regar zona N por M min» = abrir válvula → prender bomba → M min → apagar bomba → cerrar válvula. La bomba sólo prende con una válvula abierta. Una zona por vez, con cola. Chequeo de flujo: sin flujo a los **15 s** de prender (de fábrica) → aviso; **sólo cuentan muestras posteriores al encendido de la bomba**. Un riego en curso termina su secuencia aunque se reconfigure; la cola descarta zonas que ya no existen |
| `arbiter_*` | una salida, un dueño a la vez. Precedencia de fábrica: manual > regla con duración activa > controlador > respaldo. **Reclamos por reclamante dentro de cada nivel** (`controlador:hr`, `regla:x`): en controlador gana prendido si alguno lo pide; en regla gana la más reciente, y al vencer vuelve la anterior. Una orden puntual con un dueño de mayor nivel se descarta y se registra como ignorada: no queda latente. Reconfigurar suelta todos los reclamos de controlador, y los controladores nuevos reclaman en el tick siguiente. **Luz en modo horario:** las salidas del rol `luz` las reclama el horario a nivel controlador, con causa `luz:horario`, así un reinicio a mitad de ciclo las vuelve a prender; en modo sensor el master no las manda. **Reafirmación:** si el estado observado difiere de la orden vigente por más de 5 s, se reenvía, como mucho una vez cada 30 s |
| `co2_guard` | bloqueos del gas: tope, subida con la válvula cerrada, sensor congelado y sensor errático; se sueltan solos. Lee la lectura cruda de la fuente de CO₂ y el estado mandado u observado de las salidas de gas. La sala corta en `gas_safe_` y en `command_allowed` toda orden de prender gas mientras bloquea |
| `alerts_*` | dispositivo sin señal (de fábrica 5 min), bomba sin flujo, y la acción «avisar» de las reglas; anti-repetición |
| `datalog_*` | formato de la línea CSV y del ring del gráfico corto |
| `profile_*` | grabador y repetidor de 48 h de `cp_node` (§5.2) |
| `sntp_*` | armar y parsear el paquete de 48 bytes |
| `proto_*` | parsers puros: eventos SSE de ESPHome, JSON de Shelly y Tasmota, armado de URLs con escape |

**JSON:** ArduinoJson **7.4.3**, la misma versión que fija ESPHome 2026.11.3 (`components/json/__init__.py:20-22`).
En target entra por `AUTO_LOAD: json`; en host, por el single header oficial (MIT) en `third_party/`,
sólo para tests y simulador. No se mantiene un parser propio.

**Banda:** con banda ≤ 0 el controlador no actúa (`BAD_BAND`). La config no llega ahí: al leerla, una banda menor al piso de la variable (`band_floor`, en `controller.h`) se sube al piso. Con banda 0, dos salidas opuestas prenden juntas y conmutan cada segundo.

**Sentido de cada salida:** lo pone la física, no la config (`role_effect` en `controller.cpp`, publicado en `GET /cp/api/limits` → `efectos`). HR: deshumidificador baja, humidificador sube. VPD: deshumidificador sube, humidificador baja. Temperatura: calefactor sube. CO2: válvula sube. El `direction` del JSON se ignora en esos casos y sólo cuenta donde depende de algo que el master no sabe: el aire en temperatura (es el modo: frío baja, calor sube), el extractor en T/HR/VPD (depende del aire de afuera) y un rol que el master no conoce. Un rol que no regula la variable (luz, ventilador, riego; el aire en HR/VPD; el extractor en CO2, que ahí es el corte fijo de la inyección) da 400.

**Sin dato válido:** un controlador cuya fuente está vencida **apaga sus salidas y
avisa**. Es una línea de código, no un módulo de failsafe, y evita inyectar CO₂ o prender el deshumidificador a
ciegas.

---

## 7. Qué se puede probar sin placas y qué no

| Se prueba | Cómo |
|---|---|
| lógica de `cp_core` | `bash tools/test.sh`: tests host con g++ o MinGW, `-std=c++17 -Wall -Wextra -Werror` |
| que las recetas validan | `bash tools/validar_recetas.sh` (`esphome config`, segundos por receta) |
| que componentes y recetas compilan | `tools/compile_all.ps1`, con ESPHome 2026.11.3 y, en Windows, `ESPHOME_ESP_IDF_PREFIX` corto (T18) |
| web + API + lógica de punta a punta | simulador (`sim/`): dispositivos falsos más el master compilado para la PC |

**No se prueba sin placa:**

- WiFi real y mDNS en el aire;
- SD física, SSE contra un nodo real, latido y respaldo en target;
- sensores, códigos IR, compatibilidad del 0-10 V, consumo de RAM en uso real.

Queda listado para el bring-up. **`platform: host` no corre en Windows** (G4.8): no intentarlo.

## 8. Upgrades (sólo ganchos; no se construyen en v1)

- **RTC:** `ds1307`/`pcf8563` oficiales, como fuente de hora en nodos y master.
- **Latch** de fuga o riego, **pánico** y **topes**: módulos opcionales de `cp_node`.
- **Home Assistant:** los nodos suman `api:`.
- **Asistente:** lee el CSV exportado y propone cambios por la API del master.
- **Un master para varias salas:** el modelo ya tiene `room` en todo.
- **Control remoto** por HA o VPN.

## 9. Trampas verificadas — leer antes de escribir código

| ID | Trampa | Ref |
|---|---|---|
| T1 | `request->url()` no existe en 2026.9: usar `url_to(buf)` | G1.2 |
| T2 | handlers HTTP en la tarea httpd: `defer()` al loop | G1.5 |
| T3 | server ESP32 sólo GET/POST; form >1024 B da 400; POST sin Content-Length da 411 | G1.4, G2.1 |
| T4 | `http_request` bloquea el loop: red en tarea propia | G1.17 |
| T5 | preferences: largo exacto y NVS recién a los 60 s → NVS propio | G1.6-7 |
| T6 | SD no oficial: incluir componentes IDF y `require_fatfs`/`require_vfs_dir` | G1.10-11 |
| T7 | Tasmota: mDNS apagado y `SetOption128` bloquea `/cm` en ≥15.5 | G2.17, G2.19 |
| T8 | nodo ESPHome con `api:` sin cliente se reinicia cada 15 min | G5.5 |
| T9 | SSE: 1 por nodo; LRU del httpd puede cortarla; reconectar | G2.5 |
| T10 | CORS: el browser no le pega a nodos; todo por el master | G2.8 |
| T11 | SNTP: IDF usa sólo el primer server salvo `CONFIG_LWIP_SNTP_MAX_SERVERS` | G5.13 |
| T12 | zona horaria: fijarla o toma la de la PC que compila; `on_time` se saltea saltos >900 s | G3.31-32 |
| T13 | sensores que fallan no publican NaN: `filter: timeout` | G3.12, G3.27-28 |
| T14 | CO₂: ASC/ABC apagado con CO₂ enriquecido | G3.23-25 |
| T15 | `climate_ir` restaura el modo guardado al arrancar **sin transmitirlo**: el estado publicado coincide con lo mandado y el aire real está apagado → el master reenvía al abrirse el stream (§4.4), no alcanza la reafirmación por diferencia. `transmit_raw` sin 38 kHz no anda | G3.16-17; `climate_ir.cpp:27-67` @2026.11.3 |
| T16 | `pulse_meter`: 2 flancos después del timeout | G3.1 |
| T17 | PSRAM sólo por caps; S3 octal toma GPIO26-37 | G1.20-21 |
| T18 | En Windows, `ESPHOME_ESP_IDF_PREFIX` a una ruta corta (p. ej. `C:\ESPHome\idf`) es **obligatorio** por dos causas: MAX_PATH (`LongPathsEnabled=0`) y las apps empaquetadas (MSIX) que redirigen `AppData\Local`. Sin prefijo, `idf-env.json` guarda la ruta redirigida, la búsqueda usa la sin redirigir, cae a `targets=all` y falla con "riscv32-esp-elf has no installed versions" | G4.7; medido |
| T24 | **`esphome compile` desde Git Bash/MSYS no compila y dice `Successfully compiled program.` con exit 0.** Con `MSYSTEM=MINGW64`, idf.py no construye y el resumen de RAM/flash sale del `esp_idf_size.json` del build anterior; en un build nuevo falta el `.bin`. `env -u MSYSTEM` no alcanza. Compilar desde PowerShell (`tools/compile_all.ps1`). Un compile sólo cuenta si además hay 0 líneas `MSys/Mingw` o `Firmware not found` y existe el `.bin` nuevo | medido (`esphome/espidf/toolchain.py:440-445` @2026.8.2; en 2026.11.3 ESPHome llama a cmake y ninja sin idf.py: sin volver a medir) |
| T26 | El SSE de ESPHome va con **chunked transfer**: cada evento sale envuelto en `%08x
…
` (`sse_chunk.cpp:38-62` @2026.11.3). `esp_http_client` lo des-chunkea al leer; quien lea el socket crudo tiene que des-chunkear antes | medido |
| T25 | `esphome clean` borra también `~/.platformio/.cache`, la cache **global** de descargas de PlatformIO que usan otros proyectos. Se re-descarga sola, pero no usarlo: para limpiar un build, borrar su carpeta `.esphome/build/<nombre>` | medido |
| T23 | ESPHome 2026.11.3 saca `esp_http_client` del build por defecto: `cp_master` llama `esp32.include_builtin_idf_component("esp_http_client")` en `to_code`, como `http_request` | `esp32/__init__.py:271` (2026.11.3) |
| T19 | componentes externos: sólo fuentes planos en la raíz; tests fuera de `components/` | G4.11 |
| T20 | doc de `ezo` con métodos inexistentes | G3.4 |
| T21 | reinicio por software conserva la hora; `on_time_sync` salta al boot sin red: no es señal de master vivo | G5.2 |
| T22 | `millis()` de 32 bits da la vuelta a los **49,7 días**, dentro de un ciclo de cultivo: toda resta de tiempos en `cp_core` tiene que tolerar el wrap | versión anterior del firmware |

## 10. Lecciones que siguen valiendo

De la versión anterior del firmware, que no usaba ESPHome:

- **WiFi para ESP32:** WPA2-AES (no WPA3), modo mixto n/ax (nunca ax-only), canal fijo 1/6/11, 20 MHz y band
  steering apagado. Es del stack WiFi del chip y vale igual con ESPHome.
- **Sobrecorriente:** la corta la térmica física, nunca un ESP32 (`SISTEMA.md` §8).
- **Test de alta:** el camino «recién grabado, sin confirmar» lleva su propio test. Antes ningún test arrancaba
  sin identidad, y eso escondió dos bugs de arranque.
- **Descubrimiento con límite de tasa:** un loop de anuncio sin límite llegó a hacer 3,5 M publicaciones en 12 s.
- **Datos:** filas en orden de **medición**, no de llegada; el id de un dispositivo va **sin la sala**, así
  mudarlo no le fractura la historia.

**Datos de una instalación real, útiles para valores de fábrica y recetas:**
- sala de 42.100 L;
- lámparas de 960 W, driver MOSO X6E-240M343, que apaga de verdad con dim a 0,4-0,7 V;
- el deshumidificador sube el VPD (~80 % del efecto es su propio calor);
- un sensor de riego roto pidiendo agua son 31 L en 12 eventos.

**Idea, no base:** T y HR congeladas **juntas** = sensor trabado. Si se implementa, es un caso más de «fuente
vencida» en `signal_*`, no un módulo aparte.

## 11. Notas de la API

El contrato completo está en [API.md](API.md).

### Estado: plazos, riego y almacenamiento

`/cp/api/state` publica los plazos manuales monotónicos del árbitro (`manual_remaining_s`),
su proyección epoch cuando hay hora (`manual_until_s`) y de dónde vino (`manual_by`, hoy
`"web"`). Publica la etapa de Irrigation, tiempo restante de etapa (`null` en esperas
sin plazo), presupuesto de riego actual más FIFO y cola con zona/minutos efectivos.
`storage.kind/ok/last_error` usa DataLog: FileLog distingue disco/sin destino y si hay
filas sin guardar; en ESP32 se deriva de `sd_log.ready()` con motivo genérico si no está disponible.
No modifica decisiones ni secuencias de control. Contrato completo y unidades en
[API.md](API.md).

`/history` identifica las acciones como `source:command`, `observed:null`; por rango las
tuplas agregan esos dos campos después de los cuatro existentes. Los eventos tienen
`source:event`, también con observación desconocida. No reconstruye continuidad física
de órdenes enviadas ni completa el pasado con la observación actual. El consumidor debe
mostrar esos tramos como desconocidos; los flancos contados siguen siendo de órdenes.

### Datos extra

`GET /cp/api/data?key=<sensor>` conserva `samples` y sus dos primeras posiciones
`[epoch, media]`; agrega `[min, max, n]`, quedando `[epoch, media, min, max, n]`.
Para sensores recibidos, el epoch ubica el inicio del minuto cerrado y `n` cuenta
recepciones finitas, incluso si repiten valor. No se rellenan minutos sin recepciones.
Las derivadas internas conservan el formato existente de snapshot con `n=0`,
`min=max=value` y epoch del snapshot; la web las identifica y no dibuja una banda de
recepciones. Para registros viejos sin estadísticas, las tres posiciones nuevas son
`null`. El ring conserva hasta 360 minutos
con datos por clave; la web filtra la ventana de las últimas 6 h.

En `/state`, los controles con fuente `average`, `min` o `max` conservan
`members.used/expected` y agregan `members.included/excluded`: puntos configurados
con/sin lectura válida de la variable, según el mismo `source_members` del control.
VPD requiere el par T/HR válido. No se reconstruye la pertenencia desde el valor agregado.
Cada control agrega `takes`: por rol suyo, las salidas que toma (`Room::outputs_taken`, con el mismo `takes_output_`
que reclama cada paso: su `keys` y sin el aire del módulo). La web no lo reconstruye desde roles y salidas.
Los sensores agregan `derived`: la misma distinción `received_sensor` que usa el log
para separar recepciones de snapshots internos. La dispersión excluye derivadas y
lecturas vencidas; no mezcla un promedio virtual con los sensores que lo alimentan.

`GET /cp/api/history?hours=6&observed=1` agrega los registros `state` ya existentes
en CSV como `[epoch, salida, on|off, cause, "observed", bool]`, deduplicados contra
las últimas 256 observaciones en RAM. Las órdenes mantienen `source:command` y
`observed:null`. Sin `observed=1`, la respuesta del historial conserva su comportamiento.
Son flancos informados por el equipo, no pruebas de efecto físico ni intervalos continuos.

Extra datos usa `cp-extra-datos` en localStorage (`1` prendida, resto apagada).
Si falla la lectura o escritura, la vista queda apagada. Sólo con la preferencia prendida
aparece en el menú y los valores de Estado enlazan a `#datos?sensor=<clave codificada>`.
La exportación diaria de CSV vive siempre en Ajustes → Historial.
