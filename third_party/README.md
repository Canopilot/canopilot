# third_party

Código ajeno: el de host (tests de `cp_core` y simulador) y el grabador del sitio. En el firmware no entra:
ESPHome trae lo suyo.

| Qué | Versión | Licencia | De dónde |
|---|---|---|---|
| `arduinojson/ArduinoJson-v7.4.3.h` | 7.4.3 | MIT (`arduinojson/LICENSE.txt`) | release oficial: `github.com/bblanchon/ArduinoJson/releases/download/v7.4.3/ArduinoJson-v7.4.3.h` |
| `esp-web-tools/*.js` | 10.4.0 | Apache-2.0 (`esp-web-tools/LICENSE`) | `dist/web` del paquete npm: `registry.npmjs.org/esp-web-tools/-/esp-web-tools-10.4.0.tgz` (integridad `sha512-3pwkeFFm…PTMPQ==`, la del registro). Sólo el sitio (`tools/sitio.mjs` lo copia a `ewt/`) |
| `cpp-httplib/httplib.h` | 0.56.0 | MIT (`cpp-httplib/LICENSE`) | tag oficial: `github.com/yhirose/cpp-httplib/blob/v0.56.0/httplib.h` (sha256 `1f99e518…f730b4`). Sólo el simulador (`sim/`) |

La versión es la misma que fija ESPHome 2026.11.3 en `components/json/__init__.py`
(`add_idf_component(name="bblanchon/arduinojson", ref="7.4.3")`). Si se actualiza ESPHome, se revisa.
