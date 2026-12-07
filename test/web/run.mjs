#!/usr/bin/env node
// Corre los tests de la web (test/web/tests/NN-tema.js, armados por armar.mjs) dentro de la web real del master,
// en un celular de 390 px, con Playwright (navegador-playwright.mjs):
// nunca el Chrome del usuario.
// Uso: node test/web/run.mjs URL_DEL_MASTER [filtro] [--archivos 03,05] [--tanda i/n]   (sim/web_test.sh arma el cuarto)
// Sin --archivos corren todos. Con --archivos corren esos trozos más los que declaran helpers que usan (se listan).
// Con --tanda i/n (i desde 0) corren sólo los tests del tramo i de n (armar.mjs, tramo); sim/web_test.sh suma las n.
// Sale con 1 si falla un test, si no corre ninguno (salvo un tramo vacío o filtrado) o si la página tira un error de JS
// o de consola.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { armarFuente, tramo } from './armar.mjs';
// Contratos de rótulos que no necesitan navegador; cualquier fallo corta la suite.
import './display-labels.mjs';
import '../controller_band_test.mjs';
import '../graficos_ciclo_test.mjs';
import '../camara_ciclo_test.mjs';

const aqui = path.dirname(fileURLToPath(import.meta.url));
const web = await import(pathToFileURL(path.join(aqui, 'navegador-playwright.mjs')).href);
const args = process.argv.slice(2);
const iArchivos = args.indexOf('--archivos');
let pedidos = [];
if (iArchivos >= 0) {
  if (!args[iArchivos + 1]) { console.error('uso: --archivos lleva una lista, p. ej. --archivos 03,05'); process.exit(2); }
  pedidos = args[iArchivos + 1].split(',').filter(Boolean);
  args.splice(iArchivos, 2);
}
const iTanda = args.indexOf('--tanda');
let tanda = null;
if (iTanda >= 0) {
  const m = /^(\d+)\/(\d+)$/.exec(args[iTanda + 1] || '');
  if (!m || Number(m[1]) >= Number(m[2])) { console.error('uso: --tanda i/n, con 0 <= i < n'); process.exit(2); }
  tanda = {i: Number(m[1]), n: Number(m[2])};
  args.splice(iTanda, 2);
}
const [url, filtro = ''] = args;
if (!url) { console.error('uso: node test/web/run.mjs URL [filtro] [--archivos a,b] [--tanda i/n]'); process.exit(2); }
let armado;
try { armado = armarFuente(path.join(aqui, 'tests'), pedidos); } catch (e) { console.error(e.message); process.exit(2); }
const { fuente, incluidos, arrastrados } = armado;
const numeros = (trozos) => trozos.map((f) => f.split('-')[0]).join(' ');
const propios = tanda && tramo(path.join(aqui, 'tests'), incluidos, tanda.i, tanda.n);
if (tanda) console.log(`tramo ${tanda.i + 1}/${tanda.n}: ${numeros(propios) || 'ninguno'}`);
else console.log(`trozos: ${numeros(incluidos)}${arrastrados.length ? `   (arrastrados por helpers: ${numeros(arrastrados)})` : ''}`);
const historia = JSON.parse(fs.readFileSync(path.join(aqui, 'fixtures/history-real.json'), 'utf8'));
const host = new URL(url).hostname;

let resultados = [];
const consola = [];
await web.conNavegador({}, async (nav) => {
  // Sólo el master de prueba, con POST (los tests guardan configuración y la borran al terminar).
  nav.politica = { modo: 'leer', post: true, tipos: null, permitido: (u) => { try { return new URL(u).hostname === host; } catch { return false; } } };
  const pag = await nav.renderizar(url, { esperaS: 3 });
  await pag.send('Runtime.enable');
  await pag.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
  nav.cdp.on((metodo, p, sesion) => {
    if (sesion !== pag.sessionId) return;
    if (metodo === 'Runtime.exceptionThrown') consola.push('excepción: ' + (p.exceptionDetails.exception?.description || p.exceptionDetails.text));
    if (metodo === 'Runtime.consoleAPICalled' && p.type === 'error') consola.push('console.error: ' + p.args.map((a) => a.value ?? a.description).join(' '));
  });
  await web.dormir(400);
  await nav.evaluar(pag, `window.__cpHistoryFixture = ${JSON.stringify(historia)}`);
  await nav.evaluar(pag, `window.__filtro = ${JSON.stringify(filtro)}`);
  if (propios) await nav.evaluar(pag, `window.__tramo = ${JSON.stringify(propios)}`);
  resultados = await nav.evaluar(pag, fuente);
});

let fallas = 0;
// Cero resultados es que el armado o la web no cargaron, no que todo pasó.
// En una tanda, un tramo sin tests es válido si no tenía trozos o si un filtro o --archivos lo dejó sin ninguno.
const vacioValido = tanda && (filtro || pedidos.length > 0 || propios.length === 0);
if (!Array.isArray(resultados) || (resultados.length === 0 && !vacioValido)) {
  console.log(`  FALLA  no corrió ningún test (resultado: ${JSON.stringify(resultados)})`);
  resultados = Array.isArray(resultados) ? resultados : [];
  fallas++;
}
for (const r of resultados) {
  if (r.ok) console.log(`  ok     ${r.name}`);
  else { fallas++; console.log(`  FALLA  ${r.name}\n         ${r.error}`); }
}
for (const c of consola) { fallas++; console.log(`  FALLA  la página tiró un error\n         ${c}`); }
console.log(`web: ${resultados.length - resultados.filter((r) => !r.ok).length}/${resultados.length} ok${consola.length ? `, ${consola.length} errores de consola` : ''}`);
process.exit(fallas ? 1 : 0);
