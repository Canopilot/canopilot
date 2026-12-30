// Selector y ejecutor con suites falsas; los recorridos reales se verifican aparte.
import assert from 'node:assert/strict';
import { mkdtemp, mkdir, copyFile, writeFile, readFile, rm, access } from 'node:fs/promises';
import { spawnSync } from 'node:child_process';
import { resolve, join } from 'node:path';
const root = resolve(import.meta.dirname, '..');
await mkdir(join(root, '.build/probar-test'), { recursive: true });
const work = await mkdtemp(join(root, '.build/probar-test/run-'));
for (const d of ['tools', 'sim/recipes', 'bin', 'test']) await mkdir(join(work, d), { recursive: true });
await copyFile(join(root, 'tools/probar.sh'), join(work, 'tools/probar.sh'));
const put = (p, s) => writeFile(join(work, p), s, { mode: 0o755 });
await put('bin/git', '#!/usr/bin/env bash\n[[ ${FAIL:-} != git-$1 ]] || exit 37\ncase "$1" in rev-parse|merge-base) echo HEAD;; diff) [[ -z ${CHANGED:-} ]] || printf "%s\\0" "$CHANGED";; esac\n');
await put('bin/esphome', '#!/usr/bin/env bash\nexit 0\n');
await put('test/instalar_linux_test.sh', 'exit 0\n');
await put('bin/python3', '#!/usr/bin/env bash\nexit 0\n');
await put('bin/node', '#!/usr/bin/env bash\n[[ $1 != sim/control_blocking.mjs || -e build-hecho ]] || exit 39\necho "node $*" >> trace\n[[ ${FAIL:-} != latencia || $1 != sim/control_blocking.mjs || $# != 1 ]] || exit 37\n');
// build deja build-hecho al terminar bien; web y E2E (y latencia, en bin/node) salen 39 si arrancan antes.
// web y E2E duermen y marcan si se superpusieron: corren juntas, nunca encima de build.
for (const [file, name] of Object.entries({'tools/test.sh':'cpp','sim/build.sh':'build','sim/web_test.sh':'web','sim/e2e.sh':'e2e','sim/recipes/run.sh':'recetas','tools/validar_recetas.sh':'validar'})) {
  const antes = name === 'build' ? 'rm -f build-hecho; sleep 0.3\n' : name === 'web' || name === 'e2e' ? '[[ -e build-hecho ]] || exit 39\n' : '';
  const despues = name === 'build' ? 'touch build-hecho\n' : name === 'web' || name === 'e2e' ? 'touch '+name+'-corre; sleep 1; ls web-corre e2e-corre >/dev/null 2>&1 && touch juntas; rm -f '+name+'-corre\n' : '';
  await put(file, '#!/usr/bin/env bash\n'+antes+'echo "'+name+'" >> trace\n[[ ${FAIL:-} != '+name+' ]] || exit 37\n'+despues);
}
const bash = process.env.BASH_EXE || (process.platform === 'win32' ? 'C:/Program Files/Git/usr/bin/bash.exe' : 'bash');
async function run(args, changed = '', fail = '') {
  await put('trace', '');
  for (const f of ['juntas', 'build-hecho']) await rm(join(work, f), { force: true });
  const r = spawnSync(bash, ['-c', 'export PATH="$PWD/bin:/usr/bin:/bin"; bash tools/probar.sh "$@"', '_', ...args], {
    cwd: work, env: {...process.env, CHANGED:changed, FAIL:fail}, encoding:'utf8', timeout:30000,
  });
  if (r.error) throw r.error;
  return {...r, trace:await readFile(join(work,'trace'),'utf8')};
}
let r = await run(['--todo','HEAD']);
assert.equal(r.status, 0, r.stdout+r.stderr);
for (const s of ['cpp', 'build', 'web', 'e2e', 'recetas', 'validar']) assert.match(r.trace, new RegExp('^' + s + '$', 'm'), '--todo debe ejecutar ' + s);
assert.match(r.stdout, /ok +cpp[^]*ok +artefactos[^]*ok +build[^]*ok +web[^]*ok +e2e[^]*ok +latencia[^]*ok +recetas[^]*ok +validar/,
  'el informe sigue el orden de siempre aunque corran en paralelo');
await access(join(work, 'juntas')).catch(() => assert.fail('web y E2E deben correr a la vez, después de build'));
assert.equal(r.trace.split('sim/control_blocking.mjs').length-1, 3, 'normal (COMMAND e historia), timeout y conexión fallida');
for (const f of ['web/src/estado.js','components/cp_core/master.cpp','sim/devices/main.cpp','sim/e2e.sh','sim/control_blocking.mjs','tools/lib/compilar.sh','.github/workflows/pruebas.yml']) {
  r = await run(['--plan','HEAD'],f);
  assert.equal(r.status,0);
  assert.match(r.stdout,/e2e/,f+' debe seleccionar E2E');
  assert.match(r.stdout,/latencia/,f+' debe seleccionar latencia');
  assert.equal(r.trace,'','--plan no ejecuta');
}
r = await run(['--plan','HEAD'],'docs/DESARROLLO.md');
assert.match(r.stdout,/nada que correr/);
for (const f of ['sitio/inicio.html','sim/sitio_test.mjs','tools/sitio.mjs','tools/md_html.mjs']) {
  r = await run(['--plan','HEAD'],f);
  assert.match(r.stdout,/^ +sitio +por/m,f+' debe seleccionar el sitio');
  assert.doesNotMatch(r.stdout,/cpp|e2e|latencia|recetas/,f+' sólo corre el sitio');
}
r = await run(['HEAD'],'sitio/inicio.html');
assert.equal(r.status,0,r.stdout+r.stderr);
assert.match(r.trace,/^node tools\/sitio\.mjs --sin-firmware\nnode sim\/sitio_test\.mjs --sin-firmware$/m,'arma el sitio y después lo prueba');
r = await run(['--plan','HEAD'],'test/test_light.cpp');
assert.match(r.stdout,/cpp/); assert.doesNotMatch(r.stdout,/e2e|latencia/);
for (const fail of ['web','e2e','latencia','build']) {
  r = await run(['--todo','HEAD'],'',fail);
  assert.equal(r.status,1,fail+' debe propagarse');
  assert.match(r.stdout,/rc 37/,fail+' debe conservar su código en el informe');
  assert.doesNotMatch(r.stdout,/probar: ok/);
  if (fail === 'build') assert.doesNotMatch(r.trace,/^web$|^e2e$|control_blocking/m,'sin build no ejecuta dependientes');
}
for (const fail of ['git-diff','git-ls-files']) {
  r = await run(['--plan','HEAD'],'',fail);
  assert.equal(r.status,2,'un error al listar cambios no puede aprobar el plan');
  assert.doesNotMatch(r.stdout,/nada que correr|probar: ok/);
}
await import('node:fs/promises').then(fs => fs.rename(join(work,'bin/esphome'),join(work,'bin/esphome-disabled')));
r = await run(['--todo','HEAD']);
assert.equal(r.status,2,'sin ESPHome la comprobación es incompleta');
assert.match(r.stdout,/incompleta/); assert.doesNotMatch(r.stdout,/probar: ok/);
console.log('probar_test: ok (selección, paralelo después de build, orden del informe y códigos de salida; '+work+')');
