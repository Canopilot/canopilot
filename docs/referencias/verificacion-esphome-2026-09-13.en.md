[Español](verificacion-esphome-2026-09-13.md) · **English**

# Verification of technical assumptions — 2026-09-13

> Checked against primary sources (ESPHome code 2026.8.2 / dev, official docs, Shelly, Tasmota, ESP-IDF 5.5.x, a Windows PC). Read by group (G1 extending ESPHome · G2 device APIs · G3 recipe components · G4 Windows build · G5 node backup). `ARQUITECTURA.md` §9 summarizes the pitfalls.


## G1-extending-esphome
1. [confirmed] (1) An external component on ESP32 can register its own HTTP routes over web_server_base with add_handler(AsyncWebHandler*), the same on esp-idf and on arduino
   NOTE: Inherit AsyncWebHandler and override canHandle()/handleRequest(). In Python, cv.use_id(web_server_base.WebServerBase); in setup, base->init() + add_handler() (add_handler_without_auth skips the auth). The first canHandle()==true wins and web_server keeps '/': use your own prefix (/cp/...).
   SRC: esphome tag 2026.8.2 (2026-08-31): components/web_server_base/web_server_base.h:120-138,158-166; web_server_base.cpp:8-22; web_server_base/__init__.py:15-20; ca
2. [confirmed] On ESP32 both frameworks use the same server (web_server_idf over esp_http_server, with an AsyncWebServer-style API); ESPAsyncWebServer is no longer used on ESP32
   NOTE: The strings are std::string. request->url() was deprecated in 2026.3.0 and removed in 2026.9.0: use char buf[AsyncWebServerRequest::URL_BUF_SIZE]; StringRef u = req->url_to(buf). Third-party code that calls url() breaks starting in 2026.9.
   SRC: esphome 2026.8.2: web_server_base/web_server_base.h:8-19; web_server_base/__init__.py:15-20,56-59; web_server_idf/web_server_idf.h:116-125 (url() deprecated). be
