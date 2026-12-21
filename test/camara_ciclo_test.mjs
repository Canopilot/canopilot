// Cámara no pinta una respuesta que llega después de salir, y el reloj no lee la ancla ajena.
// Uso: node test/camara_ciclo_test.mjs
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { crearPantallaCamara } from '../web/src/camara.mjs';
import { crearReloj } from '../web/src/reloj.mjs';

const raizRepo = join(dirname(fileURLToPath(import.meta.url)), '..');
const camara = { id: 'cam1', name: 'Sala', host: '10.0.0.5', port: 8080, photos_per_day: 6, live_interval_s: 60,
  last_photo: { date: '2026-10-15', file: '120000-000.jpg' } };

function elemento(tag, attrs = {}, kids = []) {
  const node = {
    tag,
    attrs,
    className: typeof attrs.class === 'string' ? attrs.class : '',
    children: [],
    value: attrs.value ?? '',
    disabled: false,
    textContent: '',
    dataset: {},
    classList: { add() {}, remove() {}, toggle() {}, contains: () => false },
    setAttribute(k, v) { node.attrs[k] = v; },
    append(...nodos) {
      for (const n of nodos.flat()) {
        if (n === null || n === undefined || n === false) continue;
        const child = n && typeof n === 'object' && ('tag' in n || 'children' in n) ? n : { tag: '#text', className: '', children: [], text: String(n) };
        child.parent = node;
        node.children.push(child);
      }
    },
    replaceChildren(...nodos) {
      node.children = [];
      node.reemplazado = (node.reemplazado || 0) + 1;
      node.append(...nodos);
    },
    querySelector(sel) { return buscar(node, sel); },
    closest(sel) {
      let n = node;
      while (n) {
        if (coincide(n, sel)) return n;
        n = n.parent;
      }
      return null;
    },
    addEventListener() {},
    removeEventListener() {},
  };
  node.append(...kids);
  return node;
}

function clases(node) {
  return new Set(String(node.className || '').split(/\s+/).filter(Boolean));
}

function coincide(node, sel) {
  if (!node || node.tag === '#text') return false;
  if (sel.startsWith('[') && sel.endsWith(']')) {
    const cuerpo = sel.slice(1, -1);
    const eq = cuerpo.indexOf('=');
    if (eq < 0) return Object.prototype.hasOwnProperty.call(node.attrs, cuerpo);
    let valor = cuerpo.slice(eq + 1);
    if (valor.startsWith('"') && valor.endsWith('"')) valor = valor.slice(1, -1);
    return node.attrs[cuerpo.slice(0, eq)] === valor;
  }
  if (sel.startsWith('.')) return sel.slice(1).split('.').every((c) => clases(node).has(c));
  const m = /^(\w+)\.(.+)$/.exec(sel);
  return !!m && node.tag === m[1] && m[2].split('.').every((c) => clases(node).has(c));
}

function buscar(node, sel) {
  const partes = sel.trim().split(/\s+/);
  const walk = (n, i) => {
    for (const ch of n.children || []) {
      if (coincide(ch, partes[i])) {
        if (i === partes.length - 1) return ch;
        const adentro = walk(ch, i + 1);
        if (adentro) return adentro;
      }
      const abajo = walk(ch, i);
      if (abajo) return abajo;
    }
    return null;
  };
  return walk(node, 0);
}

function h(tag, attrs, ...kids) {
  if (attrs === undefined || attrs === null || typeof attrs !== 'object' || attrs.tag || attrs.children) return elemento(tag, {}, [attrs, ...kids]);
  return elemento(tag, attrs, kids);
}

// La misma fusión de la página: comun-app.js no es un módulo.
const comunApp = readFileSync(join(raizRepo, 'web/src/comun-app.js'), 'utf8');
const fusionarPorId = new Function('L', comunApp.slice(comunApp.indexOf('const contiene ='), comunApp.indexOf('// `partes` ({nombre')) +
  '\nreturn fusionarPorId;')((es) => es);
