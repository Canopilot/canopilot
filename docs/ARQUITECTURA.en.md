[Español](ARQUITECTURA.md) · **English**

# Canopilot — architecture

How what [SISTEMA.md](SISTEMA.en.md) describes is built.

**Verified technical basis.** Every claim about ESPHome, Shelly, Tasmota or ESP-IDF comes from
[referencias/verificacion-esphome-2026-09-13.md](referencias/verificacion-esphome-2026-09-13.en.md) (groups G1-G5,
checked against code and official docs); the `Gx.y` references in this file point there.

**Pinned version: ESPHome 2026.11.3**, ESP-IDF framework. Updating requires re-verifying §9.

---

## 1. Map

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

## 2. What ESPHome provides and what we provide

| From ESPHome (not rewritten) | Ours |
|---|---|
| WiFi, OTA, logger, mDNS, NVS/preferences, base HTTP server, PSRAM | `cp_core`: pure C++17 logic, tested on the PC |
| Drivers: `sht4x`, `sht3xd`, `scd4x`, `mhz19`, `senseair`, `pzemac`, `gp8403`, `ledc`, `remote_transmitter`, `climate_ir`/`heatpumpir`, `pulse_meter`, `ufire_ise`/`ufire_ec`/`ezo`/`ads1115`, `bh1750`, `aht10`, `htu21d`, `bme280_i2c`/`bme280_base`, `bmp280_i2c`/`bmp280_base`, `scd30`, `gpio` | `cp_master`: thin wrapper of the master (network, web, SD, NVS, SNTP) that delegates to `cp_core` |
| `web_server` on the nodes: REST + SSE | `cp_node`: thin wrapper of the node (heartbeat, 48 h fallback) |
| — | YAML recipes, master SPA web, simulator |

**Rule:** if something exists in ESPHome, it is used; `cp_*` only covers what does not exist.

## 3. Repo structure

```text
canopilot/
  README.md
  docs/                    SISTEMA · ARQUITECTURA · HARDWARE · PUESTA-EN-MARCHA · PRUEBA-LARGA · API · ATAJOS · DESARROLLO · ZIGBEE · PLANTILLAS-CICLO · referencias/
  components/
    cp_core/               pure logic, FLAT (see trap T-plano), no ESPHome/IDF headers
    cp_master/             __init__.py + flat .h/.cpp; AUTO_LOAD: cp_core
    cp_node/               __init__.py + flat .h/.cpp; AUTO_LOAD: cp_core
    pca9554_caliente/      ESPHome's PCA9554 with hot start (the Power node's S3 variant)
  Nodos/                   one node per folder: recipe, README, PINOUT, schematic and bench web page
  recipes/                 master.yaml, master/, packages/, secrets.example.yaml
  test/                    host tests of cp_core (outside components/: they never enter the firmware)
  web/                     source of the master's SPA; the build embeds it gzipped in cp_master
  sim/                     fake devices and the master compiled for the PC
  artifacts/               sources of the nodes' bench web pages (tools/webs.py)
  tools/                   test.sh, compile_all, flash.ps1, diagramas/, sincronizar_nodos.py, build_web.mjs…
  third_party/             ArduinoJson and cpp-httplib, host only
```

- **T-plano (verified, G4.11):** ESPHome copies to the build **only the root-level sources** of each
  component; subfolders are silently ignored. `cp_core` is flat, with module prefixes
  (`rules.h`, `phase.cpp`…).
- `cp_core` as a component without config, auto-loaded by the other two: a pattern used by
  utility components in ESPHome's core.

---

## 4. Master — `cp_master`

### 4.1 Hardware

- **ESP32-S3 N16R8** (16 MB flash, 8 MB PSRAM) + microSD module over SPI.
- With octal PSRAM, **GPIO26-37** are taken (G1.21): do not use them.
- PSRAM is used only through capabilities: `new`/`std::vector` do **not** use it (G1.20). Large buffers
  (short-chart ring) with `heap_caps_malloc(n, MALLOC_CAP_SPIRAM)`.
- A classic ESP32 works with less memory; the design does not depend on the S3.

### 4.2 Threads

| Where it runs | What |
|---|---|
| ESPHome **main loop** | all of `cp_core`'s logic, NVS, SD |
| **`cp_net` task** (own FreeRTOS task) | `esp_http_client`: SSE to nodes, REST commands, polling of Shelly/Tasmota, Telegram |
| ESPHome **httpd task** | handlers of the master web |

- The `cp_net` task and httpd talk to the loop **only through queues**, or via `defer()` from httpd
  (G1.5). An HTTP handler never touches the engine, NVS or the SD directly.
- **Do not use the `http_request` component**: it is synchronous in the main loop and can freeze it for seconds
  (G1.17, G2.20). Since without it ESPHome drops `esp_http_client` from the build, `cp_master` includes it by hand
  (T23).
- Declare sockets with `socket.consume_sockets(n, "canopilot")` in the component's validation
  (G1.18).

### 4.3 Discovery and onboarding

- `mdns_query_async_new` + `mdns_query_async_get_results` in `loop()`, non-blocking (G1.13). It looks for:
  - `_esphomelib._tcp` (ESPHome with `api:`);
  - `_http._tcp` with ESPHome TXT (no `api:`);
  - `_shelly._tcp` (Gen2+).
- **Tasmota does not appear over mDNS** (it ships with it off, G1.14/G2.19) → manual onboarding by IP. On Tasmota
  ≥15.5, the master web also shows the `SetOption128 1` instruction (G2.17).
- A discovered device stays **"new"** until the user confirms it and assigns it
  **room, role, and which entity each thing is**. Only confirmed devices receive commands and heartbeat.
- **A "new" device is read, but not commanded:** it is polled read-only so the onboarding card shows its
  entities, with lower priority than confirmed ones and at most every 60 s (factory default).
- **Port of an ESPHome device:** with `api:`, the node announces `_esphomelib._tcp` on the API port (6053,
  `mdns_component.cpp:96`), which does not speak HTTP. The port of `_http._tcp` from the same host is used; if it
  did not appear, 80. The port in the SRV of `_esphomelib` is ignored.

### 4.4 Device drivers

