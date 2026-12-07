import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { runInNewContext } from 'node:vm';

const require = createRequire(import.meta.url);
const GRABADO = JSON.parse(readFileSync(new URL('../sitio/simu/grabado.json', import.meta.url), 'utf8'));
const window = { fetch: () => {}, parent: { postMessage() {} }, addEventListener() {} };
runInNewContext(readFileSync(new URL('../sitio/simu/master.js', import.meta.url), 'utf8'), {
  GRABADO, Cuarto: require('../sitio/simu/cuarto.js'), window, structuredClone, URL, URLSearchParams,
  location: {search: '', href: 'http://demo.test/'}, Date, Math, Response, DOMException,
  setInterval() {}, setTimeout, console,
});
const response = await window.fetch('/cp/api/devices');
assert.equal(response.status, 200);
const { devices } = await response.json();
for (const device of devices) {
  assert(device.admitted_roles, `${device.id}: falta admitted_roles`);
  // Los ajustes (number/) tienen su lista aparte: no son señales ni salidas y el master no les calcula roles.
  const ajustes = new Set((device.settings || []).map((s) => s.entity));
  for (const entity of new Set([...device.seen.filter((e) => !ajustes.has(e)), ...device.links.map((link) => link.entity)])) {
    assert(device.admitted_roles[entity], `${device.id}: falta ${entity}`);
  }
}
const byId = Object.fromEntries(devices.map((device) => [device.id, device]));
assert(byId.potencia.admitted_roles['light/Luces dim'].potencia.includes('luz'));
assert.deepEqual(byId.potencia.admitted_roles['switch/Valvula CO2'].potencia, ['co2_valvula']);
assert(byId.riego.admitted_roles['switch/Bomba'].riego.includes('bomba'));
assert(byId.clima1.admitted_roles['sensor/Luz clima_bh1750_23'][''].includes('luz_sensor'));
console.log('demo: admitted_roles presentes para todos los equipos y señales');