const base = {
  L: (es) => es,
  fusionarPorId,
  h,
  hace: (t) => `hace ${t}`,
  segs: (s) => `${s} s`,
  field: (_rotulo, input) => h('div', {}, input),
  quitarBoton: () => h('button'),
  sumFlecha: (...nodos) => h('summary', {}, ...nodos),
  plazoMs: () => 10000,
  document: { hidden: true, addEventListener() {}, removeEventListener() {} },
  fetch: () => { throw new Error('la prueba no pide frames'); },
  performance: { now: () => 0 },
  URL: { createObjectURL() { throw new Error('sin blob'); }, revokeObjectURL() {} },
  setTimeout: () => 0,
  clearTimeout() {},
  AbortController: class { abort() {} },
  reloj: { ahora: () => null, fecha: () => null },
};

function diferido() {
  let soltar;
  const promise = new Promise((r) => { soltar = r; });
  return { promise, soltar };
}

const listaTardia = diferido();
let pintadas = 0;
let vista = 'estado';
let activo = true;
const pantalla = crearPantallaCamara({
  ...base,
  api: (path) => path === 'cameras' ? listaTardia.promise : Promise.resolve([]),
  render: () => { pintadas += 1; vista = 'camara'; },
}, { activo: () => activo, renovar() { throw new Error('no recarga'); } });
activo = false;
vista = 'estado';
listaTardia.soltar([camara]);
await pantalla;
assert.equal(pintadas, 0, 'la lista tardía pintó la cámara');
assert.equal(vista, 'estado', 'la lista tardía reemplazó la vista activa');

const fotosTardias = diferido();
let raiz = null;
let activoGaleria = true;
let pintadasGaleria = 0;
const galeria = crearPantallaCamara({
  ...base,
  api: (path) => {
    if (path === 'cameras') return Promise.resolve([camara]);
    if (path === 'cameras/photo-ids') return Promise.resolve([]);
    if (String(path).includes('/photos')) return fotosTardias.promise;
    return Promise.resolve(null);
  },
  render: (nodo) => { pintadasGaleria += 1; raiz = nodo; },
}, { activo: () => activoGaleria, renovar() {} });
await galeria;
const cajon = buscar(raiz, '.camara-galeria');
assert.ok(cajon, 'no armó el cajón de la galería');
assert.equal(cajon.reemplazado || 0, 0);
const pintadasAlSalir = pintadasGaleria;
activoGaleria = false;
fotosTardias.soltar({ dates: ['2026-10-15'], date: '2026-10-15', files: ['120000-000.jpg'] });
await fotosTardias.promise;
await new Promise((r) => setTimeout(r, 0));
assert.equal(cajon.reemplazado || 0, 0, 'la galería tardía escribió en la cámara ya dejada');
assert.equal(pintadasGaleria, pintadasAlSalir, 'la galería tardía volvió a pintar la pantalla');

const fotosVivas = diferido();
let raizViva = null;
const galeriaViva = crearPantallaCamara({
  ...base,
  api: (path) => {
    if (path === 'cameras') return Promise.resolve([camara]);
    if (path === 'cameras/photo-ids') return Promise.resolve([]);
    if (String(path).includes('/photos')) return fotosVivas.promise;
    return Promise.resolve(null);
  },
  render: (nodo) => { raizViva = nodo; },
}, { activo: () => true, renovar() {} });
await galeriaViva;
const cajonVivo = buscar(raizViva, '.camara-galeria');
fotosVivas.soltar({ dates: ['2026-10-15'], date: '2026-10-15', files: ['120000-000.jpg'] });
await fotosVivas.promise;
await new Promise((r) => setTimeout(r, 0));
assert.equal(cajonVivo.reemplazado, 1, 'la galería de la vista activa no se actualizó');
assert.equal(buscar(cajonVivo, '.camara-dia').value, '', 'el selector no quedó en los últimos días');

