// La web sin código muerto: nombres del programa entero (tools/nombres_js.mjs) y eslint. Sin navegador.
// Uso: node test/limpieza_test.mjs   (sale con 1 si algo falla)
// No se importa desde test/web/run.mjs: un fallo en un contrato importado corta la suite web entera.
import { spawnSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const raiz = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const fallas = [];
const exige = (cond, msg) => { if (!cond) fallas.push(msg); };

// Nombres sin declarar y declaraciones sin uso sobre el programa concatenado.
const nombres = spawnSync(process.execPath, [path.join(raiz, 'tools/nombres_js.mjs')], { cwd: raiz, encoding: 'utf8' });
exige(nombres.status === 0, `tools/nombres_js.mjs salió con ${nombres.status}: ${(nombres.stdout + nombres.stderr).trim().slice(0, 400)}`);

// eslint por archivo. Sin eslint instalado no se puede verificar: eso también es un fallo.
const eslint = spawnSync('npx --no-install eslint web/src sitio/simu', { cwd: raiz, encoding: 'utf8', shell: true });
if (eslint.status === 0) console.log('eslint web/src sitio/simu: limpio');
else exige(false, `npx eslint web/src sitio/simu salió con ${eslint.status}: ${(eslint.stdout + eslint.stderr).trim().slice(0, 400)}`);

if (fallas.length) {
  for (const f of fallas) console.error('FALLA: ' + f);
  process.exit(1);
}
console.log('limpieza OK');
