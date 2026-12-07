// Arma web/index.html concatenando web/src/ en el orden de web/src/ORDEN.txt. El marcador SISTEMA de estilo.html se
// reemplaza por web/sistema.css, el sistema visual que comparte con las webs de nodo.
// Uso: node tools/build_web.mjs          escribe web/index.html
//      node tools/build_web.mjs --check  sale 1 si web/index.html no coincide con las fuentes.
//      node tools/build_web.mjs --output RUTA  escribe una copia para el simulador, sin tocar web/index.html.
//      --check también corre tools/embed_web.mjs --check (HTML y assets embebidos, sin escribir).
import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const src = join(root, 'web', 'src');
const salida = process.argv.indexOf('--output');
if (salida >= 0 && (!process.argv[salida + 1] || process.argv[salida + 1].startsWith('--') || process.argv.includes('--check'))) {
  console.error('uso: node tools/build_web.mjs --output RUTA (sin --check)');
  process.exit(2);
}
const target = salida >= 0 ? resolve(process.argv[salida + 1]) : join(root, 'web', 'index.html');

// Acepta CRLF: un checkout de Windows sin eol=lf lo deja así.
const orden = readFileSync(join(src, 'ORDEN.txt'), 'utf8').split(/\r?\n/).filter(Boolean);
const enOrden = new Set(orden);
const sueltos = readdirSync(src).filter((f) => f !== 'ORDEN.txt' && !/^LEEME(\.en)?\.md$/.test(f) && !enOrden.has(f));
if (sueltos.length) {
  console.error(`web/src: archivos que no están en ORDEN.txt: ${sueltos.join(', ')}`);
  process.exit(2);
}

const MARCA = '/*SISTEMA*/';
// Los módulos ES van en un solo <script type="module"> de cierre.html. Son fuentes sin imports: el puente
// iniciarCanopilot (arranque.js) les pasa crearReloj, crearPantallaCamara y crearGraficos por parámetro.
const MODULOS = ['reloj.mjs', 'camara.mjs', 'graficos-tiempo.mjs', 'graficos-calculo.mjs', 'graficos-resumen.mjs', 'graficos-dibujo.mjs', 'graficos.mjs'];
const modulos = orden.filter((f) => f.endsWith('.mjs'));
if (modulos.length !== MODULOS.length || modulos.some((f, i) => f !== MODULOS[i])) {
  console.error(`web/src: se esperan los módulos ${MODULOS.join(', ')}`);
  process.exit(2);
}
const MARCA_MODULOS = '/*MODULOS_ES*/';
const clasicas = Buffer.concat(orden.filter((f) => !f.endsWith('.mjs')).map((f) => readFileSync(join(src, f)))).toString('utf8');
if (clasicas.split(MARCA_MODULOS).length !== 2) {
  console.error(`web/src: ${MARCA_MODULOS} tiene que estar una vez, en cierre.html`);
  process.exit(2);
}
const modulo = modulos.map((f) => readFileSync(join(src, f), 'utf8')).join('\n');
const piezas = clasicas.replace(MARCA_MODULOS, () => modulo + '\niniciarCanopilot(crearReloj, crearPantallaCamara, crearGraficos);\n');
if (piezas.split(MARCA).length !== 2) {
  console.error(`web/src: ${MARCA} tiene que estar una vez, en estilo.html`);
  process.exit(2);
}
const sistema = readFileSync(join(root, 'web', 'sistema.css'), 'utf8').replace(/\r\n/g, '\n').trimEnd();
const html = Buffer.from(piezas.replace(MARCA, () => sistema), 'utf8');

if (process.argv.includes('--check')) {
  let rc = 0;
  if (!existsSync(target) || !readFileSync(target).equals(html)) {
    console.error('web/index.html no coincide con web/src: correr node tools/build_web.mjs');
    rc = 1;
  } else {
    console.log(`web/index.html al día (${html.length} B)`);
  }
  const emb = spawnSync(process.execPath, [join(root, 'tools', 'embed_web.mjs'), '--check'], { stdio: 'inherit' });
  if (emb.error) {
    console.error(`no pude correr tools/embed_web.mjs --check: ${emb.error.message}`);
    process.exit(1);
  }
  process.exit(rc || emb.status || 0);
} else {
  writeFileSync(target, html);
  console.log(`${salida >= 0 ? target : 'web/index.html'}: ${html.length} B desde ${orden.length} piezas`);
}
