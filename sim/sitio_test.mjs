// Prueba la portada armada (node tools/sitio.mjs) en Chromium, servida en 127.0.0.1: que la portada y la web del master
// carguen sin errores contra el master falso, en cada pantalla; que la portada reciba los segundos de la sala; y que cada
// causa dé su efecto en la sala simulada: el deshumidificador baja la humedad, un pulso sube el CO₂, el atajo de presencia corta
// el gas y la puerta abierta lo hace caer. Si cambia lo que contesta la API, falla acá: se vuelve a grabar con
// node tools/sitio_grabar.mjs. Además recorre los enlaces del sitio desde la portada, con las lecciones y las guías.
// Y «¿Qué querés lograr?»: que sitio/objetivos.json coincida con los recorridos y con que-comprar, y que cada
// combinación de casillas dé una lista sin repetidos.
// Uso: node sim/sitio_test.mjs [carpeta] [--sin-firmware]   (por defecto .build/sitio; antes: node tools/sitio.mjs, con el
//      mismo --sin-firmware si se armó así)
import { chromium } from 'playwright';
import { createServer } from 'node:http';
import { createHash } from 'node:crypto';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { dirname, extname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { anclas } from '../tools/md_html.mjs';
import '../test/demo_roles_test.mjs';

const repoRaiz = join(dirname(fileURLToPath(import.meta.url)), '..');
const args = process.argv.slice(2);
const raiz = resolve(args.find((a) => !a.startsWith('--')) || join(repoRaiz, '.build', 'sitio'));
const sinFirmware = args.includes('--sin-firmware');
const TIPOS = { '.html': 'text/html; charset=utf-8', '.svg': 'image/svg+xml', '.png': 'image/png', '.json': 'application/json',
  '.txt': 'text/plain; charset=utf-8', '.xml': 'application/xml; charset=utf-8', '.js': 'text/javascript; charset=utf-8' };
const servidor = createServer((req, res) => {
  const ruta = decodeURIComponent(new URL(req.url, 'http://x').pathname);
  const archivo = join(raiz, ruta.endsWith('/') ? ruta + 'index.html' : ruta);
  if (!archivo.startsWith(raiz) || !existsSync(archivo)) { res.writeHead(404); res.end(); return; }
  res.writeHead(200, { 'Content-Type': TIPOS[extname(archivo)] || 'application/octet-stream' });
  res.end(readFileSync(archivo));
});
await new Promise((r) => servidor.listen(0, '127.0.0.1', r));
const base = `http://127.0.0.1:${servidor.address().port}/`;

let fallas = 0, total = 0;
async function prueba(nombre, fn) {
  total++;
  try { await fn(); console.log(`  ok     ${nombre}`); } catch (e) { fallas++; console.log(`  FALLA  ${nombre}\n         ${e.message}`); }
}
const cierto = (c, m) => { if (!c) throw new Error(m); };
const browser = await chromium.launch();
// Como lo ve un visitante de acá: sin esto, el Chromium del CI arranca en en-US y UTC, y el sitio sale en inglés.
const ACA = { locale: 'es-AR', timezoneId: 'America/Argentina/Buenos_Aires' };
// Lo que una página pide a otro origen: el sitio no carga nada de afuera (ni CDN ni fuentes).
const afuera = new Set();
const vigilar = (page) => { page.on('request', (r) => { const u = r.url(); if (!u.startsWith(base) && !/^(data|blob):/.test(u)) afuera.add(u); }); return page; };
// Errores de consola y de página, de la portada y del iframe.
async function abrir(url, viewport = { width: 1440, height: 900 }, extra = {}, reloj = null) {
  const ctx = await browser.newContext({ ...ACA, viewport, ...extra });
  if (reloj) await ctx.clock.install({ time: reloj });
  const page = vigilar(await ctx.newPage()), errores = [];
  page.on('console', (m) => { if (['error', 'warning'].includes(m.type())) errores.push(m.text()); });
  page.on('pageerror', (e) => errores.push(e.message));
  await page.goto(base + url);
  return { page, errores, cerrar: () => ctx.close() };
}

await prueba('llms: ambos idiomas, paquetes completos y enlaces .md desde la raíz del repo', async () => {
  for (const sufijo of ['', '.en']) {
    const indice = readFileSync(join(raiz, `llms${sufijo}.txt`), 'utf8');
    cierto(indice.startsWith('# Canopilot\n\n> '), 'falta el nombre o el resumen');
    cierto(indice.includes(readFileSync(join(repoRaiz, 'VERSION'), 'utf8').trim()), 'falta la versión actual');
    const costos = JSON.parse(readFileSync(join(repoRaiz, 'sitio/objetivos.json'), 'utf8')).costos;
    cierto(indice.includes('US$ ' + costos.nodos.clima.join('–')), 'el costo no coincide con objetivos.json');
    const esperados = ['README', 'docs/SISTEMA', 'docs/PUESTA-EN-MARCHA', 'docs/HARDWARE', 'docs/ATAJOS', 'docs/ZIGBEE', 'docs/API', 'FAQ']
      .map((p) => `${p}${sufijo}.md`);
    const lecciones = ['aprender', 'guias'].flatMap((d) => readdirSync(join(repoRaiz, d))
      .filter((p) => p.endsWith('.md') && p.endsWith('.en.md') === !!sufijo).map((p) => `${d}/${p}`));
    for (const [nombre, fuentes] of [['full', esperados], ['aprender', lecciones]]) {
      const texto = readFileSync(join(raiz, `llms-${nombre}${sufijo}.txt`), 'utf8');
      const archivos = [...texto.matchAll(/^# Archivo: (.+?) · https?:\/\/\S+$/gm)].map((m) => m[1]);
      cierto(archivos.slice().sort().join() === fuentes.slice().sort().join(), `${nombre}${sufijo}: faltan o sobran documentos`);
      for (const [, ruta] of texto.matchAll(/\]\(([^\s)#]+\.md)(?:#[^)]*)?\)/g)) {
        if (/^[a-z]+:/i.test(ruta)) continue;
        cierto(!ruta.startsWith('../') && existsSync(join(repoRaiz, ruta)), `${nombre}${sufijo}: enlace sin raíz ${ruta}`);
      }
    }
  }
});

// Frases que el firmware desmiente: sin red el nodo sigue con la hora estimada, y un Shelly no
// puede llevar el rol de CO₂ (equipment_configuration.cpp contesta 400).
await prueba('textos: ninguna página repite lo que el firmware desmiente', async () => {
  const falsas = [/deja todo apagado hasta sincronizar/, /keeps everything off until it syncs/, /Shelly de riego (?:y|o) de CO₂/,
    /Shelly used for irrigation or CO₂/, /(?:válvula|la) de CO₂ en un (?:\*\*|<strong>)?Shelly/, /CO₂ valve on a (?:\*\*|<strong>)?Shelly/];
  for (const nombre of [...readdirSync(raiz).filter((n) => n.endsWith('.txt')), 'index.html']) {
    const texto = readFileSync(join(raiz, nombre), 'utf8').replace(/\s+/g, ' ');
    for (const f of falsas) cierto(!f.test(texto), `${nombre}: ${f}`);
  }
});

await prueba('llms: sin marcadores ni datos de instalación; cada URL del sitio responde', async () => {
  const portada = readFileSync(join(raiz, 'index.html'), 'utf8');
  const sitio = new URL(portada.match(/<link rel="canonical" href="([^"]+)"/)[1]);
  const urls = new Set();
  for (const nombre of readdirSync(raiz).filter((n) => n.endsWith('.txt'))) {
    const texto = readFileSync(join(raiz, nombre), 'utf8');
    cierto(!/\{\{[^}]*\}\}/.test(texto), `${nombre}: marcador sin llenar`);
    cierto(!/192\.168\.|\bCOM\d\b|[A-Za-z]:\\\\?Users|\/c\/Users|127\.0\.0\.1/.test(texto), `${nombre}: dato de instalación`);
    for (const [u] of texto.matchAll(/https?:\/\/[^\s<>"'`\])}]+/g)) {
      const url = new URL(u);
      if (url.origin === sitio.origin && url.pathname.startsWith(sitio.pathname)) urls.add(url.pathname.slice(sitio.pathname.length));
    }
  }
  for (const ruta of urls) cierto((await fetch(base + ruta)).ok, `URL del sitio sin salida: ${ruta}`);
  const robots = readFileSync(join(raiz, 'robots.txt'), 'utf8');
  cierto(robots.includes('User-agent: *\nAllow: /\n') && robots.includes(`Sitemap: ${sitio}sitemap.xml`), 'robots.txt no permite todo o no anuncia el sitemap');
});

await prueba('sitio: sitemap completo, pares es/en y metadatos por página', async () => {
  const htmls = readdirSync(raiz, { recursive: true }).map((p) => p.replace(/\\/g, '/')).filter((p) => p.endsWith('.html')).sort();
  const page = vigilar(await browser.newPage(ACA));
  try {
    const resultado = await page.evaluate(({ xml, paginas }) => {
      const parser = new DOMParser(), mapa = parser.parseFromString(xml, 'application/xml'), malas = [];
      if (mapa.querySelector('parsererror')) return ['sitemap.xml inválido'];
      const sitio = new URL(parser.parseFromString(paginas.find(([p]) => p === 'index.html')[1], 'text/html').querySelector('[rel=canonical]').href);
      const urls = [...mapa.getElementsByTagName('url')];
      const archivo = (loc) => new URL(loc).pathname.slice(sitio.pathname.length) || 'index.html';
      const rutas = urls.map((u) => archivo(u.querySelector('loc').textContent));
      if (rutas.sort().join() !== paginas.map(([p]) => p).sort().join()) malas.push('el sitemap no lista cada .html una sola vez');
      for (const u of urls) {
        const loc = u.querySelector('loc').textContent, ruta = archivo(loc);
        // Google toma el canonical como la dirección de la página: un loc distinto lo marca como duplicada.
        const canonical = parser.parseFromString(paginas.find(([p]) => p === ruta)?.[1] ?? '', 'text/html').querySelector('[rel=canonical]')?.href;
        if (canonical && canonical !== loc) malas.push(`${ruta}: el sitemap dice ${loc} y el canonical ${canonical}`);
        const es = ruta.replace(/\.en\.html$/, '.html'), en = es.replace(/\.html$/, '.en.html');
        const pares = [...u.getElementsByTagNameNS('http://www.w3.org/1999/xhtml', 'link')];
        if (rutas.includes(es) && rutas.includes(en)) {
          for (const [lang, r] of [['es', es], ['en', en]]) if (!pares.some((p) => p.getAttribute('hreflang') === lang && p.getAttribute('href') === new URL(r, sitio).href)) malas.push(`${ruta}: falta el par ${lang}`);
        } else if (pares.length) malas.push(`${ruta}: par sin página`);
      }
      for (const [ruta, html] of paginas.filter(([p]) => p === 'index.html' || /^(aprender|guias|docs|recipes)\//.test(p) || /^FAQ|^indice/.test(p))) {
        const doc = parser.parseFromString(html, 'text/html'), en = ruta.endsWith('.en.html');
        const canonical = doc.querySelector('[rel=canonical]')?.href;
        if (canonical !== new URL(ruta === 'index.html' ? '' : ruta, sitio).href) malas.push(`${ruta}: canonical incorrecto`);
        for (const k of ['title', 'description', 'url', 'type', 'locale']) if (!doc.querySelector(`[property="og:${k}"]`)?.content) malas.push(`${ruta}: falta og:${k}`);
        if (doc.querySelector('[property="og:url"]')?.content !== canonical || doc.querySelector('[property="og:title"]')?.content !== doc.title) malas.push(`${ruta}: OG no coincide con la página`);
        if (doc.querySelector('[property="og:locale"]')?.content !== (en ? 'en_US' : 'es_AR')) malas.push(`${ruta}: locale incorrecto`);
        if (doc.querySelector('[name="twitter:card"]')?.content !== 'summary_large_image') malas.push(`${ruta}: falta twitter:card`);
        if (doc.querySelector('[property="og:image"]')?.content !== new URL('canopilot.png', sitio).href) malas.push(`${ruta}: falta og:image`);
        const llms = `llms${en ? '.en' : ''}.txt`;
        if (![...doc.querySelectorAll('link[rel=alternate][type="text/markdown"]')].some((a) => a.getAttribute('href') === new URL(llms, sitio).href)) malas.push(`${ruta}: falta el alternate de agentes`);
        if (![...doc.querySelectorAll('footer a')].some((a) => a.getAttribute('href')?.endsWith(llms))) malas.push(`${ruta}: falta el pie de agentes`);
      }
      return malas;
    }, { xml: readFileSync(join(raiz, 'sitemap.xml'), 'utf8'), paginas: htmls.map((p) => [p, readFileSync(join(raiz, p), 'utf8')]) });
    cierto(!resultado.length, resultado.join('\n         '));
    cierto(existsSync(join(raiz, 'canopilot.png')), 'falta canopilot.png, la imagen de og:image');
  } finally { await page.close(); }
});

await prueba('portada: carga, la muestra arranca, el registro se llena y una orden llega al master', async () => {
  const { page, errores, cerrar } = await abrir('');
  await page.waitForFunction(() => document.querySelectorAll('#registro li .txt').length > 0, null, { timeout: 15000 });
  const r = await page.evaluate(() => ({
    vivo: !document.querySelector('#estado-sim').classList.contains('mal'),
    lecturas: [...document.querySelectorAll('.cuarto [data-l]')].map((b) => b.textContent),
    equipos: document.querySelectorAll('.cuarto [data-e]').length,
    hora: document.querySelector('#hora').textContent,
    scroll: document.documentElement.scrollWidth > innerWidth,
  }));
  cierto(r.vivo, 'la portada no marca la simulación en vivo');
  cierto(r.lecturas.length === 4 && r.lecturas.every((l) => /\d/.test(l)), `la sala del hero no muestra las lecturas: ${r.lecturas}`);
  cierto(r.equipos === 4 && /^\d\d:\d\d$/.test(r.hora), `la sala del hero sin equipos o sin hora: ${r.equipos} ${r.hora}`);
  cierto(!r.scroll, 'la portada tiene scroll horizontal en 1440 px');
  const f = page.frame({ url: /master\.html/ });
  await f.waitForFunction(() => document.querySelectorAll('.metric .big').length >= 4, null, { timeout: 10000 }).catch(() => {});
  const metricas = await f.evaluate(() => [...document.querySelectorAll('.metric .big')].map((x) => x.textContent));
  cierto(metricas.length >= 4 && metricas.every((m) => /\d/.test(m)), `la web del master no muestra las lecturas: ${metricas}`);
  // El deshumidificador queda prendido a mano hasta que se lo vuelve a automático: el estado vuelve en los segundos de la sala.
  const deshu = (si) => page.waitForFunction((x) => document.querySelector('[data-orden="deshu"]').getAttribute('aria-pressed') === x, String(si), { timeout: 10000 });
  await page.click('[data-orden="deshu"]');
  await deshu(true);
  cierto(await f.evaluate(() => { const m = window.cpMuestra.cuarto.manuales.get('potencia/deshumidificador'); return m?.on && m.hasta === null; }), 'el deshumidificador no quedó prendido sin plazo');
  await page.click('[data-orden="deshu"]');
  await deshu(false);
  // La barra acompaña: al pie de la página sigue a la vista, con el tema a mano.
  await page.evaluate(() => scrollTo({ top: document.documentElement.scrollHeight, behavior: 'instant' }));
  await page.waitForFunction(() => document.querySelector('#barra').classList.contains('baja'), null, { timeout: 5000 });
  const tema = await page.evaluate(() => document.documentElement.dataset.theme);
  await page.click('#cp-tema');
  cierto(await page.evaluate((x) => document.documentElement.dataset.theme !== x && scrollY > 1000, tema), 'abajo de todo no se puede cambiar el tema sin subir');
  // Las figuras del estante de nodos cargan.
  await page.locator('#nodos').scrollIntoViewIfNeeded();
  for (const img of await page.locator('#nodos img').all()) await img.evaluate((i) => i.decode().catch(() => {}));
  const figuras = await page.evaluate(() => [...document.querySelectorAll('#nodos img')].filter((i) => !i.naturalWidth).map((i) => i.src));
  cierto(!figuras.length, `figuras sin cargar: ${figuras}`);
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
  await cerrar();
});

await prueba('portada: «Mirá cómo decide» grafica las cuatro lecturas y sombrea el deshumidificador prendido a mano', async () => {
  const { page, errores, cerrar } = await abrir('');
  await page.waitForFunction(() => [...document.querySelectorAll('.vivo .grafico .linea')].filter((l) => l.getAttribute('points').split(' ').length > 30).length === 4,
    null, { timeout: 15000 }).catch(() => {});
  const r = await page.evaluate(() => [...document.querySelectorAll('.vivo .panel')].map((p) => ({
    valor: p.querySelector('.valor')?.textContent, puntos: p.querySelector('.linea')?.getAttribute('points').split(' ').length || 0, ancho: p.querySelector('svg')?.getBoundingClientRect().width || 0 })));
  cierto(r.length === 4 && r.every((x) => /\d/.test(x.valor) && x.puntos > 30 && x.ancho > 100), 'gráficos vacíos: ' + JSON.stringify(r));
  await page.click('[data-orden="deshu"]');
  await page.waitForFunction(() => document.querySelector('#p-rh .chip.prendido') && document.querySelector('#p-rh .tramo'), null, { timeout: 10000 }).catch(() => {});
  cierto(await page.evaluate(() => !!document.querySelector('#p-rh .chip.prendido') && !!document.querySelector('#p-rh .tramo')),
    'el deshumidificador prendido a mano no se ve en el gráfico de humedad');
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
  await cerrar();
});

await prueba('portada: el registro junta los pulsos de CO₂ en una fila y cuenta el cambio de consigna del aire', async () => {
  const { page, errores, cerrar } = await abrir('');
  await page.waitForFunction(() => document.querySelectorAll('#registro li .txt').length > 0, null, { timeout: 15000 });
  const f = page.frame({ url: /master\.html/ });
  // Diez minutos con luces: el CO₂ pulsa seguido y, sin juntar, llenaría las cuatro filas.
  await f.evaluate(() => { const c = window.cpMuestra.cuarto; c.hasta(c.t + 10 * 60e3); });
  await page.click('[data-orden="calor"]');
  // La orden viaja por postMessage: adelantar recién cuando la sala la tomó.
  await f.waitForFunction(() => window.cpMuestra.cuarto.calorHasta > window.cpMuestra.cuarto.t, null, { timeout: 10000 });
  await f.evaluate(() => { const c = window.cpMuestra.cuarto; c.hasta(c.t + 15 * 60e3); });
  await page.waitForFunction(() => [...document.querySelectorAll('#registro li .txt')].some((x) => /consigna del aire/.test(x.textContent)), null, { timeout: 10000 }).catch(() => {});
  const filas = await page.$$eval('#registro li .txt', (l) => l.map((x) => x.textContent));
  const co2 = filas.filter((x) => /CO₂/.test(x) && /pulso/i.test(x));
  cierto(co2.length <= 1, 'más de una fila de pulsos de CO₂: ' + co2.join(' | '));
  cierto(filas.some((x) => /^Bajó la consigna del aire de \d+ a \d+ °C: el canopy estaba en [\d,]+ °C y el objetivo es \d+\.$/.test(x)),
    'el registro no cuenta la bajada de consigna: ' + filas.join(' | '));
  const ejemplo = await page.textContent('#ejemplo-res.hecho', { timeout: 5000 }).catch(() => '');
  cierto(/Bajó la consigna del aire/.test(ejemplo), 'la tarjeta del ejemplo no contesta lo que provocó: ' + ejemplo);
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
  await cerrar();
});

await prueba('portada: el registro cuenta un pulso de CO₂ por apertura, no también el cierre', async () => {
  const { page, cerrar } = await abrir('');
  await page.waitForFunction(() => document.querySelectorAll('#registro li .txt').length > 0, null, { timeout: 15000 });
  const r = await page.evaluate(() => {
    const t0 = 1e12, valor = { pulso_s: 5, value: 1080, target: 1200 };
    const salida = (rol, on, s) => ({ tipo: 'salida', rol, on, t: t0 + s * 1e3, cause: 'controlador:x (demand)', valor });
    const serie = (rol, n) => Array.from({ length: n }, (_, i) => [salida(rol, true, i * 100), salida(rol, false, i * 100 + 5)]).flat().slice(0, -1);
    const antes = S.avisos;
    const dice = (rol) => { S.avisos = serie(rol, 5); return textoGrupo({ grupo: rol, ultimo: S.avisos.at(-1) }); };
    const out = { co2: dice('co2_valvula'), deshu: dice('deshumidificador') };
    S.avisos = antes;
    return out;
  });
  cierto(/^5 pulsos de CO₂ /.test(r.co2), `5 aperturas y 4 cierres: ${r.co2}`);
  cierto(/prendió 5 veces/.test(r.deshu), `5 encendidos y 4 apagados: ${r.deshu}`);
  await cerrar();
});

await prueba('portada: lo que se provoca se ve en segundos (la sala corre acelerada mientras dura)', async () => {
  const { page, errores, cerrar } = await abrir('');
  await page.waitForFunction(() => document.querySelectorAll('#registro li .txt').length > 0, null, { timeout: 15000 });
  const f = page.frame({ url: /master\.html/ });
  const antes = await f.evaluate(() => ({ t: window.cpMuestra.cuarto.t, co2: window.cpMuestra.cuarto.verdad.co2 }));
  await page.click('[data-orden="puerta"]');
  await page.waitForFunction(() => /Acelerado ×\d+/.test(document.querySelector('#estado-sim').textContent), null, { timeout: 5000 });
  // Con la puerta abierta el CO₂ se escapa: en una sala a tiempo real tarda medio minuto; acelerada, un par de segundos.
  await f.waitForFunction((c0) => window.cpMuestra.cuarto.verdad.co2 < c0 - 100, antes.co2, { timeout: 10000 }).catch(() => {});
  const durante = await f.evaluate(() => ({ t: window.cpMuestra.cuarto.t, co2: window.cpMuestra.cuarto.verdad.co2 }));
  cierto(durante.co2 < antes.co2 - 100, `con la puerta abierta el CO₂ no cayó en segundos: ${Math.round(antes.co2)} -> ${Math.round(durante.co2)}`);
  const t1 = await f.evaluate(() => [window.cpMuestra.cuarto.t, Date.now()]);
  await page.waitForTimeout(2000);
  const t2 = await f.evaluate(() => [window.cpMuestra.cuarto.t, Date.now()]);
  const ritmo = (t2[0] - t1[0]) / (t2[1] - t1[1]);
  cierto(ritmo > 5, `la sala no se aceleró: anduvo a ×${ritmo.toFixed(1)}`);
  // Pasado el rato de la orden vuelve a tiempo real, con el cartel.
  await page.waitForFunction(() => /En vivo/.test(document.querySelector('#estado-sim').textContent), null, { timeout: 45000 }).catch(() => {});
  cierto(await page.evaluate(() => /En vivo/.test(document.querySelector('#estado-sim').textContent)), 'la muestra no volvió a tiempo real');
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
  await cerrar();
});

await prueba('portada: tema oscuro con el del sistema, y el botón lo cambia y lo guarda', async () => {
  const { page, errores, cerrar } = await abrir('', undefined, { colorScheme: 'dark' });
  const claros = () => [...document.querySelectorAll('body, .sec, .lograr, .vivo .panel, .provocar button, .meta, .nodo-plan, .raro .item, .compat > span, dialog.grabar')]
    .filter((e) => { const [r, g, b] = getComputedStyle(e).backgroundColor.match(/\d+/g).map(Number); return r + g + b > 600; })
    .map((e) => e.className || e.tagName);
  const oscuro = await page.evaluate(() => ({ tema: document.documentElement.dataset.theme, demo: document.querySelector('#master').getAttribute('src') }));
  oscuro.claros = await page.evaluate(claros);
  cierto(oscuro.tema === 'dark' && /tema=oscuro/.test(oscuro.demo), `con el sistema oscuro: tema ${oscuro.tema}, demo ${oscuro.demo}`);
  cierto(!oscuro.claros.length, 'fondos claros en el tema oscuro: ' + oscuro.claros.join(', '));
  await page.click('#cp-tema');
  const elegido = await page.evaluate(() => [document.documentElement.dataset.theme, localStorage.getItem('cp-web:tema')]);
  cierto(elegido[0] === 'light' && elegido[1] === '"claro"', `el botón no pasó al claro ni lo guardó: ${elegido}`);
  await page.reload();
  cierto(await page.evaluate(() => document.documentElement.dataset.theme) === 'light', 'al recargar no quedó el tema elegido');
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
  await cerrar();
  const claro = await abrir('', undefined, { colorScheme: 'light' });
  cierto(await claro.page.evaluate(() => document.documentElement.dataset.theme) === 'light', 'con el sistema claro la portada no arranca clara');
  await claro.cerrar();
});

await prueba('portada: sin scroll horizontal en 390 px', async () => {
  const { page, cerrar } = await abrir('', { width: 390, height: 844 }, { isMobile: true, hasTouch: true });
  await page.waitForLoadState('networkidle');
  const anchos = await page.evaluate(() => [document.documentElement.scrollWidth, innerWidth]);
  cierto(anchos[0] <= anchos[1], `la portada mide ${anchos[0]} px en un celular de ${anchos[1]}`);
  await cerrar();
});

// El menú de arriba se esconde en el celular (900 px o menos): justo arriba de eso es donde menos lugar tiene.
await prueba('portada: el menú entra en una línea y sin scroll horizontal, de 901 a 1100 px', async () => {
  const malos = [];
  for (const ancho of [901, 1000, 1100]) {
    const { page, cerrar } = await abrir('', { width: ancho, height: 800 });
    for (const vuelta of [0, 1]) {
      if (vuelta) await page.click('#cp-idioma');
      const m = await page.evaluate(() => [document.documentElement.lang, document.documentElement.scrollWidth > innerWidth,
        new Set([...document.querySelectorAll('.barra nav a')].map((a) => Math.round(a.getBoundingClientRect().top))).size]);
      if (m[1] || m[2] !== 1) malos.push(`${ancho} px, ${m[0]}: ${m[1] ? 'scroll horizontal' : ''} ${m[2]} filas de menú`);
    }
    await cerrar();
  }
  cierto(!malos.length, malos.join('; '));
});

await prueba('portada: EN/ES cambia en el lugar y queda guardado', async () => {
  const { page, cerrar } = await abrir('');
  const antes = await page.locator('h1').innerText();
  await page.click('#cp-idioma');
  const despues = await page.locator('h1').innerText();
  const lang = await page.evaluate(() => [document.documentElement.lang, localStorage.getItem('cp-web:idioma')]);
  cierto(antes !== despues && lang[0] !== 'es' || antes !== despues, `el título no cambió de idioma: ${antes} / ${despues}`);
  cierto(lang[1] === JSON.stringify(lang[0]), `el idioma no quedó guardado: ${lang}`);
  const muestra = page.frame({ url: /master\.html/ });
  await muestra.waitForFunction((idioma) => document.documentElement.lang === idioma, lang[0]);
  cierto(await muestra.evaluate(() => document.documentElement.lang) === lang[0], 'la muestra no tomó el idioma de la portada');
  await cerrar();
});
await prueba('portada: cada enlace al repositorio existe, y en inglés va al .en.md', async () => {
  const { page, cerrar } = await abrir('');
  const leer = () => page.evaluate(() => [document.documentElement.lang,
    [...document.querySelectorAll('[data-repo]')].map((a) => a.getAttribute('href'))]);
  const vistas = [await leer()];
  await page.click('#cp-idioma');
  vistas.push(await leer());
  await cerrar();
  for (const [lang, hrefs] of vistas) {
    for (const ruta of hrefs.map((h) => h.replace(/^\.\.\/\.\.\//, '').split('#')[0]).filter(Boolean)) {
      cierto(existsSync(join(repoRaiz, ruta)), `${lang}: no existe ${ruta}`);
      cierto(!ruta.endsWith('.md') || ruta.endsWith('.en.md') === (lang === 'en'), `${lang}: ${ruta} no es de su idioma`);
    }
  }
});

// El recorrido: desde index.html, cada enlace y cada imagen del sitio en los dos idiomas. Lo interno tiene que existir, y
// su ancla también (el id de un elemento de esa página); lo que va al repo en GitHub, a un archivo del repo y, si es un
// .md, a uno de sus títulos. Los data-repo de la portada los prueba la de arriba, y la web del master no se recorre: sus #
// son pantallas, no anclas, como los # de una guía de nodo a sí misma (#problemas). Las páginas de aprender/, guias/, docs/,
// FAQ y el índice, además, sin scroll horizontal en 390 px.
await prueba('portada: cada «(N)» y «Las N lecciones» cuenta lo que hay en su lista', async () => {
  const { page, cerrar } = await abrir('index.html');
  const malos = await page.evaluate(() => [...document.querySelectorAll('details')].flatMap((d) => {
    const s = d.querySelector(':scope > summary');
    const m = s && s.textContent.match(/\((\d+)\)|(\d+) (?:lecciones|lessons)/);
    if (!m) return [];
    const hay = d.querySelectorAll(m[1] ? ':scope > ol > li, :scope > ul > li' : 'li').length;
    return +(m[1] || m[2]) === hay ? [] : [`«${s.textContent.trim()}» dice ${m[1] || m[2]} y lista ${hay}`];
  }));
  await cerrar();
  cierto(!malos.length, malos.join('; '));
});

await prueba('sitio: desde la portada, cada enlace lleva a una página y un ancla que existen', async () => {
  // Las anclas de un .md son sus títulos y sus <a id> a mano (los de la lista de PUESTA-EN-MARCHA), no los de dentro de código.
  cierto(anclas('# Uno\n- <a id="x"></a>**1**\n`<a id="y"></a>`\n```\n<a id="z"></a>\n```').join() === 'uno,x', 'anclas() no ve los <a id> fuera de código');
  const ctx =await browser.newContext({ ...ACA, viewport: { width: 390, height: 844 } });
  const page = vigilar(await ctx.newPage());
  await page.route(/\/master\.html$/, (r) => r.abort());  // la muestra no hace falta para los enlaces
  const ids = new Map(), anclasPedidas = [], cola = ['index.html'], malas = [], repos = new Set();
  const GITHUB = /^https:\/\/github\.com\/([^/]+\/[^/]+)\/(?:blob|tree)\/main\/([^#]*)(?:#(.*))?$/;
  const leerPagina = () => page.evaluate(() => ({
    ids: [...document.querySelectorAll('[id], a[name]')].map((e) => e.id || e.getAttribute('name')),
    enlaces: [...document.querySelectorAll('a[href]:not([data-repo]), img[src]')].map((e) => e.href || e.src),
    scroll: document.documentElement.scrollWidth > innerWidth,
  }));
  while (cola.length) {
    const ruta = cola.shift();
    if (ids.has(ruta)) continue;
    await page.goto(base + ruta);
    // una fuente ancha, como la que cae en Linux (el CI): el scroll horizontal que en Windows no se ve, acá sí
    await page.addStyleTag({ content: '*{font-family:Verdana,"DejaVu Sans",sans-serif !important}' });
    const vista = await leerPagina();
    if (await page.$('#cp-idioma')) {
      // en 390 px las guías de nodo lo tienen en el menú; y cambian de idioma recargando
      await page.$eval('#cp-idioma', (b) => b.click());
      await page.waitForTimeout(300);
      await page.waitForLoadState('load');
      vista.enlaces.push(...(await leerPagina()).enlaces);
    }
    ids.set(ruta, new Set(vista.ids));
    if (/^(aprender|guias|docs|recipes)\/|^FAQ|^indice/.test(ruta) && vista.scroll) malas.push(`${ruta}: scroll horizontal en 390 px`);
    for (const u of new Set(vista.enlaces)) {
      const url = new URL(u), gh = u.match(GITHUB);
      if (gh) {
        const [, repo, archivo, ancla] = gh, ruta_ = decodeURIComponent(archivo);
        repos.add(repo);
        if (!existsSync(join(repoRaiz, ruta_))) malas.push(`${ruta}: al repo, no existe ${ruta_}`);
        else if (ancla && ruta_.endsWith('.md') && !anclas(readFileSync(join(repoRaiz, ruta_), 'utf8')).includes(decodeURIComponent(ancla))) {
          malas.push(`${ruta}: al repo, ${ruta_} no tiene el título #${decodeURIComponent(ancla)}`);
        }
        continue;
      }
      if (url.origin !== new URL(base).origin) continue;
      const destino = decodeURIComponent(url.pathname).replace(/^\//, '').replace(/(^|\/)$/, '$1index.html');
      if (!existsSync(join(raiz, destino))) { malas.push(`${ruta}: no existe ${destino}`); continue; }
      if (!destino.endsWith('.html') || destino === 'master.html') continue;
      cola.push(destino);
      if (url.hash.length > 1 && !(destino === ruta && ruta.startsWith('nodos/'))) {
        anclasPedidas.push([ruta, destino, decodeURIComponent(url.hash.slice(1))]);
      }
    }
  }
  await ctx.close();
  // Una guía de nodo sólo dibuja los grupos de conexiones de su placa: un #cx-<grupo> que no es de ella lo resuelve el motor
  // (irAncla, artifacts/_base/motor.js) saltando a su variante (cx-puerta → cx-puerta-di) o, si no, a «cableado».
  const llega = (pagina, ancla) => ids.get(pagina).has(ancla) || (pagina.startsWith('nodos/') && /^cx-[\w-]+$/.test(ancla)
    && ([...ids.get(pagina)].some((i) => i.startsWith(ancla + '-')) || ids.get(pagina).has('cableado')));
  for (const [desde, destino, ancla] of anclasPedidas) {
    if (!llega(destino, ancla)) malas.push(`${desde}: ${destino} no tiene el ancla #${ancla}`);
  }
  cierto(ids.size > 70, `el recorrido llegó a pocas páginas: ${ids.size}`);
  cierto(repos.size <= 1, `los enlaces al repo van a más de un repo: ${[...repos]}`);
  cierto(!malas.length, [...new Set(malas)].join('\n         '));
});

// Que nadie se pierda: cada página dice dónde está y lleva a la portada; las que van en orden (lecciones, recorridos, guías de
// un tema) tienen anterior o siguiente; las guías de nodo, una barra para volver al sitio; y lo que sale del sitio se marca.
await prueba('páginas: cada una dice dónde estás, vuelve a la portada y marca lo que sale del sitio', async () => {
  const malas = [], leerH = (r) => readFileSync(join(raiz, r), 'utf8');
  const docs = readdirSync(raiz, { recursive: true }).map((p) => p.replace(/\\/g, '/'))
    .filter((p) => /^(aprender|guias|docs)\/[^/]+\.html$|^recipes\/.+\.html$|^FAQ(\.en)?\.html$|^indice(\.en)?\.html$/.test(p));
  cierto(docs.some((p) => p.startsWith('docs/')) && docs.some((p) => p.startsWith('recipes/')) && docs.includes('indice.html') &&
    docs.includes('indice.en.html'), 'faltan los docs, la receta del master o el índice');
  for (const ruta of docs) {
    const html = leerH(ruta), migas = html.match(/<nav class="migas"[^>]*>([\s\S]*?)<\/nav>/)?.[1];
    if (!migas) { malas.push(`${ruta}: no dice dónde estás`); continue; }
    const primera = migas.match(/<a href="([^"]+)"/)?.[1];
    if (!primera || new URL(primera, base + ruta).href !== base + 'index.html') malas.push(`${ruta}: las migas no empiezan en la portada`);
    if (/^aprender\/\d\d-|^guias\/recorrido-/.test(ruta) && !/<nav class="seguir"/.test(html)) malas.push(`${ruta}: sin anterior ni siguiente`);
    if (/^aprender\/\d\d-|^guias\/(?!README)|^docs\/|^recipes\//.test(ruta) && (migas.match(/<a /g) ?? []).length < 2) malas.push(`${ruta}: las migas no dicen su sección`);
    const cuerpo = html.split('<main')[1].split('</main>')[0];
    for (const [a] of cuerpo.matchAll(/<a [^>]*href="https?:[^"]*"[^>]*>/g)) if (!/class="sale"/.test(a)) malas.push(`${ruta}: sale sin marca: ${a}`);
  }
  for (const n of readdirSync(join(raiz, 'nodos')).filter((f) => f.endsWith('.html'))) {
    if (!/<nav class="cp-volver"[^>]*><a href="\.\.\/index\.html">/.test(leerH(`nodos/${n}`))) malas.push(`nodos/${n}: sin la barra para volver al sitio`);
  }
  cierto(!malas.length, [...new Set(malas)].join('\n         '));
});

// Las webs de nodo: cada prueba del banco dice qué revisar si no da y lleva a un problema o a una sección de
// la misma guía que existe, en cada placa de la guía (no sólo en la de arranque: el «Ver» cambia con la placa).
await prueba('webs de nodo: cada prueba del banco dice qué revisar si no da y lleva a algo que existe en la guía', async () => {
  const ctx = await browser.newContext({ ...ACA, viewport: { width: 1280, height: 900 } });
  const page = vigilar(await ctx.newPage()), malas = [];
  for (const n of ['clima', 'potencia', 'riego', 'camara']) {
    const respuesta = await page.goto(base + `nodos/${n}.html`);
    cierto(respuesta?.ok(), `${n}: la guía no carga (HTTP ${respuesta?.status()})`);
    await page.waitForSelector('.prueba');
    // El selector de placa sólo está si la guía tiene más de una (la de la Cámara no lo tiene: se mira la única).
    const placas = await page.$$eval('#cp-placa option:not([disabled])', (os) => os.map((o) => o.value));
    for (const placa of placas.length ? placas : ['(única)']) {
      if (placas.length) await page.selectOption('#cp-placa', placa);
      const r = await page.evaluate(() => [...document.querySelectorAll('.prueba')].map((p) => {
        const a = p.querySelector('.si a.ver'), destino = a ? a.getAttribute('href') : null;
        return { id: p.dataset.item, si: !!p.querySelector('.si'), destino, existe: !!destino && !!document.getElementById(destino.slice(1)) };
      }));
      if (!r.length) malas.push(`${n} ${placa}: no tiene pruebas de banco`);
      for (const x of r) {
        if (!x.si) malas.push(`${n} ${placa} ${x.id}: no dice qué revisar si no da`);
        else if (!x.existe) malas.push(`${n} ${placa} ${x.id}: lleva a ${x.destino}, que no existe`);
      }
    }
  }
  await ctx.close();
  cierto(!malas.length, malas.join('\n         '));
});

await prueba('portada: en un celular de 390 px no hay scroll horizontal', async () => {
  const { page, cerrar } = await abrir('', { width: 390, height: 844 });
  await page.waitForTimeout(3000);
  cierto(!(await page.evaluate(() => document.documentElement.scrollWidth > innerWidth)), 'scroll horizontal en 390 px');
  await cerrar();
});

// La sala del héroe sangra a la derecha y .heroe corta lo que se sale: entre 920 y 1340 px la lectura de CO₂ quedaba
// cortada.
await prueba('portada: ninguna lectura del héroe queda cortada, de 920 a 1600 px', async () => {
  const malas = [];
  for (const width of [920, 1024, 1180, 1280, 1340, 1600]) {
    const { page, cerrar } = await abrir('', { width, height: 900 });
    const sale = await page.evaluate(() => {
      const h = document.querySelector('.heroe').getBoundingClientRect(), borde = Math.min(h.right, innerWidth);
      return Math.max(...[...document.querySelectorAll('.heroe .lectura')].map((e) => {
        const q = e.getBoundingClientRect();
        return Math.max(q.right - borde, h.left - q.left);
      }));
    });
    if (sale > 0.5) malas.push(`${width} px: ${Math.round(sale)} px afuera`);
    await cerrar();
  }
  cierto(!malas.length, malas.join(', '));
});

await prueba('portada: en el celular, el menú abre entero, lleva a la sección y se cierra', async () => {
  const { page, cerrar } = await abrir('', { width: 360, height: 740 });
  await page.click('#cp-menu');
  const m = await page.evaluate(() => ({ boton: document.querySelector('#cp-menu').getBoundingClientRect().right, enlaces: [...document.querySelectorAll('#secciones a')].filter((x) => x.offsetParent).length }));
  cierto(m.boton <= 352 && m.enlaces >= 5, `menú cortado o vacío: ${JSON.stringify(m)}`);
  await page.click('#secciones a[href="#nodos"]');
  await page.waitForFunction(() => Math.abs(document.querySelector('#nodos').getBoundingClientRect().top - 64) < 3, null, { timeout: 10000 });
  cierto(await page.evaluate(() => !document.querySelector('#barra').classList.contains('abierta')), 'el menú quedó abierto');
  await cerrar();
});

// Entre 901 y ~1100 px, al achicar la portada el texto se reacomoda en menos renglones y el alto no sigue a la escala:
// ahí un ajuste proporcional se pasa de largo (950×830 y 1000×768 son de esa zona).
await prueba('portada: en PC entra entera en la primera pantalla, sin achicarse de más', async () => {
  const malas = [];
  for (const [width, height] of [[950, 830], [1000, 768], [1024, 768], [1100, 768], [1280, 830], [1536, 730], [1707, 960]]) {
    const { page, cerrar } = await abrir('', { width, height });
    await page.waitForLoadState('networkidle');
    await page.evaluate(() => document.fonts.ready);
    const m = await page.evaluate(() => {
      const h = document.querySelector('.heroe'), z = parseFloat(h.style.getPropertyValue('--z'));
      const fin = h.getBoundingClientRect().bottom;
      // El alto no siempre crece con la escala: en Linux, a 1000×768, 0,906 no entra y 0,922 sí (renglones que cambian
      // con el redondeo de la letra). Por eso el margen para «se achicó de más» es 5 %, no la precisión del encaje.
      h.style.setProperty('--z', Math.min(1, z + .05));
      const finMas = h.getBoundingClientRect().bottom;
      h.style.setProperty('--z', z);
      // Si falla, dice si el encaje quedó viejo (uno nuevo da otra escala) y cómo estaban las fuentes.
      encajarPortada();
      const ahora = parseFloat(h.style.getPropertyValue('--z'));
      h.style.setProperty('--z', z);
      return { z, fin, finMas, alto: innerHeight, min: ESCALA_MIN, ahora, fuentes: document.fonts.status };
    });
    const pista = `(encajada de nuevo: ${m.ahora}; fuentes ${m.fuentes})`;
    // En la escala mínima puede no entrar: ahí la letra ya no se achica más.
    if (m.fin > m.alto + 1 && m.z > m.min + .001) malas.push(`${width}×${height}: termina en ${Math.round(m.fin)} con escala ${m.z} ${pista}`);
    if (m.z < 1 && m.finMas <= m.alto + .5) malas.push(`${width}×${height}: escala ${m.z} y entraba un 5 % más grande ${pista}`);
    await cerrar();
  }
  cierto(!malas.length, malas.join(', '));
});

// Actualizar a pedido: cada binario de fábrica trae el programa solo y el manifiesto que lee el nodo (tools/fabrica.py
// le compila <sitio>/firmware/<binario>.ota.json). El md5 es el del programa y la versión, la de VERSION: si no, el nodo
// avisaría «hay otra versión» para siempre o rechazaría la descarga.
await prueba('firmware: cada binario de fábrica trae su manifiesto de actualización, con md5 y versión', async () => {
  if (sinFirmware) return;
  const version = readFileSync(join(repoRaiz, 'VERSION'), 'utf8').trim(), dir = join(raiz, 'firmware'), malas = [];
  const fabrica = readdirSync(dir).filter((f) => f.endsWith('.bin') && !f.endsWith('.ota.bin'));
  cierto(fabrica.length, 'firmware/ no trae binarios de fábrica');
  for (const f of fabrica) {
    const base = f.slice(0, -4), archivo = join(dir, `${base}.ota.json`);
    if (!existsSync(archivo)) { malas.push(`${base}: sin ${base}.ota.json`); continue; }
    const m = JSON.parse(readFileSync(archivo, 'utf8')), b = m.builds?.[0] ?? {}, o = b.ota ?? {};
    const chip = /-c3$/.test(base) ? 'ESP32-C3' : /-s3(-|$)/.test(base) ? 'ESP32-S3' : 'ESP32';
    const programa = o.path && join(dir, o.path), datos = programa && existsSync(programa) ? readFileSync(programa) : null;
    const md5 = datos && createHash('md5').update(datos).digest('hex');
    if (m.version !== version || !/^Canopilot /.test(m.name) || m.builds.length !== 1 || b.chipFamily !== chip ||
        o.path !== `${base}.ota.bin` || !datos || datos[0] !== 0xe9 || o.md5 !== md5) {
      malas.push(`${base}: ${JSON.stringify({ name: m.name, version: m.version, chip: b.chipFamily, ota: o, md5 })}`);
    }
  }
  cierto(!malas.length, malas.join('; '));
});

// El grabador (ESP Web Tools) va con el sitio, en ewt/: esta prueba no necesita internet. Con --sin-firmware prueba
// sólo el diálogo. Los nodos y sus placas salen de sitio/objetivos.json; tienen binario de fábrica 38, c3 y las Waveshare.
const OBJ = JSON.parse(readFileSync(join(repoRaiz, 'sitio', 'objetivos.json'), 'utf8'));
const CON_BINARIO = ['38', 'c3', 's3w', 's3w6'];
await prueba('portada: Grabar lleva a cada placa su manifest y su binario de fábrica, y el grabador carga', async () => {
  const { page, errores, cerrar } = await abrir('');
  const nodos = Object.keys(OBJ.nodos).filter((n) => OBJ.nodos[n].grabar.firmware);
  cierto(nodos.sort().join() === 'aire,clima,potencia,riego', `nodos que se graban desde el sitio: ${nodos}`);
  cierto(sinFirmware || existsSync(join(raiz, 'firmware')), 'el sitio no trae firmware/: ¿se armó con --sin-firmware?');
  const malas = [];
  for (const id of nodos) {
    const nodo = OBJ.nodos[id].grabar.firmware;
    await page.click(`[data-grabar="${id}"]`);
    await page.$$eval('#grabar details.otra', (ds) => ds.forEach((d) => { d.open = true; }));
    for (const placa of await page.$$eval('#grabar input[name=placa]', (is) => is.map((i) => i.value))) {
      await page.check(`#grabar input[value="${placa}"]`);
      if (!CON_BINARIO.includes(placa)) {
        // Sin binario: Conectar avisa y lleva a la guía.
        await page.click('#grabar [data-conectar]');
        if (!(await page.isVisible('#grabar [data-aviso="sin-firmware"] a[data-guia]'))) malas.push(`${nodo} ${placa}: no avisa que no se graba desde acá`);
        continue;
      }
      const url = await page.getAttribute('#grabar esp-web-install-button', 'manifest');
      if (url !== `firmware/${nodo}-${placa}.json`) { malas.push(`${nodo} ${placa}: manifest ${url}`); continue; }
      if (sinFirmware) continue;
      // El binario de fábrica va entero en 0x0: el bootloader (imagen 0xE9) está en 0x1000 en el ESP32 y en 0 en el C3 y el S3.
      const r = await page.evaluate(async (u) => {
        const m = await (await fetch(u)).json(), b = m.builds[0], p = b.parts[0];
        const bin = new Uint8Array(await (await fetch(new URL(p.path, new URL(u, location.href)))).arrayBuffer());
        return { m, chip: b.chipFamily, offset: p.offset, kb: bin.length >> 10, magia: bin[b.chipFamily === 'ESP32' ? 0x1000 : 0] };
      }, url);
      const chip = placa === 'c3' ? 'ESP32-C3' : placa.startsWith('s3') ? 'ESP32-S3' : 'ESP32';
      if (r.chip !== chip || r.offset !== 0 || r.magia !== 0xe9 || r.kb < 500 || !/^Canopilot /.test(r.m.name) || !r.m.version) {
        malas.push(`${nodo} ${placa}: ${JSON.stringify({ ...r, m: undefined, name: r.m.name, version: r.m.version })}`);
      }
    }
    await page.click('#grabar button[value=cerrar]');
  }
  // Sin binario todavía (la Cámara): Conectar avisa y lleva a la guía.
  await page.click('[data-grabar="camara"]');
  await page.click('#grabar [data-conectar]');
  cierto(await page.isVisible('#grabar [data-aviso="sin-firmware"]'), 'la Cámara no avisa que todavía no se graba desde acá');
  await page.click('#grabar button[value=cerrar]');
  // Con Web Serial el grabador se define y muestra Conectar.
  await page.click('[data-grabar="clima"]');
  cierto(await page.evaluate(() => 'serial' in navigator), 'este Chromium no trae Web Serial');
  await page.waitForFunction(() => customElements.get('esp-web-install-button'), null, { timeout: 20000 })
    .catch(() => { throw new Error('ESP Web Tools no cargó de ewt/'); });
  cierto(await page.isVisible('#grabar esp-web-install-button [slot=activate]'), 'el Conectar del grabador no se ve');
  await cerrar();
  // Sin Web Serial (el celular): ningún Conectar, el aviso de Chrome, Edge o Firefox y el link a la guía.
  const cel = await abrir('', { width: 390, height: 844 }, { isMobile: true, hasTouch: true });
  await cel.page.evaluate(() => delete Navigator.prototype.serial);
  await cel.page.click('[data-grabar="clima"]');
  const sin = await cel.page.evaluate(() => ({
    aviso: !document.querySelector('#grabar [data-aviso="sin-navegador"]').hidden,
    guia: document.querySelector('#grabar [data-aviso="sin-navegador"] a[data-guia]')?.getAttribute('href'),
    conectar: [...document.querySelectorAll('#grabar [data-conectar], #grabar esp-web-install-button')].some((e) => !e.hidden),
  }));
  await cel.cerrar();
  if (!sin.aviso || sin.guia !== 'nodos/clima.html#grabar' || sin.conectar) malas.push(`sin Web Serial: ${JSON.stringify(sin)}`);
  errores.push(...cel.errores);
  cierto(!malas.length, malas.join('\n         '));
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
});

// La Waveshare 8DI-8RO va por cable o por WiFi: Grabar le pide la antena y el cable de red desenchufado, y la WiFi se pide
// como en las otras placas, con su red de rescate. Lo de la antena y el cable sólo se ve con ella (data-solo="s3w").
await prueba('portada: Grabar en la 8DI-8RO pide la antena, el cable desenchufado y la WiFi', async () => {
  const { page, errores, cerrar } = await abrir('');
  await page.click('[data-grabar="potencia"]');
  const malas = [];
  for (const placa of ['s3w', '38']) {
    await page.check(`#grabar input[value="${placa}"]`);
    const pasos = await page.$eval('#grabar ol', (ol) => ol.innerText);
    if (!/Connect to Wi-Fi/.test(pasos)) malas.push(`${placa}: no pide la WiFi`);
    if (!(await page.isVisible('#grabar [data-rescate]'))) malas.push(`${placa}: no explica la red de rescate`);
    const dice = /antena/.test(pasos) && /cable de red/.test(pasos);
    if (dice !== (placa === 's3w')) malas.push(`${placa}: ${dice ? 'habla' : 'no habla'} de la antena y el cable de red`);
    if (/No usa WiFi/.test(pasos)) malas.push(`${placa}: dice que no usa WiFi`);
  }
  await cerrar();
  cierto(!malas.length, malas.join('\n         '));
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
});

// «¿Qué querés lograr?»: sitio/objetivos.json es la fuente; la sección 2 de cada recorrido («Qué
// necesitás») tiene que decir lo mismo. Cada pieza del objetivo aparece con su clave (lo necesario en las tablas, lo
// opcional en «Opcional», lo que quizás ya tenés en esa línea), y cada entrada de que-comprar que enlaza la sección es
// de una pieza del objetivo. En castellano y en inglés.
function piezasDe(o) {
  const nec = new Set(OBJ.comunes.necesario), opc = new Set();
  for (const n of o.nodos) for (const id of OBJ.nodos[n].necesario) nec.add(id);
  for (const p of Object.values(o.piezas)) {
    for (const id of p.necesario ?? []) nec.add(id);
    for (const id of p.opcional ?? []) opc.add(id);
  }
  for (const id of nec) opc.delete(id);
  return { nec, opc, ya: new Set(o.ya ?? []) };
}
await prueba('objetivos: el «Qué necesitás» de cada recorrido coincide con sitio/objetivos.json', async () => {
  const malas = [], sinObjetivo = OBJ.sin_objetivo ?? [];
  for (const r of sinObjetivo) {
    if (!existsSync(join(repoRaiz, r))) malas.push(`sin_objetivo: ${r} no existe`);
    if (OBJ.objetivos.some((o) => o.recorrido === r)) malas.push(`sin_objetivo: ${r} ya lo sigue un objetivo`);
  }
  for (const f of readdirSync(join(repoRaiz, 'guias')).filter((f) => /^recorrido-.*\.md$/.test(f) && !f.endsWith('.en.md'))) {
    if (sinObjetivo.includes(`guias/${f}`)) continue;
    if (!OBJ.objetivos.some((o) => o.recorrido === `guias/${f}`)) malas.push(`${f}: ningún objetivo lo sigue`);
  }
  for (const o of OBJ.objetivos.filter((x) => /\/recorrido-/.test(x.recorrido))) {
    const { nec, opc, ya } = piezasDe(o);
    for (const [i, ruta, rotOpc, rotYa] of [[0, o.recorrido, '**Opcional:**', '**Quizás ya tenés:**'],
      [1, o.recorrido.replace(/\.md$/, '.en.md'), '**Optional:**', '**You may already have:**']]) {
      const s2 = readFileSync(join(repoRaiz, ruta), 'utf8').split(/^## 2\. .*$/m)[1]?.split(/^## 3\. /m)[0];
      if (!s2) { malas.push(`${ruta}: no tiene sección 2`); continue; }
      const parrafo = (rot) => { const k = s2.indexOf(rot); return k < 0 ? '' : s2.slice(k).split(/\n\s*\n/)[0]; };
      const opcional = parrafo(rotOpc), yaTexto = parrafo(rotYa), tablas = s2.replace(opcional, '').replace(yaTexto, '');
      const claves = (id) => [OBJ.piezas[id].clave[i]].flat();
      const tiene = (t, id) => claves(id).every((c) => t.toLowerCase().includes(c.toLowerCase()));
      for (const id of nec) if (!tiene(tablas, id)) malas.push(`${ruta}: lo necesario no nombra «${claves(id).join('» y «')}» (${id})`);
      for (const id of opc) if (!tiene(opcional, id)) malas.push(`${ruta}: «Opcional» no nombra «${claves(id).join('» y «')}» (${id})`);
      for (const id of ya) if (!tiene(yaTexto, id)) malas.push(`${ruta}: «Quizás ya tenés» no nombra «${claves(id).join('» y «')}» (${id})`);
      const deLasPiezas = new Set([...nec, ...opc].map((id) => i ? OBJ.anclas_en[OBJ.piezas[id].comprar] : OBJ.piezas[id].comprar));
      for (const [, a] of s2.matchAll(/que-comprar(?:\.en)?\.md#([^)\s]+)\)/g)) {
        if (!deLasPiezas.has(decodeURIComponent(a))) malas.push(`${ruta}: enlaza a que-comprar#${a}, que no es de ninguna pieza de «${o.id}»`);
      }
    }
  }
  cierto(!malas.length, malas.join('\n         '));
});
await prueba('objetivos: cada pieza va a una entrada de que-comprar que existe, en castellano y en inglés', async () => {
  const es = anclas(readFileSync(join(repoRaiz, 'guias', 'que-comprar.md'), 'utf8'));
  const en = anclas(readFileSync(join(repoRaiz, 'guias', 'que-comprar.en.md'), 'utf8'));
  const malas = Object.entries(OBJ.piezas).filter(([, p]) => !es.includes(p.comprar) || !en.includes(OBJ.anclas_en[p.comprar]))
    .map(([id, p]) => `${id}: #${p.comprar} / #${OBJ.anclas_en[p.comprar]}`);
  cierto(!malas.length, 'sin entrada en que-comprar: ' + malas.join(', '));
});
// En la portada, en 390 px: las 127 combinaciones de casillas. Nodos, piezas de cada nodo y recorridos, sin repetir; los
// nodos, los que piden los objetivos tildados; el electricista de lo que lleva 220 V, tildado y sin poder destildarse;
// la alarma de CO₂, recomendada, en «Opcional»: sin tildar y destildable. Después, todo tildado y en los dos idiomas:
// cada enlace del plan va a una página y un ancla que existen, y en inglés no queda castellano a la vista.
await prueba('portada: «¿Qué querés lograr?» da, para cada combinación, una lista sin repetidos, con el electricista fijo y la alarma opcional', async () => {
  const { page, errores, cerrar } = await abrir('', { width: 390, height: 844 });
  const malas = await page.evaluate(() => {
    const casillas = [...document.querySelectorAll('#objetivos input')], malas = [], D = DATOS.objetivos;
    const rep = (xs) => xs.filter((x, i) => xs.indexOf(x) !== i);
    for (let m = 1; m < 1 << casillas.length; m++) {
      casillas.forEach((c, i) => { c.checked = !!(m & (1 << i)); });
      casillas[0].dispatchEvent(new Event('change', { bubbles: true }));
      const ids = casillas.filter((c) => c.checked).map((c) => c.value), que = ids.join('+');
      const nodos = [...document.querySelectorAll('#plan .nodo-plan')].map((a) => a.dataset.nodo).filter((n) => n !== '_');
      const piden = [...new Set(D.objetivos.filter((o) => ids.includes(o.id)).flatMap((o) => o.nodos))];
      if (rep(nodos).length || nodos.slice().sort().join() !== piden.sort().join()) malas.push(`${que}: nodos ${nodos}`);
      for (const a of document.querySelectorAll('#plan .nodo-plan')) {
        const ps = [...a.querySelectorAll('input[data-pieza]')].map((i) => i.dataset.pieza);
        if (rep(ps).length) malas.push(`${que}: ${a.dataset.nodo} repite ${rep(ps)}`);
        const elec = a.querySelector('[data-fija=electricista]');
        if (!!D.nodos[a.dataset.nodo]?.v220 !== !!elec || (elec && !(elec.checked && elec.disabled))) malas.push(`${que}: ${a.dataset.nodo}, el electricista`);
      }
      const recorridos = [...document.querySelectorAll('#plan ol.orden a')].map((a) => a.dataset.sitio);
      if (rep(recorridos).length || recorridos.length !== ids.length) malas.push(`${que}: recorridos ${recorridos}`);
      const alarma = [...document.querySelectorAll('#plan input[data-pieza=alarma]')];
      if (ids.includes('co2') !== (alarma.length === 1) || alarma.some((i) => i.checked || i.disabled)) malas.push(`${que}: la alarma de CO₂ no es opcional`);
      if (!document.querySelector('#plan [data-copiar-lista]')) malas.push(`${que}: sin «Copiar la lista de compras»`);
      // Con CO₂, el Clima del resumen suma el SCD41: el rango del nodo solo no lo cubre.
      const clima = [...document.querySelectorAll('#resumen li')].find((li) => /^Clima/.test(li.firstElementChild.textContent));
      const extra = ids.includes('co2') ? D.costos.piezas.scd41 : 0;
      const esperado = '~US$ ' + [...new Set(D.costos.nodos.clima.map((x) => Math.ceil((x + extra) / 5) * 5))].join('–');
      if (clima && clima.querySelector('.v').textContent !== esperado) malas.push(`${que}: el Clima cuesta ${clima.querySelector('.v').textContent}, no ${esperado}`);
      if (document.documentElement.scrollWidth > innerWidth) malas.push(`${que}: scroll horizontal en 390 px`);
    }
    return malas;
  });
  const enlaces = [];
  for (const idioma of ['es', 'en']) {
    if (idioma === 'en') await page.click('#cp-idioma');
    enlaces.push(...(await page.evaluate(() => [...document.querySelectorAll('#plan a[href]')].map((a) => a.href))));
    if (idioma === 'en') {
      const castellano = await page.evaluate(() => [...document.querySelectorAll('#plan [lang=es]')].some((e) => e.offsetParent !== null));
      if (castellano) malas.push('en inglés se ve castellano en el plan');
    }
  }
  await cerrar();
  for (const u of new Set(enlaces)) {
    const url = new URL(u), archivo = join(raiz, decodeURIComponent(url.pathname));
    if (!existsSync(archivo)) { malas.push(`el plan enlaza a ${url.pathname}, que no existe`); continue; }
    const ancla = decodeURIComponent(url.hash.slice(1));
    if (ancla && !readFileSync(archivo, 'utf8').includes(`id="${ancla}"`)) malas.push(`el plan enlaza a ${url.pathname}#${ancla}, que no existe`);
  }
  cierto(!malas.length, [...new Set(malas)].slice(0, 20).join('\n         '));
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
});
// Grabar desde el plan: los nodos del plan quedan elegidos para pasar de uno al otro; la placa se pregunta sólo donde hay
// dos (Potencia y master), con la recomendada marcada; la PC se instala. Al cerrarse el grabador, el diálogo vuelve con
// «va a aparecer en tu master, en Equipos» y el siguiente nodo.
await prueba('portada: Grabalo desde el plan deja los nodos elegidos y al terminar dice que aparece en Equipos', async () => {
  const { page, errores, cerrar } = await abrir('');
  const r = await page.evaluate(async () => {
    for (const v of ['humedad', 'co2']) document.querySelector(`#objetivos input[value=${v}]`).checked = true;
    document.querySelector('#objetivos').dispatchEvent(new Event('change'));
    const dlg = document.querySelector('#grabar'), visibles = (s) => [...dlg.querySelectorAll(s)].filter((e) => e.checkVisibility());
    document.querySelector('#plan [data-grabalo=potencia]').click();
    const potencia = { lista: visibles('[data-lista] button').map((b) => b.dataset.ir), actual: dlg.querySelector('[aria-current]')?.dataset.ir,
      placas: visibles('input[name=placa]').map((i) => i.value), marcada: dlg.querySelector('input[name=placa]:checked').value,
      rec: visibles('.rec').length };
    dlg.querySelector('[data-ir=master]').click();
    const master = { placas: visibles('input[name=placa]').map((i) => i.value), marcada: dlg.querySelector('input[name=placa]:checked').value,
      pc: visibles('[data-aviso=pc] a[data-guia]').length, pasos: visibles('[data-flasheo]').length };
    dlg.querySelector('[data-ir=clima]').click();
    const clima = { placas: visibles('input[name=placa]').map((i) => i.value), otra: !!dlg.querySelector('details.otra:not([open]) input[value=c3]') };
    const e = document.createElement('ewt-prueba-dialogo');
    document.body.append(e);
    await new Promise((ok) => setTimeout(ok, 50));
    const cerrado = !dlg.open;
    e.remove();
    await new Promise((ok) => setTimeout(ok, 50));
    const despues = { abierto: dlg.open, texto: visibles('[data-despues]').map((d) => d.innerText).join(''),
      siguiente: visibles('[data-siguiente]').map((b) => b.innerText).join('') };
    return { potencia, master, clima, cerrado, despues };
  });
  await cerrar();
  const malas = [];
  if (r.potencia.lista.join() !== 'master,clima,potencia' || r.potencia.actual !== 'potencia') malas.push(`la lista del plan: ${JSON.stringify(r.potencia)}`);
  if (r.potencia.placas.join() !== 's3w,38,s3w6' || r.potencia.marcada !== 's3w' || r.potencia.rec !== 1) malas.push(`la placa de la Potencia: ${JSON.stringify(r.potencia)}`);
  if (r.master.placas.join() !== 'pc,pi,s3' || r.master.marcada !== 'pc' || !r.master.pc || r.master.pasos) malas.push(`el master: ${JSON.stringify(r.master)}`);
  if (r.clima.placas.join() !== '38' || !r.clima.otra) malas.push(`el Clima pregunta la placa: ${JSON.stringify(r.clima)}`);
  if (!r.cerrado || !r.despues.abierto || !/master, en Equipos/.test(r.despues.texto) || !/Potencia/.test(r.despues.siguiente)) malas.push(`al terminar: ${JSON.stringify(r)}`);
  cierto(!malas.length, malas.join('\n         '));
  cierto(!errores.length, 'errores en consola: ' + errores.join(' | '));
});

const PANTALLAS = ['estado', 'control/ambiente', 'control/reglas', 'control/atajos', 'control/tareas', 'graficos', 'riego', 'camara',
  'fases', 'dispositivos', 'ajustes'];
await prueba('portada: en un celular táctil, deslizar sobre la muestra mueve la página hasta que la tocás', async () => {
  const { page, cerrar } = await abrir('', { width: 390, height: 844 }, { hasTouch: true, isMobile: true, reducedMotion: 'reduce' });
  const activa = () => page.evaluate(() => document.querySelector('#muestra .lado').classList.contains('activa'));
  const esperar = (quiero, m) => page.waitForFunction((q) => document.querySelector('#muestra .lado').classList.contains('activa') === q,
    quiero, { timeout: 3000 }).catch(() => { throw new Error(m); });
  const cdp = await page.context().newCDPSession(page);
  const deslizar = async (y, dy) => {
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x: 195, y }] });
    for (let i = 1; i <= 20; i++) {
      await cdp.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: 195, y: y + dy * i / 20 }] });
      await page.waitForTimeout(16);
    }
    // el dedo se frena antes de levantarse: sin inercia, porque un toque durante la inercia sólo la frena, no hace clic
    await page.waitForTimeout(300);
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: 195, y: y + dy }] });
    await page.waitForTimeout(100);
    await cdp.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    await page.waitForTimeout(1500);
  };
  const medir = () => page.evaluate(() => {
    const f = document.querySelector('#master');
    return { pagina: scrollY, master: [...f.contentDocument.querySelectorAll('*')].reduce((a, e) => a + e.scrollTop, 0),
      medio: f.getBoundingClientRect().top + f.getBoundingClientRect().height / 2 };
  });
  await page.waitForTimeout(2500);
  await page.evaluate(() => scrollTo(0, scrollY + document.querySelector('#master').getBoundingClientRect().top - 80));
  await page.waitForTimeout(600);
  const a = await medir();
  await deslizar(a.medio, -300);
  const b = await medir();
  cierto(b.pagina - a.pagina > 100 && b.master === a.master, `sin tocarla, la muestra se queda con el dedo: página +${b.pagina - a.pagina}, master +${b.master - a.master}`);
  await page.tap('#activar-muestra');
  await esperar(true, 'tocarla no la activa');
  await page.waitForTimeout(800);  // al activarla la página se acomoda; sin esperar, el dedo cae donde estaba antes
  const c = await medir();
  await deslizar(c.medio, -300);
  const d = await medir();
  cierto(d.master > c.master && Math.abs(d.pagina - c.pagina) < 5, `tocada, la muestra no scrollea: página +${d.pagina - c.pagina}, master +${d.master - c.master}`);
  await page.tap('#soltar-muestra');
  await esperar(false, '«Listo» no suelta la muestra');
  cierto(!(await activa()), '«Listo» no suelta la muestra');
  await cerrar();
});
await prueba('master falso: cada pantalla carga sin errores ni datos sueltos', async () => {
  const malas = [];
  for (const p of PANTALLAS) {
    const { page, errores, cerrar } = await abrir('master.html#' + p, { width: 390, height: 844 });
    await page.waitForFunction(() => document.querySelector('#app')?.children.length > 0, null, { timeout: 15000 });
    await page.waitForTimeout(p === 'graficos' ? 3000 : 1800);
    const texto = await page.evaluate(() => document.querySelector('#app').innerText);
    const sueltos = texto.match(/\b(null|undefined|NaN)\b/g);
    if (errores.length || sueltos) malas.push(`${p}: ${[...errores, ...(sueltos || [])].join(' | ')}`);
    await cerrar();
  }
  cierto(!malas.length, malas.join('\n         '));
});

await prueba('master falso: Estado muestra las luces y el deshumidificador arriba, y «Estoy en la sala» con la mano', async () => {
  const { page, cerrar } = await abrir('master.html#estado', { width: 390, height: 844 });
  await page.waitForFunction(() => document.querySelector('.atajo-glifo'), null, { timeout: 15000 });
  await page.waitForTimeout(1500);
  const r = await page.evaluate(() => ({
    salidas: [...document.querySelectorAll('#app section, #app .card, #app article')].find((x) => /^\s*Equipos/.test(x.innerText))?.innerText.replace(/\s+/g, ' '),
    mano: [...document.querySelectorAll('.atajo-glifo')].some((g) => g.dataset.icono === 'mano' && /Estoy en la sala/.test(g.parentElement.innerText)),
  }));
  await cerrar();
  cierto(/^Equipos Luz .* Deshumidificador .* Ver 2 más/.test(r.salidas || ''), 'Equipos: ' + r.salidas);
  cierto(r.mano, '«Estoy en la sala» sin la mano');
});

// Las pruebas de causa y efecto adelantan la sala en la página del master, con su motor (window.cpMuestra).
// La sala sigue la hora del día (afuera hace más calor a la tarde): la página arranca hoy a las 14 h, así el
// resultado no depende de a qué hora corre la prueba. Argentina no tiene horario de verano.
const hoyAca = new Date().toLocaleDateString('en-CA', { timeZone: ACA.timezoneId });
const { page: m, errores: errM, cerrar: cerrarM } = await abrir('master.html#estado', undefined, {}, new Date(hoyAca + 'T14:00:00-03:00'));
await m.waitForFunction(() => window.cpMuestra?.cuarto.segundos.length > 0);
const cuarto = (fn, arg) => m.evaluate(fn, arg);

await prueba('sala: con la humedad alta prende el deshumidificador y la humedad baja', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto;
    c.auto('potencia/deshumidificador');
    c.verdad.rh = 70;
    c.hasta(c.t + 15e3);
    const prendio = c.salidas.get('potencia/deshumidificador').on, desde = c.lecturas['clima/rh'];
    c.hasta(c.t + 40e3);
    return { prendio, desde, hasta: c.lecturas['clima/rh'] };
  });
  cierto(r.prendio, 'el deshumidificador no prendió con 70 % de humedad');
  cierto(r.hasta < r.desde - 1.5, `la humedad no bajó con el deshumidificador: ${r.desde.toFixed(1)} -> ${r.hasta.toFixed(1)}`);
});

