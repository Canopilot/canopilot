// Ciclo de Gráficos sin navegador: entrar, salir y volver con consultas en vuelo. Uso: node test/graficos_ciclo_test.mjs
// La generación es el global de comun-app.js (libre en graficos.mjs): aquí se maneja con globalThis.generation.
import assert from 'node:assert/strict';
import { importarGraficos } from './fuente_graficos.mjs';

const { crearGraficos } = await importarGraficos();

// Globales del navegador que graficos.mjs lee directo (no vienen por servicios).
globalThis.document ??= { activeElement: null, createElementNS: () => ({}) };
globalThis.localStorage ??= { getItem: () => null, setItem() {}, removeItem() {} };

const pendientes = [];
const detener = (servicios) => { if (servicios.timer !== null) clearInterval(servicios.timer); servicios.timer = null; };
const pendiente = (nombre, motivo) => pendientes.push(`${nombre} — ${motivo}`);

function diferido() {
  let resolver;
  const promise = new Promise((r) => { resolver = r; });
  return { promise, resolver };
}

// Estado mínimo del master: una señal de un punto y un catálogo que el test puede cambiar por visita.
function respuestasMaster(catalogo) {
  return {
    state: { room: 'Sala', time: { valid: true, epoch: 1_700_000_000 }, sensors: [{ key: 'clima/temp' }], outputs: [], phase: 'vege' },
    data: { keys: ['clima/temp'], catalog: catalogo },
    views: { views: [] },
    phases: { phases: [] },
    controllers: { controllers: [] },
    devices: { devices: [] },
  };
}

// Servicios con los nombres que graficos.mjs desestructura. La pintura se registra por generación
// igual que renderApp de comun-app.js: si la generación ya no es la vigente, no pinta.
function crearServicios(respuestas, pintados) {
  const api = async (nombre) => {
    const r = respuestas[nombre];
    return typeof r === 'function' ? r() : r;
  };
  const nodo = () => new Proxy(function () {}, {
    get: (t, k) => (k === Symbol.toPrimitive ? () => '' : k === 'then' ? undefined : (t[k] ??= nodo())),
    set: (t, k, v) => { t[k] = v; return true; },
    apply: () => nodo(),
  });
  return {
    $: () => nodo(), h: () => nodo(), api, IDIOMA: 'es', L: (es) => es, T: {}, VARS: {},
    BANDA_DE_FABRICA: {}, ayuda: () => nodo(), causa: () => '', conUnidad: (v) => String(v), enlacesDeSalidas: () => [],
    escribirPreferencias() {}, field: () => nodo(), fmt: (v) => String(v), go() {}, inicial: (s) => s, insigniaFranja: () => nodo(),
    leerPreferencias: () => ({ vistas: [], ultima: null }), lugarDe: () => '', nombreClave: (s) => s, nombreFase: (n) => n,
    nombreMedicion: (s) => s, nombrePunto: (s) => s, nombreSalidaVisible: (s) => s, nombresSalidas: () => new Map(),
    nombresSensores: () => new Map(), objetivoDeFase: () => null, p2: () => '', prendidoApagado: () => 'Prendido',
    nombresPuntosVisibles: Object.create(null), location: { hash: '#graficos', pathname: '/', search: '' },
    STATE_MS: 60_000, timer: null,
    renderApp(gen, ...hijos) { if (gen === globalThis.generation) pintados.push({ gen, hijos: hijos.length }); },
    salidaDisponible: () => true, segs: (s) => `${s}s`, sumFlecha: () => nodo(), text: () => nodo(), toast() {},
    topeSenales: () => 16, topeVistas: () => 12, variableDe: (k) => k.slice(k.lastIndexOf('/') + 1),
    hashAncla: (...p) => '#' + p.join('/'), textoHistorial: () => '', puntosComparables: () => [],
    // Último recurso de puntoGeneral (estado-salidas.js) sin virtuales: el primer punto. Este test no asevera cuál es.
    puntoGeneral: (puntos) => puntos[0], icono: () => nodo(),
  };
}

