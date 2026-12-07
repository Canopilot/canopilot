**Español** · [English](verificacion-esphome-2026-09-13.en.md)

# Verificación de supuestos técnicos — 2026-09-13

> Contra fuente primaria (código ESPHome 2026.8.2 / dev, docs oficiales, Shelly, Tasmota, ESP-IDF 5.5.x, una PC con Windows). Leer por grupo (G1 extender ESPHome · G2 APIs de dispositivos · G3 componentes de recetas · G4 build en Windows · G5 respaldo del nodo). `ARQUITECTURA.md` §9 resume las trampas.


## G1-extender-esphome
1. [confirmed] (1) Un external component en ESP32 puede registrar rutas HTTP propias sobre web_server_base con add_handler(AsyncWebHandler*), igual en esp-idf y en arduino
   NOTE: Heredar AsyncWebHandler y hacer override de canHandle()/handleRequest(). En Python cv.use_id(web_server_base.WebServerBase); en setup base->init() + add_handler() (add_handler_without_auth saltea la auth). Gana el primer canHandle()==true y web_server se queda con '/': usar prefijo propio (/cp/...).
   SRC: esphome tag 2026.8.2 (2026-08-31): components/web_server_base/web_server_base.h:120-138,158-166; web_server_base.cpp:8-22; web_server_base/__init__.py:15-20; ca
2. [confirmed] En ESP32 los dos frameworks usan el mismo servidor (web_server_idf sobre esp_http_server, con API estilo AsyncWebServer); ESPAsyncWebServer ya no se usa en ESP32
   NOTE: Los strings son std::string. request->url() quedó deprecado en 2026.3.0 y se eliminó en 2026.9.0: usar char buf[AsyncWebServerRequest::URL_BUF_SIZE]; StringRef u = req->url_to(buf). El código de terceros que llama a url() se rompe desde 2026.9.
   SRC: esphome 2026.8.2: web_server_base/web_server_base.h:8-19; web_server_base/__init__.py:15-20,56-59; web_server_idf/web_server_idf.h:116-125 (url() deprecado). be