await prueba('master.html suelto: el panel Simulador sube la humedad y el ambiente pide (recorrido de humedad)', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto, panel = document.getElementById('simulador');
    if (!panel) return { panel: false };
    const hr = () => c.controles.find((k) => k.id === 'hr');
    // La prueba anterior deja el deshumidificador prendido: bajar del corte. La humedad sale de la VPD de la fase
    // (65,2 % de día y 63,7 de noche, ± 2,5): 60 queda abajo de los dos cortes y 70, arriba de los dos arranques.
    c.verdad.rh = 60;
    c.hasta(c.t + 10e3);
    const antes = { rh: c.verdad.rh, why: hr().why };
    for (let i = 0; i < 2; i++) panel.querySelector('[data-simular="rh+"]').click();
    const subio = c.verdad.rh - antes.rh;
    c.hasta(c.t + 10e3);
    return { panel: true, botones: panel.querySelectorAll('button').length, antes: antes.why, subio, despues: hr().why };
  });
  cierto(r.panel && r.botones === 5, 'master.html suelto no tiene el panel Simulador con su título y sus 4 botones');
  cierto(r.antes !== 'demand', `con 60 % de humedad el ambiente ya pedía: ${r.antes}`);
  cierto(Math.abs(r.subio - 10) < 1e-6, `HR +5 % dos veces no subió 10 puntos: ${r.subio}`);
  cierto(r.despues === 'demand', `con 70 % el ambiente de humedad no pide el deshumidificador: ${r.despues}`);
});