`DeviceIo` interface in `cp_core`; ESPHome, Shelly and Tasmota in both masters; Zigbee2MQTT on the host:

- **EsphomeDriver**
  - **States:** **one** SSE connection `/events` per node; the initial dump serves as resync.
  - **Dead node:** ~30 s without `ping` (it arrives every 10 s). Reconnect on its own, because the node's httpd LRU can cut the SSE (G2.4, G2.5).
  - **Commands:** POST only, with `Content-Length` (411 if missing):
    - `/switch/<Nombre>/turn_on|turn_off`;
    - `/number/<Nombre>/set?value=`;
    - **Node settings** (`GET /cp/api/devices` → `settings[]`, `POST /cp/api/devices/setting {device, entity, value}`):
      a `number/*` or a `switch/*` with `entity_category` config (the initial dump carries it). Each setting
      has `kind` (`number` | `switch` | `button`) in addition to the usual fields (`entity`, `name`, `value`, `unit`, `min`,
      `max`, `step`, `config`). A config switch is 1 (ON) or 0 (OFF), with no limits, and it is changed with `value` 1 or 0
      (any other number gives 400) → `POST /switch/<Nombre>/turn_on|turn_off`. **It is never an output**: it does not enter
      `seen` (what is offered to link in Devices) and `output_link` rejects it. A common switch, without a config
      category, is still an output and is not a setting. A config `button/*` such as «Calibrar CO2» (calibrate CO2) is a setting with no
      value: `value` is ignored → `POST /button/<Nombre>/press`; it does not enter `seen` either. A `text_sensor/*` with `entity_category` 2 (diagnostic), such as «Calibracion CO2» (CO₂ calibration), is not a setting: it goes to `diagnostics[]` of `GET /cp/api/devices` (`entity`, `name`, `value` = last text state), at most 8 per device. Without a category and unknown, it is not a diagnostic; a device rename keeps it.
    - `/light/<Nombre>/turn_on?brightness=0..255`;
    - `/climate/<Nombre>/set?mode=COOL|HEAT|OFF&target_temperature=X` (`web_server.cpp:1496-1545`,
      mode case-insensitive). The Air page's air conditioner (`aire` role) always goes with `mode=COOL` and its setpoint,
      in a single command. A controller request on a climate entity: turning on with a LOWERS output → `mode=COOL`, with RAISES → `mode=HEAT`, both with `target_temperature` = target
      rounded to the device's `step` and within its range. `step`, `min_temp` and `max_temp` come from the
      **initial dump of the stream** (`list_entities.cpp:81` sends `state_detail_all`, which
      `web_server_idf.cpp:1094-1107` emits as `state`) and are refreshed on every reconnection. If they did not arrive:
      1 °C step and no clamping. If the target changes while the air conditioner is on, the setpoint is resent. **When a node's stream opens** (the climate's initial dump arrives), the master forgets what it sent to that output and resends mode and setpoint on the next tick: `climate_ir` restores the saved mode at boot without transmitting (`climate_ir.cpp:52-56`), so after a node-only reboot the published state matches what was sent, but the physical air conditioner was left off and the difference-based reassertion does not see it. Cost: one redundant IR per reconnection. Turn off → `mode=OFF`.
  - **An air conditioner is not turned on without a mode:** a manual or on/off rule on a climate is not sent; it stays
    `orden no enviada … (un aire se prende con modo)` ("order not sent … (an air conditioner needs a mode to turn on)"). The web offers cool / heat / off.
  - **Command that cannot be built** (role linked to an entity of another type): it is not recorded as
    an action; an event `orden no enviada: <salida> <motivo>` is logged and an alert is raised.
  - **URLs:** `<Nombre>` is the entity's **name**, case-sensitive and URL-encoded. The JSON of
    2026.8 carries `id` in the form `dominio/Nombre` (G2.1-3, G2.7).
  - **Auth:** optional; set `type` explicitly, because the default changes in 2027.1 (G2.6).
- **ShellyDriver**
  - **States:** polling of `GET /rpc/Shelly.GetStatus`, which returns all the `switch:N` in a single request
    (`output`, `apower`, `aenergy.total`). That way unlinked channels also show up, such as the `switch:1` of
    a Plus 2PM. Energy is taken from `aenergy.total`, not from `by_minute` (G2.12).
  - **Commands:** `GET /rpc/Switch.Set?id=N&on=true` (G2.11). An ON to a pump, zone valve or CO₂ valve with a known time adds `&toggle_after=<s>` (seconds left + margin): the device switches itself off if the master is missing. OFF does not carry it.
  - **Auth:** SHA-256 digest if it is active (G2.13).
- **TasmotaDriver**
  - **States:** polling of `/cm?cmnd=Status%2010` (sensors) and `Status%2011` (relays).
  - **Commands:** `/cm?cmnd=Power%20On`.
  - **Auth:** basic, if there is a WebPassword.
  - **Sensor keys:** do not hardcode; they depend on the driver (G2.16-18).
  - **Tasmota IR (`IRHVAC`):** with tasmota-ir firmware (`Status 2` says «(ir)»), the master adds the `IRHVAC` entity
    to the inventory. It takes the Air role; the command carries the brand (chosen on the Air page), power, mode,
    setpoint and `FanSpeed` Auto. It reports no state: the last command with its 200 counts (assumed state).
- **Heartbeat to `cp_node` nodes:** `POST /cp/hb` every **30 s** (factory default). `calef` names the outputs with the
  Heater Function: 6 hexadecimal letters per output, the hash of its name, and it is empty when there are none. Up to 13:
  the body has to fit in the 192 B an already flashed node reads. Those that do not fit, and another output with the same
  hash, go to the history.

#### Native Zigbee2MQTT (master host)

`sim/master_host/main.cpp` is the production master for this integration. It speaks MQTT 3.1.1
over TCP with the local broker (for example Mosquitto on the PC); Zigbee2MQTT connects that broker to
the USB coordinator and the Zigbee network. It does not require Home Assistant. The ESP32 adapter
`components/cp_master` is built without Zigbee transport and declares `supported:false`; no
IDF dependencies or changes to `recipes/master.yaml` are added. Its ESPHome build remains unverified in this work, due to an explicit restriction from the user.

