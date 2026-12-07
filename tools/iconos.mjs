// Genera los PNG de la PWA (web/icono-180, -192, -512 y icono-fuente) desde web/icono.svg, con el Chromium de Playwright.
// Uso: node tools/iconos.mjs   y después node tools/embed_web.mjs, que los embebe en el master.
// A sangre: el fondo llena el cuadrado (iOS y Android le ponen su propia máscara) y la marca queda dentro del 80 % central,
// la zona segura de un ícono enmascarable.
import { chromium } from 'playwright';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const svg = readFileSync(join(root, 'web', 'icono.svg'), 'utf8').replace('<svg ', '<svg width="100%" height="100%" ');
const browser = await chromium.launch();
const page = await browser.newPage({ deviceScaleFactor: 1 });
for (const n of [180, 192, 512, 1024]) {
  const m = Math.round(n * 0.86);
  await page.setViewportSize({ width: n, height: n });
  await page.setContent(`<body style="margin:0"><div style="width:${n}px;height:${n}px;background:#0B7A56;display:grid;place-items:center">` +
    `<div style="width:${m}px;height:${m}px">${svg}</div></div></body>`);
  const salida = join('web', n === 1024 ? 'icono-fuente.png' : `icono-${n}.png`);
  await page.locator('body > div').screenshot({ path: join(root, salida) });
  console.log('ok ' + salida.replace(/\\/g, '/'));
}
await browser.close();