await prueba('sala: con el CO₂ bajo y luces, el master abre un pulso y el CO₂ sube', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto;
    c.finAtajo();
    c.verdad.co2 = 900; c.nube = 0;
    const t0 = c.t;
    c.hasta(c.t + 120e3);
    const tramo = c.segundos.filter((x) => x.t >= t0);
    const i = tramo.findIndex((x) => x.co2v);
    return { luz: c.luz().on, pulso: i >= 0, minimo: Math.min(...tramo.map((x) => x.co2)), despues: tramo.at(-1).co2 };
  });
  cierto(r.luz, 'la muestra no está de día');
  cierto(r.pulso, 'no abrió la válvula con el CO₂ en 900 ppm');
  cierto(r.despues > r.minimo + 60, `el CO₂ no subió después del pulso: mínimo ${Math.round(r.minimo)}, después ${Math.round(r.despues)}`);
});

await prueba('sala: la Potencia no abre la válvula más de 120 s por hora aunque el master la pida', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto;
    c.finAtajo();
    const t0 = c.t, abiertos = [];
    for (let q = 0; q < 8; q++) {
      const desde = c.t;
      for (let i = 0; i < 90; i++) { c.verdad.co2 = 700; c.hasta(c.t + 10e3); }  // una fuga: el CO₂ no sube y el master pide sin parar
      const tramo = c.segundos.filter((x) => x.t > desde);
      abiertos.push(tramo.filter((x) => x.co2v).length * 900 / tramo.length);
    }
    return { abiertos, hora: Math.max(...abiertos.slice(3).map((_, i) => abiertos.slice(i, i + 4).reduce((a, b) => a + b, 0))), dia: c.luz().on && t0 > 0 };
  });
  cierto(r.dia, 'la muestra no está de día');
  cierto(r.abiertos[0] > 30, `con el CO₂ bajo casi no abrió la válvula: ${r.abiertos.map(Math.round)}`);
  cierto(r.hora <= 121, `abrió ${Math.round(r.hora)} s en una hora (tope 120): ${r.abiertos.map(Math.round)}`);
});