function parsear(t) {
  return t?.valid ? /(?:^| )(\d\d):(\d\d)(?::(\d\d))?$/.exec(t.local || '') : null;
}
let ancla = null;
const reloj = crearReloj({ leerAncla: () => ancla, ahoraMs: () => 4000, parsear });
assert.equal(reloj.ahora(), null);
assert.equal(reloj.fecha(), null);
ancla = { time: { valid: true, local: '2026-10-15 12:00:00' }, recibido: 1000 };
const esperado = Date.UTC(2026, 9, 15) + (12 * 3600 + 3) * 1000;
assert.equal(reloj.ahora(), esperado);
assert.equal(reloj.fecha(), '2026-10-15');
ancla = { time: { valid: false, local: '2026-10-15 12:00:00' }, recibido: 1000 };
assert.equal(reloj.ahora(), null);

for (const archivo of ['web/src/camara.mjs', 'web/src/reloj.mjs']) {
  const texto = readFileSync(join(raizRepo, archivo), 'utf8');
  assert.doesNotMatch(texto, /\bgeneration\b/, archivo);
  assert.doesNotMatch(texto, /\banclaHora\b/, archivo);
  assert.doesNotMatch(texto, /\bwindow\b/, archivo);
  assert.doesNotMatch(texto, /\bglobalThis\b/, archivo);
}

const flush = () => new Promise((r) => setTimeout(r, 0));
const rojos = [];
async function caso(nombre, fn) {
  try {
    await fn();
  } catch (e) {
    rojos.push(`${nombre}: ${e.message}`);
    console.error(`ROJO  ${nombre}\n      ${e.message}`);
  }
}

// El ciclo copia el de arranque.js: `activo` es la entrada; `accion` mira la generación al clic.
function mundo() {
  let generacion = 1;
  let disco = [structuredClone(camara)];
  const posts = [];
  const gets = [];
  const pinturas = [];
  const control = { sostenerPost: false, pendientes: [], enDisco: (fn) => { disco = fn(disco); } };
  let relectura = false;
  const servicios = {
    ...base,
    quitarBoton: (_rotulo, fn) => h('button', { class: 'danger', onclick: () => fn() }),
    api(path, body) {
      if (path === 'cameras/probe') return Promise.resolve({ ok: true });
      if (path === 'cameras' && body !== undefined) {
        posts.push(body.map((x) => ({ id: x.id, name: x.name })));
        if (control.sostenerPost && control.pendientes.length === 0) {
          const d = diferido();
          control.pendientes.push({ d, body });
          return d.promise;
        }
        disco = body.map((x) => ({ ...x }));
        return Promise.resolve({});
      }
      if (path === 'cameras') {
        const foto = disco.map((x) => ({ ...x }));
        // La relectura de un guardado contesta en el momento; las de armar la pantalla las suelta cada caso.
        if (relectura) { relectura = false; return Promise.resolve(foto); }
        const d = diferido();
        gets.push(d);
        return d.promise.then(() => foto);
      }
      if (path === 'cameras/photo-ids') return Promise.resolve([]);
      if (String(path).includes('/photos')) return Promise.resolve({ dates: [], date: '', files: [] });
      return Promise.resolve(null);
    },
    render(nodo) { pinturas.push({ generacion, nodo }); },
  };
  function ciclo(gen) {
    return {
      activo: () => gen === generacion,
      renovar() {
        if (gen !== generacion) return;
        generacion += 1;
        return crearPantallaCamara(servicios, ciclo(generacion));
      },
      accion() {
        const en = generacion;
        relectura = true;
        return {
          vigente: () => en === generacion,
          renovar() {
            if (en !== generacion) return;
            generacion += 1;
            return crearPantallaCamara(servicios, ciclo(generacion));
          },
        };
      },
    };
  }
  const pantalla = crearPantallaCamara(servicios, ciclo(generacion));
  return {
    posts, gets, pinturas, pantalla, control,
    get generacion() { return generacion; },
  };
}

async function entrar() {
  const m = mundo();
  m.gets[0].soltar();
  await m.pantalla;
  await flush();
  return m;
}

function texto(node) {
  if (!node) return '';
  if (node.textContent) return node.textContent;
  return (node.children || []).map((ch) => ch.text ?? texto(ch)).join('');
}

