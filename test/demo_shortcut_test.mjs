import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createRequire} from 'node:module';
import {runInNewContext} from 'node:vm';

const require = createRequire(import.meta.url);
const read = path => readFileSync(new URL('../sitio/simu/' + path, import.meta.url), 'utf8');
const window = {addEventListener() {}, fetch() { throw Error('fetch externo'); }};
window.parent = {postMessage() {}};
const context = {window, location: {search: '', origin: 'http://demo.local', href: 'http://demo.local/'},
  URL, URLSearchParams, Request, Response, structuredClone, setInterval() {}, setTimeout(run) { run(); },
  Cuarto: require('../sitio/simu/cuarto.js'), GRABADO: JSON.parse(read('grabado.json'))};
runInNewContext(read('master.js'), context);
const post = (path, payload) => window.fetch('/cp/api/' + path, {method: 'POST', body: JSON.stringify(payload)});
const state = async () => (await window.fetch('/cp/api/state')).json();
const co2 = doc => doc.outputs.find(o => o.key === 'potencia/co2');

// El controlador de CO₂ va por pulsos: si al cortar el atajo justo pide CO₂, su orden reemplaza a la del atajo, y
// eso también está bien. Para probar el caso en que nadie la reemplaza, el controlador queda apagado un segundo antes.
const {cuarto} = window.cpMuestra;
cuarto.controles.find(k => k.variable === 'co2').cfg.enabled = false;
cuarto.hasta(cuarto.t + 1000);

assert.equal((await post('shortcut', {id: 'presencia'})).status, 200);
const durante = await state();
assert.equal(durante.shortcut.active, true);
assert.equal(co2(durante).command.cause, 'atajo:presencia');
assert.equal(co2(durante).command.on, false);
assert.equal(co2(durante).command.origin, 'shortcut');
assert.equal(co2(durante).command.origin_id, 'presencia');

assert.equal((await post('shortcut/stop', {})).status, 200);
const despues = await state();
assert.equal(despues.shortcut.active, false);
// Contrato del master: la última orden era del atajo y ninguna otra la reemplazó, así que ya no rige.
assert.equal(co2(despues).command, null);
assert.equal(co2(despues).effective_command, null);
console.log('demo: contrato de atajo y Stop ok');
