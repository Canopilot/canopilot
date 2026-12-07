// Criterio de tools/nombres_js.mjs: no-undef y no-unused-vars sobre el JavaScript efectivo
// (ORDEN.txt, con los scripts inline). Una pantalla puede usar lo que otra declara en el mismo
// programa, y esa referencia cuenta como uso. Un nombre que no existe, uno local de otra pantalla
// o una declaración que nadie lee tiene que fallar con el archivo y la línea originales.
// Uso: node test/nombres_js_test.mjs
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { revisarPrograma } from '../tools/nombres_js.mjs';

const raiz = join(dirname(fileURLToPath(import.meta.url)), '..');
const fixture = (nombre) => join(raiz, 'test', 'fixtures', 'nombres-js', nombre);

const valido = revisarPrograma(fixture('valido'), { exigirUsados: false });
assert.deepEqual(valido, [], 'referencias entre pantallas: ' + JSON.stringify(valido));

const mal = revisarPrograma(fixture('inexistente'), { exigirUsados: false });
assert.deepEqual(mal.map((e) => [e.archivo, e.linea, e.nombre]), [
  ['test/fixtures/nombres-js/inexistente/pantalla-b.js', 3, 'nombreInexistente'],
], JSON.stringify(mal));

const local = revisarPrograma(fixture('local'), { exigirUsados: false });
assert.deepEqual(local.map((e) => [e.archivo, e.linea, e.nombre]), [
  ['test/fixtures/nombres-js/local/pantalla-b.js', 2, 'secreto'],
], JSON.stringify(local));

const sinUso = revisarPrograma(fixture('sin-uso'), { exigirUsados: false });
assert.deepEqual(sinUso.map((e) => [e.archivo, e.linea, e.nombre, e.texto]), [
  ['test/fixtures/nombres-js/sin-uso/pantalla-b.js', 2, 'muerto', 'declaración sin uso: muerto'],
  ['test/fixtures/nombres-js/sin-uso/pantalla-b.js', 3, 'sobra', 'parámetro sin uso: sobra'],
], JSON.stringify(sinUso));

const real = revisarPrograma(join(raiz, 'web', 'src'));
assert.deepEqual(real, [], 'web/src: ' + JSON.stringify(real));

function cli(dir) {
  return spawnSync(process.execPath, [join(raiz, 'tools', 'nombres_js.mjs'), dir], { encoding: 'utf8' });
}

const cliMal = cli(fixture('inexistente'));
assert.notEqual(cliMal.status, 0, cliMal.stdout + cliMal.stderr);
assert.match(cliMal.stderr, /test\/fixtures\/nombres-js\/inexistente\/pantalla-b\.js:3:\d+: nombre inexistente: nombreInexistente/);

const cliOk = cli(fixture('valido'));
assert.equal(cliOk.status, 0, cliOk.stdout + cliOk.stderr);
assert.match(cliOk.stdout, /^nombres: ok/m);

const cliSinUso = cli(fixture('sin-uso'));
assert.notEqual(cliSinUso.status, 0, cliSinUso.stdout + cliSinUso.stderr);
assert.match(cliSinUso.stderr, /test\/fixtures\/nombres-js\/sin-uso\/pantalla-b\.js:2:\d+: declaración sin uso: muerto/);
assert.match(cliSinUso.stderr, /test\/fixtures\/nombres-js\/sin-uso\/pantalla-b\.js:3:\d+: parámetro sin uso: sobra/);

console.log('nombres_js_test: ok');