function idsDe(nodo) {
  const ids = [];
  const walk = (n) => {
    if (n?.attrs?.['data-camara-id']) ids.push(n.attrs['data-camara-id']);
    for (const ch of n?.children || []) walk(ch);
  };
  walk(nodo);
  return ids;
}

async function agregarPatio(m) {
  const alta = buscar(m.pinturas[0].nodo, '.camara-alta');
  buscar(alta, '[name="name"]').value = 'Patio';
  buscar(alta, '[name="host"]').value = '192.168.1.50';
  const boton = buscar(alta, '.camara-agregar');
  return boton.attrs.onclick({ currentTarget: boton });
}

// Pendientes: arreglos de la v1 que la 0.9 no tiene (el refactor no cambia conducta). Se activan al portarlos.
const pendiente = async () => {};
await caso('guardar en la pantalla vigente no recarga', async () => {
  const m = await entrar();
  const card = buscar(m.pinturas[0].nodo, '[data-camara-id]');
  buscar(card, '.camara-config [name="name"]').value = 'Sala nueva';
  const guardar = buscar(card, '.camara-guardar');
  await guardar.attrs.onclick({ currentTarget: guardar });
  assert.deepEqual(m.posts[0], [{ id: 'cam1', name: 'Sala nueva' }]);
  assert.equal(m.generacion, 1);
  assert.equal(buscar(card, '.camara-nombre').textContent, 'Sala nueva');
  assert.equal(buscar(card, '.camara-guardado').textContent, 'Guardado.');
});

await caso('alta y quitar en la tarjeta vieja', async () => {
  const m = await entrar();
  await agregarPatio(m);
  assert.deepEqual(m.posts.map((p) => p.map((x) => x.id)), [['cam1', 'cam2']]);
  assert.equal(m.generacion, 2, 'el alta no renovó');
  const card = buscar(m.pinturas[0].nodo, '[data-camara-id]');
  const quitar = buscar(card, '.danger');
  await quitar.attrs.onclick();
  assert.deepEqual(m.posts.map((p) => p.map((x) => x.id)), [['cam1', 'cam2'], ['cam2']], 'quitar mandó la lista con la que se armó la pantalla');
  assert.equal(m.generacion, 3, 'el segundo clic no volvió a cargar');
  m.gets[1].soltar();
  await flush();
  assert.equal(m.pinturas.length, 1, 'la recarga del alta pintó después de quitar');
  m.gets[2].soltar();
  await flush();
  assert.deepEqual(idsDe(m.pinturas.at(-1).nodo), ['cam2']);
});

await caso('el alta vieja no vuelve a mandar', async () => {
  const m = await entrar();
  await agregarPatio(m);
  await agregarPatio(m);
  assert.equal(m.posts.length, 1, `el alta vieja volvió a mandar: ${JSON.stringify(m.posts)}`);
});

await caso('guardar en la tarjeta vieja incluye la cámara nueva', async () => {
  const m = await entrar();
  await agregarPatio(m);
  const card = buscar(m.pinturas[0].nodo, '[data-camara-id]');
  buscar(card, '.camara-config [name="name"]').value = 'Sala nueva';
  const guardar = buscar(card, '.camara-guardar');
  await guardar.attrs.onclick({ currentTarget: guardar });
  assert.deepEqual(m.posts[1]?.map((x) => x.id), ['cam1', 'cam2'], `guardar mandó ${JSON.stringify(m.posts[1])}`);
  assert.equal(m.posts[1][0].name, 'Sala nueva');
  assert.equal(m.generacion, 3, 'guardar no invalidó la recarga que ya iba en vuelo');
  m.gets[1].soltar();
  await flush();
  assert.equal(m.pinturas.length, 1, 'la recarga del alta pintó después de guardar');
});