Contract of `GET/POST /cp/api/settings` (additional fields, partial POST):

| Field | Default | Contract |
|---|---|---|
| `mqtt_host` | `""` | Host/IP of the broker; empty disables the transport. |
| `mqtt_port` | `1883` | Integer 1..65535. |
| `mqtt_user` | `""` | MQTT user; up to 256 bytes. |
| `mqtt_password` | `""` | Up to 256 bytes, requires a user; GET returns `"***"` if one exists. POST `"***"` keeps it, `""` clears it. |
| `mqtt_base_topic` | `"zigbee2mqtt"` | Up to 128 bytes, no `+`/`#`, no leading/trailing `/`. |
| `mqtt` | volatile state | GET only: `{supported, connected, last_error, devices_seen}`. Also in `/cp/api/state`. |

Settings are saved with the same settings mechanism. The JSON configuration backup
includes full credentials, such as Telegram's; the normal API masks them. `last_error` contains
local transport labels without payloads or credentials. `devices_seen` counts valid non-Coordinator devices
in the last catalog received (it does not mean they are alive).

The core receives `Master::on_mqtt_message(topic,payload,wall,now_ms)` and transport state through
`on_mqtt_status`; it produces `MqttPublish{topic,payload,output,energizes}` via
`take_mqtt_outbox()`, separate from HTTP requests. No platform socket or header enters
`cp_core`. The host has a dedicated MQTT worker: CONNECT clean session with optional auth,
SUBSCRIBE `<base>/#` QoS0, PUBLISH QoS0 not retained, keepalive 30 s (PINGREQ after 15 s without sending,
PINGRESP timeout 10 s), reconnect with waits of 1/2/4/8/16/30 s. It verifies CONNACK and SUBACK before
announcing connected. It uses the socket support already included by cpp-httplib; no new dependencies.
DNS, connection and handshake run outside the tick mutex; non-blocking publications are
serialized with the API so pauses are respected. There is no command queue during a disconnection.

| Topic | Behavior |
|---|---|
| `<base>/bridge/devices` retained | List: skips Coordinator, creates NEW by `ieee_address` (stored in `host`), keeps onboarding/links if `friendly_name` changes (stored in `name`). Registry port 1883 identifies this driver; the broker's effective port is the global setting. |
| `<base>/<friendly_name>` | Partial JSON: only confirmed links receive sensors/observations; NEW devices are only seen during onboarding. Accepts `/` inside friendly_name. |
| `<base>/<friendly_name>/availability` | JSON `{"state":"online/offline"}` or legacy text. Online marks alive; offline invalidates signals/observations and marks silence immediately. A later retained state does not revert an explicit offline. |
| `<base>/<friendly_name>/set` | Property JSON with its original `value_on`/`value_off`, keeping strings, booleans or numbers. Sending does not count as an observation. |

`definition.exposes` walks `features` up to depth 8. Binary with `access & 2` is an output;
numeric is a sensor with a unit, even if it is settable (it is not offered as a setting). Switch/light wrappers
use flat properties; composite uses dotted paths and nested JSON. Enum/text/list
and read-only binary are not included. `GET /cp/api/devices` returns `seen`, normalized `exposes`
(`property,type,output,unit,value_on,value_off`) and `alive` for Zigbee. Metadata and links persist
so outputs can be rebuilt on restart; the catalog does not invent life or physical state. Limit of 64
devices and 64 entities/device; the retained list does not use the mDNS limit of 8 onboardings/minute.
MQTT messages up to 1 MiB; invalid or foreign JSON is ignored. Sensors keep the existing
180 s expiry. Changing broker/credentials/base drops the connection and discards pending commands.

Onboarding: discover, `POST /devices/confirm` with the `exposes` properties as `entity`, assign
room keys/roles. They take part in the same arbitration, controllers, rules and `<salida>_duty`.
They have no `cp_node`, heartbeat or autonomous fallback. Disconnecting the broker invalidates data and observation;
QoS0 and the lack of local protection do not guarantee that an OFF reaches a real load.
TCP has no TLS: the configuration is intended for the local network broker; it does not implement QoS1/2 or MQTT5.

