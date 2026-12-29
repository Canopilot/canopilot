[Español](API.md) · **English**

# Master API

HTTP contract of the master: the same on the ESP32 (`cp_master`) and on the PC (`sim/master_host`), because both use
`cp_core`. The master's web page is one more client of this API.
Prefix `/cp/api`. JSON UTF-8. GET reads, POST modifies. When a password is enabled, the web UI and the API require
Basic auth (`admin`). Invalid or missing credentials yield 401 `{"ok":false,"error":"falta la contraseña"}`.
`GET /ping` is public. A new installation starts with user `admin` and password `canopilot` already active.
POST takes a JSON object; invalid JSON: 400. Unknown route: 404.
Errors: `{"ok":false,"error":"mensaje"}`; successful write: `{"ok":true}` unless stated otherwise.
A 500 starting with *Aplicado, pero no se pudo guardar* means the change is already in force and is lost when the master
restarts.

On the ESP32 master, the HTTP deadline distinguishes a request still pending from one already started.
If it expires before starting, it responds 503 and states that it was not executed; the loop discards that request.
If it expires during execution, it responds 503 with «resultado incierto» («uncertain result»): the action may still complete.
The web checks the state after that result and keeps the alert; it does not resend the POST.
An already resolved response is used without extending the handler's wait indefinitely.
Querying the state reports what is available; by itself it does not prove a physical effect.

## Factory password

The application still enters through `/cp/` with authentication when enabled, without a public welcome page. The first walkthrough offers an optional room name and access to password settings with `admin` visible; it uses the same `POST /room` and `POST /settings` operations as Settings.

A new installation is a store where the `config` bundle, the `formato` marker and every configuration section
loaded at boot are absent. Clock data, views and history do not count. A read error counts as existing state,
not as a new installation.

In that case the master enables the factory password — user `admin`, password `canopilot` — and saves it in
`settings` immediately, so a reboot does not treat it as new again. Change it under Settings → Access
(`POST /settings`). An installation that already had configuration keeps its access, including a disabled password.

- `GET /ping` stays public.
- `GET /state` publishes `factory_password` (boolean): `true` only while the password is still the factory one
  and is enabled. That response does not include the password text.
- There is no `/setup` route. Without credentials, `GET` or `POST /setup` return 401; with current authentication, 404.

## Camera: probe before adding (PC)

`GET /state` includes `cameras`, the master's capability: PC and Raspberry Pi support captures; on the ESP32 the menu hides Camera and a direct link to `#camara` explains their absence.

