// Graba lo que el master del simulador le contesta a su web, para la muestra viva de sitio/. Arma una sala con
// deshumidificador, CO₂ por pulsos, luces y la bomba de riego (los equipos falsos de sim/devices), recorre cada pantalla de la web con
// Playwright y guarda cada GET de /cp/api en sitio/simu/grabado.json. El master falso de la muestra contesta con eso
// y pone encima los valores de su sala simulada. Se vuelve a grabar cuando cambia lo que contesta la API.
// Uso: node tools/sitio_grabar.mjs   (antes: bash sim/build.sh)
import { spawn } from 'node:child_process';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { chromium } from 'playwright';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const H = '127.0.0.1', M = 8097, BASE = 9141;
const EQUIPOS = [['clima1', 'clima-co2'], ['clima2', 'clima'], ['potencia', 'potencia'], ['riego', 'riego']];
const PANTALLAS = ['estado', 'control/ambiente', 'control/reglas', 'control/atajos', 'control/tareas', 'graficos', 'riego',
  'camara', 'fases', 'dispositivos', 'ajustes'];
const espera = (ms) => new Promise((r) => setTimeout(r, ms));

const carpeta = mkdtempSync(join(tmpdir(), 'cp-sitio-'));
writeFileSync(join(carpeta, 'settings.json'), '{}\n');
const bin = join(root, '.build', 'sim');
const procesos = [
  spawn(join(bin, 'cp_fake_devices.exe'), ['--bind', H, '--speed', '1',
    ...EQUIPOS.flatMap(([id, perfil], i) => ['--esphome', `${id}:${BASE + i}:${perfil}`])], { stdio: 'ignore' }),
  spawn(join(bin, 'cp_master_host.exe'), ['--bind', H, '--port', String(M), '--speed', '1', '--state', carpeta], { stdio: 'ignore' }),
];
const cortar = () => { for (const p of procesos) p.kill(); };
process.on('exit', cortar);

async function api(ruta, cuerpo) {
  const r = await fetch(`http://${H}:${M}/cp/api/${ruta}`, cuerpo === undefined ? {} :
    { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(cuerpo) });
  const j = await r.json().catch(() => ({}));
  if (!r.ok) throw new Error(`${ruta}: ${r.status} ${j.error || ''}`);
  return j;
}

for (let i = 0; ; i++) {
  if (await api('ping').then(() => true, () => false)) break;
  if (i > 50) throw new Error('el master del simulador no arrancó (¿bash sim/build.sh?)');
  await espera(200);
}

// La sala de la muestra. Los valores de los sensores no importan: los pone la sala simulada del navegador.
// El POST pide la sala entera, como la manda Ajustes: se cambia sólo el nombre.
const sala = await api('room');
await api('room', { id: 'Sala 1', light_mode: sala.light_mode, on_lux: sala.on_lux, off_lux: sala.off_lux });
for (const [i, [id]] of EQUIPOS.entries()) await api('devices/add', { driver: 'esphome', host: H, port: BASE + i, id });
for (const id of ['clima1', 'clima2']) {
  await api('devices/confirm', { id, kind: 'clima', links: [{ entity: 'sensor/Temperatura clima_sht4x_44', key: `${id}/sht4x_44/temp` },
    { entity: 'sensor/Humedad clima_sht4x_44', key: `${id}/sht4x_44/rh` },
    // El SCD41 del clima1: su CO₂ es un punto más del Clima.
    ...(id === 'clima1' ? [{ entity: 'sensor/CO2 clima_scd4x_62', key: 'clima1/scd4x_62/co2' }] : [])] });
}
await api('devices/confirm', { id: 'potencia', kind: 'potencia', links: [
  { entity: 'switch/Salida 1', key: 'potencia/deshumidificador', role: 'deshumidificador' },
  { entity: 'switch/Valvula CO2', key: 'potencia/co2', role: 'co2_valvula' },
  { entity: 'light/Luces dim', key: 'potencia/luces', role: 'luz' }] });
await api('devices/confirm', { id: 'riego', kind: 'riego', links: [
  { entity: 'switch/Bomba', key: 'riego/bomba', role: 'bomba' },
  { entity: 'binary_sensor/Flujo', key: 'riego/flujo', role: 'flujo' }] });
await api('virtuals', { virtuals: [{ id: 'clima', name: 'Clima', op: 'average', points: ['clima1/sht4x_44', 'clima2/sht4x_44', 'clima1/scd4x_62'] }] });
await api('controllers', { controllers: [
  { id: 'hr', variable: 'rh', source: { op: 'single', points: ['clima'] }, targets: [],
    band: 5, outputs: [{ role: 'deshumidificador', direction: 'lowers' }] },
  { id: 'co2', variable: 'co2', source: { op: 'single', points: ['clima'] }, targets: [{ phase: 'vege', day: 1200, night: 1200 }],
    band: 100, outputs: [{ role: 'co2_valvula', direction: 'raises' }], pulse_s: 5, pulse_max_s: 12, wait_s: 45 },
  // Sin salidas: el aire va con su termostato y Canopilot sólo vigila la banda, con los objetivos de la fase.
  { id: 'temp', variable: 'temp', source: { op: 'single', points: ['clima'] }, targets: [], band: 1.5, outputs: [] },
  { id: 'vpd', variable: 'vpd', source: { op: 'single', points: ['clima'] }, targets: [], band: 0.2, outputs: [] }] });
