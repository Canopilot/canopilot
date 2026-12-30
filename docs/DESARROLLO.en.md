[Español](DESARROLLO.md) · **English**

# Development

Short guide to working on the code. What it describes lives in the repo; if that changes, this guide changes too. How to propose changes: [CONTRIBUTING.md](../CONTRIBUTING.en.md).

## What you need

- **C++:** bash and g++ with C++17 (on Windows, MinGW-w64 and Git Bash). Enough for `tools/test.sh`.
- **Web:** Node 22. For the web tests, also Playwright with Chromium.
- **Recipes:** Python 3.12 or 3.13 with the ESPHome version pinned in `requirements.txt`, in a `.venv` at the repo root. The scripts look for it there.

To set everything up on Windows, with the repo in a short path such as `C:\canopilot`: Windows rejects paths longer than 260 characters, and with the repo deep inside other folders the ESPHome installation exceeds that limit and fails.

1. Git for Windows (includes Git Bash) and MinGW-w64.
2. Node 22: the portable zip from [nodejs.org](https://nodejs.org/dist/), in a folder of your own added to the PATH. It
   needs no installer.
3. At the repo root, the same packages the CI installs (they go to `node_modules/`, which git ignores):

   ```
   npm install --no-save playwright eslint@9 @eslint/js@9 globals
   npx playwright install chromium
   ```

4. The `.venv`, with ESPHome and clang-format (the CI's style alert):

   ```
   py -m venv .venv
   .venv\Scripts\python -m pip install -r requirements.txt clang-format
   ```

5. To build firmware, ESP-IDF needs a short path (ARQUITECTURA, pitfall T18): `tools/compile_all.ps1` sets `ESPHOME_ESP_IDF_PREFIX=C:\ESPHome\idf` automatically. The first build downloads ESP-IDF and the toolchains (several GB).

The repo uses LF on all systems (`.gitattributes`): with CRLF the bash scripts do not run, and the embedded web does not produce the same bytes on Windows as on Linux.

## Structure

- `components/cp_core/`: host-side C++ logic (controller, master HTTP handlers, history, state). It is also compiled for the PC so the tests can run.
  - `master_api_*.cpp`: master API handlers (irrigation, control, phases, devices, data, settings, etc.).
  - `master_historial.cpp`, `master_estado.cpp`: master history and state.
- `components/cp_master/`, `components/cp_node/`, `components/pca9554_caliente/`: ESPHome components: master, node and `pca9554_caliente`.
- `web/src/`: web sources (loose JS and HTML files). `web/index.html` is generated: do not edit it by hand.
- `test/`: host tests in C++ (`test/*.cpp`, fixtures and fakes in `test/`). `test/web/tests/`: web tests against the real page (`NN-tema.js`).
- `sim/`: room and browser simulator (`sim/build.sh`, `sim/cuarto.sh`, `sim/vivo.sh`, `sim/recipes/run.sh`).
- `tools/`: build, test and validation scripts.

## How to test

- `bash tools/test.sh [filter]`: host tests of cp_core. The filter is a substring of the test name; on Windows, write it without accents (`guardi`, not `guardián`), because the console may change the argument's encoding.
- `bash sim/web_test.sh [filter] [--archivos 03,05]`: web tests in a browser at 390 px, in parallel batches
  (`WEB_TEST_TANDAS`, half the cores by default, between 1 and 4): each batch sets up its own room and runs a
  contiguous range of chunks; the `web: ok/total` summary adds them all up.
- `bash sim/e2e.sh`: API → master → fake devices (ESPHome, Shelly, Tasmota and MQTT), control, restore (pending review in the master) and fallback. Builds before starting.
- `node sim/control_blocking.mjs`: control continuity regressions during delayed COMMAND and history reads. Also, `--scenario command --timeout` and `--scenario command --connection-error` check real transport errors. Requires `bash sim/build.sh`.
- `node test/probar_test.mjs`: runner selection, order and exit codes with fake suites.
- `powershell -NoProfile -ExecutionPolicy Bypass -File test/instalar_pc_test.ps1`: the PC installer
  (`tools/pc-master/instalar.ps1`) on a temporary folder, with the task, the firewall, the processes and the network
  simulated: new install, an update that keeps the port, and a different `-Puerto` when updating. Windows only;
  `probar.sh` runs it in the artefactos suite if it finds `powershell.exe`.
- `bash sim/test_cleanup.sh`: induces failures with real processes (E2E with a live heartbeat loop and web before the browser), requires rc 1 and 37 and checks terminated PIDs and free ports.
- `bash sim/recipes/run.sh`: simulation of the recipe barriers.
- `bash tools/validar_recetas.sh`: validates the recipes and the Nodos with ESPHome (needs ESPHome installed).
- `bash sim/vivo.sh [speed] [seed]`: a simulated room with the climate moving on its own, to look at the web at `http://127.0.0.1:8095/cp/` without hardware.
- `bash tools/probar.sh [--plan] [--todo] [base]`: runs only the suites that match what changed against the base. `--plan` shows what would run without running it; `--todo` runs all of them, including the web artifact check (`node tools/build_web.mjs --check` and `node tools/embed_web.mjs --check`). Logs go to `.build/probar/`.

Without options, `probar.sh` combines changes against `base` (the merge-base with `origin/main` by default) and uncommitted files. Documentation alone selects no suites; C++ tests select `cpp`; web, cp_core, simulator and shared compiler changes also select E2E and latency; the home page (`sitio/`, `tools/sitio.mjs`, `sim/sitio_test.mjs`) selects `sitio`. An unrecognized path selects everything. `--plan` applies the same rules without executing; `--todo` forces `cpp`, `artefactos`, `build`, `web`, `e2e`, `latencia`, `recetas`, `validar` and `sitio`. Latency runs each of the three commands above once. Failed suites are not retried.

Suites run in parallel and are reported in the usual order as they finish. Web, E2E and latency wait for build and then run together, using the binaries in `.build/sim/`: `sim/build.sh` does not relink an up-to-date `.exe` (Windows cannot relink a running binary), so their internal calls do not overwrite what another suite is running. The version (`CP_VERSION`) only goes into the sources that use it: a new commit does not rebuild the whole sim. If build fails, its dependents are reported as skipped due to failure; they do not count as passed. Exit status is 0 if everything selected passed, 1 on failures and 2 if ESPHome was missing and the check remained incomplete. `--plan` with status 0 only confirms the plan.

Everything uses loopback and its own state. `probar.sh` and CI run web on 8193 and devices from 9321 (overridable with `WEB_TEST_MASTER` and `WEB_TEST_BASE`); direct invocation keeps 8093 and 9121. Web batch i (from 0) uses master `WEB_TEST_MASTER+i` and six ports from `WEB_TEST_BASE+10*i`: the sixth (base+5) is a simulated ESPHome, the «candidate», that answers and is not registered, to test adding a device that responds. E2E uses `CP_E2E_MASTER_PORT` (18090), `CP_E2E_BASE_PORT` (19101, seven consecutive ports), `CP_E2E_MQTT_PORT` (19401) and `CP_E2E_ZIG_ADMIN_PORT` (19402); it stops if occupied. State, logs and PIDs go to `.build/e2e/run-*/`. Latency uses ephemeral ports and its own data in `.build/control-blocking/run-*/`, kept only on failure; cleanup uses 18290, 18293, 18294, 21101-21107, 21201-21205, 21211-21215, 21401 and 21402, with logs in `.build/cleanup/run-*/`. None uses the installed master's data. Traps terminate and wait only for processes from that run.

In `.github/workflows/pruebas.yml`, the web job runs web, E2E, latency and the cleanup test in series. E2E, latency and cleanup run even if an earlier suite fails, provided build passed and the job was not cancelled; the job retains its failure. Pipelines use `pipefail` and upload logs and diagnostics on failure. CI also checks the selector contract.

## How the web is built

1. Edit `web/src/*.js` and `web/src/*.html`, not `web/index.html`.
2. `web/src/ORDEN.txt` sets the concatenation order. A new file must be listed there or the build fails.
3. `node tools/build_web.mjs` regenerates `web/index.html`. `node tools/embed_web.mjs` regenerates the embedded headers (`web_index_gz.h` and `web_pwa_gz.h`). With `--check`, neither writes and it exits with 1 if it does not match its source: the embedded bytes are compared after decompression. `node tools/build_web.mjs --check` also runs that check. CI and `bash tools/probar.sh --todo` run it.
4. The files share globals and functions, so ESLint on each `web/src` file turns off `no-undef` and `no-unused-vars` (see `eslint.config.mjs`): a name defined on another screen would be a false positive. Both rules run on the effective JavaScript, concatenated in the order of `ORDEN.txt` and including the inline scripts, with `node tools/nombres_js.mjs`. A name that another script of the same program references counts as used.
5. A number field starts with a number, not empty: the saved value, a factory one, or 0 if it accepts 0 and reading 0 is not confusing. It stays empty in two cases:
   - when empty says something ("uses the phase's", "no limit");
   - when it is a node setting not read yet, because there 0 would be made up and saving would send it to the node.

## First walkthrough and Camera contracts

- `/cp/` keeps authenticated entry on both PC and ESP32; no public welcome page is added. The password shortcut shows `admin`. The first walkthrough offers an optional room name: “Choose name” opens `#ajustes/sala/id`; “Not now” only hides that proposal and lets the Climate walkthrough continue. `#ajustes/acceso` opens password settings. These reuse `POST /cp/api/room` and `POST /cp/api/settings`, with no separate setup or rename operation. The browser asks for credentials again on the request after a password change.
- `GET /cp/api/state` exposes `cameras`: the master's capability, not a camera's connectivity. PC and Raspberry Pi support it; on the ESP32 the menu hides Camera and a direct link to `#camara` shows the explanation. Missing capability does not erase saved cameras.
- PC only: `POST /cp/api/cameras/probe` receives `{"host":"192.168.1.40","port":8080}` and checks `GET http://host:port/`. Invalid host/port (1-65535) returns 400; connection failure 503; timeout 504; a response other than HTTP 200 with JPEG start/end markers 422; success 200 `{"ok":true}`. The probe has a 5 s total deadline and creates no configuration, photos or card. Web onboarding waits for success before saving the list with `POST /cp/api/cameras`. Correcting an address after failure requires another test.
- The existing transport is HTTP at `/`, default port 8080: no TLS, RTSP or custom paths. Pasting a URL in the web form supplies host and port, without promising to use its path. Marker validation identifies the expected format; it does not fully decode the image.
- Verify access in a clean browser with factory credentials, a changed password and access disabled; open `/cp/` and the PWA, rename and check existing references. Camera: `test/web/tests/11-camara.js` covers the UI; `sim/test_camaras.cpp` covers JPEG probing, format, timeout and no persistence. Preserve the form on failure and retry without duplication; on ESP32 verify the missing-capability explanation. ES/EN guides link the measure/control/irrigate paths from `guias/README`.

## One visual system

The master's web and the node webs look the same because they share `web/sistema.css`: the light and dark colors, the typeface, the radii, and the components both have (bar and brand, cards, the data grid, chips, monospace marks, buttons, alerts, tables, eyebrows and labels, segmented control). Each rule carries the class names of both webs together, so a change there reaches both. `tools/build_web.mjs` places it where the `SISTEMA` marker is in `web/src/estilo.html`, and `tools/webs.py` places it before `artifacts/_base/base.css`. Each stylesheet keeps only its own part: the layout of the master screens (with 48 px touch areas, which the tests require) and that of the guides.

## The home page and the live sample

`node tools/sitio.mjs` builds in `.build/sitio/` the project home page (`sitio/inicio.html`, with the hero room from `sitio/cuarto.mjs` and the node drawings from `sitio/figuras/`), the node guides, and `master.html`: the master's web with a fake master in front that answers `/cp/api` without network. What hardly changes comes from `sitio/simu/grabado.json`, which is what the simulator's master answered to its web; the live part comes from a simulated room in the browser (`sitio/simu/cuarto.js`), with the same controllers as `cp_core` and an invented physics so that each cause shows its effect within a couple of minutes. `node sim/sitio_test.mjs` tests it in Chromium (the CI does too); if what the API answers changes, it fails, and it is recorded again with `node tools/sitio_grabar.mjs` (before: `bash sim/build.sh`). `.github/workflows/pages.yml` publishes it to GitHub Pages on every push to `main`, if the Pages setting in the repo has «GitHub Actions» as its source.

The lessons, the guides and the FAQ (`aprender/`, `guias/` and `FAQ.md`, with their `.en.md`) also go to the site, as
pages, and so do the docs in the `DOCS` list in `tools/sitio.mjs` (part of `docs/` and the master's recipe):
`tools/md_html.mjs` turns each `.md` into HTML, with no dependencies and with GitHub's anchors, and `sitio/pagina.html`
gives it the site's CSS, where you are, the previous and next pages and the related ones. Links between them go to
`.html`, and those to a node's README, PINOUT and PRUEBAS go to its web page; the rest leave for the repo on GitHub,
with the address in `REPO`, in `tools/sitio.mjs`, and carry ↗. The index (`indice.html`) and the front page's
walkthroughs, lessons and guides come from `guias/README.md` and `aprender/README.md`. `sim/sitio_test.mjs` walks the
site's links from `index.html`, in both languages, and fails if a file or an anchor is missing.

Each node's «Flash» button flashes from the browser with [ESP Web Tools](https://github.com/esphome/esp-web-tools) (version 10.4.0, copied into `third_party/esp-web-tools` and served by the site itself) and enters the WiFi via Improv, over the same cable (on the 8DI-8RO, with the network cable unplugged: [Power node › Waveshare boards](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)). It flashes the factory binary of `Nodos/<Nodo>/<receta>-fabrica.yaml`: the node's recipe with no compiled-in WiFi network, with Improv over USB and no OTA password (`recipes/packages/cp-fabrica.yaml` says why). `python tools/fabrica.py` builds them into `.build/fabrica/` (from PowerShell; the first time, minutes per recipe) and `tools/sitio.mjs` publishes them in `firmware/`, with one manifest per board. Without them `tools/sitio.mjs` fails, except with `--sin-firmware`, as in `pruebas.yml`; `pages.yml` builds them before publishing. Each binary is signed with the project's keys (`CP_FIRMA`, a folder with `rsa3072.pem` and `ecdsa_v1.pem`; in `pages.yml`, the secrets `CP_FIRMA_RSA3072` and `CP_FIRMA_ECDSA_V1`) and carries the entity that updates it from the site on request, which reads `firmware/<binary>.ota.json`. To test without the keys, `--sin-firma`. The keys are generated once (`espsecure generate-signing-key --version 2 --scheme rsa3072 rsa3072.pem` and `espsecure generate-signing-key --version 1 ecdsa_v1.pem`) and also kept offline: a signed node only accepts programs signed with the same key, so losing it means reflashing every factory node over USB, and a leaked key cannot be revoked.

That is why the published site is never touched by hand: every push to `main` rebuilds the binaries from that commit's recipes, components and `VERSION`, and the manifest carries that version, the same as each recipe's `project:`. To change the firmware that gets flashed, you change the recipe or the component, and for a new version, `VERSION` («Versions», below). The binaries live on the same site and not in the Releases because GitHub sends no CORS headers for Release files, and without them the browser cannot download them. Web Serial needs https (Pages) or `localhost`, and works in desktop Chrome, Edge and Firefox 151 or newer, not on phones: there the dialog points to the node's guide.

## The node webs

Each `Nodos/<Node>/web.html` is generated: you edit `artifacts/<node>/fuente.html` (the node's data in `NODO` and its prose) and the shared part in `artifacts/_base/` (`motor.js` and `base.css`). `python tools/webs.py` builds them; with `--check` it exits with 1 if any of them does not match its source, and the CI runs it. The web works on its own, without internet: the schemas from `Nodos/<Node>/diagramas/` are included inside («The diagrams», below). The format of `NODO` is explained at the top of `motor.js`.

The webs are in Spanish and in English, with a button to switch. Each text carries both languages side by side: in `NODO`, `{es: '…', en: '…'}`; in the prose, the content of each block in `<span lang="es">` and `<span lang="en">`; in code, `L('…', '…')`. If you add or change a Spanish text, `--check` fails until it has its English. `python tools/idioma.py faltan pendientes.tsv` lists what is missing, and `python tools/idioma.py aplicar pendientes.tsv traducido.tsv` adds it from a table «id, inglés». The schemas stay in Spanish.

## The diagrams

All the diagrams in `aprender/img/`, `guias/img/` and `Nodos/<Node>/diagramas/` are generated: you edit the figure in `tools/diagramas/<name>.mjs` (Node, no dependencies) and regenerate it, and the `.svg` and `.png` files are never touched by hand.

- Regenerate: `node tools/diagramas/todos.mjs [filter]` runs all the figures, or the ones with the filter in their name (`node tools/diagramas/todos.mjs riego-esquema`), and exits with 1 if any fails.
- Style: `tools/diagramas/estilo.mjs` (palette from `web/sistema.css`, parts and the `t('es', 'en')` of each text); its conventions are in the comment at the top.
- Outside this family: the isometric figures on the home page (`sitio/figuras/`), which are home-page illustration, and `docs/img/` (banner and screenshot). They do not use `estilo.mjs` and `todos.mjs` does not run them.
- Languages: each figure comes out as `<name>.svg` (Spanish) and `<name>.en.svg` (English).
- PNG: the node schematics (`Nodos/<Node>/diagramas/esquema*.svg`) and the master's (`recipes/master/diagramas/esquema.svg`) also come out as PNG at 2×, the one the READMEs, the PINOUTs, the assembly guides and lesson 01 link: `node tools/diagramas/render.mjs <svg…> --out <its diagramas folder> --escala 2`. `render.mjs` uses Playwright's Chromium (step 3 of «What you need») and warns about text that overlaps, leaves the canvas or touches the legend box; without `--out`, it leaves the PNGs in `%TEMP%\canopilot-diagramas`, outside the repo.
- After changing a node schematic, `python tools/webs.py`: the node's web carries the SVG inside.

## Versions

- There is a single version for the whole project, in [`VERSION`](../VERSION), in the form of [SemVer](https://semver.org/). Every release raises the third number, whether it brings fixes or something new. The second and the first go up only when the maintainer decides. Between releases, `VERSION` is not touched. Two releases never share a number, and the number carries no dates.
- `python tools/sincronizar_nodos.py` copies it into the `project:` of each recipe in `Nodos/`. Nodes with cp_node report it in the heartbeat and the master shows it in Devices; the CI fails if a recipe was left with another one.
- The masters show it in Settings: alone if the commit is the tagged one, and otherwise with `-dev`, like `1.0.1-dev`; in a copy without git, alone. The PC and Linux masters take it from `tools/version.sh`, and the ESP32 master from `components/cp_master`, with the same rule, at build time.
- To release a version:
  1. change `VERSION`;
  2. write its section, with the date, in `CHANGELOG.md` and `CHANGELOG.en.md` (`bash tools/cambios.sh` lists what changed since the last tag);
  3. run `python tools/sincronizar_nodos.py` and commit;
  4. `git tag v1.0.1` and `git push origin v1.0.1`: the tag triggers `.github/workflows/master-pc.yml`, which builds the PC master on Windows, tests it and uploads its zip to the tag's Release, with the CHANGELOG section as notes.

### Publication candidate

For manual dispatch of Pages and master-pc, `candidate_commit` is a required full SHA;
`candidate_ref` optionally checks it against a tag or a reference available in Git. A mismatch fails.
Automatic triggers pin the event SHA. Resolving a reference never changes the checkout.
Both workflows wait for every job in `pruebas.yml`, reused with that SHA; each job and packaging verify
HEAD and a clean tree. Results from another branch or only the site/ZIP smoke test cannot qualify it.

From the root of a clean candidate checkout, with `CANDIDATE_COMMIT=<full SHA>`:

- `node tools/candidato.mjs resolve <reference> <SHA>` checks local selection.
- `bash tools/pc-master/empaquetar.sh` requires that SHA and produces the ZIP, an internal `candidate.json`
  and a sibling `<name>.zip.candidate.json` recording the hash of the entire ZIP.
- `python tools/fabrica.py` records only binaries produced by that run. A failure invalidates the previous
  manifest. `node tools/sitio.mjs` checks that inventory before copying firmware and writes a `candidate.json`
  covering every site file, plus the factory inventory in `firmware/candidate.json`.
- Each inventory records commit, VERSION, paths, byte counts and SHA-256. `node tools/candidato.mjs verify-manifest <directory> [name]`
  rechecks it against local code and files; it does not certify that test suites have run.

`node test/candidato_test.mjs` tests inconsistent references, HEAD changes, dirty trees and hashes,
using a `git archive` test ZIP (VERSION, without compiling the master) and local DAG checks. This is not a GitHub Actions execution.
Before a Release, the remote tag is checked again; a missing or moved tag fails. `gh release create` uses
`--verify-tag --target` to prevent creating an absent tag from another HEAD.
Existing triggers remain: Pages deploys; master-pc publishes Releases only for tags, while its manual dispatch
only uploads artifacts. Choosing a candidate does not decide which variants are announced.

## Style and CI

- `.clang-format` (C++) and `.editorconfig` (everything else) describe today's style. No existing code was reformatted.
- Job `estilo` in `.github/workflows/pruebas.yml`:
  - `git clang-format --diff HEAD~1 -- '*.cpp' '*.h' '*.hpp' '*.cc'`: alert about what changed; it does not fail.
  - `cppcheck --error-exitcode=1 ... components/cp_core`: fails only on error severity. Suppressions go in the code as `// cppcheck-suppress <id>`.
  - `npx --no-install eslint web/src`: fails on any error. File exceptions are in `eslint.config.mjs`.
  - `node tools/nombres_js.mjs`: `no-undef` and `no-unused-vars` on the JavaScript concatenated according to `ORDEN.txt`. `node test/nombres_js_test.mjs` locks the criterion with fixtures.
- To run the local alert: `git clang-format --diff HEAD~1 -- '*.cpp' '*.h'`.

## Author's bench

What whoever develops it measures to validate the design, once per reference board and module, and publishes along
with the board and module used. It is not a user test: what the installer does is in
[PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.en.md). The assembled system, 15 days in a row before publishing: [PRUEBA-LARGA](PRUEBA-LARGA.en.md).
*(not measured)* is a measurement not done yet; the result goes next to it.

### Power node: the relays

- **Cold start (PUESTA 1.2):** CH1-CH4 close one at a time, 60 s between each (the factory «Espera entre lámparas»,
  lamp wait): four spaced clicks, the fourth at 3 min. *(not measured)*
- **Clicks before the sequence:** with the multimeter on an NO during a cold start and an RST, no relay clicks
  before. *(not measured)*
- **Relay pin level before setup,** with an oscilloscope. ESPHome touches the pin only in the setup of its GPIO
  component, priority 800 (`esphome/core/component.h:43`,
  `esphome/components/gpio/output/gpio_binary_output.h:13-20`, ESPHome 2026.11.3); before that, the chip decides. If an
  IN goes low, a 10 kΩ pull-up from IN to 3.3 V, only on reviewed low-trigger modules. *(not measured)*
- **Restart over OTA (PUESTA 1.5):** the lamps turn off on purpose (it never restores an ON) and, with no hot start,
  the 12 relays release for a few seconds; when the master asks for them, CH1 comes back first and the other three
  one at a time, 60 s between each: the fourth takes 3 min. *(not measured)*
- **Staggering (PUESTA 1.6):** the «Espera entre lámparas» goes from 0.5 to 120 s; at 2 s, they close every 2 s. With
  «Escalonar lámparas» (stagger lamps) unticked, all four in a row, in milliseconds. Saved in flash: «Escalonar
  lámparas» (`RESTORE_DEFAULT_ON`) and the wait (`restore_value: true`); «Lámparas» is not: after a restart it starts
  off and the global `lamparas_guardada` never enables an ON (package `cp-lamparas.yaml`). *(not measured)*
- **Polarity (PUESTA 1.0b):** the factory `reles_invertidos: "true"` is at `Nodos/Potencia/potencia.yaml`.
- **Hang and watchdog:** with the ESP32 hung, each relay pin stays as it was until
  the watchdog restarts the board. How long that restart takes on the Power node and the irrigation node. *(not measured)*

### Power node: dimming (PUESTA 1.7b and §3)

- **A single driver,** with its lamp and the multimeter on `DIM+`–`DIM−`, from the node's page:
  - 100 %: 9.7 V or more (prediction: ~10 V, the driver sets the high) and the lamp at full output;
  - 50 %: ~5 V average and the lamp at half, by eye; the BH1750 on Climate sensor 1 gives the figure;
  - 10 %: the lamp dim and on;
  - off: less than 0.3 V and the lamp dark (the MOSO turns off at 0.4-0.7 V). The pin stays fixed high, no pulses:
    the transistor conducts all the time.

  If at 100 % it reads less than 9.7 V, the driver may not be taking the PWM: measure again without the transistor.
  *(not measured)*
- **With a real driver and GPIO32 high,** the 2N2222 collector stays below 0.3 V. *(not measured)*
- **The 16 drivers:** 10 % and 100 % again. In the dark with «Luces dim» off, no glow (the MOSO datasheet warns about
  it); if there is, the datasheet asks to try grounding the luminaire. *(not measured)*
- **The ramp,** with «Rampa luces» at 60 s, from the node's page: turning it off, the lamp goes down for ~60 s to dim
  and switches off; turning it on, it starts dim and rises in ~60 s. From the master, by hand, it takes 5 s. *(not
  measured)*
- **The lux of the BH1750 on Climate sensor 1** in the dark, at 10 % and at 100 %: the «Fuga de luz» (light leak) threshold
  goes between dark and 10 %, closer to dark. The «Fuga de luz» (light leak) rule in PUESTA §3 uses 1000 lx. *(not measured)*
- **The «Fuga de luz» sustain:** the master computes it from the node's «Rampa luces» plus 1 min: 60 s gives 2 min and
  300 s gives 6 min, with a minimum of 2, and it also covers an open door. If the ramp changes, the sustain follows
  it. The condition checks Luces dim and not the schedule: turned on by hand at night, it does not cut.
- **The light leak, at night,** with «Luces dim» off: release the GPIO32 wire from the 2N2222 base. Prediction:
  lamps at 100 %; after ~2 min CH1-CH4 open together and the alert arrives. Reconnected, they stay cut until 5 min
  before the next day, when they come back one at a time. *(untested)*

### The WiFi rescue (PUESTA §2)

- The rescue network is named like the node: if `wifi: ap:` has no `ssid`, ESPHome uses `App.get_name()`
  (`wifi/wifi_component.cpp:1108-1121`, ESPHome 2026.11.3), which on Climate sensor carries the MAC suffix
  (`name_add_mac_suffix`).
- `recipes/packages/cp-node-base.yaml` has `wifi: ap:` with `password: !secret fallback_password` and
  `ap_timeout: 10min`, and `captive_portal:` at the top level. The default `ap_timeout` is `90s`
  (`wifi/__init__.py:181`): it is the Camera's, which does not use the base. `ap_timeout` goes only under `wifi: ap:`:
  `captive_portal:` does not accept it (`captive_portal/__init__.py:41-52`).
- `fallback_password` is that network's WPA key: 8 to 64 characters (`wifi/__init__.py:271-278`). ESPHome sets no
  minimum length for `ota_password` (`components/esphome/ota/__init__.py:329`): 8 or more is a recommendation.
- Does the network turn off by itself when the WiFi comes back? According to ESPHome's code (read, not tested on the
  board): yes. When the STA connects, `wifi/wifi_component.cpp:1833-1840` closes the portal and turns off the AP
  (`disable_ap_()`). While the AP is up, the node keeps retrying the STA. *(not verified on the board)*
- In a later outage it comes back: when it turns off, `ap_setup_` is set to `false` (`wifi_component.cpp:1181-1190`) and
  the loop brings it up again after `ap_timeout` (`947-975`). With ESPHome 2026.8.2 it did not come back until restart.
- Bench test: wrong password → rescue network → portal → corrected WiFi → does the network turn off? → another outage →
  does it come back? Prediction from the code: yes to both. *(untested)*

### Code citations from the user docs

- **Devices (PUESTA 1.4b):** the id of a device found by mDNS comes from its name
  (`components/cp_core/devices.cpp:120`), which is the recipe's `name:` (ESPHome's `components/mdns/mdns_esp32.cpp:46`),
  and the card shows it with the first letter capitalized (`inicial()` in `web/src/comun-base.js`): `Cp-potencia`. That
  the web shows the role when a Name is empty was cited by PUESTA at `web/index.html:1197-1198`, which today is
  something else. *(not located)*
- **The CO₂ cap (PUESTA 1.8, SISTEMA §5.8):** «CO2 tope por hora» is the number `co2_tope_hora`
  in `Nodos/Potencia/potencia.yaml` and `potencia-s3.yaml`, from 1 to 3600 s; out of range, it does not open.
  Usage in the last hour goes to flash with its own preference (`cp_co2_abierta_hora`): before opening it reserves
  previous usage plus one maximum 30 s pulse, with a bit marking the pending opening. Closing saves actual usage.
  If it restarts open, it waits 15 min and retains the dose debt for up to 61 min: it can only use the remainder.
  The first tick reads flash and until then it does not open. Scenarios H1 to H9 in `sim/recipes/g2_sim.cpp` test
  restarts with the cap exhausted, open, with previous usage, with an older reserve and during the wait.
- **The Camera's photo (its README, «What it does»):** the `GET /` route and the snapshot mode come from
  `camera_web_server.cpp:64-65` and `:159-160` of ESPHome's `esp32_camera_web_server` component.
