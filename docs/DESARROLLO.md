**Español** · [English](DESARROLLO.en.md)

# Desarrollo

Guía corta para tocar el código. Lo que describe está en el repo; si cambia, cambia esta guía. Cómo proponer
cambios: [CONTRIBUTING.md](../CONTRIBUTING.md).

## Qué hace falta

- **C++:** bash y g++ con C++17 (en Windows, MinGW-w64 y Git Bash). Alcanza para `tools/test.sh`.
- **Web:** Node 22. Para los tests de la web, además, Playwright con Chromium.
- **Recetas:** Python 3.12 o 3.13 con la versión de ESPHome fijada en `requirements.txt`, en un `.venv` en la raíz del
  repo. Los scripts lo buscan ahí.

Para armar todo en Windows, con el repo en una ruta corta, como `C:\canopilot`: Windows corta las rutas de más de 260
caracteres, y con el repo muy adentro de otras carpetas la instalación de ESPHome las pasa y falla.

1. Git for Windows (trae Git Bash) y MinGW-w64.
2. Node 22: el zip portable de [nodejs.org](https://nodejs.org/dist/), en una carpeta tuya agregada al PATH. No pide
   instalar nada.
3. En la raíz del repo, lo mismo que instala la CI (queda en `node_modules/`, que git ignora):

   ```
   npm install --no-save playwright eslint@9 @eslint/js@9 globals
   npx playwright install chromium
   ```

4. El `.venv`, con ESPHome y clang-format (el aviso de estilo de la CI):

   ```
   py -m venv .venv
   .venv\Scripts\python -m pip install -r requirements.txt clang-format
   ```

5. Para compilar firmware, ESP-IDF necesita una ruta corta (ARQUITECTURA, trampa T18): `tools/compile_all.ps1` pone
   `ESPHOME_ESP_IDF_PREFIX=C:\ESPHome\idf` solo. La primera compilación baja ESP-IDF y las toolchains (varios GB).

El repo usa LF en todos los sistemas (`.gitattributes`): con CRLF los scripts de bash no corren y la web embebida no da
los mismos bytes en Windows que en Linux.

## Estructura

- `components/cp_core/`: lógica C++ de host (controlador, handlers HTTP del master, historial, estado). Se compila también en la PC para los tests.
  - `master_api_*.cpp`: handlers de la API del master (riego, control, fases, equipos, datos, ajustes, etc.).
  - `master_historial.cpp`, `master_estado.cpp`: historial y estado del master.
- `components/cp_master/`, `components/cp_node/`, `components/pca9554_caliente/`: componentes ESPHome: master, nodo y `pca9554_caliente`.
- `web/src/`: fuentes de la web (JS y HTML sueltos). `web/index.html` es generado: no se edita a mano.
- `test/`: tests host en C++ (`test/*.cpp`, fixtures y fakes en `test/`). `test/web/tests/`: tests de la web en la página real (`NN-tema.js`).
- `sim/`: simulador de la sala y del navegador (`sim/build.sh`, `sim/cuarto.sh`, `sim/vivo.sh`, `sim/recipes/run.sh`).
- `tools/`: scripts de build, prueba y validación.

## Cómo probar

- `bash tools/test.sh [filtro]`: tests host de cp_core. El filtro es un substring del nombre del test; en Windows,
  sin tildes (`guardi` y no `guardián`), porque la consola puede cambiar la codificación del argumento.
- `bash sim/web_test.sh [filtro] [--archivos 03,05]`: tests de la web en un navegador a 390 px, en tandas paralelas
  (`WEB_TEST_TANDAS`, por defecto la mitad de los núcleos, entre 1 y 4): cada tanda arma su sala y corre un tramo
  seguido de trozos; el resumen `web: ok/total` suma todas.
- `bash sim/e2e.sh`: recorrido API → master → equipos falsos (ESPHome, Shelly, Tasmota y MQTT), control, restauración (revisión pendiente en el master) y respaldo. Compila antes de arrancar.
- `node sim/control_blocking.mjs`: regresiones de continuidad del control durante COMMAND demorado y lectura de historial. Además, `--scenario command --timeout` y `--scenario command --connection-error` comprueban errores reales de transporte. Requiere `bash sim/build.sh`.
- `node test/probar_test.mjs`: selección, orden y códigos de salida del ejecutor con suites falsas.
- `powershell -NoProfile -ExecutionPolicy Bypass -File test/instalar_pc_test.ps1`: el instalador de la PC
  (`tools/pc-master/instalar.ps1`) sobre una carpeta temporal, con la tarea, el firewall, los procesos y la red
  simulados: instalación nueva, actualización que conserva el puerto y otro `-Puerto` al actualizar. Sólo en Windows;
  `probar.sh` lo corre en la suite artefactos si encuentra `powershell.exe`.
- `bash sim/test_cleanup.sh`: provoca fallas con procesos reales (E2E con latidor vivo y web antes del navegador), exige rc 1 y 37 y verifica PIDs terminados y puertos libres.
- `bash sim/recipes/run.sh`: simulación de barreras de recetas.
- `bash tools/validar_recetas.sh`: valida recetas y Nodos con ESPHome (necesita ESPHome instalado).
- `bash sim/vivo.sh [velocidad] [semilla]`: una sala simulada con el clima moviéndose solo, para mirar la web en
  `http://127.0.0.1:8095/cp/` sin hardware.
- `bash tools/probar.sh [--plan] [--todo] [base]`: corre sólo las suites que corresponden a lo que cambió contra la base. `--plan` muestra qué correría sin correrlo; `--todo` corre todas, incluida la comprobación de artefactos web (`node tools/build_web.mjs --check` y `node tools/embed_web.mjs --check`). Logs en `.build/probar/`.

Sin opciones, `probar.sh` combina los cambios contra `base` (por defecto el merge-base con `origin/main`) y los archivos sin commit. Sólo documentación no selecciona suites; tests C++ seleccionan `cpp`; web, cp_core, simulador y compilador compartido seleccionan también E2E y latencia. Una ruta no reconocida selecciona todo. `--plan` aplica las mismas reglas sin ejecutar; `--todo` fuerza `cpp`, `artefactos`, `build`, `web`, `e2e`, `latencia`, `recetas` y `validar`. Latencia ejecuta los tres comandos anteriores una sola vez cada uno. No reintenta suites fallidas.

Las suites corren en paralelo y se informan en el orden de siempre a medida que terminan. web, E2E y latencia esperan a build y después corren juntas, con los binarios de `.build/sim/`: `sim/build.sh` no reenlaza un `.exe` al día (Windows no permite reenlazar un binario vivo), así que sus llamadas internas no pisan lo que otra suite está corriendo. La versión (`CP_VERSION`) sólo entra en las fuentes que la usan: un commit nuevo no recompila el sim entero. Si build falla, sus dependientes se informan como omitidos por falla; no cuentan como aprobados. La salida es 0 si todo lo seleccionado pasó, 1 si hubo fallas y 2 si faltó ESPHome y la comprobación quedó incompleta. `--plan` con salida 0 sólo confirma el plan.

Todo usa loopback y estado propio. `probar.sh` y CI usan web en 8193 y equipos desde 9321 (se pueden cambiar con `WEB_TEST_MASTER` y `WEB_TEST_BASE`); la invocación directa conserva 8093 y 9121. Cada tanda de la web usa el master `WEB_TEST_MASTER+i` y seis puertos desde `WEB_TEST_BASE+10*i` (i desde 0): el sexto (base+5) es un ESPHome simulado, «candidato», que contesta y no está registrado, para probar el alta de un equipo que responde. E2E usa `CP_E2E_MASTER_PORT` (18090), `CP_E2E_BASE_PORT` (19101, siete puertos consecutivos), `CP_E2E_MQTT_PORT` (19401) y `CP_E2E_ZIG_ADMIN_PORT` (19402); corta si están ocupados. Guarda estado, logs y PIDs en `.build/e2e/run-*/`. Latencia usa puertos efímeros y datos propios en `.build/control-blocking/run-*/`, que quedan sólo si falla; limpieza usa 18290, 18293, 18294, 21101-21107, 21201-21205, 21211-21215, 21401 y 21402, con logs en `.build/cleanup/run-*/`. Ninguno usa los datos del master instalado. Los traps terminan y esperan sólo procesos de esa corrida.

En `.github/workflows/pruebas.yml`, el job web ejecuta web, E2E, latencia y la prueba de limpieza en serie. E2E, latencia y limpieza se ejecutan aun si una suite anterior falla, siempre que el build haya pasado y el job no esté cancelado; conservan la falla del job. Los pipelines usan `pipefail` y suben logs y diagnósticos al fallar. La CI también comprueba el contrato del selector.

## Cómo se arma la web

1. Se edita `web/src/*.js` y `web/src/*.html`, no `web/index.html`.
2. `web/src/ORDEN.txt` fija el orden de concatenación. Un archivo nuevo tiene que estar ahí o el build falla.
3. `node tools/build_web.mjs` regenera `web/index.html`. `node tools/embed_web.mjs` regenera los headers embebidos (`web_index_gz.h` y `web_pwa_gz.h`). Con `--check`, ninguno escribe y sale 1 si no coincide con su fuente: el embebido se compara descomprimido. `node tools/build_web.mjs --check` también corre esa comprobación. La CI y `bash tools/probar.sh --todo` la corren.
4. Los archivos comparten globals y funciones, así que ESLint sobre cada archivo de `web/src` deja `no-undef` y `no-unused-vars` apagados (ver `eslint.config.mjs`): un nombre definido en otra pantalla sería un falso positivo. Las dos reglas corren sobre el JavaScript efectivo, concatenado en el orden de `ORDEN.txt` e incluyendo los scripts inline, con `node tools/nombres_js.mjs`. Un nombre que otro script del mismo programa referencia cuenta como usado.
5. Un campo numérico arranca con un número, no vacío: el valor guardado, uno de fábrica, o 0 si acepta 0 y leer 0 no confunde. Queda vacío en dos casos:
   - cuando vacío dice algo («usa el de la fase», «sin tope»);
   - cuando es un ajuste de un nodo que todavía no se leyó, porque ahí 0 sería inventar y al guardar llegaría al nodo.

## Contratos del primer recorrido y Cámara

- `/cp/` conserva la entrada autenticada tanto en PC como en ESP32; no se agrega bienvenida pública. `admin` se muestra en el acceso al cambio de clave. El primer recorrido ofrece nombre de sala opcional: «Elegir nombre» abre `#ajustes/sala/id`; «Ahora no» oculta sólo esa propuesta y permite seguir al Clima. `#ajustes/acceso` abre el cambio de clave. Se reutilizan `POST /cp/api/room` y `POST /cp/api/settings`; no hay un alta paralela ni otra operación de renombre. El navegador vuelve a pedir credenciales en la solicitud siguiente al cambio de clave.
- `GET /cp/api/state` publica `cameras`: capacidad del master, no conectividad de una cámara. PC y Raspberry Pi la admiten; en el ESP32 el menú no muestra Cámara y un enlace directo a `#camara` muestra la explicación. La ausencia de capacidad no borra cámaras guardadas.
- Sólo PC: `POST /cp/api/cameras/probe` recibe `{"host":"192.168.1.40","port":8080}` y comprueba `GET http://host:port/`. Valida host y puerto 1-65535; responde 400 si no sirven, 503 si no conecta, 504 por timeout, 422 si no recibe HTTP 200 con marcadores JPEG de inicio y fin, o 200 `{"ok":true}`. La sonda tiene plazo total de 5 s y no crea configuración, fotos ni ficha. El alta web espera su éxito antes de guardar la lista por `POST /cp/api/cameras`. Cambiar dirección después de una falla obliga a probar de nuevo.
- El transporte existente es HTTP a `/`, puerto 8080 por defecto: no implementa TLS, RTSP ni rutas personalizadas. Pegar una URL en la web toma host y puerto; no promete usar la ruta pegada. La comprobación de marcadores identifica el formato esperado; no es una decodificación completa de imagen.
- Verificación de acceso: navegador limpio con fábrica, clave cambiada y acceso deshabilitado; abrir `/cp/` y la PWA, renombrar y comprobar referencias existentes. Cámara: `test/web/tests/11-camara.js` cubre la interfaz; `sim/test_camaras.cpp` cubre sonda JPEG, formato, timeout y ausencia de persistencia. Conservar el formulario al fallar y probar reintento sin duplicado; en ESP32 comprobar explicación de capacidad ausente. Las guías ES/EN enlazan los caminos medir/controlar/regar desde `guias/README`.

## Un solo sistema visual

La web del master y las webs de los nodos se ven igual porque comparten `web/sistema.css`: los colores en claro y
oscuro, la letra, los radios, y los componentes que tienen las dos (barra y marca, tarjetas, la grilla de datos, chips,
marcas en monoespaciada, botones, avisos, tablas, cejas y rótulos, control segmentado). Cada regla lleva los nombres de
clase de las dos webs juntos, así un cambio ahí llega a las dos. `tools/build_web.mjs` lo pone en el lugar del
marcador `SISTEMA` de `web/src/estilo.html`, y `tools/webs.py`, antes de `artifacts/_base/base.css`. En cada hoja queda
sólo lo propio: el armado de las pantallas del master (con 48 px de área táctil, que los tests piden) y el de las guías.

## La portada y la muestra viva

`node tools/sitio.mjs` arma en `.build/sitio/` la portada del proyecto (`sitio/inicio.html`, con la sala del
hero de `sitio/cuarto.mjs` y los dibujos de los nodos de `sitio/figuras/`), las guías de los nodos y `master.html`: la web del master con un master falso adelante que contesta `/cp/api`
sin red. Lo que casi no cambia sale de `sitio/simu/grabado.json`, lo que contestó el master del simulador a su web; lo
vivo sale de una sala simulada en el navegador (`sitio/simu/cuarto.js`), con los mismos controladores que
`cp_core` y una física inventada para que cada causa muestre su efecto en un par de minutos. `node sim/sitio_test.mjs`
lo prueba en Chromium (la CI también); si cambia lo que contesta la API, falla, y se vuelve a grabar con
`node tools/sitio_grabar.mjs` (antes: `bash sim/build.sh`). `.github/workflows/pages.yml` lo publica en GitHub Pages
con cada push a `main`, si en el repo Pages tiene «GitHub Actions» como fuente.

Las lecciones, las guías y las preguntas frecuentes (`aprender/`, `guias/` y `FAQ.md`, con sus `.en.md`) también van
al sitio, como páginas, y los docs de la lista `DOCS` de `tools/sitio.mjs` (parte de `docs/` y la receta del master):
`tools/md_html.mjs` pasa cada `.md` a HTML, sin dependencias y con las anclas de GitHub, y `sitio/pagina.html` le pone
el CSS del sitio, dónde estás, la anterior y la siguiente y las relacionadas. Los enlaces entre ellas van a `.html`, y
los del README, el PINOUT y las PRUEBAS de un nodo, a su web; los demás salen al repo en GitHub, con la dirección en
`REPO`, en `tools/sitio.mjs`, y llevan ↗. El índice (`indice.html`) y los recorridos, las lecciones y las guías de la
portada salen de `guias/README.md` y `aprender/README.md`. `sim/sitio_test.mjs` recorre los
enlaces del sitio desde `index.html`, en los dos idiomas, y falla si falta un archivo o un ancla.

El botón «Grabar» de cada nodo graba desde el navegador con [ESP Web Tools](https://github.com/esphome/esp-web-tools)
(la 10.4.0, copiada en `third_party/esp-web-tools` y servida por el propio sitio) y carga la WiFi por Improv, por el mismo cable (en la 8DI-8RO, con el cable de red desenchufado: [Potencia › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)). Graba el binario de fábrica de
`Nodos/<Nodo>/<receta>-fabrica.yaml`: la receta del nodo sin red WiFi compilada, con Improv por USB y sin clave de OTA
(`recipes/packages/cp-fabrica.yaml` dice por qué). `python tools/fabrica.py` los compila en `.build/fabrica/` (desde
PowerShell; la primera vez, minutos por receta) y `tools/sitio.mjs` los publica en `firmware/`, con un manifest por
placa. Sin ellos `tools/sitio.mjs` falla, salvo con `--sin-firmware`, como en `pruebas.yml`; `pages.yml` los
compila antes de publicar. Cada binario sale firmado con las claves del proyecto (`CP_FIRMA`, una carpeta con `rsa3072.pem` y `ecdsa_v1.pem`;
en `pages.yml`, los secretos `CP_FIRMA_RSA3072` y `CP_FIRMA_ECDSA_V1`) y con la entidad que lo actualiza desde el sitio a
pedido, que lee `firmware/<binario>.ota.json`. Para probar sin las claves, `--sin-firma`. Las claves se generan una vez (`espsecure generate-signing-key --version 2 --scheme rsa3072 rsa3072.pem` y `espsecure generate-signing-key --version 1 ecdsa_v1.pem`) y se guardan también fuera de línea: un nodo firmado sólo acepta programas firmados con la misma clave, así que perderla obliga a regrabar por USB cada nodo de fábrica, y una clave filtrada no se puede revocar.

Por eso el sitio publicado no se toca a mano: cada push a `main` vuelve a compilar los binarios con las recetas, los
componentes y la `VERSION` de ese commit, y el manifest lleva esa versión, la misma que el `project:` de cada receta.
Para cambiar el firmware que se graba, se cambia la receta o el componente, y para una versión nueva, `VERSION`
(«Versiones», más abajo). Los binarios van en el mismo sitio y no en las Releases porque GitHub no manda CORS en los
archivos de una Release, y sin eso el navegador no los puede bajar. Web Serial pide https (Pages) o `localhost`, y anda
en Chrome, Edge y Firefox 151 o más nuevo, de escritorio, no en el celular: ahí el diálogo manda a la guía del nodo.

## Las webs de los nodos

Cada `Nodos/<Nodo>/web.html` es generado: se edita `artifacts/<nodo>/fuente.html` (los datos del nodo en `NODO` y su
prosa) y lo común en `artifacts/_base/` (`motor.js` y `base.css`). `python tools/webs.py` las arma; con `--check` sale 1
si alguna no coincide con su fuente, y la CI lo corre. La web sale sola, sin internet: los esquemas de
`Nodos/<Nodo>/diagramas/` van adentro («Los diagramas», abajo). El formato de `NODO` está explicado al principio de
`motor.js`.

Las webs están en castellano y en inglés, con un botón para cambiar. Cada texto lleva los dos idiomas al lado: en
`NODO`, `{es: '…', en: '…'}`; en la prosa, el contenido de cada bloque en `<span lang="es">` y `<span lang="en">`; en el
código, `L('…', '…')`. Si agregás o cambiás un texto en castellano, `--check` falla hasta que tenga su inglés.
`python tools/idioma.py faltan pendientes.tsv` lista lo que falta, y `python tools/idioma.py aplicar pendientes.tsv
traducido.tsv` lo agrega desde una tabla «id, inglés». Los esquemas quedan en castellano.

## Los diagramas

Todos los diagramas de `aprender/img/`, `guias/img/` y `Nodos/<Nodo>/diagramas/` son generados: se edita su figura en
`tools/diagramas/<nombre>.mjs` (Node, sin dependencias) y se regenera, sin tocar a mano los `.svg` ni los `.png`.

- Regenerar: `node tools/diagramas/todos.mjs [filtro]` corre todas las figuras, o las que tengan el filtro en el
  nombre (`node tools/diagramas/todos.mjs riego-esquema`), y sale 1 si alguna falla.
- Estilo: `tools/diagramas/estilo.mjs` (paleta de `web/sistema.css`, piezas y el `t('es', 'en')` de cada texto); sus
  convenciones están en el comentario del principio.
- Fuera de esta familia: las figuras isométricas de la portada (`sitio/figuras/`), que son ilustración de portada, y
  `docs/img/` (banner y captura). No usan `estilo.mjs` ni las corre `todos.mjs`.
- Idiomas: cada figura sale en `<nombre>.svg` (castellano) y en `<nombre>.en.svg` (inglés).
- PNG: los esquemas de nodo (`Nodos/<Nodo>/diagramas/esquema*.svg`) y el del master
  (`recipes/master/diagramas/esquema.svg`) además salen en PNG a 2×, que es el que enlazan los README, los PINOUT, las
  guías de armado y la lección 01: `node tools/diagramas/render.mjs <svg…> --out <su carpeta diagramas> --escala 2`.
  `render.mjs` usa el Chromium de Playwright (paso 3 de «Qué hace falta») y avisa de los textos que se pisan, se salen
  o tocan la caja de la leyenda; sin `--out`, deja los PNG en `%TEMP%\canopilot-diagramas`, afuera del repo.
- Después de cambiar un esquema de nodo, `python tools/webs.py`: la web del nodo lleva el SVG adentro.

## Versiones

- Hay una sola versión para todo el proyecto, en [`VERSION`](../VERSION), con la forma de [SemVer](https://semver.org/).
  Cada publicación sube el tercer número, traiga arreglos o cosas nuevas. El segundo y el primero suben sólo cuando
  lo decide el mantenedor. Entre publicaciones, `VERSION` no se toca. Nunca salen dos publicaciones con el mismo
  número, y el número no lleva fechas.
- `python tools/sincronizar_nodos.py` la copia al `project:` de cada receta de `Nodos/`. Los nodos con cp_node la
  informan en el latido y el master la muestra en Equipos; la CI falla si una receta quedó con otra.
- Los masters la muestran en Ajustes: sola si el commit es el del tag, y si no con `-dev`, como `1.0.1-dev`; en una
  copia sin git, sola. El de PC y el de Linux la toman de `tools/version.sh`, y el del ESP32 de `components/cp_master`,
  con la misma regla, al compilar.
- Para sacar una versión:
  1. cambiá `VERSION`;
  2. escribí su sección, con la fecha, en `CHANGELOG.md` y `CHANGELOG.en.md` (`bash tools/cambios.sh` lista lo que
     cambió desde el último tag);
  3. corré `python tools/sincronizar_nodos.py` y commiteá;
  4. `git tag v1.0.1` y `git push origin v1.0.1`: el tag dispara `.github/workflows/master-pc.yml`, que compila el
     master de PC en Windows, lo prueba y sube su zip a la Release del tag, con la sección del CHANGELOG como notas.

### Candidato de publicación

En el despacho manual de Pages y master-pc, `candidate_commit` es un SHA completo obligatorio;
`candidate_ref` permite contrastarlo con un tag o una referencia disponible en Git. Si no coinciden, falla.
En los disparadores automáticos se fija el SHA del evento. Resolver una referencia nunca cambia el checkout.
Ambos workflows esperan todos los jobs de `pruebas.yml`, reutilizado con ese SHA; cada job y el empaquetado
verifican HEAD y un árbol limpio. No se acepta el resultado de otra rama ni sólo la prueba de portada/ZIP.

Desde la raíz de un checkout limpio del candidato, con `CANDIDATE_COMMIT=<SHA completo>`:

- `node tools/candidato.mjs resolve <referencia> <SHA>` comprueba la selección local.
- `bash tools/pc-master/empaquetar.sh` exige ese SHA y produce el ZIP, `candidate.json` dentro de él y
  `<nombre>.zip.candidate.json` al lado, que registra el hash del ZIP completo.
- `python tools/fabrica.py` registra únicamente los binarios producidos por esa corrida. Un fallo invalida el
  manifiesto anterior. `node tools/sitio.mjs` comprueba ese inventario antes de copiar firmware y deja un
  `candidate.json` con todos los archivos del sitio, además del inventario de fábrica en `firmware/candidate.json`.
- Cada inventario registra commit, VERSION, rutas, bytes y SHA-256. `node tools/candidato.mjs verify-manifest <directorio> [nombre]`
  los vuelve a comprobar contra el código y los archivos locales; no acredita que se hayan ejecutado las suites.

`node test/candidato_test.mjs` prueba referencias inconsistentes, cambios de HEAD, árbol modificado y hashes,
con un ZIP de prueba de `git archive` (VERSION, sin compilar el master) y revisión local del DAG. Eso no equivale a una ejecución de GitHub Actions.
Antes de una Release se vuelve a comprobar el tag remoto; si falta o cambió, falla. `gh release create` usa
`--verify-tag --target` para impedir que un tag ausente se cree desde otro HEAD.
Los disparadores existentes se conservan: Pages publica; master-pc publica Releases sólo por tag, y el despacho
manual de master-pc deja artefactos. Elegir un candidato no decide qué variantes se anuncian.

## Estilo y CI

- `.clang-format` (C++) y `.editorconfig` (todo lo demás) describen el estilo de hoy. No se reformateó código existente.
- Job `estilo` de `.github/workflows/pruebas.yml`:
  - `git clang-format --diff HEAD~1 -- '*.cpp' '*.h' '*.hpp' '*.cc'`: aviso sobre lo cambiado, no falla.
  - `cppcheck --error-exitcode=1 ... components/cp_core`: falla sólo con severidad error. Las supresiones van con `// cppcheck-suppress <id>` en el código.
  - `npx --no-install eslint web/src`: falla con cualquier error. Las excepciones de archivo están en `eslint.config.mjs`.
  - `node tools/nombres_js.mjs`: `no-undef` y `no-unused-vars` sobre el JavaScript concatenado según `ORDEN.txt`. `node test/nombres_js_test.mjs` fija el criterio con fixtures.
- Para correr el aviso local: `git clang-format --diff HEAD~1 -- '*.cpp' '*.h'`.

## Banco del autor

Lo que mide quien desarrolla para validar el diseño, una vez por placa y por módulo de referencia, y publica con la
placa y el módulo que usó. No es una prueba del usuario: lo que hace quien instala está en
[PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.md). El sistema armado, 15 días seguidos antes de publicar: [PRUEBA-LARGA](PRUEBA-LARGA.md).
*(sin medir)* es una medición que todavía no se hizo; el resultado va al lado.

### Potencia: los relés

- **Arranque en frío (PUESTA 1.2):** CH1-CH4 cierran de a uno, 60 s entre cada uno (la «Espera entre lámparas» de
  fábrica): cuatro clics espaciados, la cuarta a los 3 min. *(sin medir)*
- **Clics antes de la secuencia:** con el tester en un NA durante un arranque en frío y un RST, ningún relé hace
  clic antes. *(sin medir)*
- **Nivel de los pines de relé antes del setup,** con osciloscopio. ESPHome toca el pin recién en el setup de su
  componente GPIO, prioridad 800 (`esphome/core/component.h:43`,
  `esphome/components/gpio/output/gpio_binary_output.h:13-17`, ESPHome 2026.8.2); antes manda el chip. Si un IN baja,
  pull-up de 10 kΩ de IN a 3,3 V, sólo en módulos de disparo en bajo revisados. *(sin medir)*
- **Reinicio por OTA (PUESTA 1.5):** las lámparas se apagan a propósito (nunca restaura un ON) y, sin arranque en
  caliente, los 12 relés se sueltan unos segundos; cuando el master las pide, CH1 vuelve primero y las otras tres de
  a una, 60 s entre cada una: la cuarta tarda 3 min. *(sin medir)*
- **Escalonado (PUESTA 1.6):** la «Espera entre lámparas» va de 0,5 a 120 s; en 2 s, cierran cada 2 s. Con «Escalonar
  lámparas» destildado, las cuatro seguidas, en milisegundos. Se guardan en flash «Escalonar lámparas»
  (`RESTORE_DEFAULT_ON`) y la espera (`restore_value: true`); «Lámparas» no: tras reiniciar arranca apagada y el global
  `lamparas_guardada` nunca habilita un ON (paquete `cp-lamparas.yaml`). *(sin medir)*
- **Polaridad (PUESTA 1.0b):** el `reles_invertidos: "true"` de fábrica está en `Nodos/Potencia/potencia.yaml`.
- **Cuelgue y watchdog:** con el ESP32 colgado, el pin de cada relé queda como
  estaba hasta que el watchdog reinicia la placa. Cuánto tarda ese reinicio en la Potencia y el Riego. *(sin medir)*

### Potencia: el dim (PUESTA 1.7b y §3)

- **Un solo driver,** con su lámpara y el tester en `DIM+`–`DIM−`, desde la página del nodo:
  - 100 %: 9,7 V o más (predicción: ~10 V, el alto lo pone el driver) y la lámpara da todo;
  - 50 %: ~5 V de promedio y la lámpara a la mitad, a ojo; el BH1750 de Clima 1 da la cifra;
  - 10 %: la lámpara tenue y prendida;
  - apagada: menos de 0,3 V y la lámpara oscura (el MOSO apaga con 0,4-0,7 V). El pin queda fijo en alto, sin
    pulsos: el transistor conduce todo el tiempo.

  Si al 100 % marca menos de 9,7 V, el driver puede no tomar el PWM: se mide de nuevo sin el transistor. *(sin medir)*
- **Con un driver real y GPIO32 en alto,** el colector del 2N2222 queda debajo de 0,3 V. *(sin medir)*
- **Los 16 drivers:** el 10 % y el 100 % de nuevo. A oscuras y con «Luces dim» apagada, sin resplandor (lo avisa la
  hoja del MOSO); si queda, la hoja pide probar la puesta a tierra de la luminaria. *(sin medir)*
- **La rampa,** con «Rampa luces» en 60 s, desde la página del nodo: al apagarla, la lámpara baja durante ~60 s hasta
  tenue y se apaga; al prenderla, arranca tenue y sube en ~60 s. Desde el master, a mano, tarda 5 s. *(sin medir)*
- **Los lux del BH1750 de Clima 1** a oscuras, al 10 % y al 100 %: el umbral de «Fuga de luz» va entre oscuro y el
  10 %, más cerca de oscuro. La regla «Fuga de luz» de PUESTA §3 usa 1000 lx. *(sin medir)*
- **El sostenido de «Fuga de luz»:** el master lo calcula con la «Rampa luces» del nodo más 1 min: 60 s dan 2 min y
  300 s dan 6 min, con 2 de mínimo, y también cubre una puerta abierta. Si cambia la rampa, el sostenido la sigue. La
  condición mira Luces dim y no el horario: prendida a mano de noche, no corta.
- **La fuga de luz, de noche,** con «Luces dim» apagada: se suelta el cable de GPIO32 de la base del 2N2222.
  Predicción: lámparas al 100 %; a los ~2 min CH1-CH4 abren juntos y llega el aviso. Al reconectarlo siguen cortadas
  hasta 5 min antes del próximo día, cuando vuelven de a una. *(sin probar)*

### El rescate WiFi (PUESTA §2)

- La red de rescate se llama como el nodo: si `wifi: ap:` no trae `ssid`, ESPHome usa `App.get_name()`
  (`wifi/wifi_component.cpp:969-984`, ESPHome 2026.8.2), que en Clima lleva el sufijo de la MAC
  (`name_add_mac_suffix`).
- `recipes/packages/cp-node-base.yaml` tiene `wifi: ap:` con `password: !secret fallback_password` y
  `ap_timeout: 10min`, y `captive_portal:` arriba de todo. El default de `ap_timeout` es `90s` (`wifi/__init__.py:169`):
  es el de la Cámara, que no lleva la base. `ap_timeout` va sólo en `wifi: ap:`: `captive_portal:` no lo acepta
  (`captive_portal/__init__.py:41-52`).
- `fallback_password` es la WPA de esa red: de 8 a 64 caracteres (`wifi/__init__.py:216-223`). A `ota_password`
  ESPHome no le fija largo mínimo (`components/esphome/ota/__init__.py:136`): 8 o más es recomendación.
- ¿Se apaga sola la red cuando vuelve la WiFi? Según el código de ESPHome (leído, sin compilar ni grabar): sí, la
  primera vez. Al conectar la STA, `wifi/wifi_component.cpp:1620-1627` cierra el portal y apaga el AP
  (`wifi_mode_({}, false)`). Mientras el AP está arriba, el nodo sigue reintentando la STA. *(sin verificar en la
  placa)*
- `ap_setup_` sólo se escribe en `wifi_component.cpp:990`, con lo que devuelve `wifi_start_ap_`; se lee en 859 y 959,
  y ningún otro punto lo pone en `false`. Si el AP ya subió en este arranque, un corte posterior no lo levanta de
  nuevo hasta reiniciar. No se arregla acá.
- Prueba en banco: clave mala → red de rescate → portal → WiFi corregida → ¿se apaga la red? Predicción por el código:
  se apaga al conectar; lo que hay que mirar es el segundo corte. *(sin probar)*

### Citas al código de las docs de usuario

- **Equipos (PUESTA 1.4b):** el id de un equipo que encontró mDNS sale de su nombre
  (`components/cp_core/devices.cpp:120`), que es el `name:` de la receta (`components/mdns/mdns_esp32.cpp:28` de
  ESPHome), y la tarjeta lo muestra con la primera letra en mayúscula (`inicial()` en `web/src/comun-base.js`):
  `Cp-potencia`. Que con un Nombre vacío la web muestre el rol lo citaba PUESTA en `web/index.html:1197-1198`, que hoy
  es otra cosa. *(sin ubicar)*
- **El tope de CO₂ (PUESTA 1.8, SISTEMA §5.8):** «CO2 tope por hora» es el number `co2_tope_hora`
  de `Nodos/Potencia/potencia.yaml` y `potencia-s3.yaml`, de 1 a 3600 s; fuera de rango no abre.
  Lo abierto en la última hora va a flash con su propia preferencia (`cp_co2_abierta_hora`): antes de abrir reserva
  el consumo previo más un pulso máximo de 30 s, con un bit que marca la apertura pendiente. Al cerrar guarda
  lo real. Si reinicia abierta, espera 15 min y conserva la deuda de dosis hasta 61 min: sólo puede usar el saldo.
  El primer tick lee la flash y hasta entonces no abre. Los escenarios H1 a H9 de `sim/recipes/g2_sim.cpp` prueban
  reinicios con el tope agotado, abierta, con consumo previo, con una reserva anterior y durante la espera.
- **La foto de la Cámara (su README, «Qué hace»):** la ruta `GET /` y el modo snapshot salen de
  `camera_web_server.cpp:64-65` y `:159-160` del componente `esp32_camera_web_server` de ESPHome.