await api('rules', { rules: [
  { id: 'aviso_calor', when: { kind: 'sensor', key: 'clima/temp', compare: 'above', value: 30, sustain_min: 5 },
    do: [{ kind: 'notify', text: 'Hace calor: {clima/temp}' }] },
  { id: 'aviso_co2', when: { kind: 'sensor', key: 'clima/co2', compare: 'above', value: 1450, sustain_min: 2 },
    do: [{ kind: 'notify', text: 'CO₂ alto: {clima/co2}' }] }] });
await api('irrigation/programs', { zones: [{ zone: 1, enabled: true, unit: 's', flow_ml_min: 35, prime_s: 8,
  blocks: [{ count: 3, amount: 40, start_min: 8 * 60, every_min: 240 }] }] });
const hoy = new Date(Date.now() - 23 * 86400e3).toISOString().slice(0, 10);
await api('cycle', { new: true, started_on: hoy });

// Que lleguen las lecturas de todos los equipos antes de mirar.
for (let i = 0; ; i++) {
  const s = await api('state');
  const claves = new Set(s.sensors.filter((x) => x.value !== null).map((x) => x.key));
  if (['clima/temp', 'clima/rh', 'clima/co2', 'riego/flujo'].every((k) => claves.has(k))) break;
  if (i > 60) throw new Error('los sensores no llegaron en 30 s: ' + [...claves].join(' '));
  await espera(500);
}
await espera(3000);

const get = {};
const errores = [];
const browser = await chromium.launch();
const contexto = await browser.newContext({ viewport: { width: 390, height: 844 } });
contexto.on('response', async (r) => {
  const u = new URL(r.url());
  if (r.request().method() !== 'GET' || !u.pathname.startsWith('/cp/api/') || !r.ok()) return;
  const ruta = u.pathname.slice('/cp/api/'.length) + u.search;
  try { get[ruta] = await r.json(); } catch { /* no es JSON (CSV, foto): la muestra no lo usa */ }
});
// Cada pantalla en una pestaña nueva: un editor abierto deja cambios sin guardar y la web no deja irse.
for (const p of PANTALLAS) {
  const page = await contexto.newPage();
  page.on('pageerror', (e) => errores.push(`${p}: ${e.message}`));
  await page.goto(`http://${H}:${M}/cp/#${p}`);
  await page.waitForFunction(() => document.querySelector('#app')?.children.length > 0, null, { timeout: 30000 });
  await espera(2500);
  // Las secciones plegadas cargan lo suyo al abrirse, y abrir una puede mostrar otras adentro.
  for (let vuelta = 0; vuelta < 4; vuelta++) {
    const plegadas = await page.locator('#app details:not([open]) > summary:visible').all();
    if (!plegadas.length) break;
    for (const s of plegadas) await s.click({ timeout: 1000 }).catch(() => {});
    await espera(800);
  }
  if (p === 'graficos') {
    // Los rangos: 6 h, 24 h y 7 d.
    for (const i of [1, 2, 0]) {
      await page.locator('[data-graph-controls] .rangos button').nth(i).click();
      await espera(1500);
    }
  }
  await espera(1500);
  await page.close();
}
await browser.close();
cortar();
await espera(500);
rmSync(carpeta, { recursive: true, force: true });
if (errores.length) throw new Error('la web tiró errores: ' + errores.join(' | '));

// El historial lo arma el master falso con su propia sala. Los equipos van con direcciones de documentación
// (192.0.2.0/24, RFC 5737) y el puerto de la web de ESPHome, no con los del simulador.
for (const k of Object.keys(get)) if (k.startsWith('history')) delete get[k];
for (const d of get.devices.devices) {
  const i = EQUIPOS.findIndex(([id]) => id === d.id);
  Object.assign(d, { host: `192.0.2.${21 + i}`, ip: `192.0.2.${21 + i}`, port: 80 });
}
get.state.version = get.state.version.replace(/-sucio$/, '');
const texto = JSON.stringify({ get: Object.fromEntries(Object.keys(get).sort().map((k) => [k, get[k]])) }, null, 1) + '\n';
for (const prohibido of [H, carpeta.replace(/\\/g, '\\\\'), `"port": ${BASE}`]) {
  if (texto.includes(prohibido)) throw new Error(`la grabación lleva un dato del simulador: ${prohibido}`);
}
writeFileSync(join(root, 'sitio', 'simu', 'grabado.json'), texto);
console.log(`grabado: ${Object.keys(get).length} rutas -> sitio/simu/grabado.json`);