3. [confirmed] Se puede servir HTML/JS comprimido embebido en flash con beginResponse(code,type,const uint8_t*,size) + Content-Encoding gzip
   NOTE: Patrón oficial: en to_code, gzip.compress + cg.add_global('constexpr uint8_t X[N] PROGMEM={...}'); en C++, req->beginResponse(200,'text/html',X,N) + addHeader('Content-Encoding','gzip'), que se envía desde flash sin copia. Ojo: AsyncResponseStream junta todo en un std::string en RAM.
   SRC: esphome 2026.8.2: captive_portal/captive_portal.cpp:125,130 + captive_index.h:8-9; web_server_idf/web_server_idf.h:79-108,161; web_server/__init__.py:354-366 (a
4. [confirmed] El server ESP32 sólo enruta GET/POST/OPTIONS y limita el body form-urlencoded; los bodies JSON grandes entran por handleBody en trozos
   NOTE: No hay PUT/DELETE/PATCH, así que la API REST va con POST. Un POST sin Content-Length da 411. Un form-urlencoded de más de 1024 B da 400. Con otro Content-Type (application/json) el body llega por handleBody(data,len,index,total) en trozos de 1460 B y después se llama a handleRequest.
   SRC: esphome 2026.8.2: web_server_idf/web_server_idf.cpp:58,137-178,181-234,258-301; web_server_idf/__init__.py:14 (CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024)
5. [confirmed] Los handlers HTTP corren en la tarea de esp_http_server, no en el main loop de ESPHome
   NOTE: Tocar desde handleRequest/handleBody el estado del motor de reglas, las preferencias/NVS o la SD es cross-thread: usar this->defer(lambda) o un mutex. El stack de httpd es el default de IDF + 256 B: no parsear JSON grande en el stack.
   SRC: esphome 2026.8.2: captive_portal/captive_portal.cpp:69-70 ('Defer save to main loop thread to avoid NVS operations from HTTP thread'); web_server_idf/web_server
6. [confirmed] (2) global_preferences->make_preference en ESP32 guarda un blob NVS y tiene save/load raw con largo en runtime
   NOTE: auto p=global_preferences->make_preference(len,fnv1_hash("cp_rules")); p.save(buf,len); p.load(buf,len). Namespace NVS 'esphome', la clave es el hash uint32 como texto. load() falla si el largo guardado != len: guardar el tamaño en otra pref o usar un tamaño fijo.
   SRC: esphome 2026.8.2: core/preference_backend.h:57-78,118-128; components/esp32/preferences.cpp:92-129,131-148,150-189; core/helpers.h:804-805 (fnv1_hash)
7. [confirmed] Las preferencias se bufferean en RAM y recién se escriben a NVS en sync() (cada 60 s por defecto)
   NOTE: save() sólo copia a un vector en heap (s_pending_save, sin mutex). NVS se escribe en sync(), por defecto cada 60 s (flash_write_interval). Después de guardar reglas llamar global_preferences->sync() desde el main loop; si no, un corte de luz en esa ventana pierde el cambio.
   SRC: esphome 2026.8.2: components/esp32/preferences.cpp:17-22,72-90,219-269; components/preferences/__init__.py:18,33-36
8. [partial] Tamaño máximo práctico de un blob de reglas en NVS
   NOTE: Techo teórico ≈433 KB con esp-idf (nvs 0x70000) y ≈370 KB con arduino (nvs 0x60000). El práctico NO está medido: la partición se comparte con WiFi y las demás prefs, y la doc avisa que NVS rinde con valores chicos y recomienda FAT para blobs grandes. Decenas de KB es razonable.
   SRC: Doc ESP-IDF v5.5 NVS https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/storage/nvs_flash.html ('Blob values are limited to 508,000 bytes o
9. [confirmed] El componente puede usar NVS de esp-idf directo, con su propio namespace
   NOTE: ESPHome ya corre nvs_flash_init() antes de setup. nvs_open("canopilot",NVS_READWRITE,&h); nvs_get_blob(h,k,NULL,&len) devuelve el tamaño; después nvs_set_blob + nvs_commit. No hay buffer en RAM ni largo fijo. El reset de preferences borra toda la partición. No lo compilé.
   SRC: esphome 2026.8.2: components/esp32/preferences.cpp:8,131-148,292-306; components/esp32/__init__.py:210-239 (nvs_flash no figura en DEFAULT_EXCLUDED_IDF_COMPONEN
10. [confirmed] (3) ESPHome no tiene componente oficial de SD card
   NOTE: No existe ni en 2026.8.2 ni en dev; sólo el hook esp32.require_fatfs() pensado para SD externas. De terceros: n-serrette/esphome_sd_card (sd_mmc_card, sólo host SDMMC, ESP32/S3, commit 889073e del 2026-03-12). Su sd_file_server usa request->url(), que se eliminó en 2026.9.
   SRC: esphome tag 2026.8.2 y dev 533002c (2026-09-13): git ls-tree esphome/components sin sd_card/sdmmc/fatfs; esp32/__init__.py:229 (2026.8.2) 'fatfs # ...ESPHome do
11. [partial] Un external component puede montar una SD con sdspi/sdmmc + FATFS de esp-idf dentro de un build ESPHome
   NOTE: En to_code: include_builtin_idf_component('fatfs') (+wear_levelling, sdmmc y esp_driver_sdspi, que 2026.9 excluye), require_fatfs() y require_vfs_dir() (opendir/mkdir vienen apagados). En C++: esp_vfs_fat_sdspi_mount. Hay evidencia en el código y en un tercero, pero no lo compilé.
   SRC: esphome 2026.8.2 esp32/__init__.py:210-239,728-736,1685-1691,1764-1770,2290-2310; beta 2026.9.0b3 esp32/__init__.py:242-243,259,269; ESP-IDF v5.5.5 components/f
12. [confirmed] Con framework arduino, las libs SD de arduino-esp32 están deshabilitadas por defecto y cg.add_library las habilita junto con fatfs
   NOTE: SD/SD_MMC/FS están en ARDUINO_DISABLED_LIBRARIES; cg.add_library('SD', None) las activa y vuelve a incluir fatfs. arduino-esp32 3.3.11 corre sobre IDF 5.5.5, así que el camino IDF (esp_vfs_fat_*) sirve para los dos frameworks con el mismo código.
   SRC: esphome 2026.8.2 esp32/__init__.py:318-319,357-388,738-755,824-828
13. [confirmed] (4) La API de query de espressif/mdns está disponible y enlazada en los builds ESP32 de ESPHome, así que se pueden descubrir _esphomelib._tcp/_shelly._tcp
   NOTE: ESPHome corre mdns_init() (AFTER_CONNECTION). mdns_query_ptr bloquea el loop; mejor mdns_query_async_new(NULL,"_shelly","_tcp",MDNS_TYPE_PTR,3000,20,NULL) y en loop() mdns_query_async_get_results(s,0,&r,&n), después results_free + async_delete. Poner DEPENDENCIES=['mdns']. No compilado.
   SRC: esphome 2026.8.2: network/__init__.py:21 (AUTO_LOAD mdns); mdns/__init__.py:188-190,211-212 (espressif/mdns 1.11.3); mdns/mdns_esp32.cpp:4,19; mdns_component.h:
14. [confirmed] Qué publica cada tipo de dispositivo por mDNS
   NOTE: ESPHome publica _esphomelib._tcp sólo si tiene api:; si no, _http._tcp. Shelly Gen2+ publica _shelly._tcp (TXT gen=2/3); Gen1 sólo _http._tcp. Tasmota trae mDNS apagado por defecto (SetOption55=0), así que el descubrimiento no lo ve: hace falta alta manual por IP.
   SRC: esphome 2026.8.2 mdns/mdns_component.cpp:85-94,227-244 y mdns_component.h:25-26; Shelly https://shelly-api-docs.shelly.cloud/gen2/General/mDNS/ (leído 2026-09-1
15. [confirmed] (5) En ESP32 http_request soporta POST y HTTPS con los dos frameworks, y sirve para Telegram
   NOTE: En ESP32 (idf y arduino) es HttpRequestIDF sobre esp_http_client: GET/POST/PUT/DELETE/PATCH y HTTPS con el bundle CMN. verify_ssl (default true) es global, no por request. La cadena de api.telegram.org termina en Go Daddy Root CA G2, que está en el CMN (medido hoy; la CA puede cambiar).
   SRC: esphome 2026.8.2 http_request/__init__.py:125-132,150,202-236,399-414; http_request_idf.cpp:61-95; ESP-IDF v5.5.5 components/mbedtls/esp_crt_bundle/cmn_crt_auth
16. [confirmed] http_request se puede llamar desde el C++ del componente
   NOTE: cv.use_id(HttpRequestComponent); auto c=http_->post(url,body,std::vector<Header>{{"Content-Type","application/json"}}); if(c){c->status_code; http_read_fully(c.get(),buf,n,chunk,to); c->end();}. Hace falta http_request: en el YAML. Pasar headers como std::list está deprecado (se elimina en 2027.1.0).
   SRC: esphome 2026.8.2 http_request/http_request.h:20-23,211-246,286-311,321-356,382-440
17. [confirmed] Trampa: http_request bloquea el main loop durante DNS+TCP+TLS
   NOTE: perform() es síncrono: esp_http_client_open hace DNS+TCP+TLS y cada fase puede tardar 'timeout' (default 4.5 s). ESPHome estira el watchdog a 3×timeout+1 s. Una alerta puede frenar reglas y fases varios segundos: encolar y mandar desde una tarea FreeRTOS propia con esp_http_client.
   SRC: esphome 2026.8.2 http_request/http_request.h:120-135; http_request_idf.cpp:105-131; http_request/__init__.py:97-122,144-146
18. [confirmed] El pool de sockets lwIP se dimensiona según lo que declaran los componentes, y http_request no declara nada
   NOTE: Un master que sondea muchos nodos y además sirve web y manda a Telegram debería llamar socket.consume_sockets(n,'canopilot')(config) en la validación, o fijar CONFIG_LWIP_MAX_SOCKETS en sdkconfig_options. Si no, puede quedarse sin sockets bajo carga.
   SRC: esphome 2026.8.2 esp32/__init__.py:2055-2118 (CONFIG_LWIP_MAX_SOCKETS=max(10, suma)); web_server_base/__init__.py:29-38; captive_portal/__init__.py:79-89; http_
19. [confirmed] (6) ESPHome soporta PSRAM en ESP32-S3 con el componente psram
   NOTE: En S3 el mode es obligatorio (quad|octal; si es el equivocado falla en runtime). speed 40/80/120MHZ: 120 exige cpu 240MHZ y octal a 120 es experimental. ignore_not_found vale true por defecto, así que arranca sin PSRAM sin avisar. En arduino agrega BOARD_HAS_PSRAM y qio_opi.
   SRC: esphome 2026.8.2 psram/__init__.py:58-79,132-156,159-203,223-260
20. [confirmed] La PSRAM entra sólo al allocator por capabilities: malloc/new siguen usando RAM interna
   NOTE: ESPHome activa SPIRAM_USE_CAPS_ALLOC. Para buffers grandes usar heap_caps_malloc(n,MALLOC_CAP_SPIRAM) o RAMAllocator<uint8_t>(RAMAllocator<uint8_t>::ALLOC_EXTERNAL). El S3 mapea hasta 32 MB. Mientras se escribe flash (NVS/OTA) la PSRAM no es accesible.
   SRC: esphome 2026.8.2 psram/__init__.py:234 y core/helpers.h:2103-2140 (RAMAllocator); ESP-IDF v5.5.5 components/esp_psram/Kconfig.spiram.common:73-86; https://docs.
21. [confirmed] En ESP32-S3 con PSRAM octal hay GPIOs que quedan tomados
   NOTE: GPIO26–32 van a flash/PSRAM. Con PSRAM o flash octal (módulos R8, por ejemplo N16R8) también se ocupan GPIO33–37. No usarlos para relés, sensores ni la SD SPI del master.
   SRC: Doc ESP-IDF v5.5 ESP32-S3 GPIO https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/gpio.html
22. [confirmed] Versiones de las fuentes y cambios que vienen
   NOTE: Las líneas citadas son de 2026.8.2 salvo que diga otra cosa; esa versión usa ESP-IDF 5.5.5 y arduino-esp32 3.3.11. 2026.9.0b3 elimina url(), excluye sdmmc/sdspi por defecto y sube espressif/mdns a 1.12.0. Fijar la versión de ESPHome del build y volver a verificar al actualizar.
   SRC: esphome tag 2026.8.2 esp32/__init__.py:824-828,879-883; git ls-remote 2026-09-13: release=8b5c06a (2026.8.2), beta=2026.9.0b3, dev=2026.10.0-dev (533002c)
SURPRISES:
- En ESP32 ESPHome ya no usa ESPAsyncWebServer ni en arduino: los dos frameworks van por web_server_idf (esp_http_server con API AsyncWebServer). Un solo código C++ sirve para ambos.
- El server ESP32 sólo enruta GET/POST/OPTIONS (no hay PUT/DELETE) y corta un POST form-urlencoded de más de 1024 B; los bodies grandes tienen que ir como application/json por handleBody.
- Los handlers HTTP corren en la tarea httpd, no en loop(): tocar reglas/NVS/SD desde ahí sin defer() es una race.
- ESPHome saca por defecto del build fatfs, wear_levelling y el soporte de directorios VFS, y desde 2026.9 también sdmmc/esp_driver_sdspi. Una SD necesita include_builtin_idf_component + require_fatfs() + require_vfs_dir().
- request->url() se eliminó en 2026.9.0: el sd_file_server de n-serrette (el componente SD de terceros más usado) lo sigue llamando.
- http_request es síncrono en el main loop (DNS+TCP+TLS, watchdog estirado a 3×4.5 s+1 s): cada alerta a Telegram puede congelar el motor de reglas si no se manda desde una tarea aparte.
- ESPPreferenceObject::load exige que el largo coincida exacto y save() sólo encola en RAM hasta el sync de cada 60 s: un blob de reglas de largo variable necesita header de tamaño o NVS directo, más sync() explícito.
- Tasmota trae mDNS apagado por defecto (SetOption55=0) y Shelly Gen1 no publica _shelly._tcp: el descubrimiento por mDNS no alcanza para 'cualquier Shelly/Tasmota'.
- La PSRAM con ESPHome va en modo CAPS_ALLOC: new/std::vector no la usan si no se pide explícito, y en S3 octal además se pierden GPIO33-37.
- http_request no declara sockets al calcular CONFIG_LWIP_MAX_SOCKETS (mínimo 10): un master que habla con muchos equipos tiene que declararlos él mismo.
- Stable 2026.8.2, beta 2026.9.0b3 y dev ya difieren en exclusiones IDF y en la versión de mdns: conviene fijar la versión de ESPHome del build.

## G2-apis-dispositivos
1. [confirmed] ESPHome web_server REST: switch se controla con /switch/<id>/turn_on|turn_off|toggle y GET /switch/<id> devuelve el estado
   NOTE: <id> = NOMBRE de la entidad tal cual el YAML (case-sensitive, espacios como %20), no object_id. Las acciones son sólo POST: un GET /switch/X/turn_on se interpreta como device/entity y falla. POST sin header Content-Length → 411. Responde 200 vacío y la acción corre diferida (defer).
   SRC: github.com/esphome/esphome tag 2026.8.2 (igual en dev 533002c, 2026-09-13): esphome/components/web_server/web_server.cpp:62-147 (match_url), :736-768 (handle_sw
2. [confirmed] ESPHome web_server: number se setea con /number/<id>/set?value=
   NOTE: POST /number/<Nombre>/set?value=24. Params en query string o form-urlencoded; un body application/json no se parsea para REST. GET /number/<Nombre> da value (decimales según step) y state con unidad; ?detail=all agrega min_value/max_value/step.
   SRC: esphome 2026.8.2 web_server.cpp:1126-1151 (parse_num_param_ 'value'); web_server_idf.cpp:203-208,258-300; web-api/index.mdx:353-372
3. [confirmed] ESPHome web_server: light turn_on acepta brightness
   NOTE: POST /light/<Nombre>/turn_on?brightness=0..255&transition=2 (brightness se divide por 255; transition en SEGUNDOS, x1000 interno). También r,g,b,white_value,color_temp,flash,effect. turn_off sólo acepta transition.
   SRC: esphome 2026.8.2 web_server.cpp:956-1004; web-api/index.mdx:224-240
4. [confirmed] ESPHome web_server expone stream SSE en /events con eventos ping/state/log y vuelca todos los estados al conectar
   NOTE: Evento siempre 'state' (volcado inicial y cambios): sirve de resync. ping cada 10 s → declarar nodo muerto tras ~25-30 s sin datos. Bajo backpressure deduplica por entidad y manda el último valor; durante el volcado inicial descarta cambios. No usarlo para contar pulsos.
   SRC: esphome 2026.8.2 web_server.cpp:388-395 (ping cada 10000 ms, retry 30000); web_server_idf.cpp:819-841 (config+iterator al conectar), :855-865 y :1080-1111 (dedu
5. [partial] Cantidad de clientes SSE simultáneos que aguanta un nodo ESPHome
   NOTE: Derivado de código, no medido. ESPHome no pone tope propio; el techo es 7 sockets httpd (ESP32) compartidos con REST. Con lru_purge la 8ª conexión cierra la menos usada, típicamente un SSE ocioso. Diseñar 1 SSE (el master) por nodo y no abrir además la web del nodo.
   SRC: esphome 2026.8.2 web_server_idf.cpp:143-151 (HTTPD_DEFAULT_CONFIG sin tocar max_open_sockets, lru_purge_enable=true), web_server_idf.h:357 (vector sin tope); we
6. [confirmed] ESPHome web_server tiene auth opcional (basic auth)
   NOTE: Sin auth: API abierta. auth:{username,password,type}. type fijo en compile: basic (default hoy, con warning) o digest (desde 2026.7.0, MD5 qop=auth, nonce sin estado). El default pasa a digest en 2027.1.0: fijar type explícito o el master deja de autenticar.
   SRC: esphome 2026.8.2 web_server/__init__.py:93-104,264-279,406-416; web_server_base.cpp:7-14 (/events también pasa por AuthMiddleware); web_server_idf.cpp:447-460 (
7. [confirmed] Cambio de formato de ids en ESPHome 2026.x
   NOTE: 2026.1.0: URLs por nombre. 2026.1.3-2026.7.x: JSON trae name_id='domain/nombre' e id legado 'domain-object_id'. 2026.7.0: URL con object_id da 404. 2026.8.0: id='sensor/Nombre' (o domain/device/nombre), sin name_id. Regla: id con '/' = nuevo.
   SRC: esphome-docs web-api/index.mdx:47-57; changelog 2026.1.0.mdx:83 (esphome#12627), 2026.7.0.mdx:92 (esphome#17113), 2026.8.0.mdx:125 (esphome#17586)
8. [confirmed] ESPHome 2026.7.0 rechaza con 403 requests de browser cross-origin salvo allowed_origins
   NOTE: Si la web del master hace fetch/EventSource desde el browser directo a un nodo, el nodo responde 403 salvo allowed_origins: ['http://master.local']. El master como cliente C++ (sin header Origin) no se ve afectado. Proxiar por el master evita el problema.
   SRC: esphome 2026.8.2 web_server.cpp:467-492, 2491-2495; esphome-docs components/web_server.mdx:177-203; changelog 2026.7.0 (esphome#17530, breaking)
9. [confirmed] Nodos ESPHome con web_server se anuncian por mDNS
   NOTE: Con web_server anuncia _http._tcp puerto 80; con api además _esphomelib._tcp (TXT version, mac, config_hash, board, friendly_name). Sin api, version/mac/config_hash van en la TXT de _http. Sirve para autodescubrir nodos propios.
   SRC: esphome dev 533002c (2026-09-13) esphome/components/mdns/mdns_component.cpp:85-110, 226-240
10. [confirmed] El cliente esp_http_client de IDF manda Content-Length en POST vacío (compatible con el 411 de ESPHome)
   NOTE: POST con write_len=0 agrega 'Content-Length: 0' (length_required para métodos != GET/HEAD/DELETE). Un cliente propio sobre socket crudo debe mandarlo a mano o recibe 411.
   SRC: espressif/esp-idf v5.5.5 components/esp_http_client/esp_http_client.c:1661-1672; ESPHome recomienda IDF 5.5.5 en esp32/__init__.py:973-976 (dev 533002c)
11. [confirmed] Shelly Gen2/Gen3: RPC local por HTTP con Switch.Set
   NOTE: GET /rpc/Switch.Set?id=0&on=true → {"was_on":bool}; toggle_after opcional. También POST /rpc/Switch.Set con JSON o POST /rpc frame completo. HTTP sin keepalive y sin notificaciones; máx 6 canales RPC no persistentes. El doc escribe 'id=0,on=true': usar &.
   SRC: shelly-api-docs.shelly.cloud/gen2/General/RPCChannels y /gen2/ComponentsAndServices/Switch (docs 'Version 1.0', bajadas 2026-09-13)
12. [confirmed] Shelly Switch.GetStatus devuelve apower y aenergy
   NOTE: GET /rpc/Switch.GetStatus?id=0: output, apower (W), voltage (V), current (A), pf, freq, aenergy{total Wh, by_minute[3] mWh, minute_ts}, ret_aenergy. Campos 'shown if applicable' (sólo modelos PM). by_minute sólo si el reloj está sincronizado.
   SRC: shelly-api-docs gen2/ComponentsAndServices/Switch, sección Status y ejemplo GetStatus (Version 1.0, 2026-09-13)
13. [partial] Shelly Gen2+: auth deshabilitada por defecto
   NOTE: La doc no dice textual 'off de fábrica': dice que se habilita con Shelly.SetAuth (user admin, realm=id, ha1=SHA256; null deshabilita). Chequear auth_en en GET /shelly (siempre sin auth). Es digest SHA-256, no MD5; esp_http_client IDF 5.5.5 soporta SHA-256.
   SRC: shelly-api-docs gen2/General/Authentication (Version 1.0) y gen2/ComponentsAndServices/Shelly (Shelly.SetAuth, auth_en), 2026-09-13; esp-idf v5.5.5 esp_http_cli
14. [confirmed] Shelly Gen2/Gen3 se anuncia por mDNS
   NOTE: Anuncia _http._tcp (puerto 80, también Gen1) y _shelly._tcp (sólo Gen2+), con TXT gen=2 o gen=3. Descubrir por _shelly._tcp y confirmar con GET /shelly (modelo, gen, auth_en).
   SRC: shelly-api-docs gen2/General/mDNS (Version 1.0, 2026-09-13); home-assistant/core dev homeassistant/components/shelly/manifest.json (zeroconf)
15. [partial] Shelly Gen2/Gen3 funciona sin cloud
   NOTE: RPC HTTP/WS va directo a la IP y Cloud es un componente apagable (Cloud.SetConfig enable:false); HA lo integra local_push. No hay frase explícita 'todo funciona offline'. Trampa: desde fw 1.7.5, AP abierto y BLE sólo 15 min tras boot si nunca obtuvo IP.
   SRC: shelly-api-docs gen2/General/RPCChannels, gen2/ComponentsAndServices/Cloud (enable), gen2/ComponentsAndServices/Sys 'Secure provisioning (since 1.7.5)'; HA core
16. [confirmed] Tasmota: HTTP /cm?cmnd=Power%20On ejecuta comandos
   NOTE: Responde JSON armado desde el log del comando ({"POWER":"ON"}; Power1..N en multi-relé). Con WebPassword: header Basic o ?user=admin&password=…; si falla, 401 JSON. Espacios %20, ';' %3B. Ver claim SetOption128: puede rechazarse antes de auth.
   SRC: arendst/Tasmota v15.6.0 tasmota/tasmota_xdrv_driver/xdrv_01_9_webserver.ino:3892-3950 (HandleHttpCommand), :767-773 (WebAuthenticate); tasmota-docs docs/Command
17. [confirmed] Tasmota >=15.5.0 bloquea la HTTP API por defecto (SetOption128)
   NOTE: Config nueva: sin Referer del propio host/IP, /cm se rechaza (log 'Referer denied. Use SO128 1') aun con password. Onboarding: SetOption128 1. Equipos actualizados conservan su flag (no hay migración). Commands.md todavía dice default 1: desactualizado.
   SRC: Tasmota CHANGELOG.md:123 ([15.4.0.2] 20260603; release 15.5.0 20260621); v15.6.0 settings.ino:1130-1132 vs v15.3.0 settings.ino:1128-1131; dev xdrv_01_9_webserv
18. [confirmed] Tasmota Status 8/10 devuelve los sensores
   NOTE: /cm?cmnd=Status%2010 → {"StatusSNS":{…}}; Status 8 es alias legado del mismo bloque (MqttShowSensor). Relés: Status 11 (StatusSTS) o Power. Claves internas dependen del driver: no hardcodear. Status 9 sólo con driver de energía.
   SRC: Tasmota dev 15.6.0.1 (85d3e55, 2026-09-12) tasmota_support/support_command.ino:1163-1175; v15.6.0 include/i18n.h:282,292; tasmota-docs Commands.md:203
19. [refuted] Tasmota trae mDNS activo en builds por defecto
   NOTE: SetOption55=0 en todos los builds; en tasmota.bin (ESP8266) ni se compila. tasmota32 lo compila pero requiere 'SetOption55 1'; entonces anuncia _http._tcp con TXT devicetype=tasmota. Plan B: alta manual por IP o sondeo HTTP.
   SRC: Tasmota v15.6.0 my_user_config.h:256 (MDNS_ENABLED false), :537-538 (//#define USE_DISCOVERY); dev tasmota_configurations_ESP32.h:573-579, 819-821 (tasmota32 co
20. [confirmed] ESPHome permite que un nodo empuje estados a una URL con http_request en on_value
   NOTE: Funciona (http_request.post con json: dentro de on_value), pero corre en el main loop: timeout 4.5 s por operación (DNS/connect/read). Con el master caído cada push congela el nodo y afecta al respaldo 48 h. Usar throttle/heartbeat, IP fija y timeout corto.
   SRC: esphome dev 533002c: components/http_request/__init__.py:147 (timeout 4.5s), :264-336 (acciones post/send, json/body, synchronous); http_request.h:485-560; esph
21. [confirmed] ESPHome tiene push nativo nodo→ESPHome sin HTTP (udp + packet_transport)
   NOTE: Emite cambios de sensor/binary_sensor (no switch/number) desde el loop y reenvía todo cada 15 s; paquetes ≤508 B por UDP, encryption opcional; el otro ESPHome los consume como providers. No bloquea ni tiene ACK: sirve para telemetría, no para comandos.
   SRC: esphome dev 533002c: components/packet_transport/__init__.py:103 (update_interval 15s), :106-115; packet_transport.cpp:225-236, 331-334, 598-599; udp/udp_compon
SURPRISES:
- ESPHome 2026.7.0 metió tres breaking changes juntos en web_server (fin de URLs por object_id, chequeo CORS/Origin con 403, enable_private_network_access pasa a false) y 2026.8.0 cambió el 'id' del JSON/SSE. Conviene fijar la versión de ESPHome de nodos y master, y testear contra 2026.8.2 (último estable; 2026.9.0b3 en beta).
- Tasmota invirtió SetOption128 en 15.4.0.2 (release 15.5.0, 2026-06-21): con config de fábrica la HTTP API rechaza clientes sin Referer del propio host, incluso con password. La doc oficial Commands.md sigue diciendo default 1. Un equipo actualizado se porta distinto que uno recién flasheado.
- El chequeo de Referer de Tasmota sólo compara si el Referer empieza con http://<hostname o IP del equipo>. Un cliente que manda ese header lo pasa, así que no protege nada frente a un cliente no-browser. Lo correcto es SO128 1 más WebPassword, no falsificar el Referer.
- En ESP32 el httpd de ESPHome tiene lru_purge_enable=true y el contador LRU sólo avanza cuando llega un request. Un SSE ocioso es la primera víctima si alguien abre ≥8 conexiones (por ejemplo la web del nodo en un browser): el master tiene que reconectar /events solo y resincronizar con el volcado inicial.
- ESPHome digest auth es MD5 con nonce sin estado (sin protección de replay) y Shelly es digest SHA-256 con nonce reutilizable. El master necesita soportar ambos; esp_http_client de IDF 5.5.5 soporta los dos algoritmos (http_auth.c:132), pero no lo probé end-to-end.
- Shelly desde fw 1.7.5: un equipo nuevo que no obtiene IP en 15 min apaga el AP abierto y el BLE hasta un power-cycle (estado provision 'locked'). Afecta al flujo de alta sin app ni cloud.
- Shelly aenergy.by_minute sólo aparece con el reloj sincronizado. En una LAN sin internet ni SNTP puede faltar: calcular energía con aenergy.total en Wh, que no depende del reloj.
- Shelly Gen2+ también tiene Local Network Messaging (multicast UDP, sin cloud) para mandar status y comandos entre equipos. Está en 'preview' desde fw 2.0.0-beta3 y la API puede cambiar, así que no conviene basarse en eso.
- Fuentes: esphome (dev 533002c), esphome-docs (2026-09-11), Tasmota (sparse, dev 85d3e55), tasmota-docs, shelly/*.txt (docs Gen2 bajadas 2026-09-13), ws_2026_8_2.cpp / wsidf_2026_8_2.cpp (tag 2026.8.2), tas_*_v1530/v1560 e idf_*_v555. No ejecuté código ajeno.

## G3-componentes-recetas
1. [confirmed] (1) pulse_meter como flujo sí/no: al vencer `timeout` publica 0
   NOTE: timeout por defecto 5min, máx 70min; al vencer publica 0.0. Trampas: tras el timeout el 1er pulso NO publica (hacen falta 2 flancos). Publica en cada loop con pulsos (usar throttle). timeout:0s pasa la validación pero, según el código, deja el sensor casi siempre en 0. No se puede compartir pin con pulse_counter.
   SRC: esphome dev@5bbfe12 (2026.10.0-dev, 2026-09-13) components/pulse_meter/sensor.py:48-52,74; pulse_meter_sensor.cpp:84-97,103,113-121; config_validation.py:1147 (
2. [confirmed] (1) pulse_counter: no tiene timeout, publica la tasa por ventana de update_interval
   NOTE: Publica pulsos/min cada update_interval (60s por defecto). El 1er update no publica. Sin flujo, el 0 recién aparece en la ventana siguiente (hasta 2x de latencia). En ESP32 use_pcnt=true por defecto y ahí internal_filter tiene tope de 13us: para un reed con rebote poné use_pcnt:false.
   SRC: esphome dev@5bbfe12 components/pulse_counter/sensor.py:57-66,116-128; pulse_counter_sensor.cpp:194-210; https://esphome.io/components/sensor/pulse_counter/ (doc
3. [confirmed] (2) ezo (Atlas EZO por I2C): la calibración es sólo por lambda
   NOTE: Plataforma `ezo`: pide i2c, address obligatorio, update 60s. Métodos: set_calibration_point_mid/low/high(float), set_calibration_generic, clear_calibration, set_t(float), get_calibration + on_calibration. No hay acciones YAML. R espera 900ms. Si la respuesta es CSV (EC,TDS…) sólo publica el 1er valor.
   SRC: esphome dev@5bbfe12 components/ezo/sensor.py:10,25-39; ezo.h:62-72; ezo.cpp:22-51,116-121,171-230; https://esphome.io/components/sensor/ezo/ ; nuevo en v1.16.0 
4. [confirmed] (2) La doc de ezo nombra métodos que no existen en el código
   NOTE: La doc usa set_i2c(uint8_t) y send_custom(payload, delay_ms, response_expected). En el código están set_address(uint8_t) y send_custom(const std::string&), sin más. Copiar la doc tira error de compilación. El ejemplo set_t("27.00") le pasa un string a un float.
   SRC: docs current@d4e36c1 sensor/ezo.mdx:68,104-107,164 vs esphome dev@5bbfe12 components/ezo/ezo.h:42,83; ezo.cpp:200,236
5. [confirmed] (2) El EZO pH sale de fábrica en UART y hay que pasarlo a I2C. Cal,mid borra los demás puntos
   NOTE: Por defecto: UART 9600 con lectura continua. Se pasa a I2C con `I2C,n` o a mano (TX a PGND al energizar), y queda en la dirección 99 (0x63). `Cal,mid` borra low y high: el orden es mid, low, high. En ESPHome: set_calibration_point_mid primero.
   SRC: Atlas Scientific EZO pH Datasheet V6.1, revisada 2/24 (files.atlas-scientific.com/pH_EZO_Datasheet.pdf), págs. 11, 21, 36-37
6. [unknown] (2) EZO-EC: calibración en seco (Cal,dry), dirección por defecto y habilitación de salidas
   NOTE: ESPHome no trae método para calibrar en seco: habría que usar send_custom("Cal,dry"), que no parsea respuesta ni ajusta el delay. Revisar el datasheet del EC antes de diseñar el flujo de calibración del master.
   SRC: No verificado: no leí el datasheet de EZO-EC
7. [confirmed] (2) Alternativas oficiales con I2C para pH/EC: ufire_ise y ufire_ec
   NOTE: `ufire_ec` (0x3C): temperature_compensation 21°C y temperature_coefficient 0.019 por defecto, acciones ufire_ec.calibrate_probe (solution, temperature) y ufire_ec.reset. `ufire_ise` pH (0x3F): calibrate_probe_low/high y reset. Las dos admiten temperature_sensor.
   SRC: esphome dev@5bbfe12 components/ufire_ec/sensor.py:48-65,99-128; ufire_ise/sensor.py:49-62,93-135; https://esphome.io/components/sensor/ufire_ec/ y /ufire_ise/
8. [confirmed] (2) pH/EC analógico con adc en ESP32: la atenuación por defecto es 0db (~1.1 V)
   NOTE: attenuation 0db por defecto (tope ~1.1V). Para 0-3.1V: 12db (11db está deprecado) o auto, que no se puede combinar con samples>1 ni con raw. samples 1-255, sampling_mode avg/min/max. La calibración de fábrica se aplica desde 2021.11. C5/C6/H2 no tienen ADC2.
   SRC: esphome dev@5bbfe12 components/adc/sensor.py:57-77,116-121; https://esphome.io/components/sensor/adc/ (docs l.34-35,66-73,80-91,107)
9. [partial] (2) ADC2 del ESP32 comparte hardware con Wi-Fi
   NOTE: La doc de IDF dice que ADC2 también lo usa Wi-Fi: adc_oneshot_read lo protege y puede devolver ESP_ERR_TIMEOUT (lectura inválida). ESPHome acepta pines ADC2 sin avisar. No medí qué pasa en ESPHome con Wi-Fi activo: para pH/EC usá ADC1.
   SRC: ESP-IDF v6.1, docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html; esphome dev@5bbfe12 components/adc/sensor.py:1
10. [confirmed] (2) ads1115: hub más plataforma sensor, con gain y multiplexer obligatorios
   NOTE: `ads1115:` (continuous_mode false por defecto) más `sensor: platform ads1115` con multiplexer (A0_GND…) y gain (6.144…0.256) obligatorios; sample_rate 860 por defecto. Trampa: gain fija el fondo de escala, pero la entrada nunca puede pasar de VDD+0.3V.
   SRC: esphome dev@5bbfe12 components/ads1115/__init__.py:20; ads1115/sensor/__init__.py:34-40,76-81; https://esphome.io/components/sensor/ads1115/ (l.79-82,101); se p
11. [confirmed] (2) La calibración analógica se hace con el filtro calibrate_linear, que queda fija al compilar
   NOTE: `calibrate_linear`: method least_squares (por defecto) o exact, mínimo 2 puntos MEDIDO -> REAL. Los puntos van en el YAML, así que recalibrar es recompilar. Para calibrar desde el master o la UI: lambda con globals o number. No trae compensación de temperatura.
   SRC: docs current@d4e36c1 components/sensor/filter/calibrate_linear.mdx:14-43 (https://esphome.io/components/sensor/filter/calibrate_linear/)
12. [confirmed] (3) pzemac = PZEM-004T V3 por Modbus/UART
   NOTE: La V1 es `pzem004t`. UART 9600 más modbus, address 1 por defecto, update 60s, acción pzemac.reset_energy. Trampas: el chip se alimenta del lado de AC y tiene que estar energizado cuando arranca el ESP. Si no responde, no publica NaN y queda el valor viejo: agregar filtro timeout.
   SRC: esphome dev@5bbfe12 components/pzemac/sensor.py:33,83-89; pzemac.cpp:22-25,66; pzemac.h:25-28; https://esphome.io/components/sensor/pzemac/ (l.26-27,37-42,93-94
13. [confirmed] (3) Otras plataformas oficiales para medir consumo
   NOTE: `pzemdc`, `pzem004t` (V1), `hlw8012` (calibrar current_resistor/voltage_divider; alterna modos), `cse7766` (4800 8E1, logger baud_rate:0), `bl0942` (4800), `ct_clamp` (sólo corriente desde adc; update_interval > sample_duration), `ina219` (DC).
   SRC: docs current@d4e36c1 sensor/ct_clamp.mdx:11,37-42; cse7766.mdx:18,27-33; hlw8012.mdx:69-83; bl0942.mdx:13; componentes presentes en esphome dev@5bbfe12 (pzemdc,
14. [confirmed] (4) Plataformas climate IR oficiales
   NOTE: ballu, coolix, daikin, daikin_arc, daikin_brc, delonghi, emmeti, fujitsu_general, gree (model obligatorio, sin receptor), hitachi_ac344/ac424, climate_ir_lg, midea_ir, mitsubishi, noblex, tcl112 (Electrolux/TCL/Fuego), toshiba, whirlpool, whynter, yashima, zhlt01, heatpumpir. Todas piden remote_transmitter.
   SRC: https://esphome.io/components/climate/climate_ir/ (docs current@d4e36c1 climate_ir.mdx:18-42); midea_ir nuevo en 2022.1.0 (PR #2847), coolix en v1.13.0
15. [confirmed] (4) heatpumpir suma protocolos, incluidos BGH y Philco
   NOTE: `heatpumpir` sólo corre con Arduino o ESP32. Protocolos: bgh_aud, philco_phs32, hisense_aud, midea, gree*, samsung_aqv, panasonic_*, entre otros. Obligatorios: protocol, horizontal_default, vertical_default, min_temperature, max_temperature. No soporta receptor.
   SRC: esphome dev@5bbfe12 components/heatpumpir/climate.py:21-76,116-123; nuevo en 2021.10.0 (PR #1343)
16. [confirmed] (4) climate_ir trabaja a lazo abierto y no retransmite el estado al arrancar
   NOTE: control() retransmite el estado completo en cada cambio. setup() restaura el estado guardado pero no lo transmite: después de un corte de luz, el equipo y la entidad pueden quedar distintos. Con receiver_id (sólo plataformas que lo soportan) se sigue al control original.
   SRC: esphome dev@5bbfe12 components/climate_ir/climate_ir.cpp:35-70,72-89; climate_ir.mdx:44-50
17. [confirmed] (4) remote_transmitter: non_blocking por defecto y portadora de transmit_raw
   NOTE: pin y carrier_duty_percent son obligatorios. `non_blocking` pasa a true por defecto desde 2025.11.0 y avisa si no lo fijás. transmit_raw usa carrier_frequency 0Hz por defecto: para IR poné 38kHz o el LED sale sin portadora. rmt_symbols por defecto: 64 (ESP32), 48 (C3/S3).
   SRC: esphome dev@5bbfe12 components/remote_transmitter/__init__.py:68-69,83-96,116-127; remote_transmitter.mdx:735-740; changelog 2025.11.0.mdx:37 (PR #11524, breaki
18. [confirmed] (4) Aprender un control desconocido: remote_receiver con dump raw y después transmit_raw
   NOTE: `dump: raw` (o pronto/all) loguea en DEBUG la lista en µs (+marca/−espacio), partida en varias líneas; hay que unirlas. Se pega en remote_transmitter.transmit_raw con carrier_frequency: 38kHz. idle 10ms y tolerance 25% por defecto.
   SRC: esphome dev@5bbfe12 components/remote_receiver/__init__.py:113-114,137; remote_base/raw_protocol.cpp:10-35; https://esphome.io/components/remote_receiver/ (l.33
19. [partial] (4) En ESP32-C3, las capturas largas de un AC pueden truncarse con los defaults de RMT
   NOTE: En C3, rmt_symbols vale 96 por defecto y la doc dice que en algunas variantes la recepción queda limitada a rmt_symbols. Un frame de estado Daikin tiene 19 bytes (152 bits o más). Inferencia no medida: subir rmt_symbols/receive_symbols. Como el frame lleva el estado entero, hace falta una captura por combinación.
   SRC: esphome dev@5bbfe12 remote_receiver/__init__.py:141-161; remote_receiver.mdx:107-124; daikin/daikin.h:40
20. [confirmed] (5) gp8403: DAC I2C de 2 canales con salida 0-5V o 0-10V
   NOTE: Hub `gp8403:` con voltage obligatorio (5V o 10V) y model GP8403 (12 bits, por defecto) o GP8413 (15 bits), en 0x58; `output: platform gp8403` con channel 0 o 1. Trampa: el rango es por chip (los dos canales iguales). setup() sólo escribe el rango; el valor lo pone la entidad.
   SRC: esphome dev@5bbfe12 components/gp8403/__init__.py:19-38; output/__init__.py:19; gp8403.cpp:22,33-41; https://esphome.io/components/output/gp8403/ ; nuevo en 202
21. [confirmed] (5) Alternativa: PWM con ledc más un conversor PWM a 0-10V externo
   NOTE: `ledc` (1kHz por defecto) más un módulo externo, que no tiene componente. Canales LEDC adyacentes comparten timer y no pueden tener frecuencias distintas. S2/S3/C2/C3 tienen timers de 14 bits. La base output trae min_power/max_power/zero_means_zero. Otros DAC: mcp4725, mcp4728, esp32_dac (0-VDD, no llegan a 10V).
   SRC: esphome dev@5bbfe12 components/ledc/output.py:54-57; output/__init__.py:19,52-67; https://esphome.io/components/output/ledc/ (l.18-19,41-44,113-115)
22. [unknown] (5) Compatibilidad eléctrica del driver 0-10V (pasivo o activo) con el GP8403 o el módulo PWM
   NOTE: Posible trampa sin verificar: algunos drivers 1-10V pasivos entregan corriente y el control tiene que absorberla. Confirmar con el datasheet del driver y del módulo antes de elegir entre DAC y PWM.
   SRC: Sin fuente: ni la doc ni el código de ESPHome lo tratan
23. [confirmed] (6) scd4x: ASC activado por defecto en ESPHome
   NOTE: `scd4x` en 0x62: automatic_self_calibration true y temperature_offset 4°C por defecto. measurement_mode: periodic (5s), low_power_periodic (30s), single_shot o single_shot_rht_only (sólo SCD41). Acciones scd4x.perform_forced_calibration (value en ppm) y scd4x.factory_reset.
   SRC: esphome dev@5bbfe12 components/scd4x/sensor.py:41-46,81-92,143-170; https://esphome.io/components/sensor/scd4x/ (l.44-51,62-69,84-125); nuevo en 2021.10.0 (PR #
24. [confirmed] (6) El ASC del SCD4x asume 400 ppm cada semana; SCD40 sólo especifica hasta 2000 ppm
   NOTE: El ASC asume al menos 3 min de aire exterior a 400 ppm por cada semana de operación. Rango especificado: SCD40 400-2000 ppm; SCD41 y SCD43 400-5000. En una sala con CO2 enriquecido: automatic_self_calibration:false más FRC, y SCD41 si se pasa de 2000 ppm.
   SRC: Sensirion SCD4x Datasheet Version 1.7, abril 2025, p.1 y 3, sección 3.8
25. [confirmed] (6) mhz19: si no configurás el ABC, queda el de fábrica
   NOTE: `mhz19` por UART a 9600. Sin automatic_baseline_calibration no manda ningún comando y sigue el ABC de fábrica (ciclo de 24 h): ponelo en false. warmup_time 75s por defecto (devuelve NAN). detection_range 2000/5000/10000 queda guardado en el sensor. calibrate_zero pide 400 ppm estables más de 20 min.
   SRC: esphome dev@5bbfe12 components/mhz19/sensor.py:44-48,70-74,125-180; https://esphome.io/components/sensor/mhz19/ (l.23-26,55-63,72-77)
26. [confirmed] (6) senseair: el ABC sólo se maneja con acciones, no hay opción YAML
   NOTE: `senseair` por UART a 9600; G+ entre 4.5 y 5.25V. Acciones: senseair.abc_enable (período de 180 h por defecto), abc_disable, abc_get_period, background_calibration y background_calibration_result (referencia 400 ppm). Para apagar el ABC hay que disparar abc_disable, por ejemplo en on_boot.
   SRC: esphome dev@5bbfe12 components/senseair/sensor.py:44,85-110; https://esphome.io/components/sensor/senseair/
27. [confirmed] (7) sht4x: la HR no se recorta y un fallo de lectura no publica NaN
   NOTE: `sht4x`: precision High, heater_max_duty 0 por defecto (apagado, máx 0.05), heater_power High, heater_time Long; mientras calienta no hay lecturas. Trampas: la HR (−6+125·raw) puede dar <0 o >100 %. Si falla el I2C sólo marca warning y queda el valor viejo: usar filtro timeout.
   SRC: esphome dev@5bbfe12 components/sht4x/sensor.py:71-78; sht4x.cpp:15-16,81-122; https://esphome.io/components/sensor/sht4x/ (l.37-39,49-51); SHT4X en v1.18.0
28. [confirmed] (7) sht3xd: heater_enabled deja el calefactor prendido fijo
   NOTE: `sht3xd` en 0x44 (0x45 alternativa; SHT85 sólo 0x44). heater_enabled:true lo prende en setup y no lo apaga: sube la T y baja la HR. Si falla la lectura hace warning y soft reset, sin NaN. Con IDF e I2C por encima de 50-100 kHz, poné timeout de 10ms en i2c.
   SRC: esphome dev@5bbfe12 components/sht3xd/sensor.py:44; sht3xd.cpp:37,55-80; https://esphome.io/components/sensor/sht3xd/
29. [confirmed] (8) switch restore_mode: por defecto ALWAYS_OFF; RESTORE_* depende de la escritura periódica a flash
   NOTE: Modos: RESTORE_DEFAULT_OFF/ON, RESTORE_INVERTED_DEFAULT_OFF/ON, ALWAYS_OFF/ON, DISABLED. RESTORE_* guarda en preferences y sincroniza a flash cada flash_write_interval (60s por defecto): un cambio hecho menos de 60s antes del corte se pierde. En ESP8266 hace falta restore_from_flash.
   SRC: esphome dev@5bbfe12 components/switch/__init__.py:46-53,75; switch.cpp:43-63; esphome@533002c components/preferences/__init__.py:19, syncer.h:15; https://esphom
30. [confirmed] (8) interlock de switch gpio: software puro y hay que declararlo en cada switch
   NOTE: `interlock: [ids]` más interlock_wait_time (0ms por defecto). Cada switch sólo apaga los de su propia lista: el grupo va en todos. En el reset los GPIO pueden activar el relé antes de que corra ESPHome; la doc recomienda enclavamiento por hardware.
   SRC: esphome dev@5bbfe12 components/gpio/switch/__init__.py:12-21,35-42; gpio_switch.cpp:43-75; https://esphome.io/components/switch/gpio/ (l.114-121); interlock des
31. [confirmed] (9) time sntp: máximo 3 servers y zona horaria tomada de la PC que compila
   NOTE: `time: platform sntp`: hasta 3 servers (0/1/2.pool.ntp.org por defecto); si hay varios bloques se fusionan. update_interval 15min. Sin timezone explícito usa la TZ de la PC que compila: fijala. "" significa UTC. Con IP manual hay que configurar DNS.
   SRC: esphome dev@5bbfe12 components/sntp/time.py:32,35-80,88-94; time/__init__.py:110-136,345,375,408; https://esphome.io/components/time/sntp/ (l.20-33) y /componen
32. [confirmed] (9) on_time sólo dispara con hora válida y se saltea eventos en saltos grandes
   NOTE: Sin hora válida no dispara. Si la hora salta más de 900 s (sync), los eventos intermedios se pierden; el DST no se reprograma. Un nodo que rebootea sin Wi-Fi ni master no tiene hora: el respaldo de 48 h no puede depender de on_time. Usar millis/interval o un RTC.
   SRC: esphome dev@5bbfe12 components/time/automation.cpp:11,20-59; time/index.mdx:39-49,216-221; RTC ds1307, pcf8563, pcf85063, bm8563 y rx8130 presentes en component
SURPRISES:
- La doc oficial de `ezo` usa set_i2c() y send_custom(payload, delay, response_expected), que no existen en el código (set_address y send_custom de un solo argumento): copiarla no compila.
- Hay componentes oficiales de pH/EC que no estaban en la lista: `ufire_ise` (pH, 0x3F) y `ufire_ec` (EC aislado, 0x3C), con acciones de calibración y temperature_sensor.
- `heatpumpir` trae los protocolos `bgh_aud` y `philco_phs32`, dos marcas comunes en Argentina que no aparecen en la tabla de climate_ir.
- pulse_meter no publica el primer pulso después de un timeout: el 'flujo sí' llega recién con el segundo pulso. Además timeout:0s pasa la validación, pero según el código deja el sensor casi siempre en 0.
- remote_transmitter pasó a non_blocking=true por defecto en 2025.11.0 (breaking), y transmit_raw sigue con carrier_frequency 0Hz por defecto: sin 38kHz explícito, el IR aprendido no funciona.
- climate_ir restaura el estado al arrancar pero no lo transmite, así que después de un corte el AC y la entidad pueden quedar distintos.
- El timezone se toma de la PC que compila si no se fija: compilar en otra máquina cambia la hora local del nodo. Además on_time se saltea eventos si la hora salta más de 900 s.
- ESPHome deja el ASC del SCD4x activado por defecto, pero Sensirion (v1.7) lo supone expuesto a 400 ppm cada semana; en un indoor con CO2 enriquecido esa suposición no se cumple. MH-Z19 y Senseair tienen el mismo problema con su ABC.
- sht4x no recorta la HR (puede publicar <0 o >100 %), y ni sht4x, sht3xd ni pzemac publican NaN cuando falla la comunicación: el master ve valores viejos si no se agrega un filtro timeout.
- El código leído es dev 2026.10.0-dev (commit 5bbfe12, 2026-09-13), con modbus muy reescrito (hooks deprecados en 2026.8.0 que se eliminan antes de 2027.2.0). La doc es de la rama current (2026.8.x): puede haber diferencias con la versión estable que compile canopilot.

## G4-build-windows
1. [confirmed] (1) esphome NO está instalado en esta máquina
   NOTE: Tampoco en uv tools (sólo skillspector). Hay que instalarlo (pip/uv en venv) antes de cualquier esphome compile; nada del repo lo usa hoy.
   SRC: Local 2026-09-13: Get-Command/where.exe esphome -> no encontrado; python -m pip show esphome -> 'Package(s) not found'; python -m esphome -> 'No module named es
2. [confirmed] (1) Python del sistema = 3.13.5, compatible con ESPHome actual
   NOTE: uv además tiene cpython 3.11.15, que NO sirve (<3.12). Ojo: developers docs dev-environment dice 'Python 3.11 or newer', desactualizado frente al pyproject.
   SRC: Local: python --version -> 3.13.5 (py -0p: única); esphome pyproject.toml:23 @2026.8.2 requires-python '>=3.12.0,<3.15'; docs InstallSelector.astro:287 (esphome
3. [confirmed] (1) PlatformIO: no está en PATH pero sí instalado (Core 6.1.19)
   NOTE: Misma versión que pinnea esphome (requirements.txt:12 @2026.8.2 platformio==6.1.19), pero ese penv es Python 3.11: no puede alojar esphome. Lo usa el platformio.ini propio de canopilot.
   SRC: Local: where pio -> nada; %USERPROFILE%\.platformio\penv\Scripts\pio.exe --version -> 'PlatformIO Core, version 6.1.19' (penv Python 3.11.7); platforms espressi
4. [confirmed] (5) g++ disponible: GCC 16.1.0 MinGW-w64 UCRT fuera del PATH
   NOTE: Junto hay cmake, ninja, gdb, mingw32-make. Invocar por ruta absoluta o CXX=; tools/test.sh ya compila con -std=c++17 -Wall -Wextra -Wconversion -Werror.
   SRC: Local: where g++ -> nada; C:\tools\mingw64\bin\g++.exe --version -> 'MinGW-W64 x86_64-ucrt-posix-seh, built by Brecht Sanders, r2) 16.1.0'; -dumpmachine x86_64-
5. [confirmed] (2) esphome compile está soportado nativo en Windows (sin WSL)
   NOTE: Instalación CLI: 'pip install esphome' en venv. Soporte oficial documentado, pero NO ejecutado acá (read-only). CI de esphome corre en windows-latest sólo pytest de Python, no builds de firmware (ci.yml:285-318 dev).
   SRC: https://esphome.io/install/ (InstallSelector.astro:177-178 'Works on Windows 10 and Windows 11', :286-309 pip 'Any operating system with Python 3.12 or newer'; 
6. [confirmed] (2) Desde 2026.7.0 ESP32 compila con toolchain ESP-IDF nativo por default, no PlatformIO
   NOTE: Clave YAML 'esp32: toolchain: esp-idf|platformio' (ADVANCED). No reutiliza ~/.platformio: descarga su propio ESP-IDF 'multi-GB' a %LOCALAPPDATA%\esphome\Cache\idf (framework.py:97-102). Carga pesada: pedir OK.
   SRC: changelog 2026.7.0.mdx:89 '[esp32] Make ESP-IDF the default toolchain' (breaking); esp32/__init__.py:1052 y :1393-1397 @2026.8.2 ('platformio' toolchain depreca
7. [confirmed] (2) Trampa MAX_PATH: en esta máquina el path default del IDF rompe el build
   NOTE: Síntoma: 'bits/c++config.h: No such file' o "cannot execute 'as'". Sin tocar registry: ESPHOME_ESP_IDF_PREFIX=C:\ESPHome\idf (corto) antes del primer compile; si ya bajó, borrar el dir y reinstalar.
   SRC: Local: HKLM\...\FileSystem LongPathsEnabled=0; path default 46 chars +245 = 291 >260. esphome espidf/framework.py:94,102,121,141-175 @2026.8.2
8. [confirmed] (3) platform: host NO funciona nativo en Windows (sólo Linux/macOS o WSL)
   NOTE: host usa platform 'platformio/native' (host/__init__.py:55) con gcc de sistema del PATH (acá no hay). Aun compilando, random_bytes hace exit(1) sin /dev/urandom y prefs piden HOME. Descartar host en Windows.
   SRC: https://esphome.io/components/host/ host.mdx:6-7 'known to work on MacOS and Linux. On Windows WSL...' (d4e36c1); esphome dev 5bbfe12: host/helpers.cpp:20 /dev/
9. [confirmed] (4) external_components local: sintaxis type: local + path, relativo al YAML
   NOTE: '- source: {type: local, path: components}' o 'source: components'. path vía CORE.relative_config_path (dir del YAML), debe existir. components default 'all' = glob */__init__.py; >100 da error 'fork'. refresh no aplica a local.
   SRC: https://esphome.io/components/external_components/ (mdx:29-32, 72-84, d4e36c1); config_validation.py:2663-2674 @2026.8.2 LOCAL_SCHEMA Required(path): directory 
10. [confirmed] (4) Estructura esperada: <dir>/<componente>/__init__.py + .h/.cpp; nombre carpeta = clave YAML = namespace C++
   NOTE: Platforms van como sensor.py/switch.py dentro del componente. Namespace 'must match the name of the component': cg.esphome_ns.namespace("x") <-> namespace esphome::x en C++.
   SRC: external_components.mdx:86-105 (d4e36c1); https://developers.esphome.io/architecture/components/ index.md:12-20, 86-90, 336-339 (developers.esphome.io 8fb6f9a, 
11. [confirmed] (4) Trampa: sólo se copian al build los fuentes en la raíz de la carpeta del componente
   NOTE: Subcarpetas (ej. logic/) se ignoran en silencio en componentes externos. Lógica pura: plana en la carpeta. Tests con main() NO van ahí o se compilan al firmware; FILTER_SOURCE_FILES() en __init__.py excluye archivos (loader.py:186-191).
   SRC: esphome loader.py:176-218 y :273 @2026.8.2 (recursive_sources=True sólo para esphome.core.config); const.py:125 SOURCE_FILE_EXTENSIONS {.cpp,.hpp,.h,.c,.tcc,.in
12. [confirmed] (4) Codegen mínimo del __init__.py
   NOTE: ns=cg.esphome_ns.namespace('x'); X=ns.class_('X', cg.Component); CONFIG_SCHEMA=cv.Schema({cv.GenerateID(): cv.declare_id(X),...}); async def to_code(config): var=cg.new_Pvariable(config[CONF_ID]); await cg.register_component(var, config); cg.add(var.set_foo(..)). AUTO_LOAD/DEPENDENCIES/MULTI_CONF.
   SRC: developers.esphome.io architecture/components/index.md:42-66, 116-136, 171-181 (commit 8fb6f9a, 2026-09-01)
13. [partial] (5) Hay harness oficial de tests C++ en host, pero no sirve en Windows ni para componentes externos
   NOTE: Tests en tests/components/<comp>/*.cpp, to_code suprimido por default. Vive en script/ y tests/ del repo, no en el paquete pip; construye con platform host => en Windows se saltea. No es opción para Canopilot en esta PC.
   SRC: esphome dev 5bbfe12: script/cpp_unit_test.py:18-52 (gtest google/googletest@^1.15.2, ASan/UBSan, host); script/build_helpers.py:452-455 'if os.name == "nt": Ski
14. [confirmed] (5) Lo práctico: lógica pura C++ sin headers de esphome, testeada con g++ del host
   NOTE: Headers de lógica sin esphome/core/*, sin Arduino/IDF; wrapper Component fino que sólo delega. Trampa: el host es x86_64 (int/long/time_t distintos del Xtensa): usar tipos de ancho fijo y probar -m32 no aplica en ucrt64; validar en target con esphome compile.
   SRC: Deducción de claims anteriores + evidencia local: Canopilot tools/test.sh ya hace exactamente esto con C:\tools\mingw64 g++ 16.1.0; host y cpp_unit_test no corre
SURPRISES:
- PlatformIO Core 6.1.19 y g++ 16.1.0 SÍ están en la PC pero fuera del PATH (%USERPROFILE%\.platformio\penv y C:\tools\mingw64\bin): where/Get-Command dan falso negativo.
- Desde ESPHome 2026.7.0 el ESP32 ya no compila con PlatformIO sino con ESP-IDF nativo (PIO deprecated, se remueve en 2027.2.0): el cache ~/.platformio no se reusa y el primer compile baja varios GB a %LOCALAPPDATA%\esphome\Cache\idf.
- LongPathsEnabled=0 en esta máquina: con el path default el toolchain IDF proyecta 291 chars (>260) y falla con errores crípticos; setear ESPHOME_ESP_IDF_PREFIX corto evita tocar el registry (que sería ASK).
- Los componentes externos ignoran subcarpetas en silencio: sólo se copian .cpp/.h de la raíz del componente; y cualquier .cpp de test con main() dejado ahí entraría al firmware salvo FILTER_SOURCE_FILES.
- El harness oficial de tests C++ de ESPHome (cpp_unit_test.py) se saltea explícitamente en Windows y no viene en el paquete pip.
- developers.esphome.io dice 'Python 3.11 or newer' pero el pyproject exige >=3.12; y enlaza la URL vieja guides/installing_esphome.
- Ya había un clone ajeno en oss/esphome (otro agente); usé oss/esphome-hostchk aparte. Ahí git gc auto-pack dejó warnings 'unable to unlink .idx' (inocuo para lectura). Último estable: 2026.8.2 (2026-08-31); beta 2026.9.0b3; dev 2026.10.0-dev.

## G5-respaldo-nodo
1. [confirmed] (1a) Si después de un sync SNTP se cae la red, el componente time del ESP32 sigue dando hora válida: el reloj sigue corriendo y nada lo invalida.
   NOTE: now() = ::time(nullptr) sobre boot_time + timer HR. Nada lo invalida al caer la red y lwIP reintenta en silencio. on_time_sync salta en cada sync (cada 15 min por default) y el modo IMMED hace settimeofday (salta ±s): medí intervalos con millis(), no con epoch.
   SRC: esphome/esphome@533002c (2026-09-13, 2026.10.0-dev; framework default esp-idf, esp32/__init__.py:2058): time/real_time_clock.h:32 (timestamp_now=::time), sntp/s
2. [confirmed] (1b) Si el nodo reinicia por software (App.reboot/esp_restart: OTA, reboot_timeout) sin red, la hora se conserva y now().is_valid() da true.
   NOTE: Hora restaurada = boot_time (registro RTC) + contador RTC, y esp_restart corre antes esp_sync_timekeeping_timers. Trampa: SNTPComponent::loop llama time_synced() una vez al boot y, si la hora que quedó es válida, dispara on_time_sync SIN red: no lo uses como señal de 'master vivo'.
   SRC: esp-idf v5.5.1 docs/en/api-reference/system/system_time.rst:11; esp_timer/src/system_time.c:31; esp_system/esp_system.c:47-53; newlib/src/port/esp_time_impl.c:6
3. [confirmed] (1c) Después de un corte de luz (power-on reset) la hora se pierde: arranca en ~1970 y now().is_valid() da false hasta el próximo sync.
   NOTE: is_valid() exige year>=2019 y campos en rango, y time.has_time chequea lo mismo. Tras un corte de luz sin red, el respaldo no sabe en qué fase del duty de 48 h está: definí un modo seguro o una fase relativa a millis(). Sin red la única salida es un RTC externo (ds1307/pcf8563/bm8563 existen en ESPHome).
   SRC: esp-idf v5.5.1 system_time.rst:11 (el power-on reset resetea el RTC timer); esphome@533002c core/time.h:82-83 (is_valid: year>=2019), time/real_time_clock.h:50 
4. [partial] (1d) Tras un reset no ordenado (panic/WDT) o una OTA, la hora sigue pero puede quedar corrida.
   NOTE: Confirmado en código: tras una OTA el retain mem del RTC se resetea y Espressif admite 'some drift' (esp_clk.c:107-118). NO verifiqué que panic/WDT se salteen el shutdown handler, ni cuánto error mete el RC de 150 kHz: unknown. Tampoco verifiqué qué le hace un brownout al RTC.
   SRC: esp-idf v5.5.1 esp_hw_support/esp_clk.c:101-118 (idéntico en v5.5.5); newlib/src/port/esp_time_impl.c:93-109
5. [confirmed] (1e) Trampa: sin red, el nodo se reinicia cada 15 min por default (reboot_timeout de wifi y de api).
   NOTE: Default 15min en los dos. api reinicia si ningún cliente API se conecta en 15 min: el master habla REST, así que un nodo con api: se reinicia solo cada 15 min aunque tenga red. Poné reboot_timeout: 0s en wifi y api. La hora sobrevive (es reboot por software), el estado en RAM del respaldo no.
   SRC: esphome@533002c wifi/__init__.py:495, wifi/wifi_component.cpp:907-921, api/__init__.py:308, api/api_server.cpp:151-155
6. [confirmed] (2a) Con el ESP32 despierto, la hora del sistema sale del timer de alta resolución (APB_CLK, del cristal principal), con desvío < ±10 ppm. La fuente del RTC sólo pesa en sleep y en la hora que queda tras un reset.
   NOTE: ±10 ppm = ≤0,86 s/día ≈ 1,7 s en 48 h: irrelevante para un duty horario. Es la cifra de spec de Espressif, no una medición del módulo. La fuente RTC sólo pesa en sleep y en la hora tras un reset. ESPHome (esp32/__init__.py) no toca LIBC_TIME_SYSCALL ni RTC_CLK_SRC.
   SRC: esp-idf v5.5.1 system_time.rst:11-22 (idéntico en v5.5.5); newlib/Kconfig:103-105 v5.5.1 / :132-134 v5.5.5 (default LIBC_TIME_SYSCALL_USE_RTC_HRT); esphome@5330
7. [confirmed] (2b) En ESP32 la fuente RTC por default es el RC interno de 150 kHz. Las alternativas son cristal externo de 32 kHz, oscilador externo o el interno de 8.5 MHz/256.
   NOTE: Espressif no da ppm para el RC, sólo dice 'afectado por temperatura'. Para cambiarlo: sdkconfig_options CONFIG_RTC_CLK_SRC_EXT_CRYS: y (con cristal en 32K_XP/XN). En un nodo que no duerme sólo mejora la hora que queda tras un reset no ordenado, no la deriva despierto.
   SRC: esp-idf v5.5.1 esp_hw_support/port/esp32/Kconfig.rtc:1-33 (idéntico en v5.5.5); system_time.rst:34-42
8. [confirmed] (2c) Espressif pide que el cristal principal de 40 MHz tenga precisión de ±10 ppm.
   NOTE: Es un requisito de diseño (tolerancia del cristal), no una garantía de estabilidad térmica ni de envejecimiento del módulo que compres. Para un grow room caliente, medí la deriva real contra SNTP en banco antes de asumirla.
   SRC: espressif/esp-hardware-design-guidelines master docs/en/schematic-checklist.rst:496,528,548 (último commit 2026-08-31); https://docs.espressif.com/projects/esp-
9. [confirmed] (3a) Un componente observa los cambios de un switch con Switch::add_on_state_callback.
   NOTE: template<F> add_on_state_callback(F&&), firma void(bool). Corre dentro de publish_state sólo si el estado cambió (Deduplicator), con el estado lógico (inversión aplicada) y después del save de restore. También salta con tus propios turn_on/off: necesitás un flag de origen.
   SRC: esphome@533002c switch/switch.h:96-98,139; switch/switch.cpp:57-70; core/helpers.h:1882-1893 (Deduplicator)
10. [confirmed] (3b) El componente controla el switch con turn_on()/turn_off()/toggle()/control(bool). write_state() es protected.
   NOTE: Públicos: turn_on(), turn_off(), toggle(), control(bool); write_state() es protected. Los comandos REST del master se difieren al main loop (defer), así que el callback corre en el loop. No llames turn_on() adentro del callback sin defer (reentrada en publish_state).
   SRC: esphome@533002c switch/switch.h:64-79,133; switch/switch.cpp:12-31; web_server/web_server.cpp:750-759
11. [confirmed] (3c) En codegen se referencia con switch.Switch. restore_mode arranca en ALWAYS_OFF y los modos RESTORE_* guardan en preferences en cada cambio.
   NOTE: Python: cv.use_id(switch.Switch) + await cg.get_variable(). restore_mode default ALWAYS_OFF (arranca en OFF tras un reboot). Con RESTORE_* cada cambio encola un save a NVS: suma desgaste y se pierde si corta la luz antes del flash_write_interval.
   SRC: esphome@533002c switch/__init__.py:40-41,75; switch/switch.cpp:33-42,62-63
12. [confirmed] (4a) Un nodo puede usar sntp contra una IP de la LAN: servers acepta un literal IP y lwIP lo resuelve sin DNS.
   NOTE: servers: ['192.168.x.y'] valida (cv.domain acepta IP) y lwIP no hace DNS para literales. Máximo 3 en YAML. El intervalo es el update_interval del time (15 min por default) y IDF fuerza un mínimo de 15 s. Sin respuesta, reintenta cada 15 s con backoff exponencial hasta 150 s.
   SRC: esphome@533002c sntp/time.py:92-94, config_validation.py:1506-1513; esp-lwip@ebabd6d (submódulo de IDF v5.5.1) src/core/dns.c:1765-1766; esp-idf v5.5.1 lwip/por
13. [partial] (4b) En esp-idf, CONFIG_LWIP_SNTP_MAX_SERVERS vale 1 por default, así que el 2º y 3er server se ignoran en silencio.
   NOTE: No encontré en esp32/__init__.py, sntp/ ni wifi/ de 533002c que ESPHome suba CONFIG_LWIP_SNTP_MAX_SERVERS (default IDF 1; un idx>=max se ignora en silencio): probablemente sólo cuenta el 1er server. Poné la IP del master primero o sdkconfig_options: CONFIG_LWIP_SNTP_MAX_SERVERS: '3'.
   SRC: esp-idf v5.5.5 components/lwip/Kconfig:1127-1129 (v5.5.1 :1113-1115); esp-lwip@ebabd6d src/apps/sntp/sntp.c:921-930 (idéntico en fd432e4/v5.5.5); github.com/esp
14. [confirmed] (4c) No hay servidor SNTP listo ni en ESPHome ni en lwIP. Para que el master sirva hora, tiene que implementar su propio respondedor UDP/123.
   NOTE: Respuesta: 48 bytes, modo 4, stratum≠0 (0=KoD), transmit timestamp en offset 40 (época 1900). IDF compila SNTP_CHECK_RESPONSE=0 y COMP_ROUNDTRIP=0: no valida originate ni puerto ni compensa RTT. Igual copiá el originate. Un master sin hora válida no debe responder.
   SRC: esphome@533002c tree esphome/components (el único *ntp* es sntp, cliente); esp-lwip@ebabd6d src/apps (sin servidor NTP), src/apps/sntp/sntp.c:3,92,106,110,114,2
15. [confirmed] (4d) Por la API nativa, el time homeassistant setea la hora del nodo con la respuesta del cliente API, vía set_epoch_time().
   NOTE: El nodo le pide la hora al cliente API al autenticarse y en cada update(); set_epoch_time() es público. Pero exige un cliente de API nativa (protobuf+Noise) en el master: caro. Sirve de patrón: una subclase de RealTimeClock que exponga synchronize_epoch_() (protected).
   SRC: esphome@533002c homeassistant/time/homeassistant_time.h:14, homeassistant_time.cpp:15; api/api_connection.cpp:1202-1204,1793
16. [confirmed] (4e) Se puede mandar fecha/hora al nodo por la API web con un datetime, pero el template datetime no setea el reloj del sistema.
   NOTE: POST /datetime/<nombre>/set?value=YYYY-MM-DD HH:MM:SS existe en el código (la doc web-api no lo lista), pero el template datetime sólo dispara set_action con hora local sin TZ: no toca el reloj. Llamá ahí a settimeofday() o a tu RTC. No uses number: float32 redondea el epoch a 128 s.
   SRC: esphome@533002c web_server/web_server.cpp:1315-1343; core/time.cpp:137-143; template/datetime/template_datetime.cpp:56-89; time/real_time_clock.h:42; number/num
17. [confirmed] (5a) flash_write_interval (default 60s) agrupa las escrituras: save() sólo encola en RAM y sync() escribe en NVS nada más lo que cambió.
   NOTE: Default 60s. save() sólo encola en RAM; sync() hace nvs_set_blob sólo si el blob cambió (memcmp). on_shutdown sincroniza en un reboot ordenado; un corte de luz pierde hasta un intervalo. Para el perfil horario podés llamar global_preferences->sync() justo después del save.
   SRC: esphome@533002c preferences/__init__.py:19; preferences/syncer.h:15-16; esp32/preferences.cpp:72-90,219-268,271-290; esphome-docs@d4e36c1 components/preferences
18. [confirmed] (5b) Guardar un perfil de 48 h cada hora en NVS está muy lejos de los límites de tamaño y de desgaste.
   NOTE: Blob ≤508000 B; entrada de 32 B, 126 por página de 4 KB; NOR aguanta ~100k borrados. Perfil de 48 h a 1 bit/min = 360 B ≈ 14 entradas. 24 escrituras/día ≈ 2,7 borrados/día repartidos en ~111 páginas (NVS 0x70000): desgaste despreciable (estimación mía).
   SRC: esp-idf v5.5.1 (=v5.5.5) docs/en/api-reference/storage/nvs_flash.rst:22,58,230; docs/en/api-guides/file-system-considerations.rst:168; espressif/esp-faq nvs.rst
19. [confirmed] (5c) Trampas de preferences: si cambia el tamaño del struct no carga, y el almacenamiento RTC es chico y volátil.
   NOTE: make_preference<T>(hash) guarda sizeof(T): si el struct cambia entre firmwares, load() falla (perfil vacío), así que versioná el hash. rtc_storage: true da 256 B en total y no sobrevive a un corte de luz: no sirve para el perfil de 48 h.
   SRC: esphome@533002c esp32/preferences.cpp:24-26,40,117-120; core/preference_backend.h:121-127; esphome-docs@d4e36c1 preferences.mdx:23-28
SURPRISES:
- api: tiene reboot_timeout de 15 min por default si no se conecta ningún cliente API nativo (api_server.cpp:151-155). Como el master usa REST, un nodo con api: se reinicia cada 15 min aunque tenga red.
- En ESP32, la hora del sistema sobrevive a los reinicios por software (esp_restart sincroniza con el RTC antes de reiniciar), y al arrancar SNTPComponent dispara on_time_sync sin red. Sólo un corte de energía (power-on reset) la borra.
- En esp-idf LWIP_SNTP_MAX_SERVERS vale 1 por default y en el código que revisé ESPHome no lo sube: es probable que de los 3 servers sólo se use el primero.
- El cliente SNTP de ESP-IDF se compila con SNTP_CHECK_RESPONSE=0: no chequea IP/puerto de origen ni el originate timestamp. Cualquier equipo de la LAN que conteste por UDP/123 le puede cambiar la hora al nodo.
- El template datetime (incluido POST /datetime/<n>/set) no toca el reloj del sistema; synchronize_epoch_ es protected. Usar un number para mandar el epoch pierde precisión (float32, pasos de 128 s).
- Las fuentes IDF que leí son de v5.5.1, pero ESPHome recomienda 5.5.5. Comparé los archivos citados (time.c, esp_time_impl.c, esp_clk.c, sntp.c, system_time.rst, Kconfig.rtc, nvs_flash.rst, lwIP sntp) y son idénticos salvo líneas de Kconfig y cambios de picolibc.
