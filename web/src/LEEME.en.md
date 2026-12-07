[Español](LEEME.md) · **English**

# web/src

Sources of web/index.html: edit them here, not in web/index.html.
The concatenation order comes from ORDEN.txt; a new file goes there or the build fails.
Regenerate: `node tools/build_web.mjs` (writes web/index.html).
Check without writing: `node tools/build_web.mjs --check` (exits with 1 if `web/index.html` does not match) and `node tools/embed_web.mjs --check` (exits with 1 if a decompressed embed does not match its source).
After changing the web: `node tools/embed_web.mjs` (regenerates the embedded .h files).