await caso('agregar conserva lo que otra pantalla agregó o cambió, y no pisa su id', async () => {
  const m = await entrar();
  const otra = { id: 'cam3', name: 'Secado', host: '10.0.0.7', port: 8080, photos_per_day: 4, live_interval_s: 1 };
  m.control.enDisco((d) => [{ ...d[0], name: 'Renombrada' }, otra]);
  await agregarPatio(m);
  assert.deepEqual(m.posts[0], [{ id: 'cam1', name: 'Renombrada' }, { id: 'cam2', name: 'Patio' }, { id: 'cam3', name: 'Secado' }]);
  const n = await entrar();
  n.control.enDisco((d) => [...d, { ...otra, id: 'cam2' }]);
  await agregarPatio(n);
  assert.equal(n.posts.length, 0, 'mandó una lista con el id que ya usó la otra pantalla');
});

await caso('quitar mientras el alta sigue en vuelo no manda la lista vieja', async () => {
  const m = await entrar();
  m.control.sostenerPost = true;
  const alta = agregarPatio(m);
  await flush();
  const card = buscar(m.pinturas[0].nodo, '[data-camara-id]');
  await buscar(card, '.danger').attrs.onclick();
  assert.deepEqual(m.posts.map((p) => p.map((x) => x.id)), [['cam1', 'cam2']], 'quitar mandó mientras el alta no había vuelto');
  m.control.pendientes[0].d.soltar({});
  m.control.sostenerPost = false;
  await alta;
});

async function chipTrasFrame(status) {
  let activo = true;
  const frame = diferido();
  let raiz = null;
  const pantalla = crearPantallaCamara({
    ...base,
    document: { hidden: false, addEventListener() {}, removeEventListener() {} },
    api(path) {
      if (path === 'cameras') return Promise.resolve([structuredClone(camara)]);
      if (path === 'cameras/photo-ids') return Promise.resolve([]);
      if (String(path).includes('/photos')) return Promise.resolve({ dates: [], date: '', files: [] });
      return Promise.resolve(null);
    },
    fetch: () => frame.promise,
    render: (nodo) => { raiz = nodo; },
  }, { activo: () => activo, renovar() {} });
  await pantalla;
  activo = false;
  frame.soltar({ ok: false, status });
  await frame.promise;
  await flush();
  return {
    chip: texto(buscar(raiz, '.camara-estado')),
    aviso: texto(buscar(raiz, '.camara-aviso')),
  };
}

await caso('503 con el ciclo apagado no escribe la tarjeta', async () => {
  const v = await chipTrasFrame(503);
  assert.equal(v.chip, 'Conectando…', 'el 503 dejó el chip en «' + v.chip + '»');
  assert.equal(v.aviso, '', 'el 503 escribió el aviso: ' + v.aviso);
});

await caso('otro status con el ciclo apagado no escribe la tarjeta', async () => {
  const v = await chipTrasFrame(500);
  assert.equal(v.chip, 'Conectando…', 'el error dejó el chip en «' + v.chip + '»');
  assert.equal(v.aviso, '', 'el error escribió el aviso: ' + v.aviso);
});

await caso('la galería tardía no pisa el día elegido después', async () => {
  const fotos = [];
  const encolar = () => { const d = diferido(); fotos.push(d); return d.promise; };
  let raiz = null;
  const pantalla = crearPantallaCamara({
    ...base,
    api(path) {
      if (path === 'cameras') return Promise.resolve([structuredClone(camara)]);
      if (path === 'cameras/photo-ids') return Promise.resolve([]);
      if (String(path).includes('/photos')) return encolar();
      return Promise.resolve(null);
    },
    render: (nodo) => { raiz = nodo; },
  }, { activo: () => true, renovar() {} });
  await pantalla;
  const dia = (fecha, file) => ({ dates: ['2026-10-12', '2026-10-13'], date: fecha, files: [file] });
  fotos[0].soltar({ dates: ['2026-10-13'], date: '2026-10-13', files: ['a.jpg'] });
  await flush();
  const cajon = buscar(raiz, '.camara-galeria');
  const sel = buscar(cajon, '.camara-dia');
  sel.attrs.onchange({ currentTarget: { value: '2026-10-12' } });
  sel.attrs.onchange({ currentTarget: { value: '2026-10-13' } });
  fotos[2].soltar(dia('2026-10-13', 'b.jpg'));
  await flush();
  fotos[1].soltar(dia('2026-10-12', 'c.jpg'));
  await flush();
  assert.equal(buscar(cajon, '.camara-dia').value, '2026-10-13', 'la respuesta del 12 pisó el día 13');
  assert.equal(buscar(cajon, '[data-camara-foto]').attrs['data-camara-foto'], 'b.jpg', 'la respuesta tardía cambió las fotos del día elegido');
});