`POST /cameras/probe` receives `{"host":"192.168.1.40","port":8080}` and tests an HTTP snapshot with `GET /`, with a 5 s total deadline. It returns 200 `{"ok":true}` for HTTP 200 with JPEG start/end markers, 400 for an invalid host/port, 503 if offline, 504 on timeout or 422 for an incompatible format. Errors use `{"ok":false,"error":"message"}`. It persists no cameras or photos: onboarding saves the list with `POST /cameras` only after a successful probe. HTTPS, RTSP and custom paths are not implemented. [Contract and verification](DESARROLLO.en.md#first-walkthrough-and-camera-contracts).

## Lights without a reliable clock

In `schedule` mode, with `time.valid=false` or `time.est=true`, `GET /state` reports
`light.state="on"` while the current light period continues and `"off"` after
cutoff or on startup with no period to continue. `light.next_off_s` counts the seconds
to that cutoff, rounded up, or is `-1` if no cutoff is pending. `light.next_on_s` is
`-1`. The state describes the schedule's decision.
On startup without a reliable clock (or with an estimated one) there is a 60 s grace: `light.state="unknown"` and the
schedule sends no OFF or ON to the lights; outputs stay as they are. If a reliable clock arrives within the grace,
the normal schedule decides; after 60 s without it the lights are turned off ("luz:horario sin hora"). Losing the
clock after having had it does not use the grace. CO₂ stays inhibited during the grace.
`POST /manual` rejects a new light output ON with 409 while the clock is unreliable.

## Light power

`GET`/`POST /room` carry `light_power_key` (the chosen output, or null) and `light_power_auto` (factory default true).
With the key null and `light_power_auto` true, the master uses the only «Lámparas» group (`switch/Lámparas` with no
function) of a confirmed device in the room, except with the `lamparas-antes-del-dia` rule enabled or with two
groups. false is «None»: it drives none. `GET /state` carries in `light.power` the one in use (`key`) and the one
Automatic would use (`auto_key`), or null. Power does not require a light sensor.

## Lamp height

`GET /room` carries `lamp_height_cm` (distance from the lamp to the canopy, or null), `lamp_height_at` (epoch of the
measurement, or null if logged without real time) and `lamp_height_max_cm` (alert limit, or null = no alert). They change
through `POST /cp/api/light/height` with `{"cm":130,"max_cm":60,"actor":"web"}` (`cm` and `max_cm` optional, each 1 to
500 or null; at least one): `cm` sets the measurement date and logs an `altura` event (value `130`, or `sin medir` with
null) in the CSV; `max_cm` alone logs no event. `POST /room` does not overwrite these fields. With a limit and `cm` above
it, the `altura-lampara` alert is active. Logging only: no command to any device changes. Out of range: 400.

## CO₂ gas: liters and tube

`GET /cp/api/co2/usage` counts the seconds the gas valve was observed open: `today.valve_s` (local day; 0 without real
time) and `tube.valve_s` (since «Puse tubo nuevo»). With the regulator flow set (`co2_flow_l_min` in `POST /settings`, a
number from 0 to 100 L/min, factory 0 = empty) it adds `flow_l_min`, `today.liters`, `tube.liters` and `tube.kg` (1 L is
about 1.84 g at 20 °C and 1 atm); without flow they are null and only seconds show. `tube.days_left` appears only with
`content_kg`, the flow and 3 whole days of data since the tube (master on for 90 % of the day); otherwise null. `gas` says whether the room has a CO₂
valve. `POST /cp/api/co2/tube` with `{"weight_kg":14.2,"content_kg":10,"actor":"web"}` (all optional, each above 0 and up
to 500) logs «new tube»: master date, tube count back to zero and a `tubo` event in the CSV. Out of range: 400. Without
real master time: 409. It is saved every 10 min and when the tube is logged, and survives a restart. Counts only: no
command to any device changes.

## VPD

The readings are air VPD in kPa. Each point with fresh `/temp` and `/rh` publishes `<point>/vpd`, including virtual
points. What decides (the VPD controllers, rules, the phases' VPD targets and the wet leaf) uses the room's leaf offset,
`leaf_offset` in `GET`/`POST /room` (°C, from -15 to 15, factory default 0), only with the lights on. `GET /state`
returns `leaf_offset_now`, the one in effect at that moment (0 in the dark). Controllers no longer carry
`leaf_offset`: an old config without the field in the room takes the one from the first enabled VPD controller,
saves it in the room and then ignores it.
It is derived on every tick; if an input is missing or expired, VPD has no value on that same tick.
In a rule, both When and If on `<point>/vpd` use leaf VPD with the room's offset and the lights on. In the dark,
when the light state is unknown or with offset 0, they use air VPD as before. Published readings and history
remain air VPD.

- `GET /state`: `{"sensors":[{"key":"clima/vpd","value":1.267,"age_s":0}]}` (excerpt).
  No value: `"value":null`. A binary sensor (door, fault) only publishes on change: it keeps its last `value` while
  its device responds. No parameters or own errors.
- `GET /data?key=clima%2Fvpd`: `{"key":"clima/vpd","samples":[[1790700000,1.267]]}`.
  No samples: `"samples":[]`; no key: `{"keys":["clima/vpd"]}`. The list also includes `catalog`: `{key, point, variable, label, unit}` for confirmed physical keys; without metadata no magnitude is invented.
- `GET /export?date=2026-09-29` (host): daily CSV, includes rows `sensor,clima/vpd,1.27`.
  404 if there is no file. Sensor sampling every 60 s, ring buffer of 360 samples per key.

## Effective controller band

`GET /controllers` returns `band` for each controller as its effective band: the total hysteresis
used by the controller, with edges at `target ± band/2`. The floor depends on the variable:
temperature 2 °C, RH 5 percentage points, VPD 0.2 kPa, and CO₂ 100 ppm. For example, a 1 °C
temperature band is used as 2 °C.

When loading an older configuration with a band below its floor, the master accepts it and raises the
effective band to the floor so the room is not left without control. In `GET /controllers`,
`band_piso:true` indicates that correction; the field is omitted when no correction was needed. The
web UI also shows the effective band and does not allow saving a value below its floor.

`POST /controllers` replaces the whole list: a controller that is left out is deleted. With
`{"patch":true,"controllers":[{"id":"a","targets":[...]}]}` only the `targets` of the named ids are replaced.
Pulse, wait, band, outputs, `co2_night` and the controllers that are not named stay as they are. `targets`
is the complete list for that climate: omitting `day` clears the day target and keeps the night target when
it is sent. An unknown id returns 404 `no existe ese controlador` and changes nothing. An empty or repeated
id, or a `patch` that is not a boolean, returns 400. An empty list does nothing. An output with the `aire` role
returns 400: the Air page drives the air conditioner. A climate saved earlier with that output still loads, with no effect.

`GET /state` includes `takes` in each controller (additive): for each role of its outputs, the keys that climate
actually takes. Without `keys` it is every output of the role; with `keys`, only those. The `aire` role is never
included. A role without outputs comes with an empty list. Status and Control say whether the
climate regulates based on this.

`cycle_s` in a controller is the [fixed cycle](SISTEMA.en.md): 0 or absent, off; otherwise 600 to 3600. Outside that
range, for CO₂, or with outputs that raise and outputs that lower at the same time, `POST /controllers` returns 400.
While the mode applies, `GET /state` adds to that controller `duty` (what % of the cycle it runs; 100 or 0 when it is
more than one band away from the target) and `cycle_left_s` (what is left of the first device's cycle; 0 when it is far).
Without the mode, or without data, they are absent.

## Dated phases

`POST /cycle` with `{"end":true}` archives the current cycle, clears its entries and active start
date, disables automatic phase changes and cancels the scheduled transition. Phase settings remain.
It requires a valid clock (409); an archive failure returns 503 without changing the cycle.
`end` and `new` are mutually exclusive (400). The web offers an optional final note through
`POST /note` before closing with `end`, `new` or `phases/activate` with `new_cycle`; skipping it still closes.

Local calendar dates `YYYY-MM-DD`, not UTC. Day 1 is the start day; week = `(day-1)/7+1`.
Without a date or a valid time, counters are null. Each phase keeps its date when its schedule is edited.
One pending schedule per room. Once the clock has a valid time again, it applies even if the master was off on that
date. Its start is the scheduled date. Activating manually cancels the schedule.

- `GET /phases`: keeps `active` and `phases`; each phase adds `started_on` (date or null).
  Adds `scheduled`: `{"name":"flora","on":"2026-10-15"}` or null.
- `POST /phases`: replaces `phases` and, if present, `cycle`. An omitted `started_on` keeps
  the existing date. `active` and `scheduled` are ignored; use `/phases/activate` and
  `/phases/schedule` to change them. An invalid table or date returns 400 without changing anything.
  With `{"patch":true}` it does not replace the table: it applies only the named phases and, within each
  one, only the keys that are present (`lights_on`, `light_minutes`, `duration_days`, `next`, `light_pct`,
  `started_on`, `day`, `night`). If `day` or `night` is present, that band is replaced; an omitted `final`
  is kept. `duration_days: null` and `light_pct: null` clear that field. A phase absent from the request
  does not change. An empty list does nothing. An unknown phase returns 404 `no existe esa fase` and changes
  nothing; a repeated phase, or a `patch` that is not a boolean, returns 400. `cycle`, `active` and
  `scheduled` are ignored. Without `patch`, or with `patch:false`, the POST still replaces the whole table.
- `POST /phases/activate`: `{"name":"flora","started_on":"2026-09-29"}`.
  Without `started_on`, it uses today if there is a time; otherwise it stays null. 404 if it does not exist;
  400 for an impossible date or a future start (when there is a time to compare it with).
- `POST /phases/schedule`: `{"name":"flora","on":"2026-10-15"}`. Requires a valid time
  and a date after today; 409 without a time, 400 invalid or non-future date, 404 unknown phase.
  To cancel: `{"scheduled":null}`.
- `POST /phases/rename`: `{"from":"flora","to":"Flowering"}`. Changes the name in the table, `next`, `scheduled`,
  the passes of the current cycle, the climate targets, the rules and the per-phase irrigation, and saves them.
  The active phase stays active. History, notes and archived cycles keep the name they had.
  `to` is trimmed; 400 if it ends up empty or longer than `fase_nombre_max` (`GET /limits`), 409 if it already
  exists, 404 if `from` does not exist. A rejection changes nothing.
- `POST /phases/order`: `{"names":["Clones","veg","flower","drying"]}`. Orders the table (the web and the one-off
  transition use it in that order); the active phase does not change. 409 if the list does not have each phase
  exactly once; 400 if it is not a list of names. The plan's next phase is still `next`.
- `GET /state`: keeps `phase` as a string; adds
  `"phase_progress":{"started_on":"2026-09-29","day":12,"week":2}` (excerpt).

Dates and the schedule are stored in the persisted `phases` section.

## Optional automatic phase changes

- `GET /phases` includes persisted booleans `automatic` and `gradient`, both off by default.
  Older configurations without these fields start with both set to `false`.
  `POST /phases` accepts `{"automatic":true}` or `{"gradient":true}` without resending the table;
  both may also accompany a full table or patch. Omitted flags keep their current value;
  non-boolean values return 400 without changing anything.
- With `automatic: true`, `duration_days` and `next` define the chain: the following phase starts
  when the duration expires, at its daily reference time. `next: null` ends the chain, retaining
  the phase and raising an alert when its duration expires. A `scheduled` transition overrides
  the next step. The destination must exist and the chain cannot form a cycle.
  With `automatic: false`, both the chain and `scheduled` are paused and retained;
  `/phases/activate` selects the phase manually.
- `gradient: true` requires `automatic: true`, a known start, duration and following phase.
  It reuses the existing linear climate ramp to move day/night temperature and RH/VPD towards
  the following phase's initial targets. Any manual final target in the phase takes priority;
  automatic endpoints are not written to the table. `today`, controllers and Air share the
  effective targets. It also interpolates `light_pct` to the nearest integer between both phases'
  initial levels, using the same ramp day and final step `duration_days - 1`.
  If either phase has no level (`null` / internal -1), the active phase's level is retained.
  Manual climate ramps do not prevent this dimmer blend; manual light commands and level rules
  retain priority. `today.light_pct` exposes the derived level (or `null` without a setting),
  without changing the stored endpoints. The light schedule and CO₂ target switch at the phase
  transition, without interpolation. Turning automatic changes off preserves the `gradient` setting.

### Temporary light level

`POST /light/level {"phase":"flora","pct":38}` replaces the phase level while the schedule
keeps the lights on. A dimmer in schedule mode is required. `pct` accepts an integer from
1 to 100 or `null` to restore the phase level. The request returns 409 if its phase is no
longer active. It ends when the schedule turns the lights off (the next day the phase rules), when the phase
changes or when `null` is sent. Set while the lights are off, it applies to the next time they turn on. Restarting the
master with the lights on keeps it; if they turned off while the master was down, it is already over when it comes back.
Without a trusted clock it waits for the time to decide. A maintenance cut does not end it. With 24 h light there is no
turn-off: it stays until the phase changes or `null` is sent. In sensor mode it is on hold.
`GET /state` exposes it as `light.phase_override_pct` (`null` with no temporary level), and
`light.level_source` is `"temporal"` while that setting is in effect.
Each saved change leaves a `nivel-temporal` event in the log: cause = the request's `actor` (`web` if absent) or
`horario` when the turn-off ended it; value = `{"phase","pct","before"}`, with `null` where there is no temporary level.

## Climate degradé and Phases mode

`POST /cycle` with `{"end":true}` archives the current cycle, empties its passes and the active start date, turns off
automatic change and cancels the scheduled transition. It keeps the phase and its settings. It requires a valid clock
(409); if archiving fails it returns 503 without changing the cycle. `end` and `new` are mutually exclusive (400). The
web offers an optional closing note through `POST /note` before closing with `end`, `new` or `phases/activate` with
`new_cycle`; skipping it does not prevent closing.

- `GET /phases` includes `advanced` (persisted boolean, false by default). `POST /phases` with only `{"advanced":true}`
  saves the mode without replacing the table. `advanced` is also accepted when saving the table. On entering
  «Avanzado» (Advanced), «Flora tardía» (late flora) is added if missing. The preset goes after `flora`, or at the end
  when that phase does not exist.
- `duration_days` is optional per phase (positive integer). `day.final` and `night.final` are optional, partial objects,
  with `temp` and the starting humidity (`rh` or `vpd`). Band example: `{"temp":25,"vpd":1.1,"final":{"temp":23,"vpd":1.4}}`.
  In `POST /phases`, omitting `duration_days`, `final` or a key inside `final` keeps its previous value for that phase.
  `duration_days: null` removes the duration, `final: null` deletes the final of the whole band, and a `null` key deletes
  that value. When switching from RH to VPD or back, the previous final humidity is discarded unless a final is sent in
  the new mode. A field without a final other than its start, or a phase without a duration, uses the start. Importing a
  backup restores its whole table.
- `today: {"name":"vege","day":{"temp":24,"vpd":1.25},"night":{"temp":21,"rh":60}}` holds the current targets of the
  active phase, with the usual derived values where they apply. The master computes it and the POST ignores it. The start
  is day 0 from `started_on`. With 0 or 24 h of light by schedule, the day changes at midnight. With other durations it
  changes at the scheduled switch-on. In sensor mode the date is taken from the last switch-on the master detected. The
  same step applies to the following night. Without a clock, the last known reference in memory is kept. Without a start
  date or a known reference, day 0 is used. The last step is `duration_days - 1`. With one day the final applies
  directly. The phase stays active until a manual or scheduled change.
- Intermediate values are rounded to 0.5 °C, 0.05 kPa and 1 % RH. Editing a final or the duration in the active phase
  can save an internal `ramp_anchor` per field in the `phases` section and in the backup. The anchor keeps the target of
  the edit day. Removing the duration or a field's final deletes the matching anchor and returns that field to its start.
  If no days remain, the new final applies at the next step. The phases API manages the anchors.

## Phase humidity: VPD or RH per band

T and RH determine VPD: fixing all three over-determines it. Each band (`day`/`night`) of a phase sets the temperature
and **one** of two values: VPD (kPa) or RH (%). The other one is derived and cannot be edited.

- Each band in `GET /phases` and `POST /phases`: `{"temp":25,"vpd":1.1}` **or** `{"temp":25,"rh":65}`.
  Both together or neither → 400, with the message `fase x, de día: fijá la humedad por VPD o por HR, no las dos`
  (“phase x, day: set humidity by VPD or by RH, not both”) /
  `fase x, de día: falta la humedad: VPD o HR` (“phase x, day: humidity missing: VPD or RH”).
  `vpd` must be a number in (0, 5] kPa; `rh`, a number, as before.
- The `GET` adds, for display only, the other humidity: `derived_rh` (%, to 0.1) if the band sets VPD, or
  `derived_vpd` (kPa, to 0.01) if it sets RH, computed at that band's target temperature. The day band uses the
  room's leaf offset; the night band uses 0. State and Phases therefore show the same derived humidity. If the
  computed RH falls outside 0-100 %, `derived_rh` is omitted. The `POST` ignores them,
  so the `GET` JSON can be returned as is. The band's mode is whichever of `vpd`/`rh` it carries.
- Controllers with no target of their own for the active phase: the temperature controller takes the band's `temp`;
  the RH controller takes `rh` **only if the band is set by RH**; the VPD controller takes `vpd` **only if the band is
  set by VPD**. Otherwise they become inactive, release their outputs, and `why` is `phase_by_vpd` ("la fase controla
  por VPD" = "the phase controls by VPD") or `phase_by_rh` ("la fase controla por HR" = "the phase controls by RH") in
  `GET /state` and in the cause. Explicit controller targets still take precedence. The mode is decided band by band:
  a phase can run by VPD during the day and by RH at night.
- Phase VPD is compared with the same VPD the controllers decide with: in the daytime, with `leaf_offset` other
  than 0, the leaf one.
- Factory defaults: «vege» (veg) and «flora» (flower) by VPD, using the earlier T/RH values rounded to 0.1 kPa
  (veg 1.1 by day and 0.9 at night; flower 1.6 and 1.2); «secado» (drying) by RH (60 %). A saved config, a backup or a
  `POST` with `rh` stays on RH until the user changes it. The factory targets are used only if there is no saved phase
  table.

## Adding with a probe

`POST /devices/probe` takes the same as `POST /devices/add` (`driver`, `host`, `port`, `id`, `label`) and tests that
address with that protocol: ESPHome through its event stream, Shelly and Tasmota with a poll whose answer has to be of
that protocol. The probe is not listed in `GET /devices`, is not saved and does not touch decommissioned names; it
expires after 12 s. If it answers, it becomes a new device. Repeating it on the same address while it runs does not open
another one. With `auto_name: true` (no name was typed), `id` and `label` are provisional: an ESPHome that states its type
in `GET /cp/node` (`project`, for example `canopilot.potencia`) comes in as `potencia1` / «Potencia 1», with the first free
number. Without `project` (older firmware), a Climate sensor is recognised by its signals and the rest keep the name from the
add. The final `id` is the one in `probes`. `GET /devices` carries `probes`: `[{id, driver, host, port, state, age_s}]` with `state` `probing`, `ok`,
`no_response` or `other` (it answered, but not with that protocol); results stay 2 min. `POST /devices/add` remains the
add without contact. `GET /devices` also carries `mdns.state`: `unknown` (the host did not report), `off`, `searching`
or `done`, with `mdns.age_s` since the last pass.

With `replace: "<id>"` the probe is «Fix address» for that device: the device stays at its address while the new one is
tested and, if it answers, the master moves it at once (host, port and `endpoint_revision`), keeping its ID, name and
links; the probe never becomes a device. The type has to be the device's, except for a new device without links. A second
address for the same device while the first one is still being tested gives 409. In `probes`, the result carries `replace`
and, with `ok`, the `id` of the moved device. `different`: a node answered that states another `project` than the
device's, so it is not that unit and it is not moved. `error`: the device is gone or could not be saved; nothing changed. The page of a
confirmed device changes its IP or port through this probe, not through `POST /devices/confirm`.

## Pending review

Restoring a backup, moving a device with `replace` or confirming a new device where a removed one was (same ID or address,
what `restore_outputs` and `replace_references` offer) leaves a pending review in the master: `GET /views` carries
`revision: {kind, device?, epoch?}` with `kind` `restore`, `move` or `replace`. It is stored with the views, outside the
backup, and every browser sees it until `POST /views` with `{"revision": null}` closes it; the web does not write it.

## Device and entity display names

`POST /devices/confirm` accepts an optional `label` on the device and on each item in `links`: text up to
128 UTF-8 bytes. Omitting it keeps the previous label; `""` clears it. `GET /devices`, saved configuration and
backups include it when nonempty. Older configurations and backups retain their original IDs and keys as the
fallback. The normal web save sends no `new_id` and does not rebuild existing keys. Changing a label does not
change `id`, `entity`, `key`, the mDNS `name`, references or historical keys. Sensor point names stay in
`POST /point-name`; they are not migrated to `label`.

`POST /devices/confirm` accepts `protection` (boolean) on each item in `links`: the «Compressor protection» tick.
It only counts on an output with the `deshumidificador` or `aire` role; with any other role it goes back to `true`.
It is `true` from the factory and in earlier configurations and backups; omitting it on a confirm keeps the previous
value. `GET /devices`, the saved configuration and backups include it only when
it is `false`. Any other type of value is 400. With `true`, a compressor does not start until 180 s after it last
stopped: with «piso apagado» published by the node it waits to see it; with no guard in the node the master holds it
(a `POST /manual` with `on: true` answers 409 with the reason meanwhile). With `false` the master holds nothing, a
«piso apagado» setting below 180 s is accepted, and a node with «piso apagado» is asked for 0.
The master writes «piso apagado» only when the role or the tick changes, and only if the node has another value;
reconciling, reconnecting and receiving reports do not write it. `GET /devices` brings `protection_updates`: one row
per output with `entity`, `output`, `value` (the required one), `read` (the one read, or `null`) and `state`.
`pending` waits for the echo; after 30 s without it the master reads it with a GET to the node, without writing, and it
stays `failed` until it reads the requested value. `differs`: the output is blocked with no request in progress and is
applied with `POST /devices/setting`, which does not rewrite an equal floor.

## Roles each entity admits

`GET /devices` adds `admitted_roles` on each device. It is not saved and it does not enter the backup: it is the
`POST /devices/confirm` policy computed when answering, except `co2` on `switch/Valvula CO2`: confirm still accepts
that role and the list does not publish it. Each key is an entity that was seen or is already linked.
The value is an object of role lists in catalog order. The web offers "Manual and rules only" separately.

```json
"admitted_roles": {
  "sensor/Luz clima_bh1750_23": {"": ["luz_sensor"], "/lux": ["luz_sensor"]},
  "sensor/Luz lateral": {"": [], "/lux": ["luz_sensor"]},
  "binary_sensor/Contador": {"": ["puerta", "falla", "flujo"]},
  "switch/Salida 1": {"potencia": ["luz", "deshumidificador", "humidificador", "calefactor", "extractor", "ventilador", "otro"]},
  "switch/Valvula CO2": {"potencia": ["co2_valvula"]},
  "switch/Lámparas": {"potencia": []}
}
```

- On an output the family key is `potencia` or `riego`. If the firmware (`canopilot.potencia` / `canopilot.riego`) or, without firmware, the already confirmed `kind` fixes the family, only that key is published. With no family, both are published: the person confirming chooses. On a signal the key is `""`: the role does not depend on the family.
- Outputs use the `known_output_role` catalog, filtered by the same entity, family and pulse rules as confirm. The exception is `switch/Valvula CO2`: it does not publish `co2`. `switch/Lámparas` on a power node is an empty list. `switch/Luces` and `light/` admit `luz` and `otro`.
- Signals use `sensor_role_allowed`. A binary admits `puerta`, `falla` and `flujo` even when the name does not say flow. The `""` list uses the saved key or the climate discovery key. The optional `"/lux"` list identifies roles that require the submitted key to end in `/lux`. When editing a key, remove those roles from the base list and add them if the key meets the condition. With an observed unit of `lx` or `lux`, `luz_sensor` is admitted with any key. With no unit, it requires `/lux`. The Zigbee expose unit overwrites the observed one.
- `aire` drives the air conditioner by IR with mode and setpoint: it only fits `switch/Aire` (the Air node), a `climate/` of an ESPHome device or the `IRHVAC` of a Tasmota IR. On a relay, a plug, a Shelly or a generic switch confirm answers 400. One saved before stays on `links`, but it does not enter the room roles: the control does not use it and the device card warns.
- `role_reasons` (next to `admitted_roles`, only when there is something to say): `{"<entity>": {"<role>": "<reason>"}}`, why that role cannot be picked there. `co2_valvula` → `co2_sensor` (there is no confirmed `<point>/co2` sensor). What the link already has is not blocked. The web shows it without recomputing it.
- A saved role that is not in the list stays on `links` and the web shows it. Saving again an unknown output role (it is not in the catalog and confirm does not reject it) is still accepted.
- `switch/Valvula CO2` lists `co2_valvula` even without the "CO2 tope por hora" setting. Confirming `co2` or `co2_valvula` without the setting is still 400. With the setting, confirming `co2` through the API is still 200. The web disables the valve's `co2_valvula` option when that setting is missing or `role_reasons` says `co2_sensor`. A saved `co2` reopens as `co2_valvula`. For `switch/Salida N` on a power node, the listed CO₂ role is `co2_valvula` when "Salida N max prendido" is between 1 and 60 s. Confirming it there requires turning off if left on with no owner. Assigning `co2` or `co2_valvula` for the first time requires a `<point>/co2` sensor.
- **Valve with a port.** If the power node publishes the "Puerto de la válvula CO2" `select` and its options include `CHN`, `co2_valvula` is also accepted on `switch/Salida N` without "Salida N max prendido": the protections are those of `switch/Valvula CO2`. The master asks the node for that port every 60 s until it sees it. While the node has not confirmed it (or the port value is missing), the output does not open: `POST /manual` with `on: true` returns 409 "falta que el nodo confirme el borne de la válvula", and closing goes through `switch/Valvula CO2`, which closes the valve on whatever channel it is on. Once the port is confirmed, ON, OFF and state go through `switch/Valvula CO2`.
- `GET /devices` includes `co2_valve_hour_s` for a power node that publishes "CO2 valvula ultima hora": seconds the valve was open in the last hour. It is `null` if the reading is invalid or older than 3 min.
  With the node's «CO2 tope por hora» setting published and a current reading it also carries `co2_valve_left_s`: what is left of the hour's dose
  (cap minus used, minimum 0). On reaching the cap (the node closes the valve by itself) ONE alert goes out per episode, key `co2-tope-hora:<device>`,
  «Tope de CO₂ por hora alcanzado (N s)»; it ends when the used amount falls below half the cap. Alert only: no order changes.
- Control does not use this field. It still uses `efectos` from `GET /limits`.
- `GET /devices` includes `impediment` on each element of `links`: why the master would not turn that function on; without an impediment it is omitted. Only on a confirmed device and on a link with a role. Values: `absent` (with a complete inventory, the node does not publish that output), `valve_port` (the node has not confirmed the valve channel), `protection` (the node has not confirmed the compressor protection yet) `co2_sensor` (there is no `<point>/co2` sensor in the room) and `aire_place` (an Air function saved outside an IR Air device, from before the rule: the control does not use it, it gets no compressor lock and it takes precedence over the others; the card says it once, in its notice, not in the impediment list). The web shows it as an impediment without recomputing it; anything else is a warning. It is not saved.
- `warning` (additive, in `links`): a master warning about that link. Today `no_power_relay`: a dimmable (DIM) light in a room without a light power relay (no power: `light.power.key` is null). Without a warning it is omitted. The web shows it as is, without deducing it.

## CO₂ guard

`GET /state` adds `co2_guard`:

```json
{"co2_guard": {"blocks": [{"kind": "sube_cerrada", "text": "CO2 bloqueado: sube con la válvula cerrada. …"}],
               "weak": false, "max_ppm": 2000, "rise_ppm_min": 30, "ppm": 850, "reading_block": ""}}
```

- `blocks`: the active blocks (`alto`, `sube_cerrada`, `congelado`, `erratico`, `puerta`, `puerta_sin_lectura`), with the text the web shows.
  Empty when the gas is clear. They release on their own; there is no route to release them by hand.
- `weak`: the CO₂ has not risen with the pulses for 1 h: not even 20 ppm, or not even 100 if it is more than 150 ppm below its target; or, without
  waiting the hour, it is under 400 ppm with the lights on, the door closed, a pulse in the last 20 min and no rise between two 5 min windows
  (or two mixing waits each, if longer): less than a 100 ppm per hour pace. Once raised, it stays until 420 ppm
  while the lights are on, the door is closed and there are pulses. It only warns: it does not block.
- `max_ppm` and `rise_ppm_min`: the current settings.
- `ppm`: the CO2 reading the gas is decided with (`null` without a reading). It comes from the source of the first CO2
  climate, enabled or not, or, without a CO₂ climate, from the `<equipo>/<slot>/co2` sensor that reads highest.
- `reading_block`: why that reading does not let the gas open, neither in automatic nor in manual: `sin sensor de CO2`,
  `sin lectura de CO2` or `CO2 en el tope de 2000 ppm`. Empty if it does. The web disables the manual ON with this text.

Settings go in `POST /settings`: `co2_max_ppm` (integer, 500-5000, factory 2000), `co2_rise_ppm_min` (integer,
5-500, factory 30) and `co2_door_min` (integer, 0-60, factory 0 = off: minutes with a room's door open that cut the gas; without a `puerta` role it never cuts. It is an intended cut: it shows in `blocks` and on the home page, but raises no alert. With the cut on, a door that does not report (its device without signal, the sensor unknown or no reading at all since start-up) also cuts, as `puerta_sin_lectura`, and releases when it reports again; it raises no alert of its own either, since «Sin señal» or «Sin lectura» already warn). Out of range or not an integer: 400, nothing changed. The cap can be lowered, never raised: a value
from 2001 to 5000 stays at 2000, which is the hard injection cap.

`light_night_min` (integer, 0-240, factory 10; 0 = no alert) is how long light must last in a row during the scheduled night
before the light-at-night alert (key `luz-noche`). It comes in `GET /settings` and is saved with `POST /settings`.

`room_down_min` (integer, 0-10, factory 0 = no such alert; with 2 it goes out after 2 min) is the window of the «Se cayó la sala» (room down) alert (key
`sala-caida`): if every device that was talking goes quiet together (3 or more, with their last voice within the window) ONE
alert goes out with how many and since when, and those devices' own alerts («sin señal», «sin lectura») do not go to Telegram: they stay in the list and in the
history. When they are back ONE «Volvió la sala tras N min» goes out; a device that is not back within 5 min gets its own alert again. If what stood
still was the master's tick, for that window or longer, «El master estuvo sin atender N min» goes out (key `master-parado`) with
no «back» message, and the devices have 5 min to talk again before alerting. Out of range: 400 without touching anything.

`lamp_drop_pct` (integer, 0 or 5-90, factory 0 = no alert) is the «Lámpara caída» (lamp down) alert (key `lampara-caida`): with the lights
on, out of the ramp and the lights' order unchanged, it alerts if the measured light falls by that percentage or more against the median of
its own normal value in ALL light sensors for over 10 min. At least two light sensors with a current reading are needed; a silent
sensor or a single sensor that drops does not alert. If the lights' order changes the reference restarts. Alert only. Out of range: 400, nothing changed.

`duty_high_pct` (integer, 0 or 50-100, factory 90; 0 = no alert): once a day, past local midnight, it alerts about each
dehumidifier, humidifier, extractor or heater output that was on that share of yesterday or more (key
`a-tope:<output>`; cleared at the next midnight). The whole day counts: what the master did not see (restart, no clock)
counts as off, so a restart may cost that day's alert, never add an extra one. A device with its alerts paused does not alert. Out of range: 400 without touching anything.

Without a CO₂ sensor in the room (a sensor entity with key `<equipo>/<slot>/co2`), `POST /devices/confirm` does not assign the
`co2_valvula` role (nor `co2`) and `POST /controllers` does not arm a CO₂ climate with an output that raises it: 400
with the reason. What was already armed can be saved again. On a confirmed device, giving that role to a `switch/Salida N`
in NC returns 409: the valve goes on NO.

CO₂ sensors of the Climate sensor: `<equipo>/<slot>/co2` comes from SCD4x (`scd4x_62`, I²C 0x62), SCD30 (`scd30_61`, I²C 0x61), MH-Z19 (`mhz19_uart`) or S8 (`s8_uart`, UART). Temperature and pressure from the BMP280 (`bmp280_76` and `bmp280_77`, I²C 0x76/0x77) are slots of the same device `<equipo>/`.

Each block and each unblock leaves an event in the log (`co2-bloqueo` / `co2-desbloqueo`, value = the type) and a
Telegram alert; while it lasts, the alert repeats at the Alerts interval (factory default 0: sent only once).

## Air conditioner setpoint

The Air page drives a single IR air conditioner with its own thermostat. It can be the Air node (`switch/Aire` and
`number/Consigna`), an ESPHome `climate/` (`climate_ir`) or the `IRHVAC` of a Tasmota IR. If several exist, the node
wins, then the `climate/`, then the `IRHVAC`, and an alert names the ones left without control. A `climate/` or an
`IRHVAC` always turns on in Cool and gets mode and setpoint in the same command. In the
Air conditioner page, `phase` (Dynamic) adjusts the setpoint to the phase target using canopy readings, `fixed` uses fixed day and night settings, and
`manual` leaves the routine setpoint to the user. All three modes resend ON every 30 min and evaluate emergency
cooling and the alarm. The new Air node waits for equipment confirmation and pauses control during a protocol search.

`GET /state` adds `aire`:

```json
{"aire": {"enabled": true, "mode": "phase", "idle": "", "output": "cp-aire/aire", "device": "cp-aire", "setpoint": 25, "target": 27,
          "temp": 26.8, "mean": 26.9, "franja": "dia", "why": "control", "text": "Canopy 27,8 °C de media en 15 min …",
          "emergency": false, "alarm": false, "door_open": false, "best_day": 25, "best_night": null, "fixed": null,
          "min_c": 20, "max_c": 27, "outlet_c": 18.5, "next_step_s": 840, "points": ["clima1/sht3x_44", "clima2/sht3x_44"]}}
```

- `idle`: why the master does not drive it, empty if it does. `apagado`: before the first tick. `sin_aire`: no output with
  the `aire` role is the Air node, a `climate/` or an `IRHVAC`. `apagar_sin_dueno`: the room would turn off the ON of an output with no owner. For the air conditioner the master
  runs, the «Turn off if left on without an owner» checkbox does not apply, ticked or not. `sin_configurar`: equipment
  needs saving. `buscando`: the node is searching. `apagado_forzado`: a manual OFF holds the output. `sin_respuesta`:
  Dynamic holds the setpoint because the canopy is not cooling. `sin_canopy`: Dynamic returned to its best known setting
  or held the current one after losing readings. `sin_contacto`: the master does not reach its node (weak signal or a
  hung node). The air keeps its last setpoint; if it does not come back alone, restart it.
- `setpoint`: the setpoint the node or the `climate/` reports; for an `IRHVAC`, the last one sent. `target`: the phase temperature for the period (`franja`: `dia` with the
  lights on, `noche` with the lights off). `temp`: the canopy average now. `mean`: the average of the control window
  without the door open, `null` without enough data.
- `outlet_c`: vent temperature from the Air node's `sensor/Salida del aire`. It is present with a valid, fresh reading.
- `why`: what left the setpoint as it is: `control`, `franja` (on a period change: the best known, or the current one shifted as much as the target changed), `fija`, `limite`,
  `emergencia`, `fin_emergencia`, `sin_respuesta` or `sin_canopy`; with `vpd_care`, also `vpd_bajo` (low VPD: it was not
  raised) and `vpd_alto` (high VPD: it was not lowered). Empty until the master changes it.
  `text`: the latest decision or the active alert.
- `best_day` and `best_night`: the last setpoint that left the canopy in band in each period. They are not saved: after
  a restart they are learned again, and the setpoint stays the one the node has saved.
- `fixed`: the fixed setpoint of the active period, or `null`. `next_step_s`: seconds until the next control check,
  0 if it is not running.
- `points`: the points that make up the average.
- `equipment` identifies the device (`device`), how the command reaches it (`via`: `nodo`, `climate` or `irhvac`), whether it
  has an `assistant`, and whether it is `configured`. On the node, once saved, it includes `protocol`, `type`, and,
  when the clock is valid, `tested_at` (UTC seconds). A `climate/` has no assistant, comes `configured`, with
  `assumed:true` (the split does not answer: the state is the last one sent) and with the `min_c`, `max_c` and
  `step_c` of its setpoint. In Manual, the Air page sends it mode (`cool` or `heat`) and setpoint through
  `POST /manual`; leaving Manual releases it with `POST /auto`. An `IRHVAC` works the same, plus the brand: it comes
  `configured` only once the brand is saved (`vendor`); without it nothing is sent. With no device limits, the setpoint
  runs from 18 to 28 °C in steps of 1.

`POST /aire/equipment` saves human confirmation. Send `device`, `protocol`, `type`, and `tested:true` after seeing
the air conditioner respond to a test. If the node is searching or has yet to report that protocol and type, it returns
409. Use `/devices/setting` for node options and buttons.

For an `IRHVAC`, `POST /aire/equipment` saves the brand: `{"device":"tasmota1","protocol":"MIDEA"}`, with no `type` or
`tested`. `protocol` is one of `GET /aire/vendors` (`{"vendors":["AIRTON", …]}`, the IRremoteESP8266 list); any other
returns 400. The command goes out as `IRHVAC {"Vendor":…,"Power":"On","Mode":"Cool","FanSpeed":"Auto","Temp":…}`.

The settings go in `POST /settings`, in the `aire` object. Each field present overwrites the current one and an absent
one keeps it:

| Field | Range | Factory | What it does |
|---|---|---|---|
| `mode` | `phase`, `fixed`, `manual` | `manual` | Dynamic, Fixed, or Manual. |
| `enabled` | bool | `false` | Compatibility with the previous configuration. `false` selects Manual. |
| `band_c` | 0.1-2 | 0.4 | Band ± around the target. |
| `step_min` | 5-240, integer | 30 | How often it may move the setpoint. |
| `window_min` | 2-60, integer, no more than `step_min` | 15 | Average of the last N min without the door (`puerta` role) open. It needs data in 60 % of those minutes. |
| `franja_settle_min` | 0-240, integer | 30 | Wait after each day/night change (including the first observed period). Learning and neighbor retries require the entire averaging window to follow this wait; control, emergency handling, and returning to the best setpoint remain active. 0 preserves previous learning behavior. |
| `step_max_c` | 1-5 | 2 | Maximum step: it moves the rounded error, at least 1 °C. |
| `min_c` | 17 to `max_c` − 1 | 20 | Dynamic routine floor, rounded up to an equipment step. |
| `max_c` | 18-30 | 27 | Dynamic routine cap. An older backup with a cap below 21 and no `min_c` loads a floor 1 °C below its cap. |
| `no_response_min` | 1-240, integer | 90 | Window Dynamic uses to check whether the canopy cools. |
| `fixed_day_c`, `fixed_night_c` | `number/Consigna` range and step in Fixed mode | `null` | Fixed mode requires both. With no node data, it uses 18-28 °C in steps of 1. The previous configuration accepts 17-30 and uses `null` to hand that period to the controller. |
| `vpd_care` | bool | `false` | Protect the VPD, in Dynamic. See below. |
| `healthy_c` | 0.5-3, more than `band_c` with `vpd_care` | 1 | Healthy band ± around the target where VPD rules. |
| `emergency_c` | 25-40 | 30 | Emergency: the sustained average at this or above… |
| `emergency_min` | 1-60, integer | 10 | …for these minutes, with data in 80 % of them. |
| `alarm_c` | more than `emergency_c`, up to 45 | 32 | Alarm. |
| `points` | up to 16 points | `[]` | Canopy points; empty = the temperature ones of the Climate sensors (`cp-clima*`). |

Out of range, with the window longer than the step, with the alarm not higher than the emergency or, with `vpd_care`,
with the healthy band not wider than `band_c`: 400, nothing changed.

**Canopy.** All three modes discard readings outside 5-45 °C and jumps above 3 °C from the point's last accepted
reading within one minute. With three or more valid points, the largest deviation is removed if it exceeds 3 °C
from the median of the others, then the remaining points are checked again. `aire:canopy_atipico` identifies the
excluded points. After 30 min without data, Dynamic uses the period's best known setting or holds the current one
and raises `aire:sin_canopy`.

**Protect the VPD.** With `vpd_care` and the canopy average no further than `healthy_c` from the target, Dynamic does not
raise the setpoint if the average VPD is below its band and a dehumidifier was on for 90 % of the window or more, nor
lower it if the average VPD is above its band and they were off for that same share. This also covers the jump on a
day/night change. If the dehumidifier cycled in the last hour, the temperature and VPD averages span whole cycles, from
turn-on to turn-on, until they cover `window_min` (60 min at most), without reaching past the last setpoint or the
day/night change. The VPD, its target and its band are those of the VPD controller in charge; the dehumidifiers are the
outputs with the `deshumidificador` role. Time with an unknown state counts against. If any of that data or the real
time is missing, it controls as without the option.

**No response.** If Dynamic reaches its floor or the reported setpoint drops by at least 3 °C over
`no_response_min` while the canopy average stays above target plus margin and fails to drop by at least 0.3 °C,
it holds the setpoint and raises `aire:sin_respuesta`. It resumes after the average drops at least 0.3 °C from the
alert baseline or the period changes. With the setpoint already at the floor, the alert gives the setpoint, the average
and the target. After a drop of 3 °C or more it states the cause: with a vent reading, a difference of 6 °C or more
below the canopy indicates insufficient cooling, and less than 3 °C indicates no cooling. In between, or without a
reading, the alert gives both possibilities.

**Emergency.** With the `emergency_min` average at `emergency_c` or above, the master requests `select/Modo` = `Frío`
(Cool) if available, sends the minimum setpoint and resends ON. The `aire:emergencia` alert goes out. During emergency
cooling it reasserts the mode and setpoint if they change. If the node reports OFF, it resends ON every minute. Below
`emergency_c` − 0.5, the alert closes, the mode stays Cool, and the setpoint returns to the fixed setting, the previous
setting in Manual, or the previous setting minus 1 °C within the Dynamic routine range. At `alarm_c` or above, `aire:alarma`
goes out and closes half a degree below that threshold.

**Force off.** `POST /manual` with the Air node's output, `on:false`, and no timeout saves `aire.forced_off:true`
and reapplies OFF on restart. If the node is searching, the master queues `button/Cancelar` before OFF. While active,
it pauses control and emergency cooling. `POST /auto` with the same output clears the flag and releases OFF.
`GET /settings` reports `aire.forced_off` (`false` by default). Use `/manual` and `/auto` to change it.
`/devices/setting` returns 409 for Search and tests that turn the unit on while the flag is active.

Each command leaves an `aire-consigna` event in the log: value = the setpoint sent, cause = `<why>: <text>`. So does
`vpd_care` when it starts holding the setpoint. A manual
or a rule that has the air conditioner off does not get the ON.

## Action history

Ring buffer of the last 256 actions sent since this boot, available even without an SD card.
The daily CSV keeps the persistent history. These are orders sent, not physical confirmations; reported states and
rejected orders do not increase the counts. A resend of `on` with no `off` in between does not count another start
either. The counts cover the retained window after filtering, regardless of `limit`, not the device's full history.

Each accepted `POST /manual`, `/manual/extend` and `/auto` also leaves a `manual` event in the log, whether or not an
order goes out (the output may already be that way): cause = the request's `actor` (`web` if absent), value =
`{"output","op","minutes"}` with `op` `on`, `off`, `extend` or `auto`, `minutes` `null` without a timeout, plus
`level`, `mode` and `temp` when given.

`GET /history?limit=100&key=p%2Fout&since=1790700000`:

```json
{"actions":[{"id":"p/out","value":"on","cause":"manual","epoch":1790700010,
"local":"2026-09-29 12:20:10","start":true}],"starts":{"p/out":1},"capacity":256}
```

Newest first. `key` and `since` are optional (epoch inclusive); `limit` is an integer 1..256, default 100. Without a
time, `epoch` and `local` are null; those actions do not match a `since` filter.
No actions: `{"actions":[],"starts":{},"capacity":256}`.
400 for a limit out of range or invalid numbers; with no matching key it returns an empty list.

## Alerts

`GET /alerts`:

```json
{"active":[{"key":"sin-senal:clima1","text":"clima1 sin señal",
"epoch":1790700000,"age_s":60}],
"history":[{"key":"sin-senal:clima1","text":"clima1 sin señal",
"epoch":1790700000,"active":true}],"capacity":128}
```

History newest first, 128 events in RAM since this boot; includes activation, effective repeat, and resolution
(`active:false`). `epoch:null` if there was no time when it was recorded. No alerts: empty arrays.
With `?history=0` it omits `history` (Settings asks that way: it only shows watching and controls); any other value
includes it. No own errors.

Each active alert that went out by Telegram carries `delivery`: `{"ok":true,"epoch":1790700005}` if Telegram received it (with
the time) or `{"ok":false}` if the send failed (it retries by itself). While it waits for the reply, or if it did not go by Telegram, there is
no `delivery`.

Additive: `watch` and `notify`. `watch` says what each alert watches now, `[{"id":"temp_high","state":"on"}]`:
it covers every alert the master evaluates. `id` is `temp_high`, `temp_low`, `rh_high`, `light_night`, `door` or
`fault` (these two only with a sensor of their role), `duty_high` (with an output that `duty_high_pct` watches), `temp_relative`, `rh_relative` or `co2_relative` (with an enabled
control of that variable), and the ones without a setting: `no_reading` (with sensors), `pairs` (with a same-air point),
`manual_long` (with outputs), `co2_no_rise` (with gas to guard), `device_silent` and `room_down` (with a confirmed device), `lamp_drop` (`no_source` with fewer than two current light sensors) and
`failures` (irrigation, air and command failures; always). `state` is `on` (set up and with a current reading),
`no_source` (set up, nothing to read), `unavailable` (set up, but it cannot be evaluated now) or `off` (off in Alerts).
With `unavailable`, `reason` says why: `no_clock` (no time), `light_mode` (lights are not on a schedule) or `no_night`
(the phase has no night); `light_night` and, without a clock, `duty_high`. The same sources each evaluator uses decide it. `notify`
says where alerts go: `{"telegram":false,"failed":false,"local_only":[]}`; `failed` means the last Telegram send
failed; `local_only`, the `controls` whose actions stay only in the log, without Telegram (today `door_cut`).

Additive: `controls`, the controls that act on outputs, `[{"id":"co2_guard","armed":true,"outputs":["gas1/valvula"],"last":null}]`.
`id` is `co2_guard` (CO₂ guard; listed when there is gas to look after) or `door_cut` (door cut-off; also needs minutes
or a door sensor). `armed`: set up and with a current reading. `outputs`: the gas outputs it acts on. `last`: its last
action since the master started, `{"action":"block"|"release","cause":"alto","age_s":300}`, or `null`. `cause` is
`alto`, `sube_cerrada`, `congelado`, `erratico`, `puerta` or `puerta_sin_lectura`. It lives in RAM and does not survive
a restart.

Keys (`<equipo>` = device, `<controlador>` = controller, `<salida>` = output): `sin-senal:<equipo>`, `sin-dato:<controlador>`, `sin-flujo:<salida>`,
`no-enviada:<salida>`, `manual-largo:<salida>`, `manual-perdido:<salida>`, `manual-sin-guardar`, `lamparas-no-prenden` (the lamps' node restarted, answered 200 to the
ON and they are still off 10 min later; not sent again), `luz-apagada` (the power has been off for 10 min during light
hours and nobody asked for it; not sent again), `luz-mantenimiento` (the power was cut at the device and the
light waits for “Resume power”). The resolved condition removes the active alert; a send failure is
resolved when another order to that output can be sent.
Long manual (`manual-largo`): more than 12 h, on or off, is cleared when the manual is released or expires.
Rule alerts are one-off (activation and immediate resolution in the history).
Telegram repeats an active alert at the Alerts interval (`alert_repeat_min`, 0-120; factory default 0 = only once) and
does not send the same key again within 10 min; this API does not depend on Telegram.


### Telegram: finding the chat

To set up Telegram without opening the `getUpdates` URL: you paste the token, write to the bot and the master finds the chat.

- `POST /cp/api/telegram/buscar` `{"token":"123456789:AA…"}`: keeps the token in memory (not in the configuration) and asks
  Telegram for the last ten messages to the bot. Without `token` (or with `"***"`) it searches with the saved one. 400 with
  `"campo":"telegram_token"` if it is missing or does not have the shape of the @BotFather ones (digits, a colon and 30 to
  64 letters, digits, `-` or `_`).
- `GET /cp/api/telegram` adds `busqueda`: `{"estado":"nada|buscando|listo|error","error":"token|webhook|sin_mensajes|sin_conexion|telegram",
  "detalle":"…","chats":[{"id":"-1002233","nombre":"Sala 1","tipo":"supergroup"}]}`. `token` is a token Telegram rejects
  (401 or 404); `webhook`, a bot with a webhook (409), where `getUpdates` does not work; `sin_mensajes`, nobody has written
  to it yet; `sin_conexion`, no answer within 20 s. It never carries the token.
- `POST /cp/api/telegram/webhook` `{}`: deletes the bot's webhook (`deleteWebhook`) and searches again. Only on request: if
  another app uses that webhook, it stops receiving messages.
- `POST /cp/api/telegram/elegir` `{"chat":"-1002233"}`: saves the token and that chat, which must have come up in the
  search (if not, 400 with `"campo":"telegram_chat"`), and sends the test alert, like `POST /cp/api/telegram/test`.

The token does not go to the log: the request is written as `telegram /bot***/getUpdates`.

Validation errors may carry `"campo"`, the key of the value that failed (for example, `"alert_repeat_min"` in
`POST /cp/api/settings`): the web opens its folded section and gives it the focus.

## Notes

`POST /cp/api/note` with `{"text":"...","actor":"web"}` (text of 1 to 512 bytes; `actor` optional, `web` by default).
It writes a `note` event to the day's CSV (the full record) and adds the note to the short list in the store
(section `notas`, the last 50). Without data storage, or with rows still waiting for the disk, it answers 503 and
saves nothing. If the disk fails right on this one, it waits in memory and answers 200.

`GET /cp/api/notes`: that list, newest first.

```json
{"notes":[{"epoch":1790700000,"text":"pH OK","actor":"web","phase":"vege",
"phase_day":12,"cycle_day":40}],"capacity":50}
```

`phase`, `phase_day` and `cycle_day` are the ones at the moment it was written (day 1 = the start day, like
`phase_progress` and `cycle` in `state`); `null` without a start date. `epoch:null` if there was no time: none is made up.

## Ping

`GET /ping` is public on PC and ESP32 and answers `{"ok":true}`. On the PC master it bypasses the tick's mutex
and adds `tick_age_ms`, the milliseconds since the last tick finished. A slow
tick (the disk, the PC building) does not delay the ping; the supervisor (`tools/pc-master/correr.ps1`) kills the
master only if `tick_age_ms` goes over `-TickMaxS` (factory 120 s) or if the ping does not answer for 1 min.
`atraso_ms` is how far the master is behind the clock: with slow ticks `tick_age_ms` goes back to zero on each one
while `atraso_ms` keeps growing; under 2 s is normal, and the supervisor does not use it. On the
ESP32 master the ping goes through the API queue. If the ticks fall behind, the PC master catches
up releasing the mutex every 100 ms, so the rest of the API answers too, more slowly. `sim/test_ping.sh` tests it with 3 s ticks.

## Device diagnostics

`GET /devices` keeps the list and adds per device:

```json
{"devices":[{"id":"clima1","host":"192.168.1.150","ip":"192.168.1.150",
"last_seen_epoch":1790700000,"last_seen_age_s":12,"rssi_dbm":-67,"rssi_age_s":12}]}
```

Partial example; driver, port, links, seen and the other earlier fields are still present.
`ip` is the known IPv4; null if the configured host is a name, which stays in `host`.
Last contact: discovery, SSE, or a successful HTTP response. Age null if there has been no contact yet; epoch null if
there was no time (mDNS carries no wall clock). RSSI in dBm, null when missing, invalid or more than 180 s old. RSSI age null if there has never been a sample.

Recognizes `WiFi senal` (WiFi signal) from the common recipe (also `WiFi señal`, `WiFi Signal`, `WiFi RSSI` and the
legacy id `sensor-wifi_senal`). When it arrives on a confirmed device, it automatically adds the link to `<id>/rssi`
if it is not linked and the key is free. It keeps WiFi links chosen by the user. New devices show diagnostics but do
not publish room signals. The automatic link is persisted; values and last contact are not.
`GET /state`, `/data?key=clima1%2Frssi` and the CSV receive the signal like the other sensors.
No new parameters or errors.

`Prendido` (uptime) and `sensor/Salida del aire` (the Air node with its probe) link themselves the same way, to
`<id>/uptime` and `<id>/salida_aire`, and reach the CSV and the chart. The outlet links on its first valid reading;
the 85 °C power-on value and anything outside -55..125 °C count as no data.

### Node restarts

The nodes' common package (`recipes/packages/cp-node-base.yaml`) publishes `Prendido` (uptime in seconds, every
60 s), `Motivo reinicio` (text_sensor of the `debug` component) and `Temperatura chip`, all three as diagnostics.
`GET /devices` adds per device:

```json
{"uptime_s": 7325, "chip_temp_c": 51.5, "reset_reason": "Brownout Reset", "restarts_hour": 1,
 "restarts": [{"epoch": 1790700000, "age_s": 7325, "reason": "Brownout Reset"}]}
```

- `uptime_s`: how long it has been on, estimated from the last reading; `null` without a reading or older than 180 s.
- `chip_temp_c`: the chip temperature, `null` as above. `reset_reason`: the last reason it showed.
- `restarts`: the last 20 restarts the master saw, oldest first. `epoch` is when it started (the master's time minus
  the uptime), `null` without a time. `reason` is `null` if the reason did not arrive.
- `restarts_hour`: how many started in the last hour.

A restart is detected when `Prendido` is more than 120 s below the expected value (the previous reading plus the time
elapsed) and does not exceed the time elapsed plus those 120 s. So a WiFi that drops and comes back does not count, nor
does an old reading the master processes late, and a restart that happened with the stream down does.
A node's first reading, when the master starts, does not count. Each restart leaves an event in the log: id = the
device, value = `reinicio`, cause = the reason, or `sin motivo` if it does not arrive within 1 min. They are not saved:
when the master restarts the list starts empty.

A single restart does not alert. With more than `node_restarts_hour` restarts in an hour (`POST /settings`, integer
0-60, factory 3; 0 = no alert) the `reinicios:<equipo>` alert goes out with the count and the last reason. It closes
on its own when the count drops.

## Configuration backup

`GET /backup`: JSON file (on host, `Content-Disposition: attachment; filename="canopilot-config.json"`).
`POST /backup`: uploads the same object; validates before changing anything. Format v1:

```json
{"format":"canopilot-config","version":1,"config":{
"devices":{"devices":[]},
"phases":{"active":"flora","scheduled":null,"phases":[{"name":"flora","started_on":null,
"lights_on":"06:00","light_minutes":720,"day":{"temp":25,"rh":50},"night":{"temp":20,"rh":50}}]},
"controllers":{"controllers":[]},"virtuals":{"virtuals":[]},"rules":{"rules":[]},
"room":{"id":"Sala","light_mode":"schedule","on_lux":100,"off_lux":50},
"settings":{"telegram_token":"","telegram_chat":"","web_password_enabled":false,"web_password":""},
"tasks":{"tasks":[]},"shortcuts":{"shortcuts":[]}
}}
```

The sections use the format of their GET/POST, with the full credentials of devices and settings.
The file contains secrets: store it as private configuration. If the password changes on restore, the next request
uses the restored password.

`version` is the config format, not the Canopilot version: it only goes up when a change breaks what is stored, and
a master with a new format migrates the previous one when loading it. A backup in a format newer than the master's
is rejected with 400 (*es de una versión más nueva de Canopilot*). If the stored config is in a newer format, for
example when going back to the previous binary after updating, the master starts with the factory config, does not
overwrite it and every save answers 500 until the master is updated or a backup in its format is restored.

Whole backup, with no partial merge. The `cp_core` validators do not silently discard invalid devices, duplicate
ids/endpoints/keys, or clashes between virtuals and devices. It keeps references to sensors/devices that are
temporarily absent, which the usual API allows. It does not include telemetry, histories, manuals, the irrigation
queue or the active shortcut.
Restoring releases manuals/queue and sends the previous outputs off before resuming automation with the new
configuration. The active shortcut keeps its copy of actions regardless of the backup. The `shortcuts` section is
backed up; an older backup without that section takes the factory shortcuts, and `shortcuts:[]` keeps the list empty.

400: invalid version/format/sections/config. 503: could not save (active config not modified).
It is persisted as a single `config` blob; later edits update that blob. The host replaces it atomically. On boot the
full blob is preferred; without it, the older sections are read.

## Shortcuts and irrigate now

Product contract: [ATAJOS.md](ATAJOS.en.md). The people-pause is generalized into a single shortcut mechanism.
`/presence` and the `presence` object in `/state` are removed.

`GET /shortcuts` and `POST /shortcuts` use the same configuration section:

```json
{"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":30,
"actions":[{"target":"co2","do":"off"},{"target":"luz","do":"level","percent":10}]}]}
```

Up to 4 shortcuts; unique ids of 1..64 bytes, non-empty name (up to 96 bytes UTF-8), integer minutes 1..1440. Each
target appears only once per shortcut. Empty lists of shortcuts and of actions are allowed. Targets/actions:

- `co2` and `riego`: `off` only; never `on`.
- `luz`: `off` or `level`, with integer `percent` 1..100. `level` only acts on `luz` outputs with brightness (ESPHome
  driver, `light/` entity, link with `"dimmable"` other than `false`: the checkbox «Regulable» («Dimmable»)). It is
  saved even if there are none: it is inactive, without invalidating configuration, backup or boot; a binary output
  does not receive DIM.
- `extractor`, `ventilador`, `deshumidificador`, `humidificador`, `calefactor`: `off` or `on`.

Targets that are temporarily absent can be saved. The web offers all of them and marks those that have no outputs.
Without a `shortcuts` section, `presencia` («Estoy en la sala», “I am in the room”, 15 min, `co2:off`) and
`fumigar` («Fumigar», “Fumigate”, 30 min, `co2`, `extractor`, `ventilador`, `luz`: `off`) are created.
`shortcuts:[]` removes the buttons; it does not restore the defaults on restart.

`POST /shortcut {"id":"fumigar"}` starts with the configured duration and requires a valid real time.
Success: `{"ok":true,"until_epoch":1790701800}`. It replaces the active one, even with the same id: the time limit
starts from zero. It adds no time or actions from the previous one. `POST /shortcut/stop {}` ends it now, is
idempotent and works without a time. There is no «Extender» (“Extend”) for shortcuts.

`GET /state` publishes the active shortcut and the copy of actions it started with:

```json
{"shortcut":{"active":true,"id":"fumigar","name":"Fumigar",
"until_epoch":1790701800,"remaining_s":840,
"actions":[{"target":"co2","do":"off"},{"target":"luz","do":"level","percent":10}]}}
```

Inactive: `active:false`, `remaining_s:0`. Without a real time and active: `remaining_s:null`, even though the master
keeps a local monotonic deadline to expire it. `until_epoch` is null if there is no active end. Editing or restoring
configuration does not change the active copy, even if its definition is deleted.

`co2` groups the `co2_valvula` role, the `co2` role, keys ending in `/co2`, and outputs of controllers that raise
CO₂; for that reason it does not include the exhaust fan that lowers it. `riego` groups the pump, zones and interlock
valves. Its `off` cuts the current request and the queue, with the pump before the valves, and does not replay them
when it ends.
The ON ban applies based on the output's membership in those groups, even if another target of the shortcut or the
fan base reaches it. It also protects the pump kept by an irrigation in progress.

`off` and `on` release earlier claims, force their state on every tick above manual, rules and controllers, and
remove opposing commands from the outbox. When it ends, automation resumes; it does not replay an earlier manual `on`.
A manual that contradicts the active force responds 409; one that matches stays allowed.

`level` does not turn on a light that is off: while it is on it sends X % and keeps the other DIM values as the normal
level. When it ends, if the light is on, it restores the last level received or requested before or during the
shortcut; without a known level it uses 100 %. Lights without brightness are skipped for `level`. Turning on and off
remain under their usual automation. If it ends off, it keeps the pending restore and sends the normal level when it
is on again.

The end time, the copy of actions and the normal brightness levels are stored in `shortcut`, outside the backup.
The normal levels survive a restart; the echo of the imposed DIM does not replace them. After restarting without a
time, it stays active until its end can be compared; if it loses the time without restarting, it may expire by uptime.
On the host it requires `cp_master_host --state DIR` (the `tools/pc-master/correr.ps1` runner uses `--state estado`).
If the record cannot be read, `config_errors` reports it and CO₂ stays paused until `POST /shortcut/stop`; starting
another one responds 409. The presence record from the earlier format is converted into a shortcut with its active
pauses; no second pause is left.

400: invalid definition, id or action. 404: unknown id. 409: no real time to start, or an unreadable active record.
503: the active change could not be saved; it is applied in RAM, but persistence is not promised (includes Stop).
SISTEMA §8 still recommends an independent alarm for people; the host tests do not confirm the physical effect.

The `ventilador` role has a base `on`, reasserted on every tick with cause "ventilación" ("ventilation"); a manual, a
rule with a duration, and a shortcut take precedence over it. For CO₂, if no output has the configured and known
`exhaust_role`, saving the controller is allowed and the exhaust barrier is considered met. With an assigned exhaust
fan, it keeps the requirement to observe it off and fresh; the other barriers still apply. An unknown role is kept
when saving, backing up and restarting, but it blocks CO₂: `why:co2_exhaust_role` and alert `extractor-rol:<id>`.
Known roles are the factory output roles and the custom roles with at least one output assigned. Fixing it removes
the alert. An OFF rule for the fan without a duration sends no commands: it records that it requires a duration; the
web requires a positive value.

`POST /irrigate` keeps `{"zone":1,"minutes":2}`; `{} ` repeats the last accepted manual request since this boot. A
finite duration >0 and up to 10080 min (7 days, the core's numeric limit).
`GET /state` adds `irrigation.last`: `{"zone":1,"minutes":2}` or null.
400 for an invalid zone/duration; 409 if there is no last request or irrigation is paused; 409 with `"la zona ya riega"`
("the zone is already irrigating") if that zone is irrigating and there is no pending stop. A request that is queued
responds 202 `{"ok":true,"queued":true}`: behind another zone or a pending stop. Each zone takes only one place in the
queue: the new request replaces the queued one.
`POST /irrigate/stop` with `{}` cuts and empties the queue. When a pause ends, the user can repeat the last request;
the pause never restarts it on its own. This shortcut is not saved between boots.

`POST /irrigate/pause` with `{}` responds 202 with `stage:"pause_requested"`, or 409 if the sequence cannot be paused.
It turns off and confirms the pump and valve in the existing order before publishing `paused`; it keeps the remaining
time and the queue. `POST /irrigate/resume` with `{}` responds 202 with `stage:"resume_requested"` only from `paused`,
or 409. `/state` publishes those stages; `remaining_s` stays stopped during the pause and `total_remaining_s` includes
the current job and the queue.
The priming `prime_s` is added once when a job is accepted; resuming does not add it again.

`POST /cp/api/irrigation/hand` with `{"liters":2.5,"ago_min":90,"actor":"web"}` (everything optional) logs a hand
watering («Log watering»): a `riego` event with value `a mano` or `a mano 2.5 L` in the CSV (and in `/history`), stamped
`ago_min` minutes ago (integer 0 to 2880, 48 h; now by default). `liters` greater than 0 and up to 10000. It only logs: it
opens no valves and touches no pumps, programs or queue. Out of range: 400. No master time: 409. No data storage, or
rows still waiting for the disk: 503, and it is not logged. If the disk fails right on this one, it waits in memory: 200.
Automatic irrigation does not write this event when it runs, so nothing is duplicated.

During an active or paused sequence, `/manual`, `/manual/extend` and `/auto` reject with 409 the commands to its pump
and to all its valves; other controls remain available.
«Parar» (Stop) empties the queue and halts the sequence, releasing its claims. A previous ON claim from another source
can become effective again when they are released: Stop does not cancel those claims.
Job, queue and manual pause are volatile and are not restored when the master restarts.

If «Pausar» (Pause), «Reanudar» (Resume) or «Agregar a cola» (Add to queue) get a 503 with uncertain result, the web
checks the state and keeps the uncertainty alert. It does not repeat the POST automatically.

## Advanced node settings (number) and priming per zone

The protections of the irrigation node and of the dehumidifier (zone cap, minimum open time, pump cap and rest,
compressor times) are ESPHome `number` entities in the configuration category: they live on the node, stay in force
even if the master or WiFi goes down, and survive a restart (`restore_value`).

`GET /devices` adds `settings` per device, one entry per `number` the device announces (cap of 48 per device):

```json
{"settings":[{"entity":"number/Bomba max","name":"Bomba max","value":600,"unit":"s",
"min":1,"max":3600,"step":1,"config":true}]}
```

`value` is the last state received over SSE (null if none has arrived yet). `unit`, `min`, `max` and `step` come from
the device's initial dump and are kept when a later state does not include them; null if the device did not provide
them. `config` is true if the category is configuration. `kind` identifies `number`, `select`, `switch`, or `button`.
A `select` carries its text `value` and the node's `options`.
`rule_output` is only sent on a setting a rule may change, on a confirmed device: it is the output targeted by the
`/rules` action `{"kind":"setting","output":"aire1/aire","entity":"select/Ventilador","value":"Media"}`. The allowed list
is fixed (today, the air conditioner fan). `POST /rules` returns 400 for any other setting, for an option the node does
not publish, or if the node has not published it yet. When it fires it sends one request, only if the value differs, and
repeats it every 60 s until the node confirms it: 6 per hour per setting at most, and it gives up after an hour. It waits
while the air conditioner assistant runs; with the output in manual it is dropped. If the node stops publishing the
option, the rule goes to `review`.

`POST /devices/setting`: `{"device":"riego1","entity":"number/Bomba max","value":900}`. A `number` uses a JSON
number, a `select` a text option published by the node, and a config `switch` 0 or 1. For a config `button` send 1.
Success: `{"ok":true}`. The new value appears when the device publishes it.

Each order that goes out leaves an `ajuste` event in the log: cause = the request's `actor` (`web` if absent), value =
`{"device","entity","from","to"}` with the value the node had (`null` if unknown) and the new one. A floor the
node already has is not rewritten and leaves no event.

| Code | Reason |
|---|---|
| 400 | Invalid `value` type, out-of-range value, unknown option, entity without a setting, or device other than ESPHome |
| 404 | unknown device or entity |
| 409 | device not confirmed; `1` on `switch/Salida N NC` for a CH in Lamps, or on `switch/Salida N en Lámparas` for a CH in NC (a lamp uses NO); `1` on `switch/Salida N NC` for the CO₂ valve's CH, or setting `select/Puerto de la válvula CO2` to a CH in NC (the valve uses NO) |

Limits that cross between settings (for example zone maximum against minimum open time, or dehumidifier off time below
180 s) cannot be expressed by a `number` alone: the node's lambda applies them when they are used, so a crossed value
does not break the device. See `Nodos/Riego/riego.yaml` and `Nodos/Potencia/potencia.yaml`.

Priming per zone: `prime_s` in `GET`/`POST /room` is a list of up to 4 numbers (seconds, 0..3600, rounded; zone i uses
the i-th). Missing or `[]` means zeros. Irrigation requested (manual, rule or controller) that enters the queue adds
`prime_s` of its zone to the duration. A repeated request for a zone already irrigating or queued does not add it
again. Out-of-range numbers, text, or more than 4 elements: 400.

`GET /irrigation/programs` includes `programmed` on each zone: `true` if the zone was saved from Programs, even off with the factory block; `false` otherwise (the web shows it blank and does not offer it as a "Copy program" source). It has a single rule, in the master: in `POST` it is optional and only marks. `true` makes it programmed; without it, or `false`, it keeps what was saved: it is not deduced from the values and a programmed zone is never unmarked. The same holds in `phase_programs`. It is persisted only when `true`; an older save without the field is read with the old rule (off, in seconds and with only the factory block = not programmed). Any other value type: 400.

`GET /irrigation/zones`: per-zone readiness, the same in Today, Programs and Installation, which reread it with the poll.
`{"pressure_switch":false,"pump":"riego1/bomba","zones":[{"zone":1,"valve":"riego1/zona1","device":"riego1","max_s":90,"flow_ml_min":0,"missing":[],"ready":true}]}`.
`pump` is the pump output (`null` without a pump or with a pressure switch). Each zone with a valve or with a program in
the effective program (the active phase's, with per-phase programs) is listed. `valve` and `device`: its output and its
device, or `null`. `max_s`: Zone max open reported by the device, `null` without data. `flow_ml_min`: the general
program's (0 = not measured). `missing`: `valve` (no valve, or a link that no longer exists), `device_silent` (the
valve's device does not answer: no news within `signal_max_age_s`), `max_unknown` or `max_zero`. `ready` is an empty
`missing`.

## Manuals, irrigation, storage and history

### Manuals and a master restart

A `POST /manual` without `minutes` survives a master restart: it is saved in `estado/manuales.json` before the reply and
comes back at startup through the same validation, compressor rest included. One with a deadline is not saved. Only the
manuals in effect are kept: `/auto`, a manual with a deadline, a shortcut that takes the output, removing the device or restoring a
backup takes it off the disk. The forced air conditioner off stays in the settings (`aire.forced_off`).

- An ON for CO₂, the irrigation pump or an irrigation valve never comes back.
- An ON for a light on a schedule waits for a trusted clock; if the light is in maintenance, it does not resume it.
- It holds for the function the output had: if its device or function changed, also with the master off, it does not come back.
- One that cannot come back is not retried and leaves the alert `manual-perdido:<salida>` with the reason. It closes with
  the next `/manual` or `/auto` for that output.
- If the file is damaged, the master still starts, loads what it can read and says so in `config_errors` (`manuales`).
- If the disk does not let it be read, it says so too, does not overwrite it and tries every minute: the manuals come back
  when it can. A `/manual` or `/auto` before that prevails over what was saved; if it still cannot be read, it is rewritten
  with the ones in effect.
- If it cannot be saved, `manual-sin-guardar` stays active and saving is retried every minute.

### Run a saved task

`GET /cp/api/tasks` returns `{"tasks":[{"id":"r","name":"Water","path":"irrigate","body":{"zone":1,"seconds":30}}]}`.
`POST /cp/api/tasks` saves the list without issuing commands.

`POST /cp/api/tasks/run` takes the displayed task object as `task`:

```json
{"task":{"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":30}}}
```

The master looks up the ID and compares the name, path and body before admitting the command in the same request.
If the task changed or was deleted, it returns 409 with `"campo":"task"` and admits no command.
Execution uses the stored body. For a `manual` task, top-level `minutes` overrides the duration for that request.
The effective duration must be a whole number from 1 to 10080 minutes and is still subject to `/manual` validation.
An override on an irrigation task returns 400. Running a task leaves the saved task intact.
For irrigation, 200 acknowledges admission. Read `irrigation` in `GET /cp/api/state` for progress.

### Extend a manual without resending the command

`POST /cp/api/manual/extend`: `{"key":"potencia1/extractor","minutes":15}`.
`key` is a non-empty string; `minutes` is required, numeric and finite, in **0..10080** minutes, like the range of
`POST /manual`. It accepts fractions; it is rounded to the nearest millisecond. A positive value that rounds to zero is
rejected; zero leaves the deadline unchanged. It is added to the previous expiry, not to the time of the extension. It
only accepts a timed manual whose deadline has not ended yet, even if the tick has not yet processed its expiry.

Success 200 (example: 44 minutes left):

```json
{"ok":true,"key":"potencia1/extractor","manual_remaining_s":2640,"manual_until_s":1790702640}
```

Times use the same calculation as `/state`: seconds remaining, rounded up, on the monotonic clock; `manual_until_s` is
the current epoch plus those seconds, or `null` without a time. The response and `/state` reflect the new deadline
immediately. It does not change `on`, mode, temperature, level, cause, owner or start of the manual; it does not
generate a resend to the device or another action in the history. Extra fields in the request are ignored. A manual
with a deadline does not survive a master restart.

A shortcut's force cannot revive an ON manual that it removed. An OFF manual accepted during the pause can be extended
and keeps its command and times in `/state` (the effective owner remains `atajo`). The CO₂ interlocks still apply on
every tick; extending does not enable opening gas without safe light/extraction. The `manual-largo` alert
keeps the age from the original request; extending does not reset its threshold of more than 12 h.

Exact errors (the manual is not modified):

| Code | Body | Condition |
|---|---|---|
| 400 | `{"ok":false,"error":"el cuerpo no es un objeto JSON"}` | Invalid JSON or not an object |
| 400 | `{"ok":false,"error":"falta key"}` | key missing, empty or not a string |
| 400 | `{"ok":false,"error":"minutos no válidos"}` | minutes missing, not numeric, boolean, not finite, or outside 0..10080 |
| 400 | `{"ok":false,"error":"duración menor que 1 ms"}` | positive minutes that round to 0 ms |
| 400 | `{"ok":false,"error":"plazo manual fuera de rango"}` | The accumulated duration since the start would exceed `UINT32_MAX` ms (4294967295 ms), the core's deadline limit |
| 409 | `{"ok":false,"error":"no hay manual temporizado activo"}` | No manual on the output, or one that is open-ended, released or expired; manual irrigation has its own stop and is not extended here |
| 409 | `{"ok":false,"error":"salida pausada por atajo"}` | Output paused by a shortcut without a current OFF manual |
| 401 | `{"ok":false,"error":"falta la contraseña"}` | Authentication required, as for the other routes |

Key and minutes are validated before the manual is checked. On a paused output, the shortcut error takes precedence over
the missing or open-ended manual error, unless there is an OFF manual.

`outputs[].command` in `GET /cp/api/state` is the latest command accepted for queuing; `outputs[].effective_command`
holds the values the driver expects for that command, and `reported` what the device was observed doing. If a current
shortcut decided the command, `command` adds `origin: "shortcut"` and `origin_id` with the shortcut ID. Other commands
omit both keys. The origin comes from the command's seal, not from the `cause` text, which stays the one in the CSV.

`command.block` (additive): if the command was blocked, the block code: `pending_off` (pending cut-off), `co2_guard`,
`co2_reading`, `co2_interlock`, `pump_first` (the pump goes first) or `pump_no_valve` (pump with no open valve). Without
a block it is omitted. The web reads it from here, not from the `cause` text.

One change is not additive: when the shortcut behind that latest command expires, stops or is replaced, the command no
longer applies even if it reached the device, and `command` and `effective_command` become `null` (the value they
already had with no command at all) until another command is accepted. `reported` and the CSV do not change. A client
that shows the command must tolerate `null`; the web already does and hides "Master command".

The rest of `GET /cp/api/state` adds fields without removing the existing ones:

- `outputs[].manual_cmd`: accepted manual command, kept separate from the state sent or observed.
  Air example: `{"on":true,"mode":"cool","temp":23.5}`; relay: `{"on":false}`;
  with a reported level: `{"on":true,"level":35}`. `on` is always a boolean; `mode` appears if it was received as a
  string (even empty), and `temp` and `level` if they were received as finite numbers. It does not include `output`,
  `key` or `minutes`. It is `null` without a manual; it is also available on open-ended manuals, and it is cleared when
  the manual is released or expires on the tick. It keeps the fields of the accepted request, including the optional
  ones of an OFF. Ignored fields are not invented. A non-null `level` requires a finite number from 0..100; boolean,
  text and out-of-range values get 400. On a light with brightness, an ON manual with `level` sends DIM; during a
  `level` shortcut, that request updates the normal level to be restored when it ends. On non-dimmable outputs it keeps
  SWITCH control, without trying DIM. Each brightness request is consumed once sent; a later reading does not re-arm
  it. The echo of the last imposed percentage keeps being ignored after Stop, so that an old report does not replace
  the normal level. An interlock can keep the output off even when `manual_cmd.on` is true: that is not physical
  confirmation.
- `outputs[].manual_remaining_s`: seconds remaining on the timed manual, rounded up; `null` without a manual or with an
  open-ended one. It is computed on the monotonic clock, even without a valid time and across the millis rollover. The
  next tick applies the expiry.
- `outputs[].manual_until_s`: estimated expiry epoch, from the time of the query; `null` without a valid time, without
  a manual, or if it is open-ended. It follows wall-clock adjustments.
- `outputs[].manual_by`: where the manual came from: `"web"` (`POST /manual`, the only source of manuals today:
  Telegram, shortcuts and rules do not create them). `null` without a manual. With a single source the web does not
  show it. It does not identify the authenticated user, nor is it inferred from the cause. `owner` and `cause` are kept.
- `outputs[].on` of an output the master does not drive (linked with `apagar_sin_dueno: false` and unowned, like an
  air conditioner run by its setpoint): there is no command, so it carries what the device reports (`false` without a
  report). The output that powers the lamps is the exception: `true` unless the maintenance cut is on.
- `outputs[].valve_port`: only on the output with the CO₂ valve that goes through the Power node's «Puerto de la válvula
  CO2» selector. `channel` is the channel the master asks the node for (in the form `"CH<n>"`) and `confirmed` whether the node
  already reports it. Until it is confirmed, the valve does not open and a manual ON is rejected.
- `irrigation.stage`: the actual stage of the sequence: `idle`, `valve_open`, `pumping`, `pump_stopped` or
  `valve_closed`. `pumping` is also used for gravity irrigation.
- `irrigation.remaining_s`: seconds of the timed stage, rounded up and clamped to zero; `0` when idle. `null` while
  waiting for an opening or closing reported by the node (there is no bounded deadline). If no pump was commanded,
  `valve_open` already uses up the irrigation time.
- `irrigation.total_remaining_s`: remaining **irrigation time** budget for the current zone plus the FIFO queue,
  including priming. It excludes confirmation waits and opening/closing; it is not a promise of a finish time. On stop
  the queue is discarded and the budget is zero, even if a valve-closing confirmation is still pending. It does not
  change when the job in progress is reconfigured.
- `irrigation.queue`: FIFO array of `{"zone":2,"minutes":2.05}`; effective minutes, with priming included and possible
  fractions. `queued` is still the counter. The current job is not in the queue. Before the first tick, all requests
  are in it.
- Per-zone readiness does not travel in `/state` (Status polls it often and does not use it): see
  `GET /irrigation/zones`.
- `irrigation.program_source` (additive): which program today's turns come from. `general` without per-phase
  programs, `phase` the active phase's own, `general_fallback` the general one because the active phase has none.
- `irrigation.today[]` (additive): run `id`. It comes from the start time (`(local day × 1440 + minute) × 16` plus the
  turn's zone, or 9-15 without a turn): it does not repeat across restarts and a restored run keeps its own. Without
  time it is the run number of this boot. A manual run in the same minute as the last restored run takes the next free
  one, and a turn's retry gets its own. It carries at most the day's last 48 runs. `stopped`: `true` if a requested Stop cut it (a stop, not a failure); with an uncertain end it is
  `false`.
- `storage`: `{"kind":"disk","ok":true,"last_error":null}`. `kind` is `disk` for FileLog with a configured directory,
  `sd` for SdLog, `none` with no configured destination. `ok` comes from `DataLog::ready()`; `false` with no
  destination, with a missing directory, with rows the disk did not accept, or when a row has waited over 60 s for the
  disk. Those rows wait in memory (16 MB on the PC, 32 KB on the ESP32; past the cap the oldest one is lost), go in in
  order once the disk writes again, and `ok` comes back by itself. After a minute the `historial-sin-guardar` alert goes
  out; if a row is lost with none left waiting, it goes out right away and closes after an hour. ESP32 inherits
  `SD no disponible` when `sd_log.ready()` is false: the current wrapper does not keep the detailed cause of the mount
  or write. `last_error` is a string or `null` when no error was reported. The legacy `sd` boolean is kept.
  `system_card` is `true` when the Linux master stores the data on the microSD the system boots
  from (a Pi): the web warns that it should move to USB. On the ESP32 and on Windows, `false`.
- `platform`: `esp32`, `windows` or `linux`, depending on where the master runs.
- `pending_rules`: time rules that irrigate and were left waiting for today's confirmation, such as
  `[{"id":"0800","name":"riego 8"}]`. Empty without a valid time. See the late-irrigation section below.

`GET /cp/api/history` keeps commands and counts, but declares its uncertainty:

- Short history: each `actions[]` adds `source:"command"` and `observed:null`. `value` and `start` keep describing what
  was sent, even if another state is reported later.
- History by range (`hours`/`keys`): each event becomes the tuple `[epoch,id,value,cause,source,observed]`; `source` is
  `command` for actions and `event` for events. The first four elements keep their meaning; `observed` is `null`. It
  applies both to the persisted CSV and to the recent ring buffer, without duplicating them.
- There are no observed spans in these records: a consumer must mark the real state between commands as unknown,
  without extending `on`/`off` from `value` as confirmation from the node. The current observation in `/state` does not
  prove the historical state either. CSV `state` records are not turned into intervals: they only record changes and do
  not prove continuity.

### Unknown-observation limit

With `history?observed=1`, a transition from known to unknown publishes `[epoch,id,"unknown",cause,"observed",null]`.
The epoch is the detection instant of the current loss of observation; it does not assert a physical change. ON/OFF
keep their booleans. It adds no commands and does not change freshness. The UI cuts the known span and leaves the gap
until the next observation; a command does not fill it.