await prueba('sala: el atajo «Estoy en la sala» (POST /shortcut) corta el CO₂', async () => {
  const r = await m.evaluate(async () => {
    const c = window.cpMuestra.cuarto;
    const res = await fetch('/cp/api/shortcut', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ id: 'presencia' }) });
    c.verdad.co2 = 850;
    const t0 = c.t;
    c.hasta(c.t + 90e3);
    const abrio = c.segundos.some((x) => x.t >= t0 && x.co2v);
    const st = await (await fetch('/cp/api/state')).json();
    const salida = st.outputs.find((o) => o.key === 'potencia/co2');
    c.finAtajo();
    return { ok: res.ok, abrio, activo: st.shortcut.active, dueno: salida.owner };
  });
  cierto(r.ok, 'POST /shortcut no contestó ok');
  cierto(!r.abrio, 'la válvula se abrió con el atajo activo');
  cierto(r.activo && r.dueno === 'atajo', `el estado no muestra el atajo: activo ${r.activo}, dueño ${r.dueno}`);
});

await prueba('sala: con la puerta abierta el CO₂ cae hacia el de afuera', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto;
    c.verdad.co2 = 1250; c.nube = 0;
    c.hasta(c.t + 6e3);
    const antes = c.lecturas['clima/co2'];
    const t0 = c.t, abrio = (d, h) => c.segundos.some((x) => x.t > d && x.t <= h && x.co2v);
    c.puerta(60);
    c.manual('potencia/co2', true, 1);  // ni a mano
    c.hasta(t0 + 60e3);
    const despues = c.lecturas['clima/co2'];
    c.auto('potencia/co2');
    c.hasta(t0 + 180e3);
    return { antes, despues, abierta: abrio(t0, t0 + 59e3), cerrada: abrio(t0 + 60e3, t0 + 180e3) };
  });
  cierto(!r.abierta, 'dio CO₂ con la puerta abierta');
  cierto(r.cerrada, 'al cerrar la puerta no volvió a dosificar');
  cierto(r.despues < r.antes - 150, `el CO₂ no cayó con la puerta abierta: ${Math.round(r.antes)} -> ${Math.round(r.despues)}`);
});