await caso('la fecha cruza la medianoche con el avance', async () => {
  const anclaNoche = { time: { valid: true, local: '2026-10-15 23:59' }, recibido: 1000 };
  const relojNoche = crearReloj({ leerAncla: () => anclaNoche, ahoraMs: () => 1000 + 120000, parsear });
  const instante = Date.UTC(2026, 9, 15) + (23 * 3600 + 59 * 60 + 120) * 1000;
  assert.equal(relojNoche.ahora(), instante);
  assert.equal(relojNoche.fecha(), '2026-10-16', 'fecha() se quedó en el día del ancla');
});

await caso('fecha inválida no usa el texto local', async () => {
  const anclaMala = { time: { valid: false, local: '2026-10-15 12:00:00' }, recibido: 1000 };
  const relojMalo = crearReloj({ leerAncla: () => anclaMala, ahoraMs: () => 4000, parsear });
  assert.equal(relojMalo.ahora(), null);
  assert.equal(relojMalo.fecha(), null, 'fecha() devolvió ' + relojMalo.fecha());
});

await caso('el frame que vuelve después de irse revoca el JPEG anterior', async () => {
  let activo = true;
  let nBlob = 0;
  const revocados = [];
  const frames = [];
  const timers = [];
  const eventos = [];
  let raiz = null;
  const pantalla = crearPantallaCamara({
    ...base,
    document: {
      hidden: false,
      addEventListener(_tipo, fn) { eventos.push(['on', fn]); },
      removeEventListener(_tipo, fn) { eventos.push(['off', fn]); },
    },
    api(path) {
      if (path === 'cameras') return Promise.resolve([structuredClone(camara)]);
      if (path === 'cameras/photo-ids') return Promise.resolve([]);
      if (String(path).includes('/photos')) return Promise.resolve({ dates: [], date: '', files: [] });
      return Promise.resolve(null);
    },
    fetch: () => { const d = diferido(); frames.push(d); return d.promise; },
    URL: {
      createObjectURL() { return `blob:${++nBlob}`; },
      revokeObjectURL(u) { revocados.push(u); },
    },
    setTimeout(fn) { const id = timers.length + 1; timers.push({ id, fn }); return id; },
    clearTimeout(id) { const t = timers.find((x) => x.id === id); if (t) t.fn = null; },
    render: (nodo) => { raiz = nodo; },
  }, { activo: () => activo, renovar() {} });
  await pantalla;
  frames[0].soltar({ ok: true, status: 200, blob: async () => ({}) });
  await flush();
  assert.deepEqual(revocados, [], 'revocó el primer frame antes de tiempo');
  const vivos = timers.filter((t) => t.fn);
  assert.equal(vivos.length, 1, `quedaron ${vivos.length} temporizadores`);
  vivos[0].fn();
  assert.equal(frames.length, 2, 'no pidió el segundo frame');
  activo = false;
  frames[1].soltar({ ok: true, status: 200, blob: async () => ({}) });
  await flush();
  assert.deepEqual(revocados, ['blob:2', 'blob:1'], `revocó ${revocados.join(', ')}`);
  assert.equal(eventos.filter((e) => e[0] === 'off').length, 1, 'el listener de visibilidad siguió');
  assert.ok(raiz);
});

await pendiente('el puente toma la generación al hacer clic', async () => {
  const texto = readFileSync(join(raizRepo, 'web/src/arranque.js'), 'utf8');
  assert.match(texto, /accion\(\) \{\s*const en = generation/);
});

if (rojos.length) throw new Error(rojos.length + ' casos en rojo:\n' + rojos.join('\n'));

console.log('camara_ciclo_test: ok');