3. [confirmed] HTML/JS compressed and embedded in flash can be served with beginResponse(code,type,const uint8_t*,size) + Content-Encoding gzip
   NOTE: Official pattern: in to_code, gzip.compress + cg.add_global('constexpr uint8_t X[N] PROGMEM={...}'); in C++, req->beginResponse(200,'text/html',X,N) + addHeader('Content-Encoding','gzip'), which is sent from flash without a copy. Watch out: AsyncResponseStream gathers everything into a std::string in RAM.
   SRC: esphome 2026.8.2: captive_portal/captive_portal.cpp:125,130 + captive_index.h:8-9; web_server_idf/web_server_idf.h:79-108,161; web_server/__init__.py:354-366 (a
4. [confirmed] The ESP32 server only routes GET/POST/OPTIONS and limits the form-urlencoded body; large JSON bodies come in through handleBody in chunks
   NOTE: There is no PUT/DELETE/PATCH, so the REST API uses POST. A POST without Content-Length returns 411. A form-urlencoded body over 1024 B returns 400. With another Content-Type (application/json), the body arrives through handleBody(data,len,index,total) in 1460 B chunks, and then handleRequest is called.
   SRC: esphome 2026.8.2: web_server_idf/web_server_idf.cpp:58,137-178,181-234,258-301; web_server_idf/__init__.py:14 (CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024)
5. [confirmed] HTTP handlers run in the esp_http_server task, not in the ESPHome main loop
   NOTE: Touching the rule engine state, preferences/NVS, or the SD card from handleRequest/handleBody is cross-thread: use this->defer(lambda) or a mutex. The httpd stack is the IDF default + 256 B: do not parse large JSON on the stack.
   SRC: esphome 2026.8.2: captive_portal/captive_portal.cpp:69-70 ('Defer save to main loop thread to avoid NVS operations from HTTP thread'); web_server_idf/web_server
6. [confirmed] (2) global_preferences->make_preference on ESP32 saves an NVS blob and has raw save/load with a length set at runtime
   NOTE: auto p=global_preferences->make_preference(len,fnv1_hash("cp_rules")); p.save(buf,len); p.load(buf,len). NVS namespace 'esphome', the key is the uint32 hash as text. load() fails if the saved length != len: store the size in another pref or use a fixed size.
   SRC: esphome 2026.8.2: core/preference_backend.h:57-78,118-128; components/esp32/preferences.cpp:92-129,131-148,150-189; core/helpers.h:804-805 (fnv1_hash)
7. [confirmed] Preferences are buffered in RAM and only written to NVS on sync() (every 60 s by default)
   NOTE: save() only copies into a heap vector (s_pending_save, no mutex). NVS is written in sync(), by default every 60 s (flash_write_interval). After saving rules, call global_preferences->sync() from the main loop; otherwise a power cut in that window loses the change.
   SRC: esphome 2026.8.2: components/esp32/preferences.cpp:17-22,72-90,219-269; components/preferences/__init__.py:18,33-36
8. [partial] Practical maximum size of a rules blob in NVS
   NOTE: Theoretical ceiling ≈433 KB with esp-idf (nvs 0x70000) and ≈370 KB with arduino (nvs 0x60000). The practical one is NOT measured: the partition is shared with WiFi and the other prefs, and the docs warn that NVS is meant for small values and recommend FAT for large blobs. Tens of KB is reasonable.
   SRC: Doc ESP-IDF v5.5 NVS https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/storage/nvs_flash.html ('Blob values are limited to 508,000 bytes o
9. [confirmed] The component can use esp-idf's NVS directly, with its own namespace
   NOTE: ESPHome already runs nvs_flash_init() before setup. nvs_open("canopilot",NVS_READWRITE,&h); nvs_get_blob(h,k,NULL,&len) returns the size; then nvs_set_blob + nvs_commit. There is no RAM buffer or fixed length. Resetting preferences erases the entire partition. I have not compiled it.
   SRC: esphome 2026.8.2: components/esp32/preferences.cpp:8,131-148,292-306; components/esp32/__init__.py:210-239 (nvs_flash is not listed in DEFAULT_EXCLUDED_IDF_COMPONEN
10. [confirmed] (3) ESPHome has no official SD card component
   NOTE: It does not exist in either 2026.8.2 or dev; there is only the esp32.require_fatfs() hook, meant for external SDs. From third parties: n-serrette/esphome_sd_card (sd_mmc_card, SDMMC host only, ESP32/S3, commit 889073e from 2026-03-12). Its sd_file_server uses request->url(), which was removed in 2026.9.
   SRC: esphome tag 2026.8.2 and dev 533002c (2026-09-13): git ls-tree esphome/components without sd_card/sdmmc/fatfs; esp32/__init__.py:229 (2026.8.2) 'fatfs # ...ESPHome do
11. [partial] An external component can mount an SD card with sdspi/sdmmc + FATFS from esp-idf inside an ESPHome build
   NOTE: In to_code: include_builtin_idf_component('fatfs') (+wear_levelling, sdmmc and esp_driver_sdspi, which 2026.9 excludes), require_fatfs() and require_vfs_dir() (opendir/mkdir are off by default). In C++: esp_vfs_fat_sdspi_mount. There is evidence in the code and in a third-party component, but I did not compile it.
   SRC: esphome 2026.8.2 esp32/__init__.py:210-239,728-736,1685-1691,1764-1770,2290-2310; beta 2026.9.0b3 esp32/__init__.py:242-243,259,269; ESP-IDF v5.5.5 components/f
12. [confirmed] With the arduino framework, the arduino-esp32 SD libraries are disabled by default, and cg.add_library enables them along with fatfs
   NOTE: SD/SD_MMC/FS are in ARDUINO_DISABLED_LIBRARIES; cg.add_library('SD', None) enables them and includes fatfs again. arduino-esp32 3.3.11 runs on IDF 5.5.5, so the IDF path (esp_vfs_fat_*) works for both frameworks with the same code.
   SRC: esphome 2026.8.2 esp32/__init__.py:318-319,357-388,738-755,824-828
13. [confirmed] (4) The espressif/mdns query API is available and linked in ESP32 builds of ESPHome, so _esphomelib._tcp/_shelly._tcp can be discovered
   NOTE: ESPHome runs mdns_init() (AFTER_CONNECTION). mdns_query_ptr blocks the loop; better mdns_query_async_new(NULL,"_shelly","_tcp",MDNS_TYPE_PTR,3000,20,NULL), then in loop() mdns_query_async_get_results(s,0,&r,&n), then results_free + async_delete. Set DEPENDENCIES=['mdns']. Not compiled.
   SRC: esphome 2026.8.2: network/__init__.py:21 (AUTO_LOAD mdns); mdns/__init__.py:188-190,211-212 (espressif/mdns 1.11.3); mdns/mdns_esp32.cpp:4,19; mdns_component.h:
14. [confirmed] What each type of device publishes over mDNS
   NOTE: ESPHome publishes _esphomelib._tcp only if it has api:; otherwise _http._tcp. Shelly Gen2+ publishes _shelly._tcp (TXT gen=2/3); Gen1 only _http._tcp. Tasmota ships with mDNS off by default (SetOption55=0), so discovery does not see it: it needs to be added manually by IP.
   SRC: esphome 2026.8.2 mdns/mdns_component.cpp:85-94,227-244 and mdns_component.h:25-26; Shelly https://shelly-api-docs.shelly.cloud/gen2/General/mDNS/ (read 2026-09-1
15. [confirmed] (5) On ESP32, http_request supports POST and HTTPS with both frameworks, and it works for Telegram
   NOTE: On ESP32 (idf and arduino) it is HttpRequestIDF over esp_http_client: GET/POST/PUT/DELETE/PATCH and HTTPS with the CMN bundle. verify_ssl (default true) is global, not per request. The chain for api.telegram.org ends in Go Daddy Root CA G2, which is in the CMN (measured today; the CA may change).
   SRC: esphome 2026.8.2 http_request/__init__.py:125-132,150,202-236,399-414; http_request_idf.cpp:61-95; ESP-IDF v5.5.5 components/mbedtls/esp_crt_bundle/cmn_crt_auth
16. [confirmed] http_request can be called from the component's C++
   NOTE: cv.use_id(HttpRequestComponent); auto c=http_->post(url,body,std::vector<Header>{{"Content-Type","application/json"}}); if(c){c->status_code; http_read_fully(c.get(),buf,n,chunk,to); c->end();}. http_request is required in the YAML. Passing headers as std::list is deprecated (it is removed in 2027.1.0).
   SRC: esphome 2026.8.2 http_request/http_request.h:20-23,211-246,286-311,321-356,382-440
17. [confirmed] Pitfall: http_request blocks the main loop during DNS+TCP+TLS
   NOTE: perform() is synchronous: esp_http_client_open does DNS+TCP+TLS, and each phase can take up to 'timeout' (default 4.5 s). ESPHome stretches the watchdog to 3×timeout+1 s. An alert can stall rules and phases for several seconds: queue it and send it from a dedicated FreeRTOS task using esp_http_client.
   SRC: esphome 2026.8.2 http_request/http_request.h:120-135; http_request_idf.cpp:105-131; http_request/__init__.py:97-122,144-146
18. [confirmed] The lwIP socket pool is sized based on what components declare, and http_request declares nothing
   NOTE: A master that polls many nodes and also serves the web and sends to Telegram should call socket.consume_sockets(n,'canopilot')(config) in validation, or set CONFIG_LWIP_MAX_SOCKETS in sdkconfig_options. Otherwise, it can run out of sockets under load.
   SRC: esphome 2026.8.2 esp32/__init__.py:2055-2118 (CONFIG_LWIP_MAX_SOCKETS=max(10, sum)); web_server_base/__init__.py:29-38; captive_portal/__init__.py:79-89; http_
19. [confirmed] (6) ESPHome supports PSRAM on ESP32-S3 with the psram component
   NOTE: On S3 the mode is required (quad|octal; if it is the wrong one, it fails at runtime). speed 40/80/120MHZ: 120 requires cpu 240MHZ, and octal at 120 is experimental. ignore_not_found is true by default, so it boots without PSRAM and without warning. On arduino it adds BOARD_HAS_PSRAM and qio_opi.
   SRC: esphome 2026.8.2 psram/__init__.py:58-79,132-156,159-203,223-260
20. [confirmed] PSRAM is only used by the capabilities allocator: malloc/new still use internal RAM
   NOTE: ESPHome enables SPIRAM_USE_CAPS_ALLOC. For large buffers, use heap_caps_malloc(n,MALLOC_CAP_SPIRAM) or RAMAllocator<uint8_t>(RAMAllocator<uint8_t>::ALLOC_EXTERNAL). The S3 maps up to 32 MB. While flash is being written (NVS/OTA), PSRAM is not accessible.
   SRC: esphome 2026.8.2 psram/__init__.py:234 and core/helpers.h:2103-2140 (RAMAllocator); ESP-IDF v5.5.5 components/esp_psram/Kconfig.spiram.common:73-86; https://docs.
21. [confirmed] On ESP32-S3 with octal PSRAM, some GPIOs are taken
   NOTE: GPIO26–32 go to flash/PSRAM. With PSRAM or octal flash (R8 modules, for example N16R8), GPIO33–37 are also taken. Do not use them for relays, sensors, or the master's SPI SD card.
   SRC: ESP-IDF v5.5 ESP32-S3 GPIO doc https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/gpio.html
22. [confirmed] Source versions and upcoming changes
   NOTE: The cited lines are from 2026.8.2 unless noted otherwise; that version uses ESP-IDF 5.5.5 and arduino-esp32 3.3.11. 2026.9.0b3 removes url(), excludes sdmmc/sdspi by default, and bumps espressif/mdns to 1.12.0. Pin the ESPHome version of the build and re-verify when updating.
   SRC: esphome tag 2026.8.2 esp32/__init__.py:824-828,879-883; git ls-remote 2026-09-13: release=8b5c06a (2026.8.2), beta=2026.9.0b3, dev=2026.10.0-dev (533002c)
SURPRISES:
- On ESP32, ESPHome no longer uses ESPAsyncWebServer, not even on arduino: both frameworks go through web_server_idf (esp_http_server with the AsyncWebServer API). A single C++ codebase serves both.
- The ESP32 server only routes GET/POST/OPTIONS (there is no PUT/DELETE) and rejects a form-urlencoded POST over 1024 B; large bodies have to be sent as application/json through handleBody.
- HTTP handlers run in the httpd task, not in loop(): touching rules/NVS/SD from there without defer() is a race condition.
- ESPHome leaves fatfs, wear_levelling and VFS directory support out of the build by default, and since 2026.9 also sdmmc/esp_driver_sdspi. An SD card needs include_builtin_idf_component + require_fatfs() + require_vfs_dir().
- request->url() was removed in 2026.9.0: n-serrette's sd_file_server (the most-used third-party SD component) still calls it.
- http_request is synchronous on the main loop (DNS+TCP+TLS, watchdog stretched to 3×4.5 s+1 s): each alert to Telegram can freeze the rule engine if it is not sent from a separate task.
- ESPPreferenceObject::load requires the length to match exactly, and save() only queues in RAM until the 60 s sync: a variable-length rules blob needs a size header or direct NVS, plus an explicit sync().
- Tasmota ships with mDNS off by default (SetOption55=0), and Shelly Gen1 does not publish _shelly._tcp: mDNS discovery is not enough to find 'any Shelly/Tasmota'.
- PSRAM with ESPHome runs in CAPS_ALLOC mode: new/std::vector do not use it unless explicitly requested, and on S3 octal you also lose GPIO33-37.
- http_request does not declare sockets when computing CONFIG_LWIP_MAX_SOCKETS (minimum 10): a master that talks to many devices has to declare them itself.
- Stable 2026.8.2, beta 2026.9.0b3 and dev already differ in IDF exclusions and in the mdns version: it is worth pinning the ESPHome version of the build.

## G2-device-apis
1. [confirmed] ESPHome web_server REST: a switch is controlled with /switch/<id>/turn_on|turn_off|toggle, and GET /switch/<id> returns its state
   NOTE: <id> = the entity NAME exactly as written in the YAML (case-sensitive, spaces as %20), not the object_id. Actions are POST only: a GET /switch/X/turn_on is parsed as device/entity and fails. A POST without a Content-Length header → 411. It replies 200 with an empty body and the action runs deferred (defer).
   SRC: github.com/esphome/esphome tag 2026.8.2 (same in dev 533002c, 2026-09-13): esphome/components/web_server/web_server.cpp:62-147 (match_url), :736-768 (handle_sw
2. [confirmed] ESPHome web_server: a number is set with /number/<id>/set?value=
   NOTE: POST /number/<Name>/set?value=24. Params go in the query string or form-urlencoded; an application/json body is not parsed for REST. GET /number/<Name> returns value (decimals according to step) and state with unit; ?detail=all adds min_value/max_value/step.
   SRC: esphome 2026.8.2 web_server.cpp:1126-1151 (parse_num_param_ 'value'); web_server_idf.cpp:203-208,258-300; web-api/index.mdx:353-372
3. [confirmed] ESPHome web_server: light turn_on accepts brightness
   NOTE: POST /light/<Name>/turn_on?brightness=0..255&transition=2 (brightness is divided by 255; transition in SECONDS, x1000 internally). Also r,g,b,white_value,color_temp,flash,effect. turn_off only accepts transition.
   SRC: esphome 2026.8.2 web_server.cpp:956-1004; web-api/index.mdx:224-240
4. [confirmed] ESPHome web_server exposes an SSE stream at /events with ping/state/log events and dumps all states on connect
   NOTE: The event is always 'state' (initial dump and changes): it serves as a resync. ping every 10 s → declare the node dead after ~25-30 s without data. Under backpressure it deduplicates by entity and sends the latest value; during the initial dump it discards changes. Do not use it to count pulses.
   SRC: esphome 2026.8.2 web_server.cpp:388-395 (ping every 10000 ms, retry 30000); web_server_idf.cpp:819-841 (config+iterator on connect), :855-865 and :1080-1111 (dedu
5. [partial] How many simultaneous SSE clients an ESPHome node can handle
   NOTE: Derived from code, not measured. ESPHome sets no cap of its own; the ceiling is 7 httpd sockets (ESP32), shared with REST. With lru_purge, the 8th connection closes the least recently used one, typically an idle SSE. Design for 1 SSE (the master) per node, and do not also open the node's web page.
   SRC: esphome 2026.8.2 web_server_idf.cpp:143-151 (HTTPD_DEFAULT_CONFIG without changing max_open_sockets, lru_purge_enable=true), web_server_idf.h:357 (vector with no cap); we
6. [confirmed] ESPHome web_server has optional auth (basic auth)
   NOTE: Without auth: the API is open. auth:{username,password,type}. type is fixed at compile time: basic (the default today, with a warning) or digest (since 2026.7.0, MD5 qop=auth, stateless nonce). The default switches to digest in 2027.1.0: set type explicitly or the master stops authenticating.
   SRC: esphome 2026.8.2 web_server/__init__.py:93-104,264-279,406-416; web_server_base.cpp:7-14 (/events also goes through AuthMiddleware); web_server_idf.cpp:447-460 (
7. [confirmed] Change of ID format in ESPHome 2026.x
   NOTE: 2026.1.0: URLs by name. 2026.1.3-2026.7.x: the JSON carries name_id='domain/name' and the legacy id 'domain-object_id'. 2026.7.0: a URL with object_id returns 404. 2026.8.0: id='sensor/Name' (or domain/device/name), no name_id. Rule: an id with '/' = new.
   SRC: esphome-docs web-api/index.mdx:47-57; changelog 2026.1.0.mdx:83 (esphome#12627), 2026.7.0.mdx:92 (esphome#17113), 2026.8.0.mdx:125 (esphome#17586)
8. [confirmed] ESPHome 2026.7.0 rejects cross-origin browser requests with 403 unless allowed_origins is set
   NOTE: If the master's web page does fetch/EventSource from the browser straight to a node, the node answers 403 unless allowed_origins: ['http://master.local'] is set. The master as a C++ client (no Origin header) is not affected. Proxying through the master avoids the problem.
   SRC: esphome 2026.8.2 web_server.cpp:467-492, 2491-2495; esphome-docs components/web_server.mdx:177-203; changelog 2026.7.0 (esphome#17530, breaking)
9. [confirmed] ESPHome nodes with web_server announce themselves over mDNS
   NOTE: With web_server it announces _http._tcp on port 80; with api it also announces _esphomelib._tcp (TXT version, mac, config_hash, board, friendly_name). Without api, version/mac/config_hash go in the _http TXT. Useful for auto-discovering your own nodes.
   SRC: esphome dev 533002c (2026-09-13) esphome/components/mdns/mdns_component.cpp:85-110, 226-240
10. [confirmed] The IDF esp_http_client sends Content-Length on an empty POST (compatible with ESPHome's 411)
   NOTE: POST with write_len=0 adds 'Content-Length: 0' (length_required for methods other than GET/HEAD/DELETE). A custom client over a raw socket must send it by hand or it gets a 411.
   SRC: espressif/esp-idf v5.5.5 components/esp_http_client/esp_http_client.c:1661-1672; ESPHome recommends IDF 5.5.5 in esp32/__init__.py:973-976 (dev 533002c)
11. [confirmed] Shelly Gen2/Gen3: local RPC over HTTP with Switch.Set
   NOTE: GET /rpc/Switch.Set?id=0&on=true → {"was_on":bool}; toggle_after is optional. Also POST /rpc/Switch.Set with JSON, or a full POST /rpc frame. HTTP without keepalive and without notifications; max 6 non-persistent RPC channels. The doc writes 'id=0,on=true': use &.
   SRC: shelly-api-docs.shelly.cloud/gen2/General/RPCChannels and /gen2/ComponentsAndServices/Switch (docs 'Version 1.0', downloaded 2026-09-13)
12. [confirmed] Shelly Switch.GetStatus returns apower and aenergy
   NOTE: GET /rpc/Switch.GetStatus?id=0: output, apower (W), voltage (V), current (A), pf, freq, aenergy{total Wh, by_minute[3] mWh, minute_ts}, ret_aenergy. Fields are 'shown if applicable' (PM models only). by_minute only appears if the clock is synchronized.
   SRC: shelly-api-docs gen2/ComponentsAndServices/Switch, Status section and GetStatus example (Version 1.0, 2026-09-13)
13. [partial] Shelly Gen2+: auth disabled by default
   NOTE: The doc does not literally say 'off from the factory': it says it is enabled with Shelly.SetAuth (user admin, realm=id, ha1=SHA256; null disables it). Check auth_en in GET /shelly (always without auth). It is digest SHA-256, not MD5; IDF 5.5.5 esp_http_client supports SHA-256.
   SRC: shelly-api-docs gen2/General/Authentication (Version 1.0) and gen2/ComponentsAndServices/Shelly (Shelly.SetAuth, auth_en), 2026-09-13; esp-idf v5.5.5 esp_http_cli
14. [confirmed] Shelly Gen2/Gen3 announces itself over mDNS
   NOTE: It announces _http._tcp (port 80, also Gen1) and _shelly._tcp (Gen2+ only), with TXT gen=2 or gen=3. Discover via _shelly._tcp and confirm with GET /shelly (model, gen, auth_en).
   SRC: shelly-api-docs gen2/General/mDNS (Version 1.0, 2026-09-13); home-assistant/core dev homeassistant/components/shelly/manifest.json (zeroconf)
15. [partial] Shelly Gen2/Gen3 works without the cloud
   NOTE: RPC over HTTP/WS goes straight to the IP, and Cloud is a component that can be turned off (Cloud.SetConfig enable:false); HA integrates it as local_push. There is no explicit sentence saying 'everything works offline'. Trap: from fw 1.7.5, the open AP and BLE only last 15 min after boot if it never got an IP.
   SRC: shelly-api-docs gen2/General/RPCChannels, gen2/ComponentsAndServices/Cloud (enable), gen2/ComponentsAndServices/Sys 'Secure provisioning (since 1.7.5)'; HA core
16. [confirmed] Tasmota: HTTP /cm?cmnd=Power%20On runs commands
   NOTE: It replies with JSON built from the command log ({"POWER":"ON"}; Power1..N on multi-relay). With WebPassword: Basic header or ?user=admin&password=…; if it fails, 401 JSON. Spaces %20, ';' %3B. See the SetOption128 claim: it can be rejected before auth.
   SRC: arendst/Tasmota v15.6.0 tasmota/tasmota_xdrv_driver/xdrv_01_9_webserver.ino:3892-3950 (HandleHttpCommand), :767-773 (WebAuthenticate); tasmota-docs docs/Command
17. [confirmed] Tasmota >=15.5.0 blocks the HTTP API by default (SetOption128)
   NOTE: New config: without a Referer from the device's own host/IP, /cm is rejected (log 'Referer denied. Use SO128 1') even with a password. Onboarding: SetOption128 1. Updated devices keep their flag (there is no migration). Commands.md still says the default is 1: outdated.
   SRC: Tasmota CHANGELOG.md:123 ([15.4.0.2] 20260603; release 15.5.0 20260621); v15.6.0 settings.ino:1130-1132 vs v15.3.0 settings.ino:1128-1131; dev xdrv_01_9_webserv
18. [confirmed] Tasmota Status 8/10 returns the sensors
   NOTE: /cm?cmnd=Status%2010 → {"StatusSNS":{…}}; Status 8 is a legacy alias for the same block (MqttShowSensor). Relays: Status 11 (StatusSTS) or Power. Internal keys depend on the driver: do not hardcode them. Status 9 only with an energy driver.
   SRC: Tasmota dev 15.6.0.1 (85d3e55, 2026-09-12) tasmota_support/support_command.ino:1163-1175; v15.6.0 include/i18n.h:282,292; tasmota-docs Commands.md:203
19. [refuted] Tasmota ships with mDNS active in default builds
   NOTE: SetOption55=0 in all builds; in tasmota.bin (ESP8266) it is not even compiled in. tasmota32 compiles it in but requires 'SetOption55 1'; then it announces _http._tcp with TXT devicetype=tasmota. Plan B: add manually by IP, or probe over HTTP.
   SRC: Tasmota v15.6.0 my_user_config.h:256 (MDNS_ENABLED false), :537-538 (//#define USE_DISCOVERY); dev tasmota_configurations_ESP32.h:573-579, 819-821 (tasmota32 co
20. [confirmed] ESPHome lets a node push states to a URL with http_request in on_value
   NOTE: It works (http_request.post with json: inside on_value), but it runs on the main loop: 4.5 s timeout per operation (DNS/connect/read). With the master down, each push freezes the node and affects the 48 h backup. Use throttle/heartbeat, a fixed IP and a short timeout.
   SRC: esphome dev 533002c: components/http_request/__init__.py:147 (timeout 4.5s), :264-336 (post/send actions, json/body, synchronous); http_request.h:485-560; esph
21. [confirmed] ESPHome has native node→ESPHome push without HTTP (udp + packet_transport)
   NOTE: It emits sensor/binary_sensor changes (not switch/number) from the loop and resends everything every 15 s; packets ≤508 B over UDP, encryption optional; the other ESPHome consumes them as providers. It does not block and has no ACK: good for telemetry, not for commands.
   SRC: esphome dev 533002c: components/packet_transport/__init__.py:103 (update_interval 15s), :106-115; packet_transport.cpp:225-236, 331-334, 598-599; udp/udp_compon
SURPRISES:
- ESPHome 2026.7.0 shipped three breaking changes together in web_server (the end of URLs by object_id, a CORS/Origin check with 403, and enable_private_network_access changing to false), and 2026.8.0 changed the 'id' in the JSON/SSE. Pin the ESPHome version of the nodes and the master, and test against 2026.8.2 (latest stable; 2026.9.0b3 is in beta).
- Tasmota inverted SetOption128 in 15.4.0.2 (release 15.5.0, 2026-06-21): with factory config the HTTP API rejects clients without a Referer from the device's own host, even with a password. The official Commands.md still says default 1. An updated device behaves differently from a freshly flashed one.
- Tasmota's Referer check only compares whether the Referer starts with http://<hostname or IP of the device>. A client that sends that header passes it, so it protects nothing against a non-browser client. The right fix is SO128 1 plus WebPassword, not forging the Referer.
- On ESP32, ESPHome's httpd has lru_purge_enable=true, and the LRU counter only advances when a request arrives. An idle SSE is the first victim if someone opens ≥8 connections (for example the node's web page in a browser): the master has to reconnect /events on its own and resync with the initial dump.
- ESPHome digest auth is MD5 with a stateless nonce (no replay protection), and Shelly is digest SHA-256 with a reusable nonce. The master needs to support both; IDF 5.5.5 esp_http_client supports both algorithms (http_auth.c:132), but I did not test it end-to-end.
- Shelly from fw 1.7.5 on: a new device that does not get an IP within 15 min turns off the open AP and BLE until a power cycle (provision state 'locked'). It affects the onboarding flow without the app or cloud.
- Shelly aenergy.by_minute only appears with the clock synchronized. On a LAN with no internet and no SNTP it may be missing: compute energy from aenergy.total in Wh, which does not depend on the clock.
- Shelly Gen2+ also has Local Network Messaging (UDP multicast, no cloud) for sending status and commands between devices. It has been in 'preview' since fw 2.0.0-beta3 and the API may change, so it is not advisable to depend on it.
- Sources: esphome (dev 533002c), esphome-docs (2026-09-11), Tasmota (sparse, dev 85d3e55), tasmota-docs, shelly/*.txt (Gen2 docs downloaded 2026-09-13), ws_2026_8_2.cpp / wsidf_2026_8_2.cpp (tag 2026.8.2), tas_*_v1530/v1560 and idf_*_v555. I did not run any third-party code.

## G3-components-recipes
1. [confirmed] (1) pulse_meter as a yes/no flow: when `timeout` expires it publishes 0
   NOTE: timeout defaults to 5 min, max 70 min; when it expires it publishes 0.0. Traps: after the timeout, the 1st pulse does NOT publish (2 edges are needed). It publishes on every loop that has pulses (use throttle). timeout:0s passes validation but, according to the code, leaves the sensor almost always at 0. The pin cannot be shared with pulse_counter.
   SRC: esphome dev@5bbfe12 (2026.10.0-dev, 2026-09-13) components/pulse_meter/sensor.py:48-52,74; pulse_meter_sensor.cpp:84-97,103,113-121; config_validation.py:1147 (
2. [confirmed] (1) pulse_counter: has no timeout; it publishes the rate per update_interval window
   NOTE: It publishes pulses/min every update_interval (60s by default). The 1st update does not publish. Without flow, the 0 only shows up in the next window (up to 2x latency). On ESP32, use_pcnt=true by default, and there internal_filter is capped at 13us: for a reed switch with bounce, set use_pcnt:false.
   SRC: esphome dev@5bbfe12 components/pulse_counter/sensor.py:57-66,116-128; pulse_counter_sensor.cpp:194-210; https://esphome.io/components/sensor/pulse_counter/ (doc
3. [confirmed] (2) ezo (Atlas EZO over I2C): calibration is only possible through lambda
   NOTE: `ezo` platform: requires i2c, address is mandatory, update 60s. Methods: set_calibration_point_mid/low/high(float), set_calibration_generic, clear_calibration, set_t(float), get_calibration + on_calibration. There are no YAML actions. R waits 900ms. If the response is CSV (EC,TDS…), it only publishes the 1st value.
   SRC: esphome dev@5bbfe12 components/ezo/sensor.py:10,25-39; ezo.h:62-72; ezo.cpp:22-51,116-121,171-230; https://esphome.io/components/sensor/ezo/ ; new in v1.16.0
4. [confirmed] (2) The ezo docs name methods that do not exist in the code
   NOTE: The docs use set_i2c(uint8_t) and send_custom(payload, delay_ms, response_expected). The code has set_address(uint8_t) and send_custom(const std::string&), and nothing else. Copying the docs gives a compile error. The set_t("27.00") example passes a string to a float.
   SRC: docs current@d4e36c1 sensor/ezo.mdx:68,104-107,164 vs esphome dev@5bbfe12 components/ezo/ezo.h:42,83; ezo.cpp:200,236
5. [confirmed] (2) The EZO pH ships from the factory in UART and has to be switched to I2C. Cal,mid erases the other points
   NOTE: By default: UART 9600 with continuous reading. It is switched to I2C with `I2C,n` or manually (TX to PGND at power-on), and it stays at address 99 (0x63). `Cal,mid` erases low and high: the order is mid, low, high. In ESPHome: call set_calibration_point_mid first.
   SRC: Atlas Scientific EZO pH Datasheet V6.1, revised 2/24 (files.atlas-scientific.com/pH_EZO_Datasheet.pdf), pp. 11, 21, 36-37
6. [unknown] (2) EZO-EC: dry calibration (Cal,dry), default address and output enablement
   NOTE: ESPHome has no method for dry calibration: you would have to use send_custom("Cal,dry"), which does not parse the response or adjust the delay. Review the EC datasheet before designing the master's calibration flow.
   SRC: Not verified: I did not read the EZO-EC datasheet
7. [confirmed] (2) Official I2C alternatives for pH/EC: ufire_ise and ufire_ec
   NOTE: `ufire_ec` (0x3C): temperature_compensation 21°C and temperature_coefficient 0.019 by default; actions ufire_ec.calibrate_probe (solution, temperature) and ufire_ec.reset. `ufire_ise` pH (0x3F): calibrate_probe_low/high and reset. Both accept temperature_sensor.
   SRC: esphome dev@5bbfe12 components/ufire_ec/sensor.py:48-65,99-128; ufire_ise/sensor.py:49-62,93-135; https://esphome.io/components/sensor/ufire_ec/ and /ufire_ise/
8. [confirmed] (2) Analog pH/EC with adc on ESP32: the default attenuation is 0db (~1.1 V)
   NOTE: attenuation defaults to 0db (cap ~1.1V). For 0-3.1V: 12db (11db is deprecated), or auto, which cannot be combined with samples>1 or with raw. samples 1-255, sampling_mode avg/min/max. Factory calibration has been applied since 2021.11. C5/C6/H2 have no ADC2.
   SRC: esphome dev@5bbfe12 components/adc/sensor.py:57-77,116-121; https://esphome.io/components/sensor/adc/ (docs l.34-35,66-73,80-91,107)
9. [partial] (2) The ESP32's ADC2 shares hardware with Wi-Fi
   NOTE: The IDF docs say that Wi-Fi also uses ADC2: adc_oneshot_read protects it and can return ESP_ERR_TIMEOUT (invalid reading). ESPHome accepts ADC2 pins without a warning. I did not measure what happens in ESPHome with Wi-Fi active: for pH/EC, use ADC1.
   SRC: ESP-IDF v6.1, docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/adc/adc_oneshot.html; esphome dev@5bbfe12 components/adc/sensor.py:1
10. [confirmed] (2) ads1115: hub plus sensor platform, with mandatory gain and multiplexer
   NOTE: `ads1115:` (continuous_mode false by default) plus `sensor: platform ads1115` with mandatory multiplexer (A0_GND…) and gain (6.144…0.256); sample_rate 860 by default. Trap: gain sets the full-scale range, but the input can never go above VDD+0.3V.
   SRC: esphome dev@5bbfe12 components/ads1115/__init__.py:20; ads1115/sensor/__init__.py:34-40,76-81; https://esphome.io/components/sensor/ads1115/ (l.79-82,101); se p
11. [confirmed] (2) Analog calibration is done with the calibrate_linear filter, which is fixed at compile time
   NOTE: `calibrate_linear`: method least_squares (default) or exact, minimum 2 points MEASURED -> REAL. The points go in the YAML, so recalibrating means recompiling. To calibrate from the master or the UI: lambda with globals or number. It does not include temperature compensation.
   SRC: docs current@d4e36c1 components/sensor/filter/calibrate_linear.mdx:14-43 (https://esphome.io/components/sensor/filter/calibrate_linear/)
12. [confirmed] (3) pzemac = PZEM-004T V3 over Modbus/UART
   NOTE: V1 is `pzem004t`. UART 9600 plus modbus, address 1 by default, update 60s, action pzemac.reset_energy. Traps: the chip is powered from the AC side and must be powered when the ESP starts. If it does not respond, it does not publish NaN and the old value stays: add a timeout filter.
   SRC: esphome dev@5bbfe12 components/pzemac/sensor.py:33,83-89; pzemac.cpp:22-25,66; pzemac.h:25-28; https://esphome.io/components/sensor/pzemac/ (l.26-27,37-42,93-94
13. [confirmed] (3) Other official platforms for measuring consumption
   NOTE: `pzemdc`, `pzem004t` (V1), `hlw8012` (calibrate current_resistor/voltage_divider; it switches between modes), `cse7766` (4800 8E1, logger baud_rate:0), `bl0942` (4800), `ct_clamp` (current only, from adc; update_interval > sample_duration), `ina219` (DC).
   SRC: docs current@d4e36c1 sensor/ct_clamp.mdx:11,37-42; cse7766.mdx:18,27-33; hlw8012.mdx:69-83; bl0942.mdx:13; components present in esphome dev@5bbfe12 (pzemdc,
14. [confirmed] (4) Official IR climate platforms
   NOTE: ballu, coolix, daikin, daikin_arc, daikin_brc, delonghi, emmeti, fujitsu_general, gree (model mandatory, no receiver), hitachi_ac344/ac424, climate_ir_lg, midea_ir, mitsubishi, noblex, tcl112 (Electrolux/TCL/Fuego), toshiba, whirlpool, whynter, yashima, zhlt01, heatpumpir. All of them require remote_transmitter.
   SRC: https://esphome.io/components/climate/climate_ir/ (docs current@d4e36c1 climate_ir.mdx:18-42); midea_ir new in 2022.1.0 (PR #2847), coolix in v1.13.0
15. [confirmed] (4) heatpumpir adds protocols, including BGH and Philco
   NOTE: `heatpumpir` only runs on Arduino or ESP32. Protocols: bgh_aud, philco_phs32, hisense_aud, midea, gree*, samsung_aqv, panasonic_*, among others. Mandatory: protocol, horizontal_default, vertical_default, min_temperature, max_temperature. It does not support a receiver.
   SRC: esphome dev@5bbfe12 components/heatpumpir/climate.py:21-76,116-123; new in 2021.10.0 (PR #1343)
16. [confirmed] (4) climate_ir runs open loop and does not retransmit the state at startup
   NOTE: control() retransmits the full state on every change. setup() restores the saved state but does not transmit it: after a power cut, the device and the entity can end up different. With receiver_id (only platforms that support it), it follows the original control.
   SRC: esphome dev@5bbfe12 components/climate_ir/climate_ir.cpp:35-70,72-89; climate_ir.mdx:44-50
17. [confirmed] (4) remote_transmitter: non_blocking by default, and the carrier for transmit_raw
   NOTE: pin and carrier_duty_percent are mandatory. `non_blocking` defaults to true from 2025.11.0, and warns if you do not set it. transmit_raw uses carrier_frequency 0Hz by default: for IR, set 38kHz or the LED comes out without a carrier. rmt_symbols default: 64 (ESP32), 48 (C3/S3).
   SRC: esphome dev@5bbfe12 components/remote_transmitter/__init__.py:68-69,83-96,116-127; remote_transmitter.mdx:735-740; changelog 2025.11.0.mdx:37 (PR #11524, breaki
18. [confirmed] (4) Learning an unknown remote: remote_receiver with raw dump, then transmit_raw
   NOTE: `dump: raw` (or pronto/all) logs the list in µs (+mark/−space) at DEBUG level, split over several lines; you have to join them. It is pasted into remote_transmitter.transmit_raw with carrier_frequency: 38kHz. idle 10ms and tolerance 25% by default.
   SRC: esphome dev@5bbfe12 components/remote_receiver/__init__.py:113-114,137; remote_base/raw_protocol.cpp:10-35; https://esphome.io/components/remote_receiver/ (l.33
19. [partial] (4) On ESP32-C3, long AC captures can be truncated with the RMT defaults
   NOTE: On C3, rmt_symbols is 96 by default, and the docs say that on some variants reception is limited to rmt_symbols. A Daikin status frame is 19 bytes (152 bits or more). Unmeasured inference: raise rmt_symbols/receive_symbols. Since the frame carries the whole state, one capture is needed per combination.
   SRC: esphome dev@5bbfe12 remote_receiver/__init__.py:141-161; remote_receiver.mdx:107-124; daikin/daikin.h:40
20. [confirmed] (5) gp8403: 2-channel I2C DAC with 0-5V or 0-10V output
   NOTE: `gp8403:` hub with mandatory voltage (5V or 10V) and model GP8403 (12 bits, default) or GP8413 (15 bits), at 0x58; `output: platform gp8403` with channel 0 or 1. Trap: the range is per chip (both channels share it). setup() only writes the range; the entity sets the value.
   SRC: esphome dev@5bbfe12 components/gp8403/__init__.py:19-38; output/__init__.py:19; gp8403.cpp:22,33-41; https://esphome.io/components/output/gp8403/ ; new in 202
21. [confirmed] (5) Alternative: PWM with ledc plus an external PWM-to-0-10V converter
   NOTE: `ledc` (1kHz by default) plus an external module, which has no component. Adjacent LEDC channels share a timer and cannot have different frequencies. S2/S3/C2/C3 have 14-bit timers. The output base provides min_power/max_power/zero_means_zero. Other DACs: mcp4725, mcp4728, esp32_dac (0-VDD, they do not reach 10V).
   SRC: esphome dev@5bbfe12 components/ledc/output.py:54-57; output/__init__.py:19,52-67; https://esphome.io/components/output/ledc/ (l.18-19,41-44,113-115)
22. [unknown] (5) Electrical compatibility of the 0-10V driver (passive or active) with the GP8403 or the PWM module
   NOTE: Possible unverified trap: some passive 1-10V drivers source current, and the control has to sink it. Confirm with the datasheets of the driver and the module before choosing between DAC and PWM.
   SRC: No source: neither the docs nor the ESPHome code cover it
23. [confirmed] (6) scd4x: ASC enabled by default in ESPHome
   NOTE: `scd4x` at 0x62: automatic_self_calibration true and temperature_offset 4°C by default. measurement_mode: periodic (5s), low_power_periodic (30s), single_shot or single_shot_rht_only (SCD41 only). Actions scd4x.perform_forced_calibration (value in ppm) and scd4x.factory_reset.
   SRC: esphome dev@5bbfe12 components/scd4x/sensor.py:41-46,81-92,143-170; https://esphome.io/components/sensor/scd4x/ (l.44-51,62-69,84-125); new in 2021.10.0 (PR #
24. [confirmed] (6) The SCD4x ASC assumes 400 ppm each week; SCD40 only specifies up to 2000 ppm
   NOTE: The ASC assumes at least 3 min of outdoor air at 400 ppm for each week of operation. Specified range: SCD40 400-2000 ppm; SCD41 and SCD43 400-5000. In a room with enriched CO2: automatic_self_calibration:false plus FRC, and SCD41 if it goes above 2000 ppm.
   SRC: Sensirion SCD4x Datasheet Version 1.7, April 2025, p.1 and 3, section 3.8
25. [confirmed] (6) mhz19: if you do not configure the ABC, the factory setting stays in effect
   NOTE: `mhz19` over UART at 9600. Without automatic_baseline_calibration it sends no command and keeps following the factory ABC (24 h cycle): set it to false. warmup_time 75s by default (returns NAN). detection_range 2000/5000/10000 is stored in the sensor. calibrate_zero requires 400 ppm stable for more than 20 min.
   SRC: esphome dev@5bbfe12 components/mhz19/sensor.py:44-48,70-74,125-180; https://esphome.io/components/sensor/mhz19/ (l.23-26,55-63,72-77)
26. [confirmed] (6) senseair: the ABC is only handled through actions; there is no YAML option
   NOTE: `senseair` over UART at 9600; G+ between 4.5 and 5.25V. Actions: senseair.abc_enable (180 h period by default), abc_disable, abc_get_period, background_calibration and background_calibration_result (400 ppm reference). To turn the ABC off, you have to trigger abc_disable, for example in on_boot.
   SRC: esphome dev@5bbfe12 components/senseair/sensor.py:44,85-110; https://esphome.io/components/sensor/senseair/
27. [confirmed] (7) sht4x: RH is not clamped, and a read failure does not publish NaN
   NOTE: `sht4x`: precision High, heater_max_duty 0 by default (off, max 0.05), heater_power High, heater_time Long; while it heats there are no readings. Traps: RH (−6+125·raw) can give <0 or >100 %. If I2C fails, it only raises a warning and the old value stays: use a timeout filter.
   SRC: esphome dev@5bbfe12 components/sht4x/sensor.py:71-78; sht4x.cpp:15-16,81-122; https://esphome.io/components/sensor/sht4x/ (l.37-39,49-51); SHT4X in v1.18.0
28. [confirmed] (7) sht3xd: heater_enabled leaves the heater permanently on
   NOTE: `sht3xd` at 0x44 (0x45 alternative; SHT85 only 0x44). heater_enabled:true turns it on in setup and never turns it off: it raises temperature and lowers RH. If a read fails, it logs a warning and does a soft reset, without NaN. With IDF and I2C above 50-100 kHz, set a 10ms timeout on i2c.
   SRC: esphome dev@5bbfe12 components/sht3xd/sensor.py:44; sht3xd.cpp:37,55-80; https://esphome.io/components/sensor/sht3xd/
29. [confirmed] (8) switch restore_mode: ALWAYS_OFF by default; RESTORE_* depends on the periodic write to flash
   NOTE: Modes: RESTORE_DEFAULT_OFF/ON, RESTORE_INVERTED_DEFAULT_OFF/ON, ALWAYS_OFF/ON, DISABLED. RESTORE_* saves to preferences and syncs to flash every flash_write_interval (60s by default): a change made less than 60s before the cut is lost. On ESP8266, restore_from_flash is required.
   SRC: esphome dev@5bbfe12 components/switch/__init__.py:46-53,75; switch.cpp:43-63; esphome@533002c components/preferences/__init__.py:19, syncer.h:15; https://esphom
30. [confirmed] (8) gpio switch interlock: pure software, and it has to be declared on every switch
   NOTE: `interlock: [ids]` plus interlock_wait_time (0ms by default). Each switch only turns off the ones in its own list: the group goes on all of them. On reset, the GPIOs can activate the relay before ESPHome runs; the docs recommend a hardware interlock.
   SRC: esphome dev@5bbfe12 components/gpio/switch/__init__.py:12-21,35-42; gpio_switch.cpp:43-75; https://esphome.io/components/switch/gpio/ (l.114-121); interlock des
31. [confirmed] (9) time sntp: at most 3 servers, and the timezone is taken from the PC that compiles
   NOTE: `time: platform sntp`: up to 3 servers (0/1/2.pool.ntp.org by default); if there are several blocks, they are merged. update_interval 15min. Without an explicit timezone it uses the TZ of the PC that compiles: set it. "" means UTC. With a manual IP, you have to configure DNS.
   SRC: esphome dev@5bbfe12 components/sntp/time.py:32,35-80,88-94; time/__init__.py:110-136,345,375,408; https://esphome.io/components/time/sntp/ (l.20-33) and /componen
32. [confirmed] (9) on_time only fires with a valid time and skips events on large jumps
   NOTE: Without a valid time it does not fire. If the time jumps by more than 900 s (sync), the intermediate events are lost; DST is not rescheduled. A node that reboots without Wi-Fi or master has no time: the 48 h backup cannot depend on on_time. Use millis/interval or an RTC.
   SRC: esphome dev@5bbfe12 components/time/automation.cpp:11,20-59; time/index.mdx:39-49,216-221; RTC ds1307, pcf8563, pcf85063, bm8563 and rx8130 present in component
SURPRISES:
- The official `ezo` docs use set_i2c() and send_custom(payload, delay, response_expected), which do not exist in the code (set_address and a single-argument send_custom): copying them does not compile.
- There are official pH/EC components that were not on the list: `ufire_ise` (pH, 0x3F) and `ufire_ec` (isolated EC, 0x3C), with calibration actions and temperature_sensor.
- `heatpumpir` ships the `bgh_aud` and `philco_phs32` protocols, two brands common in Argentina that do not appear in the climate_ir table.
- pulse_meter does not publish the first pulse after a timeout: the 'flow yes' only arrives with the second pulse. Also, timeout:0s passes validation, but according to the code it leaves the sensor almost always at 0.
- remote_transmitter switched to non_blocking=true by default in 2025.11.0 (breaking change), and transmit_raw still defaults to carrier_frequency 0Hz: without an explicit 38kHz, learned IR does not work.
- climate_ir restores the state at startup but does not transmit it, so after a power cut the AC and the entity can end up different.
- The timezone is taken from the PC that compiles if it is not set: compiling on another machine changes the node's local time. Also, on_time skips events if the time jumps by more than 900 s.
- ESPHome leaves the SCD4x ASC enabled by default, but Sensirion (v1.7) assumes it is exposed to 400 ppm every week; in an indoor setting with enriched CO2 that assumption does not hold. MH-Z19 and Senseair have the same problem with their ABC.
- sht4x does not clamp RH (it can publish <0 or >100 %), and neither sht4x, sht3xd nor pzemac publish NaN when communication fails: the master sees old values unless a timeout filter is added.
- The code read is dev 2026.10.0-dev (commit 5bbfe12, 2026-09-13), with modbus heavily rewritten (hooks deprecated in 2026.8.0 that are removed before 2027.2.0). The docs are from the current branch (2026.8.x): there may be differences with the stable version that canopilot compiles.

## G4-windows-build
1. [confirmed] (1) esphome is NOT installed on this machine
   NOTE: Not in uv tools either (only skillspector). It must be installed (pip/uv in a venv) before any esphome compile; nothing in the repo uses it today.
   SRC: Local 2026-09-13: Get-Command/where.exe esphome -> not found; python -m pip show esphome -> 'Package(s) not found'; python -m esphome -> 'No module named es
2. [confirmed] (1) System Python = 3.13.5, compatible with the current ESPHome
   NOTE: uv also has cpython 3.11.15, which does NOT work (<3.12). Careful: developers docs dev-environment says 'Python 3.11 or newer', out of date compared to the pyproject.
   SRC: Local: python --version -> 3.13.5 (py -0p: only one); esphome pyproject.toml:23 @2026.8.2 requires-python '>=3.12.0,<3.15'; docs InstallSelector.astro:287 (esphome
3. [confirmed] (1) PlatformIO: not on PATH but installed (Core 6.1.19)
   NOTE: Same version esphome pins (requirements.txt:12 @2026.8.2 platformio==6.1.19), but that penv is Python 3.11: it cannot host esphome. canopilot's own platformio.ini uses it.
   SRC: Local: where pio -> nothing; %USERPROFILE%\.platformio\penv\Scripts\pio.exe --version -> 'PlatformIO Core, version 6.1.19' (penv Python 3.11.7); platforms espressi
4. [confirmed] (5) g++ available: GCC 16.1.0 MinGW-w64 UCRT, outside the PATH
   NOTE: Alongside it there are cmake, ninja, gdb, mingw32-make. Invoke it by absolute path or set CXX=; tools/test.sh already compiles with -std=c++17 -Wall -Wextra -Wconversion -Werror.
   SRC: Local: where g++ -> nothing; C:\tools\mingw64\bin\g++.exe --version -> 'MinGW-W64 x86_64-ucrt-posix-seh, built by Brecht Sanders, r2) 16.1.0'; -dumpmachine x86_64-
5. [confirmed] (2) esphome compile is natively supported on Windows (no WSL)
   NOTE: CLI install: 'pip install esphome' in a venv. Official support is documented, but NOT run here (read-only). esphome's CI on windows-latest only runs Python pytest, not firmware builds (ci.yml:285-318 dev).
   SRC: https://esphome.io/install/ (InstallSelector.astro:177-178 'Works on Windows 10 and Windows 11', :286-309 pip 'Any operating system with Python 3.12 or newer'; 
6. [confirmed] (2) Since 2026.7.0, ESP32 compiles with the native ESP-IDF toolchain by default, not PlatformIO
   NOTE: YAML key 'esp32: toolchain: esp-idf|platformio' (ADVANCED). It does not reuse ~/.platformio: it downloads its own 'multi-GB' ESP-IDF to %LOCALAPPDATA%\esphome\Cache\idf (framework.py:97-102). Heavy load: ask for OK first.
   SRC: changelog 2026.7.0.mdx:89 '[esp32] Make ESP-IDF the default toolchain' (breaking); esp32/__init__.py:1052 and :1393-1397 @2026.8.2 ('platformio' toolchain depreca
7. [confirmed] (2) MAX_PATH trap: on this machine the default IDF path breaks the build
   NOTE: Symptom: 'bits/c++config.h: No such file' or "cannot execute 'as'". Without touching the registry: ESPHOME_ESP_IDF_PREFIX=C:\ESPHome\idf (short) before the first compile; if it already downloaded, delete the dir and reinstall.
   SRC: Local: HKLM\...\FileSystem LongPathsEnabled=0; default path 46 chars +245 = 291 >260. esphome espidf/framework.py:94,102,121,141-175 @2026.8.2
8. [confirmed] (3) platform: host does NOT work natively on Windows (only Linux/macOS or WSL)
   NOTE: host uses platform 'platformio/native' (host/__init__.py:55) with the system gcc from PATH (there is none here). Even when compiling, random_bytes calls exit(1) without /dev/urandom, and prefs ask for HOME. Discard host on Windows.
   SRC: https://esphome.io/components/host/ host.mdx:6-7 'known to work on MacOS and Linux. On Windows WSL...' (d4e36c1); esphome dev 5bbfe12: host/helpers.cpp:20 /dev/
9. [confirmed] (4) external_components local: syntax type: local + path, relative to the YAML
   NOTE: '- source: {type: local, path: components}' or 'source: components'. path goes through CORE.relative_config_path (the YAML's dir) and must exist. components default 'all' = glob */__init__.py; >100 gives error 'fork'. refresh does not apply to local.
   SRC: https://esphome.io/components/external_components/ (mdx:29-32, 72-84, d4e36c1); config_validation.py:2663-2674 @2026.8.2 LOCAL_SCHEMA Required(path): directory 
10. [confirmed] (4) Expected structure: <dir>/<component>/__init__.py + .h/.cpp; folder name = YAML key = C++ namespace
   NOTE: Platforms go as sensor.py/switch.py inside the component. Namespace 'must match the name of the component': cg.esphome_ns.namespace("x") <-> namespace esphome::x in C++.
   SRC: external_components.mdx:86-105 (d4e36c1); https://developers.esphome.io/architecture/components/ index.md:12-20, 86-90, 336-339 (developers.esphome.io 8fb6f9a, 
11. [confirmed] (4) Trap: only the source files at the root of the component's folder get copied into the build
   NOTE: Subfolders (e.g. logic/) are silently ignored in external components. Pure logic: flat in the folder. Tests with main() must NOT go there, or they get compiled into the firmware; FILTER_SOURCE_FILES() in __init__.py excludes files (loader.py:186-191).
   SRC: esphome loader.py:176-218 and :273 @2026.8.2 (recursive_sources=True only for esphome.core.config); const.py:125 SOURCE_FILE_EXTENSIONS {.cpp,.hpp,.h,.c,.tcc,.in
12. [confirmed] (4) Minimal codegen of __init__.py
   NOTE: ns=cg.esphome_ns.namespace('x'); X=ns.class_('X', cg.Component); CONFIG_SCHEMA=cv.Schema({cv.GenerateID(): cv.declare_id(X),...}); async def to_code(config): var=cg.new_Pvariable(config[CONF_ID]); await cg.register_component(var, config); cg.add(var.set_foo(..)). AUTO_LOAD/DEPENDENCIES/MULTI_CONF.
   SRC: developers.esphome.io architecture/components/index.md:42-66, 116-136, 171-181 (commit 8fb6f9a, 2026-09-01)
13. [partial] (5) There is an official C++ test harness on host, but it does not work on Windows or for external components
   NOTE: Tests in tests/components/<comp>/*.cpp, with to_code suppressed by default. It lives in script/ and tests/ of the repo, not in the pip package; it builds with platform host => on Windows it is skipped. It is not an option for Canopilot on this PC.
   SRC: esphome dev 5bbfe12: script/cpp_unit_test.py:18-52 (gtest google/googletest@^1.15.2, ASan/UBSan, host); script/build_helpers.py:452-455 'if os.name == "nt": Ski
14. [confirmed] (5) Practical takeaway: pure C++ logic with no esphome headers, tested with the host g++
   NOTE: Logic headers without esphome/core/*, without Arduino/IDF; a thin Component wrapper that only delegates. Trap: the host is x86_64 (int/long/time_t differ from Xtensa): use fixed-width types, and trying -m32 does not apply on ucrt64; validate on the target with esphome compile.
   SRC: Inference from earlier claims + local evidence: Canopilot tools/test.sh already does exactly this with C:\tools\mingw64 g++ 16.1.0; host and cpp_unit_test do not run
SURPRISES:
- PlatformIO Core 6.1.19 and g++ 16.1.0 ARE on the PC but outside the PATH (%USERPROFILE%\.platformio\penv and C:\tools\mingw64\bin): where/Get-Command give a false negative.
- Since ESPHome 2026.7.0 the ESP32 no longer compiles with PlatformIO but with native ESP-IDF (PIO deprecated, removed in 2027.2.0): the ~/.platformio cache is not reused and the first compile downloads several GB to %LOCALAPPDATA%\esphome\Cache\idf.
- LongPathsEnabled=0 on this machine: with the default path the IDF toolchain projects 291 chars (>260) and fails with cryptic errors; setting a short ESPHOME_ESP_IDF_PREFIX avoids touching the registry (which would be ASK).
- External components silently ignore subfolders: only the .cpp/.h files at the component root get copied; and any test .cpp with main() left there would go into the firmware unless FILTER_SOURCE_FILES excludes it.
- ESPHome's official C++ test harness (cpp_unit_test.py) is explicitly skipped on Windows and does not ship in the pip package.
- developers.esphome.io says 'Python 3.11 or newer' but the pyproject requires >=3.12; and it links to the old URL guides/installing_esphome.
- There was already a clone at oss/esphome that was not mine (another agent); I used oss/esphome-hostchk separately. There, git gc auto-pack left warnings 'unable to unlink .idx' (harmless for reading). Latest stable: 2026.8.2 (2026-08-31); beta 2026.9.0b3; dev 2026.10.0-dev.

## G5-node-backup
1. [confirmed] (1a) If the network drops after an SNTP sync, the ESP32 time component keeps giving a valid time: the clock keeps running and nothing invalidates it.
   NOTE: now() = ::time(nullptr) over boot_time + HR timer. Nothing invalidates it when the network drops, and lwIP retries silently. on_time_sync fires on every sync (every 15 min by default), and the IMMED mode does settimeofday (jumps ±s): measure intervals with millis(), not with epoch.
   SRC: esphome/esphome@533002c (2026-09-13, 2026.10.0-dev; framework default esp-idf, esp32/__init__.py:2058): time/real_time_clock.h:32 (timestamp_now=::time), sntp/s
2. [confirmed] (1b) If the node reboots by software (App.reboot/esp_restart: OTA, reboot_timeout) without a network, the time is kept and now().is_valid() gives true.
   NOTE: Restored time = boot_time (RTC register) + RTC counter, and esp_restart runs before esp_sync_timekeeping_timers. Trap: SNTPComponent::loop calls time_synced() once at boot and, if the time left over is valid, fires on_time_sync WITHOUT a network: do not use it as a 'master alive' signal.
   SRC: esp-idf v5.5.1 docs/en/api-reference/system/system_time.rst:11; esp_timer/src/system_time.c:31; esp_system/esp_system.c:47-53; newlib/src/port/esp_time_impl.c:6
3. [confirmed] (1c) After a power cut (power-on reset) the time is lost: it starts at ~1970 and now().is_valid() gives false until the next sync.
   NOTE: is_valid() requires year>=2019 and fields in range, and time.has_time checks the same. After a power cut without a network, the backup does not know which phase of the 48 h duty it is in: define a safe mode or a phase relative to millis(). Without a network the only way out is an external RTC (ds1307/pcf8563/bm8563 exist in ESPHome).
   SRC: esp-idf v5.5.1 system_time.rst:11 (the power-on reset resets the RTC timer); esphome@533002c core/time.h:82-83 (is_valid: year>=2019), time/real_time_clock.h:50 
4. [partial] (1d) After an unclean reset (panic/WDT) or an OTA, the time keeps going but may be off.
   NOTE: Confirmed in code: after an OTA the RTC retain mem is reset, and Espressif admits 'some drift' (esp_clk.c:107-118). I did NOT verify whether panic/WDT skip the shutdown handler, nor how much error the 150 kHz RC adds: unknown. I also did not verify what a brownout does to the RTC.
   SRC: esp-idf v5.5.1 esp_hw_support/esp_clk.c:101-118 (identical in v5.5.5); newlib/src/port/esp_time_impl.c:93-109
5. [confirmed] (1e) Trap: without a network, the node reboots every 15 min by default (reboot_timeout of wifi and of api).
   NOTE: Default 15min in both. api reboots if no API client connects within 15 min: the master speaks REST, so a node with api: reboots by itself every 15 min even when it has a network. Set reboot_timeout: 0s on wifi and api. The time survives (it is a software reboot); the backup's state in RAM does not.
   SRC: esphome@533002c wifi/__init__.py:495, wifi/wifi_component.cpp:907-921, api/__init__.py:308, api/api_server.cpp:151-155
6. [confirmed] (2a) With the ESP32 awake, the system time comes from the high-resolution timer (APB_CLK, from the main crystal), with drift < ±10 ppm. The RTC source only matters in sleep and for the time left after a reset.
   NOTE: ±10 ppm = ≤0.86 s/day ≈ 1.7 s over 48 h: irrelevant for an hourly duty. It is Espressif's spec figure, not a measurement of the module. The RTC source only matters in sleep and for the time after a reset. ESPHome (esp32/__init__.py) does not touch LIBC_TIME_SYSCALL or RTC_CLK_SRC.
   SRC: esp-idf v5.5.1 system_time.rst:11-22 (identical in v5.5.5); newlib/Kconfig:103-105 v5.5.1 / :132-134 v5.5.5 (default LIBC_TIME_SYSCALL_USE_RTC_HRT); esphome@5330
7. [confirmed] (2b) On ESP32 the default RTC source is the internal 150 kHz RC. The alternatives are an external 32 kHz crystal, an external oscillator, or the internal 8.5 MHz/256.
   NOTE: Espressif gives no ppm for the RC; it only says 'affected by temperature'. To change it: sdkconfig_options CONFIG_RTC_CLK_SRC_EXT_CRYS: y (with a crystal on 32K_XP/XN). On a node that does not sleep, it only improves the time left after an unclean reset, not the drift while awake.
   SRC: esp-idf v5.5.1 esp_hw_support/port/esp32/Kconfig.rtc:1-33 (identical in v5.5.5); system_time.rst:34-42
8. [confirmed] (2c) Espressif asks that the 40 MHz main crystal have ±10 ppm accuracy.
   NOTE: It is a design requirement (crystal tolerance), not a guarantee of thermal stability or of aging of the module you buy. For a hot grow room, measure the real drift against SNTP on the bench before assuming it.
   SRC: espressif/esp-hardware-design-guidelines master docs/en/schematic-checklist.rst:496,528,548 (latest commit 2026-08-31); https://docs.espressif.com/projects/esp-
9. [confirmed] (3a) A component observes a switch's changes with Switch::add_on_state_callback.
   NOTE: template<F> add_on_state_callback(F&&), signature void(bool). It runs inside publish_state only if the state changed (Deduplicator), with the logical state (inversion applied) and after the restore save. It also fires with your own turn_on/off: you need an origin flag.
   SRC: esphome@533002c switch/switch.h:96-98,139; switch/switch.cpp:57-70; core/helpers.h:1882-1893 (Deduplicator)
10. [confirmed] (3b) The component controls the switch with turn_on()/turn_off()/toggle()/control(bool). write_state() is protected.
   NOTE: Public: turn_on(), turn_off(), toggle(), control(bool); write_state() is protected. The master's REST commands are deferred to the main loop (defer), so the callback runs in the loop. Do not call turn_on() inside the callback without defer (reentry into publish_state).
   SRC: esphome@533002c switch/switch.h:64-79,133; switch/switch.cpp:12-31; web_server/web_server.cpp:750-759
11. [confirmed] (3c) In codegen it is referenced as switch.Switch. restore_mode starts at ALWAYS_OFF, and the RESTORE_* modes save to preferences on every change.
   NOTE: Python: cv.use_id(switch.Switch) + await cg.get_variable(). restore_mode default ALWAYS_OFF (starts OFF after a reboot). With RESTORE_* every change queues a save to NVS: it adds wear and is lost if the power cuts before the flash_write_interval.
   SRC: esphome@533002c switch/__init__.py:40-41,75; switch/switch.cpp:33-42,62-63
12. [confirmed] (4a) A node can use sntp against a LAN IP: servers accepts an IP literal and lwIP resolves it without DNS.
   NOTE: servers: ['192.168.x.y'] validates (cv.domain accepts an IP) and lwIP does no DNS for literals. Maximum 3 in YAML. The interval is the time's update_interval (15 min by default), and IDF enforces a minimum of 15 s. With no answer, it retries every 15 s with exponential backoff up to 150 s.
   SRC: esphome@533002c sntp/time.py:92-94, config_validation.py:1506-1513; esp-lwip@ebabd6d (IDF v5.5.1 submodule) src/core/dns.c:1765-1766; esp-idf v5.5.1 lwip/por
13. [partial] (4b) In esp-idf, CONFIG_LWIP_SNTP_MAX_SERVERS defaults to 1, so the 2nd and 3rd servers are silently ignored.
   NOTE: I did not find in esp32/__init__.py, sntp/ or wifi/ at 533002c that ESPHome raises CONFIG_LWIP_SNTP_MAX_SERVERS (IDF default 1; an idx>=max is silently ignored): probably only the 1st server counts. Put the master's IP first, or sdkconfig_options: CONFIG_LWIP_SNTP_MAX_SERVERS: '3'.
   SRC: esp-idf v5.5.5 components/lwip/Kconfig:1127-1129 (v5.5.1 :1113-1115); esp-lwip@ebabd6d src/apps/sntp/sntp.c:921-930 (identical in fd432e4/v5.5.5); github.com/esp
14. [confirmed] (4c) There is no ready SNTP server in either ESPHome or lwIP. For the master to serve time, it has to implement its own UDP/123 responder.
   NOTE: Reply: 48 bytes, mode 4, stratum≠0 (0=KoD), transmit timestamp at offset 40 (1900 epoch). IDF builds with SNTP_CHECK_RESPONSE=0 and COMP_ROUNDTRIP=0: it does not validate originate, port, or compensate RTT. Copy the originate anyway. A master without valid time must not respond.
   SRC: esphome@533002c tree esphome/components (the only *ntp* is sntp, the client); esp-lwip@ebabd6d src/apps (no NTP server), src/apps/sntp/sntp.c:3,92,106,110,114,2
15. [confirmed] (4d) Through the native API, the homeassistant time sets the node's clock with the response from the API client, via set_epoch_time().
   NOTE: The node asks the API client for the time when it authenticates and on every update(); set_epoch_time() is public. But it requires a native API client (protobuf+Noise) on the master: expensive. It serves as a pattern: a subclass of RealTimeClock that exposes synchronize_epoch_() (protected).
   SRC: esphome@533002c homeassistant/time/homeassistant_time.h:14, homeassistant_time.cpp:15; api/api_connection.cpp:1202-1204,1793
16. [confirmed] (4e) You can send date/time to the node through the web API with a datetime, but the template datetime does not set the system clock.
   NOTE: POST /datetime/<name>/set?value=YYYY-MM-DD HH:MM:SS exists in the code (the web-api doc does not list it), but the template datetime only fires set_action with local time without TZ: it does not touch the clock. There, call settimeofday() or your RTC. Do not use number: float32 rounds the epoch to 128 s.
   SRC: esphome@533002c web_server/web_server.cpp:1315-1343; core/time.cpp:137-143; template/datetime/template_datetime.cpp:56-89; time/real_time_clock.h:42; number/num
17. [confirmed] (5a) flash_write_interval (default 60s) batches the writes: save() only queues in RAM and sync() writes to NVS only what changed.
   NOTE: Default 60s. save() only queues in RAM; sync() calls nvs_set_blob only if the blob changed (memcmp). on_shutdown syncs on an orderly reboot; a power cut loses up to one interval. For the hourly profile you can call global_preferences->sync() right after the save.
   SRC: esphome@533002c preferences/__init__.py:19; preferences/syncer.h:15-16; esp32/preferences.cpp:72-90,219-268,271-290; esphome-docs@d4e36c1 components/preferences
18. [confirmed] (5b) Saving a 48 h profile every hour to NVS is far from the size and wear limits.
   NOTE: Blob ≤508000 B; entry of 32 B, 126 per 4 KB page; NOR endures ~100k erases. 48 h profile at 1 bit/min = 360 B ≈ 14 entries. 24 writes/day ≈ 2.7 erases/day spread over ~111 pages (NVS 0x70000): negligible wear (my estimate).
   SRC: esp-idf v5.5.1 (=v5.5.5) docs/en/api-reference/storage/nvs_flash.rst:22,58,230; docs/en/api-guides/file-system-considerations.rst:168; espressif/esp-faq nvs.rst
19. [confirmed] (5c) Traps with preferences: if the struct's size changes it does not load, and RTC storage is small and volatile.
   NOTE: make_preference<T>(hash) stores sizeof(T): if the struct changes between firmwares, load() fails (empty profile), so version the hash. rtc_storage: true gives 256 B in total and does not survive a power cut: it is no use for the 48 h profile.
   SRC: esphome@533002c esp32/preferences.cpp:24-26,40,117-120; core/preference_backend.h:121-127; esphome-docs@d4e36c1 preferences.mdx:23-28
SURPRISES:
- api: it has a reboot_timeout of 15 min by default if no native API client connects (api_server.cpp:151-155). Since the master uses REST, a node with api: reboots every 15 min even when it has a network.
- On ESP32, the system time survives software reboots (esp_restart syncs with the RTC before rebooting), and on startup SNTPComponent fires on_time_sync without a network. Only a power cut (power-on reset) erases it.
- In esp-idf LWIP_SNTP_MAX_SERVERS defaults to 1, and in the code I reviewed ESPHome does not raise it: it is likely that of the 3 servers only the first is used.
- The ESP-IDF SNTP client is built with SNTP_CHECK_RESPONSE=0: it does not check the source IP/port or the originate timestamp. Any device on the LAN that answers on UDP/123 can change the node's time.
- The template datetime (including POST /datetime/<name>/set) does not touch the system clock; synchronize_epoch_ is protected. Using a number to send the epoch loses precision (float32, steps of 128 s).
- The IDF sources I read are v5.5.1, but ESPHome recommends 5.5.5. I compared the cited files (time.c, esp_time_impl.c, esp_clk.c, sntp.c, system_time.rst, Kconfig.rtc, nvs_flash.rst, lwIP sntp) and they are identical except for Kconfig lines and picolibc changes.
