// HTTP real, sin credenciales: assets públicos y página/API protegidas.
// Uso: node sim/pwa-http.mjs (antes: bash sim/build.sh). Sólo loopback.
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { once } from 'node:events';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import http from 'node:http';
import net from 'node:net';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { gunzipSync } from 'node:zlib';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '..');
mkdirSync(join(root, '.build'), { recursive: true });
const state = mkdtempSync(join(root, '.build', 'pwa-http-'));
// Contraseña descartable del fixture; nunca usa una configuración real.
writeFileSync(join(state, 'settings.json'), JSON.stringify({ web_password_enabled: true, web_password: 'pwa-test' }));
const probe = net.createServer();
probe.listen(0, '127.0.0.1');
await once(probe, 'listening');
const port = probe.address().port;
await new Promise((resolve) => probe.close(resolve));
const child = spawn(join(root, '.build', 'sim', 'cp_master_host.exe'),
  ['--bind', '127.0.0.1', '--port', String(port), '--state', state], { cwd: root, stdio: 'ignore' });
let launchError;
child.on('error', (error) => { launchError = error; });
const exited = new Promise((resolve) => child.once('exit', resolve));
const get = (path, authorization, extra = {}) => new Promise((resolve, reject) => {
  const req = http.get({ hostname: '127.0.0.1', port, path,
    headers: { ...(authorization ? { Authorization: authorization } : {}), ...extra } }, (res) => {
    const chunks = [];
    res.on('data', (chunk) => chunks.push(chunk));
    res.on('error', reject);
    res.on('end', () => resolve({ status: res.statusCode, headers: res.headers, body: Buffer.concat(chunks) }));
  });
  req.setTimeout(2000, () => req.destroy(new Error('HTTP timeout')));
  req.on('error', reject);
});
try {
  let ready = false;
  for (let i = 0; i < 60; i++) {
    if (launchError) throw launchError;
    assert.equal(child.exitCode, null, 'el master propio murió al arrancar');
    try { ready = (await get('/cp/')).status === 401; } catch {}
    if (ready) break;
    await new Promise((resolve) => setTimeout(resolve, 100));
  }
  assert.ok(ready, 'el master no arrancó con autenticación');
  const assets = [
    ['manifest.webmanifest', 'application/manifest+json'],
    ['icono-192.png', 'image/png'], ['icono-512.png', 'image/png'], ['icono-180.png', 'image/png'],
    ['icono.svg', 'image/svg+xml'],
  ];
  for (const [file, type] of assets) {
    const response = await get(`/cp/${file}`);
    assert.equal(response.status, 200, file);
    assert.equal(response.headers['content-type'], type, file);
    assert.equal(response.headers['content-encoding'], 'gzip', file);
    assert.equal(response.headers['www-authenticate'], undefined, file);
    const body = response.headers['content-encoding'] === 'gzip' ? gunzipSync(response.body) : response.body;
    assert.deepEqual(body, readFileSync(join(root, 'web', file)), `${file}: cuerpo exacto`);
    if (file.endsWith('.png')) {
      assert.equal(body.subarray(0, 8).toString('hex'), '89504e470d0a1a0a');
      const size = Number(file.match(/\d+/)[0]);
      assert.equal(body.readUInt32BE(16), size);
      assert.equal(body.readUInt32BE(20), size);
    } else if (file.endsWith('.svg')) {
      assert.match(body.toString('utf8'), /^<svg[\s>]/);
    } else {
      const manifest = JSON.parse(body);
      assert.equal(manifest.name, 'Canopilot');
      assert.equal(manifest.short_name, 'Canopilot');
      assert.equal(manifest.start_url, '/cp/');
      assert.equal(manifest.scope, '/cp/');
      assert.equal(manifest.display, 'standalone');
      assert.equal(manifest.background_color, '#18201A');
      assert.equal(manifest.theme_color, '#18201A');
      assert.deepEqual(manifest.icons, [192, 512].map((size) => ({ src: `/cp/icono-${size}.png`, sizes: `${size}x${size}`, type: 'image/png', purpose: 'any maskable' })));
    }
    console.log(`ok GET /cp/${file}: 200 ${type}, sin auth, cuerpo verificado`);
  }
  for (const path of ['/cp', '/cp/', '/cp/api/state']) {
    const response = await get(path);
    assert.equal(response.status, 401, path);
    assert.equal(response.headers['www-authenticate'], 'Basic realm="canopilot"');
    console.log(`ok GET ${path}: 401 con desafío Basic`);
  }
  assert.equal((await get('/cp/', `Basic ${Buffer.from('admin:pwa-test').toString('base64')}`)).status, 200);
  assert.equal((await get('/cp/asset-inexistente.png')).status, 404);
  assert.equal((await get('/cp/manifestXwebmanifest')).status, 404);
  assert.equal((await get('/cp/icono-192Xpng')).status, 404);

  const htmlSource = readFileSync(join(root, 'web', 'index.html'));
  const embeddedHeader = readFileSync(join(root, 'components', 'cp_master', 'web_index_gz.h'), 'utf8');
  const embeddedMatch = embeddedHeader.match(/CP_WEB_INDEX_GZ\[(\d+)\]\s*=\s*\{([\s\S]*?)\};/);
  assert.ok(embeddedMatch, 'header HTML gzip embebido');
  const embeddedBytes = Buffer.from(embeddedMatch[2].match(/\d+/g).map(Number));
  assert.equal(embeddedBytes.length, Number(embeddedMatch[1]));
  assert.deepEqual(gunzipSync(embeddedBytes), htmlSource, 'HTML gzip embebido igual a la fuente');

  const auth = `Basic ${Buffer.from('admin:pwa-test').toString('base64')}`;
  let aliasChecks = 0;
  const aliasFailures = [];
  for (const route of ['/cp', '/cp/', '/']) {
    const page = await get(route, auth);
    assert.equal(page.status, 200, `página ${route}`);
    assert.equal(page.headers['content-encoding'], undefined, `PC no declara gzip para ${route}`);
    assert.deepEqual(page.body, htmlSource, `HTML de PC igual a la fuente en ${route}`);
    const html = page.body.toString('utf8');
    const links = [
      ['manifest', /<link[^>]*rel="manifest"[^>]*href="([^"]+)"/, 'manifest.webmanifest', 'application/manifest+json'],
      ['icono', /<link[^>]*rel="apple-touch-icon"[^>]*href="([^"]+)"/, 'icono-180.png', 'image/png'],
      ['favicon', /<link[^>]*rel="icon"[^>]*href="([^"]+)"/, 'icono.svg', 'image/svg+xml'],
    ];
    for (const [name, expression, file, expectedType] of links) {
      const match = html.match(expression);
      assert.ok(match, `link ${name} en ${route}`);
      const target = new URL(match[1], `http://127.0.0.1:${port}${route}`);
      assert.equal(target.origin, `http://127.0.0.1:${port}`, `${name} mismo origen desde ${route}`);
      const response = await get(target.pathname, auth);
      aliasChecks++;
      const expectedBody = readFileSync(join(root, 'web', file));
      const body = response.headers['content-encoding'] === 'gzip' ? gunzipSync(response.body) : response.body;
      if (response.status !== 200 || response.headers['content-type'] !== expectedType || !body.equals(expectedBody)) {
        aliasFailures.push(`${route} ${name} -> ${target.pathname}: HTTP ${response.status}, ${response.headers['content-type'] || 'sin MIME'}`);
      }
      console.log(`${response.status === 200 ? 'ok' : 'falló'} alias ${route} ${name} -> ${target.pathname}: HTTP ${response.status}`);
    }
  }
  // Con Accept-Encoding va el gzip embebido, y con la ETag de la última vez, un 304 sin cuerpo.
  const comprimida = await get('/cp/', auth, { 'Accept-Encoding': 'gzip, deflate, br' });
  assert.equal(comprimida.status, 200);
  assert.equal(comprimida.headers['content-encoding'], 'gzip', 'la página va comprimida');
  assert.deepEqual(gunzipSync(comprimida.body), htmlSource, 'el gzip trae la misma página');
  assert.equal(comprimida.headers['cache-control'], 'no-cache');
  const etag = comprimida.headers.etag;
  assert.ok(etag, 'la página trae ETag');
  const igual = await get('/cp/', auth, { 'Accept-Encoding': 'gzip', 'If-None-Match': etag });
  assert.equal(igual.status, 304, 'misma versión: 304');
  assert.equal(igual.body.length, 0);
  assert.equal((await get('/cp/', undefined, { 'If-None-Match': etag })).status, 401, 'la ETag no saltea la contraseña');
  console.log(`ok GET /cp/: gzip de ${comprimida.body.length} B (plana ${htmlSource.length} B) y 304 con su ETag`);
  assert.deepEqual(aliasFailures, [], `enlaces PWA rotos (${aliasFailures.length}/${aliasChecks}): ${aliasFailures.join('; ')}`);
  console.log(`pwa-http: ${aliasChecks} enlaces resueltos desde /cp, /cp/ y /; HTML gzip embebido igual a fuente`);
  console.log(`pwa-http: ${assets.length} assets públicos, manifest/PNG/SVG válidos y autenticación preservada ok`);
} finally {
  if (child.exitCode === null && !launchError) { child.kill(); await exited; }
}