Contract sources: [Z2M topics](https://www.zigbee2mqtt.io/guide/usage/mqtt_topics_and_messages.html),
[exposes](https://www.zigbee2mqtt.io/information/exposes.html),
[availability](https://www.zigbee2mqtt.io/guide/configuration/device-availability.html),
[MQTT 3.1.1](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html).
Plan and limits of the local implementation: ZIGBEE-IMPLEMENTACION.
Tests: `test/test_zigbee.cpp`, mini broker + plug/power, temperature/RH and soil in
`sim/devices/zigbee.h`, onboarding/ON/state/OFF/reconnect/keepalive walkthrough in `sim/e2e.sh`.

### 4.5 Engine

- Evaluates in `cp_core` with a **1 s** tick. Model in §6.
- **Every action carries its cause:** rule N, controller X, manual, fallback.

### 4.6 Persistent configuration

- Direct NVS with its own **`canopilot` namespace** (G1.9): one blob per section (devices,
  rooms/phases, controllers, rules, settings), with a version byte and length.
- Do not use `make_preference`: it requires a fixed length and defers to NVS for up to 60 s (G1.6-7).
- Writes from the loop, with an explicit commit.

### 4.7 Data on SD

- **Mount:** `esp_vfs_fat_sdspi_mount`. In `to_code`: `include_builtin_idf_component` for
  `fatfs`, `wear_levelling`, `sdmmc` and `esp_driver_sdspi`, plus `require_fatfs()` and
  `require_vfs_dir()` (G1.11).
- **File:** one CSV per day, `/sd/cp/AAAA-MM-DD.csv`, with columns
  `ts,room,kind,id,value,cause,min,max,n` (`kind` = sensor|state|event|action). `ts` carries the local time
  offset.
- **Sampling:** each sensor, one row per minute with the mean in `value` and `min`, `max` and `n` (the readings
  received); states, events and actions as they occur. A row the SD card or the disk does not accept waits in memory
  and is retried in order; on the ESP32, every 30 s and 8 rows at a time, so the loop is not held up. A restart loses the
  waiting ones. A binary (`binary_sensor`) publishes only on change: it
  leaves a row only in the minutes with changes, with cause `binary`, and its silence is not a gap.
- **Gaps and boots:** if a sensor stops arriving or sends NaN, the event `sensor:<key>,gap` is written (cause
  `expired`, `nan` or `unavailable`), and `recovered` when it comes back. With the first valid time of each boot,
  `master,arranque` (boot) with the version as the cause. A long test's report comes from there:
  `python tools/informe_prueba.py <folder with the CSVs>` (boots, silences, each sensor's coverage, unconfirmed
  commands, interventions and alerts).
- **Export:** `GET /cp/api/export?date=AAAA-MM-DD`.
- **No SD:** it is recorded only in a RAM/PSRAM ring for the short chart, and the web raises an alert. It is not
  an error that stops anything.

### 4.8 Time

- **Master's time sources, in order:**
  1. Internet SNTP;
  2. RTC (upgrade);
  3. **the phone**: the web sends the browser's time when it is opened.
- **No valid time:** time-based rules and scheduled phase transitions pause. In schedule mode, lights
  that are already on finish the current period using elapsed monotonic time since the last valid
  clock reading. They turn off at the end and stay off until the clock returns. After a restart
  without valid time, or in a continuous-light phase with no scheduled end, the master keeps the
  lights off. Estimated time recovered after a restart also leaves the lights off. Status shows
  the time remaining until that cutoff. Light rules use the same period, including the off transition
  and offsets relative to it. If the
  schedule calls for the lights to turn on when valid time returns, the master resends the DIM level.
- **Answer SNTP UDP/123 for the nodes:**
  - 48 bytes, mode 4, stratum ≠ 0 (G5.14);
  - **only answers with a valid time**;
  - neither ESPHome nor lwIP provides one.
- **Fixed time zone** in the YAML (`America/Argentina/Buenos_Aires`). If it is not set, it takes the zone of the
  PC that compiles (G3.31).

### 4.9 Telegram

- Alert queue; HTTPS `esp_http_client` from `cp_net`. The IDF certificate bundle covers
  `api.telegram.org` (G1.15).
- Token and chat in settings (NVS).
- The same alert is sent at most **1 time every 10 min** (factory default).

### 4.10 Master web

- **Lightweight SPA:** vanilla JS + CSS, no framework. `tools/embed_web.mjs` compresses it with gzip into a
  header, served from flash with `beginResponse(...)` + `Content-Encoding: gzip` (G1.3).
- **JSON API** under `/cp/api/…`, with its own prefix because `web_server` keeps `/` (G1.1):
  - **GET and POST** only (G1.4);
  - JSON bodies come in through `handleBody` in chunks;
  - use `url_to(buf)`, not `url()` (G1.2).
  - **Controllers:** `GET /cp/api/controllers` returns `{controllers: [...]}`;
    `POST /cp/api/controllers` validates, replaces and saves that list. Each controller has a stable
    `id` and an optional `name` (default `""`). Leading and trailing spaces are trimmed;
    the maximum is **40 UTF-8 characters**, and exceeding it returns **400** with a message in Spanish
    without changing the configuration. Empty means the web derives the name. The GET and the
    persisted configuration include `name`; earlier files without that field load
    with an empty name. Alerts use the name if it is set, or the `id` as a fallback.
    Causes keep `controlador:<id> (<motivo>)` and append the name afterwards, if there is one;
    alert keys and claimants keep using the `id`.
  - **History for P4:** `GET /cp/api/history?keys=clima1/temp,clima1/rh,clima1/vpd&hours=24`.
    `hours` is required in this mode and only accepts `6`, `24` or `168`; any other value
    returns **400**. Without a valid time it returns **409**. `keys` is a list of keys
    separated by commas (up to 16 distinct, 128 bytes per key; repeats are deduplicated).
    An unknown key returns `[]`; without keys only events are queried.
    Response: `{hours, from, to, bucket_s, sample_s, series: {"clima1/temp": [[epoch, average], ...]},
    events: [[epoch, id, value, cause], ...]}`. `from` and `to` are the UTC epoch of the range
    inclusive, ending at the time of the request. Each series has up to **360** points:
    buckets of **60 / 240 / 1680 s** for 6 h / 24 h / 7 d, anchored at `from`.
    `sample_s` is how often the history saves a sample (60 s), not the bucket.
    The point's epoch is the start of its bucket; the last one includes `to`. The finite numeric
    samples are averaged, empty buckets are omitted and points are sorted by time.
    `events` includes `event` and `action` records from all outputs, without filtering by
    the sensor keys; it keeps value and cause (it does not represent physical confirmation).
    The order of events is not guaranteed; the consumer can sort them by epoch.
    The ring takes priority over the CSV for samples with the same key and timestamp;
    actions/events present in both RAM and disk are returned only once.
    `DataLog::read_day(day, callback)` lets each local file be read day by day;
    by default it returns `false` (not available). PC uses the data directory (`datos/`)
    and ESP32 `/sd/cp/`. The reader holds only one CSV record (maximum **4096 bytes**) and
    the accumulators; it does not load whole files. The response does take memory
    proportional to the returned points and events. It tolerates quoted CSV fields,
    discards invalid records, empty timestamps and the last row without a newline.
    It converts the local timestamp using the offset of the request's `WallTime`: it requires
    keeping the same fixed time zone on the master (§4.8; the CSV does not store historical offsets).
    Missing days or unavailable reads leave gaps; without storage, only the ring samples and the last 256 actions / 256 events in RAM survive.
    **Compatibility:** without `keys` or `hours` parameters, `/cp/api/history` keeps the
    short action history with `key`, `since`, `limit`, `actions` and `starts`.
- **Proxy:** the browser never talks directly to a node, because ESPHome ≥2026.7 answers 403 to
  cross-origin requests (G2.8). Everything goes through the master.
- **Password:** on a new installation (no saved configuration) `cp_core` enables user `admin` and password
  `canopilot`, and saves them. The ESP32 master registers the web UI with `add_handler`, and the httpd → loop
  queue passes the `Authorization` header to the API.
- **WiFi from the web:** `save_wifi_sta` does not reconnect if there is already a connection (`wifi_component.cpp:1275-1288`).
  Saving answers "el master se reinicia en la red nueva" ("the master restarts on the new network") and reboots from the loop 2 s later
  (`App.safe_reboot`). `master.yaml` has `wifi: ap:` with password from `secrets` + `captive_portal:`:
  if the new network does not connect, it brings up its own network to fix the password.
- **Texts:** in Spanish, in a separate table.

---

## 5. Node — `cp_node` and recipes

### 5.1 Common base of every recipe (`recipes/packages/cp-node-base.yaml`)

- **Network:** `wifi:` with `reboot_timeout: 0s`.
- **Optional HA:** if there is an `api:`, also `reboot_timeout: 0s`. The master speaks REST, so without
  this the node reboots every 15 min (G5.5).
- **Web:** `web_server:` (REST + SSE).
- **Time:** `time: sntp`, with the **master's IP first** and `pool.ntp.org` after it, and
  `sdkconfig_options: CONFIG_LWIP_SNTP_MAX_SERVERS: "2"`. With the IDF default only the
  first server counts (G5.12-13).
- **Time zone** fixed.
- **Outputs:** `restore_mode: ALWAYS_OFF`, which is the default anyway (G3.29).
- **Sensors:** `filter: timeout`. `sht4x`, `sht3xd` and `pzemac` **do not publish NaN** when they fail, and
  the master would see stale values (G3.27-28, G3.12).
- **Component:** `cp_node` with the list of outputs it covers in fallback mode.

### 5.2 `cp_node`

- **Heartbeat:** `POST /cp/hb` handler on `web_server_base`. Stores `millis()` of the last heartbeat. `calef` goes to
  NVS only if it changed, and an empty one erases what was saved. A heartbeat without `calef` (an earlier master's), with
  a damaged one or with an unreadable body leaves it alone.
- **State:** `GET /cp/node` returns `mode`, `outputs` and `project` (the firmware project: adding by IP names the device
  after its type). Older firmware has no `project`.
- **Recorder:** `add_on_state_callback` on each listed output (G5.9). While the master is
  alive, it records the on-time per **15 min slot** (96 per day) for the **last 2 days**.
  - It does not record what it itself replays in fallback: it uses an origin flag. After a restart it records
    nothing until the first heartbeat: those switched-off outputs are not history.
  - Persists **every hour** to its own NVS, with a versioned key. Wear is negligible (G5.18).
- **Fallback:**
  - **Entry:** no heartbeat for **180 s** (factory default), with or without time.
  - **What it does:** in each slot it turns the output on for its fraction of the slot, at the start of the
    slot. It uses the average of the 2 previous days; with neither (from the third day without a master), the last
    recorded day for that slot, with no limit. A slot seen only in part (less than 95 %) does not count, and never
    overwrites the last complete one. An output named in `calef` always stays off.
  - **With estimated time after a restart:** listed light and irrigation outputs follow the profile.
    Without even an estimate, they stay off. In both cases CO₂ outputs stay closed and outputs of
    type `otra` replay their average duty cycle.
  - **Power node:** both boards keep the Lamps group outside the profile and do not restore it to ON
    at boot: it starts off. The dimmer on the classic Power node participates in the profile as a light output.
  - **Heartbeat returns:** it leaves fallback and the master reasserts its own state.
- **Scope v1:** on/off outputs only. Dim, IR and numbers **are not replayed**: they stay at their last
  state.

### 5.3 Recipes

| Recipe | ESPHome components |
|---|---|
| `recipes/master.yaml` | `cp_master`, `psram`, `web_server_base` |
| `Nodos/<Nodo>/<nodo>.yaml` | `cp_node` plus each node's own components (see its README) |

**Power node: three boards.** The reference one is an ESP32-WROOM-32 with an 8-relay module and a 4-relay one
(`Nodos/Potencia/potencia.yaml`; channels in its README). The `potencia-s3.yaml` variant is for a Waveshare
ESP32-S3-ETH-8DI-8RO: 10 A relays with NO/NC via a TCA9554 at 0x20 (I²C SDA 42, SCL 41), W5500 Ethernet,
8 isolated inputs on GPIO4-11 and RS485 on 17/18. Differences from the WROOM:
- without an expander there is no hot start: an OTA or a reboot releases the relays for a few seconds. On both boards
  the lamps turn off on purpose at every boot (they never restore an ON) and come back staggered when the master asks
  for them;
- the polarity of the relay module is a substitution, and it must be tested on the bench before wiring.

`potencia-s3-6ch.yaml` is for the Waveshare ESP32-S3-Relay-6CH: 6 relays on direct GPIO, WiFi, and the door (GPIO4) and the dim (GPIO5) on its H1 header.

Channel numbering of the S3 variant, the 8DI-8RO in `potencia-s3.yaml`. Every channel is a `cp-salida`
and the master assigns the role. The factory lamps are CH1-CH4 on the devkit and CH1-CH2 on the Waveshare boards (CH3-CH4 are added in «Lámparas»), with the relay on NO: with no power, off. What each CH does and whether it is NO or NC is chosen in the master when you add the equipment; the «Puerto de la válvula CO2» selector accepts any channel.

- **Lights:** day and night go through the drivers' `DIM`; the ones in the reference installation (MOSO) switch off at
  0.4-0.7 V. On the WROOM the level is set by a PWM on the same `DIM` through an open-collector NPN ("Luces dim" (lights dim);
  HARDWARE §2.1), which also makes the dark, with a ramp adjustable on the schedule (60 s factory default) and 5 s manually.
  A light leak at night is cut by the master with the «Fuga de luz» (light leak) rule on the lamp channels; both factory rules
  («Fuga de luz» and «Lámparas antes del día») come paused (PUESTA-EN-MARCHA §3). Without their confirmed devices they wait silently; each enters the engine once its
  outputs and, if used, its sensor exist. User-saved rules keep reference validation.
  On the Waveshare boards, «Luces dim» is the same PWM: on GPIO1 on the 8DI-8RO and on GPIO5 on the Relay-6CH.
- **Startup:** `DIM` dark, lamps staggered with "Espera entre lámparas" (Wait between lamps) (factory default 60 s; 2 s on the 8DI-8RO) and, if it is
  daytime, the `DIM` opens.
- **Configurable staggering:** the node exposes "Escalonar lámparas" (stagger lamps) (yes/no, factory default yes) and "Espera entre
  lámparas" (0.5-120 s, factory default 60 s), saved to flash: they survive a reboot. It applies
  at each step from off to on, not only at startup. If unticked, they all turn on together. In the web they go in
  the Advanced section of the Power node (Devices).
- **Pitfall (ESPHome 2026.11.3, `pca9554.cpp` `setup()`):** every boot sets the expander as input with output
  0, so on the S3 an OTA or a reboot cuts the lamps. `components/pca9554_caliente` is a copy that, on
  hot start (CONFIG_REG ≠ 0xFF), adopts OUTPUT and CONFIG instead of writing 0. On cold start the TCA9554
  starts with output at 0xFF. That does not keep the lamps: `cp_relay` preloads OFF in its setup and boot runs
  `lamparas.turn_off()`, on cold and on hot start; they stay off and come back staggered when the master asks for them.
- **CO₂:** the sensor and the buzzer go in the Climate sensor; the valve goes on a Power node relay. The Power node only turns the valve on or off, with an
  opening cap in the node in case the master drops with the valve open.
- **S3 RS485 (GPIO17/18):** free. A PZEM-016 meter (the Modbus version of the PZEM-004T) and a 0-10 V output module over Modbus would go there. The 8 DIs are opto-isolated inputs (yes/no only): they are not useful for UART
  or for sourcing voltage.

**To choose hardware:**

- **pH/EC:** `ufire_ise`/`ufire_ec` (I²C, calibration per action), EZO (calibration goes through a lambda, and the docs
  have methods that do not exist, G3.4) or analog + `ads1115`.
- **Dimming drivers that source current through `DIM`:** the MOSO drivers **source** 200-400 µA per driver (16 in
  parallel, 3.2-6.4 mA), so the output driving them must **sink**. They ask for a high of 9.7-10.3 V (set by the
  driver itself), a low ≤ 0.3 V and a PWM of 300 Hz to 2 kHz. A small NPN (BC337/2N2222) with an open collector
  on `DIM` is enough —`ledc` at 1 kHz, `inverted`, `min_power` ~0.12, `zero_means_zero`—: no DAC, no
  converter and no 12 V, sinking much more than 6.4 mA with Vce(sat) < 0.1 V. `DIM−` shares GND with the ESP32
  only if the driver's dim is isolated from the mains (on the MOSO drivers, 3750 Vac per their datasheet). The GP8403
  datasheet only characterizes *sourcing* current: it is not useful without testing it with 1.0 V across a lamp and measuring `DIM+`.
- **Analog calibration:** `calibrate_linear` stays fixed at compile time. To calibrate from the web,
  use `number` + lambda (G3.11).

---

## 6. `cp_core` — the model

**Code rules:**

- C++17 without ESPHome, IDF or Arduino headers.
- **Fixed-width types**: the host is x86_64 and the target is Xtensa/RISC-V (G4.14).
- External things come in through interfaces: `Clock` (millis and epoch with validity), `DeviceIo`, `Store`,
  `DataLog`, `Notifier`.

| Module | What it solves |
|---|---|
| `devices_*` | registry: id, driver, address, room, role, entity mapping; state "new" or confirmed |
| `signal_*` | value + timestamp + valid; expired after N s without data (factory default 180 s). A reading outside the plausible range = no data: CO₂ outside 20 to 10000 ppm (`kCo2MinPpm`, `kCo2MaxPpm` in `signal_table.h`) |
| `phase_*` | phases per room with presets (`SISTEMA.md` §5.2) and editing; active phase |
| `light_*` | schedule mode (from the phase) or sensor mode (threshold with hysteresis); on/off events; **next scheduled event**. In sensor mode it is predicted from the last observed cycle + 24 h |
| `ctrl_*` | hygrostat, thermostat, VPD, CO₂. Variable T/RH/VPD/CO₂; **source**: sensor A, sensor B, average, minimum, maximum or difference A−B (factory default average); day/night target per phase; band; outputs by role. CO₂: only with lights on and never with the exhaust running |
| `vpd_*` | saturated vapor pressure (Magnus-Tetens); air and leaf VPD. The leaf offset is a single room one (`RoomSettings::leaf_offset_c`, factory default 0) and applies with the lights on (`Room::leaf_offset_now`) |
| `rules_*` | When (Cuando) / If (Si) / Do (Hacer) with the catalog from `SISTEMA.md` §5.5; edge trigger; "sostenido N min" (sustained N min); light offsets ±; actions with duration. A sensor trigger **sets its baseline at the first evaluation** and does not fire without a real crossing; reconfiguring keeps the state of the triggers whose rule did not change (same id and same When). Without this, saving the config would water again: the 31 L pattern |
| `irrigation_*` | "irrigate zone N for M min" = open valve → turn on pump → M min → turn off pump → close valve. The pump only turns on with a valve open. One zone at a time, with a queue. Flow check: no flow **15 s** after turning on (factory default) → alert; **only samples after the pump was switched on count**. An irrigation in progress finishes its sequence even if reconfigured; the queue discards zones that no longer exist |
| `arbiter_*` | one output, one owner at a time. Factory precedence: manual > rule with an active duration > controller > fallback. **Claims per claimant within each level** (`controlador:hr`, `regla:x`): under controller, on wins if any of them asks for it; under rule, the most recent wins, and when it expires the previous one returns. A one-off command with an owner of higher level is discarded and recorded as ignored: it does not stay latent. Reconfiguring releases all controller claims, and new controllers claim on the next tick. **Light in schedule mode:** the outputs of role `luz` are claimed by the schedule at controller level, with cause `luz:horario`, so a reboot mid-cycle turns them back on; in sensor mode the master does not send them. **Reassertion:** if the observed state differs from the current command by more than 5 s, it is resent, at most once every 30 s |
| `co2_guard` | gas locks: cap, rise with the valve closed, frozen sensor and erratic sensor; they release on their own. It reads the raw reading from the CO₂ source and the commanded or observed state of the gas outputs. The room cuts off at `gas_safe_` and in `command_allowed` any order to turn gas on while it is blocking |
| `alerts_*` | device without signal (factory default 5 min), pump without flow, and the "avisar" (alert) action of the rules; anti-repeat |
| `datalog_*` | format of the CSV line and of the short-chart ring |
| `profile_*` | 48 h recorder and replayer of `cp_node` (§5.2) |
| `sntp_*` | build and parse the 48-byte packet |
| `proto_*` | pure parsers: ESPHome SSE events, Shelly and Tasmota JSON, URL building with escaping |

**JSON:** ArduinoJson **7.4.3**, the same version pinned by ESPHome 2026.11.3 (`components/json/__init__.py:20-22`).
On the target it comes in through `AUTO_LOAD: json`; on the host, through the official single header (MIT) in `third_party/`,
only for tests and the simulator. We do not maintain our own parser.

**Band:** with band ≤ 0 the controller does not act (`BAD_BAND`). The config never gets there: when read, a band below the variable's floor (`band_floor`, in `controller.h`) is raised to the floor. With band 0, two opposite outputs turn on together and switch every second.

**Direction of each output:** set by the physics, not the config (`role_effect` in `controller.cpp`, published in `GET /cp/api/limits` → `efectos`). RH: dehumidifier lowers, humidifier raises. VPD: dehumidifier raises, humidifier lowers. Temperature: heater raises. CO2: valve raises. The JSON `direction` is ignored in those cases and only counts where it depends on something the master does not know: the air conditioner on temperature (it is the mode: cooling lowers, heating raises), the exhaust on T/RH/VPD (it depends on outside air) and a role the master does not know. A role that does not regulate the variable (light, fan, irrigation; the air conditioner on RH/VPD; the exhaust on CO2, where it is the fixed cut of the injection) returns 400.

**No valid data:** a controller whose source is expired **turns its outputs off and
alerts**. It is one line of code, not a failsafe module, and it prevents injecting CO₂ or turning the dehumidifier on
blind.

---

## 7. What can be tested without boards and what cannot

| Tested | How |
|---|---|
| `cp_core` logic | `bash tools/test.sh`: host tests with g++ or MinGW, `-std=c++17 -Wall -Wextra -Werror` |
| that the recipes validate | `bash tools/validar_recetas.sh` (`esphome config`, seconds per recipe) |
| that components and recipes compile | `tools/compile_all.ps1`, with ESPHome 2026.11.3 and, on Windows, a short `ESPHOME_ESP_IDF_PREFIX` (T18) |
| web + API + logic end to end | simulator (`sim/`): fake devices plus the master compiled for the PC |

**Not testable without a board:**

- real WiFi and mDNS on the air;
- physical SD, SSE against a real node, heartbeat and fallback on target;
- sensors, IR codes, 0-10 V compatibility, RAM use in real operation.

This is listed for bring-up. **`platform: host` does not run on Windows** (G4.8): do not try it.

## 8. Upgrades (hooks only; not built in v1)

- **RTC:** official `ds1307`/`pcf8563`, as a time source for nodes and master.
- **Latch** for leaks or irrigation, **panic** and **caps**: optional `cp_node` modules.
- **Home Assistant:** the nodes add `api:`.
- **Assistant:** reads the exported CSV and proposes changes through the master's API.
- **One master for several rooms:** the model already has `room` everywhere.
- **Remote control** via HA or VPN.

## 9. Verified pitfalls — read before writing code

| ID | Pitfall | Ref |
|---|---|---|
| T1 | `request->url()` does not exist in 2026.9: use `url_to(buf)` | G1.2 |
| T2 | HTTP handlers in the httpd task: `defer()` to the loop | G1.5 |
| T3 | ESP32 server only GET/POST; form >1024 B gives 400; POST without Content-Length gives 411 | G1.4, G2.1 |
| T4 | `http_request` blocks the loop: network in its own task | G1.17 |
| T5 | preferences: exact length and NVS only after 60 s → own NVS | G1.6-7 |
| T6 | unofficial SD: include IDF components and `require_fatfs`/`require_vfs_dir` | G1.10-11 |
| T7 | Tasmota: mDNS off and `SetOption128` blocks `/cm` in ≥15.5 | G2.17, G2.19 |
| T8 | ESPHome node with `api:` and no client reboots every 15 min | G5.5 |
| T9 | SSE: 1 per node; httpd LRU can cut it; reconnect | G2.5 |
| T10 | CORS: the browser does not hit nodes; everything goes through the master | G2.8 |
| T11 | SNTP: IDF only uses the first server unless `CONFIG_LWIP_SNTP_MAX_SERVERS` | G5.13 |
| T12 | time zone: set it or it takes the one of the PC that compiles; `on_time` skips jumps >900 s | G3.31-32 |
| T13 | sensors that fail do not publish NaN: `filter: timeout` | G3.12, G3.27-28 |
| T14 | CO₂: ASC/ABC off with enriched CO₂ | G3.23-25 |
| T15 | `climate_ir` restores the saved mode at boot **without transmitting it**: the published state matches what was sent and the real air conditioner is off → the master resends when the stream opens (§4.4); the difference-based reassertion does not reach it. `transmit_raw` without 38 kHz does not work | G3.16-17; `climate_ir.cpp:27-67` @2026.11.3 |
| T16 | `pulse_meter`: 2 edges after the timeout | G3.1 |
| T17 | PSRAM only through caps; S3 octal takes GPIO26-37 | G1.20-21 |
| T18 | On Windows, `ESPHOME_ESP_IDF_PREFIX` set to a short path (e.g. `C:\ESPHome\idf`) is **mandatory** for two reasons: MAX_PATH (`LongPathsEnabled=0`) and packaged apps (MSIX) that redirect `AppData\Local`. Without the prefix, `idf-env.json` stores the redirected path, the search uses the non-redirected one, it falls back to `targets=all` and fails with "riscv32-esp-elf has no installed versions" | G4.7; measured |
| T24 | **`esphome compile` from Git Bash/MSYS does not compile and prints `Successfully compiled program.` with exit 0.** With `MSYSTEM=MINGW64`, idf.py does not build and the RAM/flash summary comes from the `esp_idf_size.json` of the previous build; in a new build the `.bin` is missing. `env -u MSYSTEM` is not enough. Compile from PowerShell (`tools/compile_all.ps1`). A compile only counts if there are also 0 lines matching `MSys/Mingw` or `Firmware not found` and the new `.bin` exists | measured (`esphome/espidf/toolchain.py:440-445` @2026.8.2; in 2026.11.3 ESPHome calls cmake and ninja without idf.py: not measured again) |
| T26 | ESPHome's SSE uses **chunked transfer**: each event is sent wrapped in `%08x
…
` (`sse_chunk.cpp:38-62` @2026.11.3). `esp_http_client` de-chunks it when reading; whoever reads the raw socket must de-chunk first | measured |
| T25 | `esphome clean` also deletes `~/.platformio/.cache`, PlatformIO's **global** download cache that other projects use. It re-downloads on its own, but do not use it: to clean a build, delete its folder `.esphome/build/<nombre>` | measured |
| T23 | ESPHome 2026.11.3 drops `esp_http_client` from the default build: `cp_master` calls `esp32.include_builtin_idf_component("esp_http_client")` in `to_code`, like `http_request` | `esp32/__init__.py:271` (2026.11.3) |
| T19 | external components: flat sources only at the root; tests outside `components/` | G4.11 |
| T20 | `ezo` docs with methods that do not exist | G3.4 |
| T21 | software reboot keeps the time; `on_time_sync` fires at boot without network: it is not a sign of a live master | G5.2 |
| T22 | 32-bit `millis()` wraps around at **49.7 days**, within a grow cycle: every time subtraction in `cp_core` must tolerate the wrap | previous firmware version |

## 10. Lessons that still hold

From the previous firmware version, which did not use ESPHome:

- **WiFi for ESP32:** WPA2-AES (not WPA3), mixed n/ax mode (never ax-only), fixed channel 1/6/11, 20 MHz and band
  steering off. It belongs to the chip's WiFi stack and applies equally with ESPHome.
- **Overcurrent:** it is cut by the physical thermal breaker, never by an ESP32 (`SISTEMA.md` §8).
- **Onboarding test:** the path "just flashed, not confirmed" has its own test. Before, no test started
  without an identity, and that hid two startup bugs.
- **Discovery with a rate limit:** an announce loop without a limit once made 3.5 M publications in 12 s.
- **Data:** rows in **measurement** order, not arrival order; a device's id goes **without the room**, so
  moving it does not break its history.

**Data from a real installation, useful for factory values and recipes:**
- room of 42,100 L;
- lamps of 960 W, MOSO X6E-240M343 driver, which really switches off with dim at 0.4-0.7 V;
- the dehumidifier raises the VPD (~80 % of the effect is its own heat);
- a broken irrigation sensor asking for water amounts to 31 L in 12 events.

**Idea, not a basis:** T and RH frozen **together** = stuck sensor. If implemented, it is one more case of "expired
source" in `signal_*`, not a separate module.

## 11. API notes

The full contract is in [API.md](API.en.md).

### Status: deadlines, irrigation and storage

`/cp/api/state` publishes the arbiter's monotonic manual deadlines (`manual_remaining_s`),
its epoch projection when there is a time (`manual_until_s`) and where it came from (`manual_by`,
`"web"` today). It publishes the Irrigation stage, remaining stage time (`null` in waits
without a deadline), current irrigation budget plus FIFO and queue with effective zone/minutes.
`storage.kind/ok/last_error` uses DataLog: FileLog distinguishes disk / no destination and whether
rows are unsaved; on ESP32 it is derived from `sd_log.ready()` with a generic reason if it is not available.
It does not modify control decisions or sequences. Full contract and units in
[API.md](API.en.md).

`/history` identifies actions as `source:command`, `observed:null`; by range the
tuples add those two fields after the four existing ones. Events have
`source:event`, also with unknown observation. It does not reconstruct the physical continuity
of commands sent nor fill the past with the current observation. The consumer must
show those spans as unknown; the counted edges still belong to commands.

### Extra data

`GET /cp/api/data?key=<sensor>` keeps `samples` and its first two positions
`[epoch, media]`; it adds `[min, max, n]`, giving `[epoch, media, min, max, n]`.
For received sensors, the epoch places the start of the closed minute and `n` counts
finite receptions, even if they repeat the value. Minutes without receptions are not filled in.
Internal derivatives keep the existing snapshot format with `n=0`,
`min=max=value` and the snapshot's epoch; the web identifies them and does not draw a band of
receptions. For old records without statistics, the three new positions are
`null`. The ring keeps up to 360 minutes
of data per key; the web filters the window of the last 6 h.

In `/state`, controls with source `average`, `min` or `max` keep
`members.used/expected` and add `members.included/excluded`: configured points
with/without a valid reading of the variable, per the same `source_members` of the control.
VPD requires the valid T/RH pair. Membership is not reconstructed from the aggregated value.
Each control adds `takes`: for each of its roles, the outputs it takes (`Room::outputs_taken`, with the same
`takes_output_` that each step claims with: its `keys` and without the Air module's air conditioner). The web does
not rebuild it from roles and outputs.
Sensors add `derived`: the same `received_sensor` distinction that the log uses
to separate receptions from internal snapshots. The spread excludes derivatives and
expired readings; it does not mix a virtual average with the sensors that feed it.

`GET /cp/api/history?hours=6&observed=1` adds the existing `state` records
in CSV as `[epoch, salida, on|off, cause, "observed", bool]`, deduplicated against
the last 256 observations in RAM. Commands keep `source:command` and
`observed:null`. Without `observed=1`, the history response keeps its behavior.
These are edges reported by the device, not proof of physical effect nor continuous intervals.

Extra data uses `cp-extra-datos` in localStorage (`1` on, anything else off).
If reading or writing fails, the view stays off. Only with the preference on
does it appear in the menu, and the Status values link to `#datos?sensor=<clave codificada>`.
The daily CSV export always lives in Settings → History.
