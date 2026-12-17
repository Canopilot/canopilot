// SVG → PNG con el Chromium headless de Playwright, y por consola los textos que se pisan, se salen del lienzo o
// caen sobre la caja de la leyenda.
// node tools/diagramas/render.mjs <svg o carpeta…> [--out <carpeta>] [--escala 1.5]
// Sin --out, los PNG van a %TEMP%\canopilot-diagramas (afuera del repo). Imprime la ruta absoluta de cada PNG.
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';
import { mkdirSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { basename, join, resolve } from 'node:path';
import { tmpdir } from 'node:os';

// Playwright como en test/web/navegador-playwright.mjs: el de test/web si está instalado; si no, el global.
async function cargarPlaywright() {
  try { return createRequire(new URL('../../test/web/package.json', import.meta.url))('playwright'); } catch { /* global */ }
  const raiz = execFileSync('npm', ['root', '-g'], { encoding: 'utf8', shell: process.platform === 'win32' }).trim();
  return createRequire(raiz + '/')('playwright');
}
const { chromium } = await cargarPlaywright();

const args = process.argv.slice(2);
const opcion = (k, def) => { const i = args.indexOf(k); return i < 0 ? def : args.splice(i, 2)[1]; };
const out = resolve(opcion('--out', join(tmpdir(), 'canopilot-diagramas')));
const escala = Number(opcion('--escala', '1'));
const svgs = args.flatMap((a) => (statSync(a).isDirectory()
  ? readdirSync(a).filter((f) => f.endsWith('.svg')).map((f) => join(a, f)) : [a]));
if (!svgs.length) { console.error('uso: node render.mjs <svg o carpeta…> [--out <carpeta>] [--escala 1.5]'); process.exit(2); }
mkdirSync(out, { recursive: true });

const b = await chromium.launch();
const pag = await b.newPage({ deviceScaleFactor: escala });
let problemas = 0;
for (const f of svgs) {
  await pag.setContent(`<body style="margin:0;background:#fff">${readFileSync(f, 'utf8')}</body>`);
  const png = join(out, basename(f).replace(/\.svg$/, '.png'));
  await pag.locator('svg').first().screenshot({ path: png });
  // Cajas de texto en coordenadas del lienzo (con los giros aplicados); se tolera 1 px de roce.
  const r = await pag.evaluate(() => {
    const svg = document.querySelector('svg'), o = svg.getBoundingClientRect();
    const ts = [...svg.querySelectorAll('text')].map((t) => {
      const c = t.getBoundingClientRect();
      return { s: t.textContent.trim().slice(0, 36), x0: c.left - o.left, y0: c.top - o.top, x1: c.right - o.left, y1: c.bottom - o.top };
    }).filter((t) => t.x1 > t.x0);
    const sol = [];
    for (let i = 0; i < ts.length; i++) for (let j = i + 1; j < ts.length; j++) {
      const a = ts[i], c = ts[j];
      if (Math.min(a.x1, c.x1) - Math.max(a.x0, c.x0) > 1 && Math.min(a.y1, c.y1) - Math.max(a.y0, c.y0) > 1) sol.push(`«${a.s}» × «${c.s}»`);
    }
    const fuera = ts.filter((t) => t.x0 < -1 || t.y0 < -1 || t.x1 > o.width + 1 || t.y1 > o.height + 1).map((t) => `«${t.s}»`);
    // La caja de la leyenda tapa lo que tiene abajo: ningún texto de afuera la toca.
    for (const g of svg.querySelectorAll('g.leyenda')) {
      const c = g.getBoundingClientRect();
      for (const t of svg.querySelectorAll('text')) {
        if (g.contains(t)) continue;
        const k = t.getBoundingClientRect();
        if (Math.min(k.right, c.right) - Math.max(k.left, c.left) > 1 && Math.min(k.bottom, c.bottom) - Math.max(k.top, c.top) > 1)
          sol.push(`«${t.textContent.trim().slice(0, 36)}» × leyenda`);
      }
    }
    return { sol, fuera };
  });
  console.log(png);
  if (r.sol.length) console.log(`  se pisan: ${r.sol.join(' · ')}`);
  if (r.fuera.length) console.log(`  se salen: ${r.fuera.join(' · ')}`);
  problemas += r.sol.length + r.fuera.length;
}
await b.close();
if (problemas) process.exitCode = 1;
