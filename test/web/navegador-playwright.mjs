// Navegador de los tests de la web: Playwright con Chromium headless.
// Sólo lo que usa run.mjs: conNavegador, dormir y nav.{renderizar, evaluar, cdp.on, politica}.
// Nunca usa el Chrome del usuario: lanza el navegador headless que trae Playwright.
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';

// Primero el módulo resoluble desde aquí; si no, el instalado global (npm root -g). En Windows npm es un .cmd:
// sin shell, execFileSync no lo encuentra (worktrees sin node_modules).
async function cargarPlaywright() {
  try { return await import('playwright'); } catch { /* sigue con la instalación global */ }
  const raiz = execFileSync('npm', ['root', '-g'], { encoding: 'utf8', shell: process.platform === 'win32' }).trim();
  return createRequire(raiz + '/')('playwright');
}

const { chromium } = await cargarPlaywright();

export const dormir = (ms) => new Promise((r) => setTimeout(r, ms));

export async function conNavegador(_opts, fn) {
  const browser = await chromium.launch({ headless: true });
  const oyentes = [];
  const nav = {
    politica: null,
    cdp: { on: (cb) => oyentes.push(cb) },
    async renderizar(url, { esperaS = 0 } = {}) {
      // La web del master toma el idioma del navegador si no hay uno elegido: los tests corren en castellano.
      // El huso también va fijo: la web compara el del navegador con el del master, y el CI corre en UTC.
      const page = await browser.newPage({ locale: 'es-AR', timezoneId: 'America/Argentina/Buenos_Aires' });
      const s = await page.context().newCDPSession(page);
      const sid = 'pag';
      for (const ev of ['Runtime.exceptionThrown', 'Runtime.consoleAPICalled'])
        s.on(ev, (p) => oyentes.forEach((cb) => cb(ev, p, sid)));
      await page.route('**/*', (route) => {
        const u = route.request().url();
        if (nav.politica && !nav.politica.permitido(u)) return route.abort();
        return route.continue();
      });
      await page.goto(url);
      if (esperaS) await dormir(esperaS * 1000);
      return { page, sessionId: sid, send: (m, p) => s.send(m, p), _s: s };
    },
    async evaluar(pag, src) {
      const r = await pag._s.send('Runtime.evaluate', { expression: src, awaitPromise: true, returnByValue: true });
      if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description || r.exceptionDetails.text);
      return r.result.value;
    },
  };
  try { await fn(nav); } finally { await browser.close(); }
}