// Caso 1: una consulta de una visita abandonada que vuelve tarde no pinta ni toca el estado de la visita nueva.
{
  globalThis.generation = 1;
  const pintados = [];
  const lenta = diferido();
  let llamadas = 0;
  const respuestas = respuestasMaster(null);
  respuestas.devices = () => (++llamadas === 1 ? lenta.promise : { devices: [] });
  const servicios = crearServicios({ ...respuestas, devices: respuestas.devices }, pintados);
  const graficos = crearGraficos(servicios);

  const visitaVieja = graficos.pintar(1);       // queda esperando la consulta lenta
  globalThis.generation = 2; graficos.salir();   // el usuario cambió de pantalla
  respuestas.devices = { devices: [] };
  await graficos.pintar(2);                      // vuelve a Gráficos
  const pintadosNuevos = pintados.filter((p) => p.gen === 2).length;
  assert(pintadosNuevos > 0, 'la visita que vuelve no pintó');
  lenta.resolver({ devices: [{ links: [] }] });
  await visitaVieja;
  assert(!pintados.some((p) => p.gen === 1), 'la visita abandonada pintó después de volver');
  detener(servicios);
  console.log('ok: consulta que vuelve tras cambiar de pantalla no pisa la visita nueva');
}

// Caso 2: la respuesta tardía de la visita abandonada no cambia el catálogo que usa la visita nueva.
{
  globalThis.generation = 10;
  const pintados = [];
  const tardio = diferido();
  const respuestas = respuestasMaster([]);
  const servicios = crearServicios(respuestas, pintados);
  const graficos = crearGraficos(servicios);
  // La primera visita espera el índice de datos (su primera pedida); el catálogo que trae es el «viejo».
  let pedidasData = 0;
  respuestas.data = () => (++pedidasData === 1 ? tardio.promise : { keys: ['clima/temp'], catalog: [] });
  const vieja = graficos.pintar(10);
  for (let i = 0; i < 10 && pedidasData === 0; i++) await Promise.resolve();
  assert.equal(pedidasData, 1, 'la visita abandonada no llegó a pedir los datos antes de salir');
  globalThis.generation = 11; graficos.salir();
  await graficos.pintar(11);
  const metaAntes = JSON.stringify(graficos.sesion.meta);
  tardio.resolver({ keys: ['viejo/temp'], catalog: [{ key: 'viejo/temp', point: 'viejo', label: 'Viejo' }] });
  await vieja;
  assert.equal(JSON.stringify(graficos.sesion.meta), metaAntes, 'la visita abandonada cambió el catálogo de la visita nueva');
  detener(servicios);
  console.log('ok: la respuesta tardía no escribe en el estado de la visita nueva');
}

pendiente('pintado de la consulta vuelta con cursor y rango fijo', 'los casos del test de la v1 usan la API pantalla(), no existe en 0.9; cubrir en test/web (08-graficos)');
// Caso 3: salir descarta el intervalo de refresco propio en Node.
{
  globalThis.generation = 20;
  const pintados = [];
  const respuestas = respuestasMaster(null);
  const servicios = crearServicios(respuestas, pintados);
  const graficos = crearGraficos(servicios);
  const clearOriginal = globalThis.clearInterval;
  let intervaloLimpiado = null;
  globalThis.clearInterval = (id) => { intervaloLimpiado = id; clearOriginal(id); };
  try {
    await graficos.pintar(20);
    const intervalo = servicios.timer;
    assert.notEqual(intervalo, null, 'la entrada a Gráficos no creó el intervalo');
    graficos.salir();
    assert.equal(intervaloLimpiado, intervalo, 'salir no limpió su intervalo');
    assert.equal(servicios.timer, null, 'salir no descartó el timer del servicio');
  } finally {
    globalThis.clearInterval = clearOriginal;
    detener(servicios);
  }
  console.log('ok: salir descarta su intervalo de refresco');
}

console.log(`pendiente (${pendientes.length}):`);
for (const p of pendientes) console.log('  - ' + p);
