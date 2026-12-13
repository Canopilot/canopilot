// Corre todas las figuras, cada una en su proceso. Figura = un .mjs de esta carpeta que llama a guardar() (empieza una
// línea con «guardar(»); los módulos base (estilo, piezas-esquema, graficos, pictogramas) y las herramientas (render,
// todos) no lo hacen y no se corren.
// node tools/diagramas/todos.mjs [filtro…]   (filtro: parte del nombre, p. ej. 04 o reles)
import { readdirSync, readFileSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const AQUI = dirname(fileURLToPath(import.meta.url));
const esFigura = (f) => /^guardar\(/m.test(readFileSync(join(AQUI, f), 'utf8'));
const filtros = process.argv.slice(2);
const figuras = readdirSync(AQUI)
  .filter((f) => f.endsWith('.mjs') && (!filtros.length || filtros.some((x) => f.includes(x))) && esFigura(f))
  .sort();
const malas = figuras.filter((f) => spawnSync(process.execPath, [join(AQUI, f)], { stdio: 'inherit' }).status !== 0);
for (const f of malas) console.error(`✗ ${f}`);
console.log(`${figuras.length - malas.length}/${figuras.length} figuras`);
process.exit(malas.length ? 1 : 0);