await prueba('sala: con calor afuera el master le baja la consigna al aire, y se la vuelve a subir cuando pasa', async () => {
  const r = await cuarto(() => {
    const c = window.cpMuestra.cuarto, t0 = c.t;
    c.calor(5, 15);
    c.hasta(c.t + 40 * 60e3);
    const aire = c.avisos.filter((a) => a.tipo === 'aire' && a.t >= t0);
    return { aire: aire.map((a) => [Math.round((a.t - t0) / 60e3), a.de, a.a, +a.canopy.toFixed(1)]), calor: c.avisos.some((a) => a.tipo === 'calor' && a.t >= t0) };
  });
  const baja = r.aire.findIndex((a) => a[0] <= 15 && a[2] < a[1]);
  cierto(r.calor, 'la sala no avisó el calor');
  cierto(baja >= 0, 'con calor afuera la consigna no bajó en 15 min: ' + JSON.stringify(r.aire));
  cierto(r.aire.slice(baja).some((a) => a[0] > 15 && a[2] > a[1]), 'pasado el calor la consigna no volvió a subir: ' + JSON.stringify(r.aire));
});

await prueba('master falso: el historial trae series con estadísticas y eventos de las salidas', async () => {
  const r = await m.evaluate(async () => {
    const q = new URLSearchParams({ keys: 'clima/temp,clima/rh,clima/vpd,clima/co2', hours: '24', observed: '1', stats: '1' });
    const h = await (await fetch('/cp/api/history?' + q)).json();
    return { bucket: h.bucket_s, series: Object.fromEntries(Object.entries(h.series).map(([k, v]) => [k, v.length])),
      campos: h.series['clima/rh'][0]?.length, deshumidificador: h.events.filter((e) => e[1] === 'potencia/deshumidificador').length, stats: !!h.selection_stats };
  });
  cierto(r.bucket === 240, `balde de 24 h distinto de 240 s: ${r.bucket}`);
  cierto(Object.values(r.series).every((n) => n > 300), 'series cortas: ' + JSON.stringify(r.series));
  cierto(r.campos === 9 && r.stats, 'las series no traen las estadísticas del master');
  cierto(r.deshumidificador > 20, `pocos eventos del deshumidificador en 24 h: ${r.deshumidificador}`);
});
await prueba('master.html en inglés: con cp-web:idioma en "en", lang="en" y la barra, el título y el panel en inglés', async () => {
  const ctx = await browser.newContext({ ...ACA, viewport: { width: 390, height: 844 } });
  await ctx.addInitScript(() => { try { localStorage.setItem('cp-web:idioma', JSON.stringify('en')); } catch (e) { /* sin almacenamiento */ } });
  const page = vigilar(await ctx.newPage()), errores = [];
  page.on('pageerror', (e) => errores.push(e.message));
  page.on('console', (m) => { if (m.type() === 'error') errores.push(m.text()); });
  await page.goto(base + 'master.html#estado');
  await page.waitForFunction(() => document.querySelector('#atajos a') && document.getElementById('simulador'), null, { timeout: 15000 });
  await page.waitForTimeout(1500);
  const r = await page.evaluate(() => ({ lang: document.documentElement.lang, barra: document.getElementById('atajos').innerText,
    seccion: document.getElementById('seccion').textContent, panel: document.getElementById('simulador').textContent,
    nav: document.getElementById('nav').getAttribute('aria-label') }));
  await ctx.close();
  cierto(r.lang === 'en', `lang: ${r.lang}`);
  cierto(/Status/.test(r.barra) && /Charts/.test(r.barra) && !/Estado|Gráficos/.test(r.barra), `la barra no está en inglés: ${r.barra}`);
  cierto(r.seccion === 'Status', `el título de la pantalla no está en inglés: ${r.seccion}`);
  cierto(/Simulator/.test(r.panel) && /RH/.test(r.panel), `el panel no está en inglés: ${r.panel}`);
  cierto(r.nav === 'All screens', `el aria-label del menú no está en inglés: ${r.nav}`);
  cierto(!errores.length, 'errores en inglés: ' + errores.join(' | '));
});

await prueba('sitio: ninguna página pide nada fuera de su origen', async () => {
  cierto(!afuera.size, [...afuera].join(' | '));
});

await prueba('master falso: sin errores en consola durante las pruebas', async () => {
  cierto(!errM.length, errM.join(' | '));
});
await cerrarM();
await browser.close();
servidor.close();
console.log(`sitio: ${total - fallas}/${total} ok`);
process.exit(fallas ? 1 : 0);
