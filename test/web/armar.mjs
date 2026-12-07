// Arma la fuente que corre test/web/run.mjs a partir de los trozos de test/web/tests/ (NN-tema.js).
// Va 00-comun.js, los trozos pedidos y 99-fin.js, en el orden de los nombres. Si un trozo pedido usa un helper
// (const/let/function de nivel superior) que está en otro trozo, ese trozo también entra: si no, el test tira
// ReferenceError al correr solo. El cruce es conservador: un nombre que aparece como identificador (aunque sea
// dentro de un string) cuenta como uso; así no se pierde ninguna dependencia real.
import fs from 'node:fs';
import path from 'node:path';

const SIEMPRE = ['00-comun.js', '99-fin.js'];
const DECLARA = /^  (?:const|let|var|function|async function) ([A-Za-z_$][\w$]*)/gm;
// Identificador usado, salvo propiedades (a.x, a?.x); el spread (...x) sí cuenta.
const USO = /(?<![\w$])(?<!(?<![.])[.])[A-Za-z_$][\w$]*/g;

export function trozosEn(dir) {
  return fs.readdirSync(dir).filter((f) => /^\d{2,}-.*\.js$/.test(f)).sort((a, b) => {
    if (a === '99-fin.js') return 1;
    if (b === '99-fin.js') return -1;
    return a.localeCompare(b, 'en', {numeric: true});
  });
}

function coincide(archivo, pedido) {
  const base = archivo.replace(/\.js$/, '');
  if (pedido === base || pedido === archivo) return true;
  return /^\d+$/.test(pedido) && base.split('-')[0] === pedido.padStart(2, '0');
}

export function armarFuente(dir, pedidos = []) {
  const archivos = trozosEn(dir);
  const info = new Map();
  for (const f of archivos) {
    const txt = fs.readFileSync(path.join(dir, f), 'utf8');
    const decl = new Set([...txt.matchAll(DECLARA)].map((m) => m[1]));
    const usa = new Set(txt.match(USO) || []);
    info.set(f, { txt, decl, usa });
  }
  const elegidos = new Set(SIEMPRE);
  for (const p of pedidos) {
    const hit = archivos.filter((f) => coincide(f, p));
    if (hit.length === 0) throw new Error(`no hay trozo «${p}» en ${dir} (están: ${archivos.join(', ')})`);
    hit.forEach((f) => elegidos.add(f));
  }
  const conPedidos = pedidos.length > 0;
  const sel = new Set(conPedidos ? elegidos : archivos);
  // Cierre: un trozo incluido arrastra los que declaran algún nombre que usa.
  let cambio = true;
  while (cambio) {
    cambio = false;
    for (const c of [...sel]) {
      for (const d of archivos) {
        if (sel.has(d)) continue;
        const { decl } = info.get(d);
        if ([...info.get(c).usa].some((n) => decl.has(n))) { sel.add(d); cambio = true; }
      }
    }
  }
  const incluidos = archivos.filter((f) => sel.has(f));
  const arrastrados = conPedidos ? incluidos.filter((f) => !elegidos.has(f)) : [];
  // Cada trozo deja su nombre en trozoActual (00-comun.js): en una tanda, test() corre sólo los de su tramo.
  const fuente = incluidos.map((f) => (SIEMPRE.includes(f) ? '' : `\n;trozoActual = ${JSON.stringify(f)};\n`) + info.get(f).txt).join('');
  return { fuente, incluidos, arrastrados };
}

// Reparte los trozos incluidos (sin 00-comun ni 99-fin) en n tramos seguidos con parecida cantidad de tests y devuelve
// el i (desde 0). Seguidos y en orden: cada tramo corre como la cola de una corrida entera, con un solo hueco (el
// principio), y el reparto sale igual en cualquier máquina con el mismo n.
export function tramo(dir, incluidos, i, n) {
  const trozos = incluidos.filter((f) => !SIEMPRE.includes(f));
  const peso = trozos.map((f) => (fs.readFileSync(path.join(dir, f), 'utf8').match(/(?<![.\w$])test\(/g) || []).length);
  const total = peso.reduce((a, b) => a + b, 0) || 1;
  const tramos = Array.from({length: n}, () => []);
  let acum = 0;
  trozos.forEach((f, k) => {
    // Cada trozo va al tramo donde cae su punto medio.
    tramos[Math.min(n - 1, Math.floor(((acum + peso[k] / 2) / total) * n))].push(f);
    acum += peso[k];
  });
  return tramos[i];
}
