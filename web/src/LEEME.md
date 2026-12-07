**Español** · [English](LEEME.en.md)

# web/src

Fuentes de web/index.html: se edita acá, no en web/index.html.
El orden de concatenación es ORDEN.txt; un archivo nuevo va ahí o el build falla.
Regenerar: `node tools/build_web.mjs` (escribe web/index.html).
Verificar sin escribir: `node tools/build_web.mjs --check` (sale 1 si `web/index.html` no coincide) y `node tools/embed_web.mjs --check` (sale 1 si un embebido descomprimido no coincide con su fuente).
Después de cambiar la web: `node tools/embed_web.mjs` (regenera los .h embebidos).
