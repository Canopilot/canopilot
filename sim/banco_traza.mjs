// Cierra la traza del banco: el POST de la regla, la fila action, el estado del master y el equipo falso.
// Uso: node sim/banco_traza.mjs <directorio de la corrida>
import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const dir = process.argv[2];
if (!dir) {
  console.error('uso: node sim/banco_traza.mjs <directorio>');
  process.exit(2);
}

const read = name => readFileSync(join(dir, name), 'utf8');
const json = name => JSON.parse(read(name));
const fallos = [];
const falla = (msg) => { fallos.push(msg); };

const REGLA = 'secar';
const SALIDA = 'potencia1/deshumidificador';
const CAUSA = 'regla:' + REGLA;
const ENTIDAD = 'switch/Salida 1';

function camposCsv(linea) {
  const campos = [];
  let actual = '';
  let comillas = false;
  for (let i = 0; i < linea.length; i++) {
    const c = linea[i];
    if (comillas) {
      if (c === '"') {
        if (linea[i + 1] === '"') { actual += '"'; i++; }
        else comillas = false;
      } else actual += c;
    } else if (c === '"') comillas = true;
    else if (c === ',') { campos.push(actual); actual = ''; }
    else actual += c;
  }
  campos.push(actual);
  return campos;
}

function filasCsv() {
  const archivos = readdirSync(join(dir, 'datos')).filter(n => n.endsWith('.csv') && !n.includes('log'));
  const filas = [];
  for (const nombre of archivos) {
    const texto = readFileSync(join(dir, 'datos', nombre), 'utf8');
    const lineas = texto.split(/\r?\n/).filter(Boolean);
    const cabecera = lineas.shift();
    if (cabecera !== 'ts,room,kind,id,value,cause,min,max,n') {
      falla('cabecera de ' + nombre + ': ' + cabecera);
      continue;
    }
    for (const linea of lineas) {
      const [ts, room, kind, id, value, cause, min, max, n] = camposCsv(linea);
      filas.push({ archivo: nombre, ts, room, kind, id, value, cause, min, max, n, linea });
    }
  }
  return { archivos, filas };
}

function rolesDe(doc) {
  const roles = [];
  const ver = (v) => {
    if (Array.isArray(v)) v.forEach(ver);
    else if (v && typeof v === 'object') {
      if (typeof v.key === 'string' && typeof v.role === 'string' && v.role !== '')
        roles.push({ key: v.key, role: v.role, entity: v.entity || '' });
      for (const hijo of Object.values(v)) ver(hijo);
    }
  };
  ver(doc);
  return roles;
}

function timing() {
  let texto;
  try { texto = read('timing.csv'); }
  catch { falla('falta timing.csv'); return []; }
  const lineas = texto.split(/\r?\n/);
  if (lineas.at(-1) === '') lineas.pop();
  const cabecera = lineas.shift();
  if (cabecera !== 'event,start_us,acquired_us,end_us,interval_us,tick_ms') {
    falla('cabecera de timing: ' + cabecera);
    return [];
  }
  const filas = [];
  for (const linea of lineas) {
    const [event, ...nums] = linea.split(',');
    if (nums.length !== 5) continue;
    const [start_us, acquired_us, end_us, interval_us, tick_ms] = nums.map(Number);
    if ([start_us, acquired_us, end_us, interval_us, tick_ms].some(n => !Number.isFinite(n))) continue;
    filas.push({ event, start_us, acquired_us, end_us, interval_us, tick_ms });
  }
  return filas;
}

const post = json('post-reglas.json');
const pedido = (post.rules || []).find(r => r.id === REGLA);
if (!pedido) falla('el POST no tiene la regla ' + REGLA);
else if (pedido.do?.[0]?.output !== SALIDA || pedido.do?.[0]?.on !== true)
  falla('el POST de ' + REGLA + ' no prende ' + SALIDA);

const otra = (post.rules || []).find(r => r.id === 'ventilar');
if (!otra || otra.do?.[0]?.output !== 'potencia1/ventilador')
  falla('falta la segunda regla, ventilar → potencia1/ventilador');

const { archivos, filas } = filasCsv();
const orden = filas.find(f => f.kind === 'action' && f.id === SALIDA && f.value === 'on' && f.cause === CAUSA);
if (!orden) falla('el CSV no tiene action ' + SALIDA + ' on ' + CAUSA);
// El alta deja un state off antes de la orden. La traza se queda con el prendido de después.
const estadoHist = filas.find(f => f.kind === 'state' && f.id === SALIDA && (f.value === 'on' || f.value === '1') &&
  (!orden || f.ts >= orden.ts));
if (!estadoHist) falla('el CSV no tiene state prendido de ' + SALIDA + ' después de la orden');

let master;
try { master = json('state.json'); }
catch (e) { falla('state.json: ' + e.message); }
const salida = master?.outputs?.find(o => o.key === SALIDA);
if (!salida) falla('el state no publica ' + SALIDA);
else {
  if (salida.command?.cause !== CAUSA)
    falla('command.cause es ' + JSON.stringify(salida.command?.cause) + ', se esperaba ' + CAUSA);
  if (salida.command?.on !== true) falla('command.on no es true');
  if (salida.reported?.on !== true) falla('reported.on no es true');
}

let equipo;
try { equipo = json('sim-state.json'); }
catch (e) { falla('sim-state.json: ' + e.message); }
if (equipo) {
  if (equipo.entities?.[ENTIDAD] !== 1) falla(ENTIDAD + ' en el falso: ' + JSON.stringify(equipo.entities?.[ENTIDAD]));
  if (!(equipo.commands >= 1)) falla('el falso no contó órdenes (commands=' + equipo.commands + ')');
}

let nodo;
try { nodo = json('nodo.json'); }
catch (e) { falla('nodo.json: ' + e.message); }
if (nodo && nodo.mode !== 'normal') falla('el nodo quedó en ' + nodo.mode);

let respaldo;
try { respaldo = json('canopilot-config.json'); }
catch (e) { falla('respaldo: ' + e.message); }
if (respaldo) {
  if (respaldo.format !== 'canopilot-config' || respaldo.version !== 1)
    falla('respaldo format/version: ' + respaldo.format + ' ' + respaldo.version);
  const plano = JSON.stringify(respaldo);
  for (const texto of [REGLA, 'ventilar', SALIDA, 'potencia1/ventilador', 'deshumidificador', 'ventilador']) {
    if (!plano.includes(texto)) falla('el respaldo no menciona ' + texto);
  }
}

let devices;
try { devices = json('devices.json'); }
catch (e) { falla('devices.json: ' + e.message); }
const roles = devices ? rolesDe(devices) : [];
for (const pedidoRol of [
  { key: SALIDA, role: 'deshumidificador' },
  { key: 'potencia1/ventilador', role: 'ventilador' },
]) {
  if (!roles.some(r => r.key === pedidoRol.key && r.role === pedidoRol.role))
    falla('devices.json no tiene ' + pedidoRol.key + ' como ' + pedidoRol.role);
}

const reloj = timing();
const http = reloj.filter(f => f.event === 'http_command');
const ticks = reloj.filter(f => f.event === 'tick' && f.interval_us > 0);
if (http.length < 1) falla('timing.csv no tiene http_command');

let stateAtajo;
try { stateAtajo = json('state-atajo.json'); }
catch (e) { falla('state-atajo.json: ' + e.message); }
const salidaAtajo = stateAtajo?.outputs?.find(o => o.key === SALIDA);
if (stateAtajo?.shortcut?.active !== true || stateAtajo.shortcut.id !== 'pausa')
  falla('Pausa no figura activa durante el atajo');
if (!salidaAtajo) falla('state-atajo no publica ' + SALIDA);
else {
  if (salidaAtajo.command?.on !== false) falla('durante el atajo command.on debe ser false');
  if (salidaAtajo.command?.cause !== 'atajo:pausa')
    falla('durante el atajo command.cause es ' + JSON.stringify(salidaAtajo.command?.cause));
  if (salidaAtajo.command?.origin !== 'shortcut' || salidaAtajo.command?.origin_id !== 'pausa')
    falla('durante el atajo el origen es ' + JSON.stringify(salidaAtajo.command?.origin) + ' ' +
      JSON.stringify(salidaAtajo.command?.origin_id));
}
const iAtajo = filas.findIndex(f => f.kind === 'action' && f.id === SALIDA && f.value === 'off' && f.cause === 'atajo:pausa');
const offAtajo = iAtajo >= 0 ? filas[iAtajo] : null;
if (!offAtajo) falla('el CSV no tiene action off atajo:pausa, legible como texto');
const bloqueada = filas.find(f => f.kind === 'event' && f.id === SALIDA && f.value === 'orden bloqueada por atajo' && f.cause === 'regla:secar');
if (!bloqueada) falla('mientras el atajo está activo la regla no figura bloqueada');
const vuelta = filas.slice(iAtajo + 1).find(f => f.kind === 'action' && f.id === SALIDA && f.value === 'on' && f.cause === 'regla:secar');
if (!vuelta) falla('después de vencer el CSV no tiene la vuelta on regla:secar');

let stateDespues;
try { stateDespues = json('state-despues.json'); }
catch (e) { falla('state-despues.json: ' + e.message); }
if (stateDespues && stateDespues.shortcut?.active !== false)
  falla('el atajo sigue activo después de vencer');
const salidaDespues = stateDespues?.outputs?.find(o => o.key === SALIDA);
if (salidaDespues?.command?.cause !== 'regla:secar')
  falla('después de vencer command.cause es ' + JSON.stringify(salidaDespues?.command?.cause));
if (salidaDespues?.command?.on !== true) falla('después de vencer command.on debe ser true');
if (salidaDespues?.command && ['origin', 'origin_id'].some(k => Object.hasOwn(salidaDespues.command, k)))
  falla('la orden de regla debe omitir origin y origin_id');

let comandosPrevios = equipo?.commands;
const equipoAtajo = {};
for (const [momento, valor] of [['atajo', 0], ['despues', 1]]) {
  try {
    const {commands, entities} = json('sim-' + momento + '.json');
    if (entities?.[ENTIDAD] !== valor || !(commands > comandosPrevios))
      falla('el equipo no confirmó ' + ENTIDAD + '=' + valor + ' en ' + momento);
    comandosPrevios = commands;
    equipoAtajo[momento] = {valor: entities?.[ENTIDAD], commands};
  } catch (e) { falla('sim-' + momento + '.json: ' + e.message); }
}

const traza = {
  sha: read('sha.txt').trim(),
  regla: REGLA,
  post: pedido || null,
  orden: orden ? { ts: orden.ts, kind: orden.kind, id: orden.id, value: orden.value, cause: orden.cause, archivo: orden.archivo } : null,
  estado_historial: estadoHist ? { ts: estadoHist.ts, kind: estadoHist.kind, id: estadoHist.id, value: estadoHist.value, cause: estadoHist.cause, archivo: estadoHist.archivo } : null,
  estado_master: salida ? {
    key: salida.key, on: salida.on, owner: salida.owner, cause: salida.cause,
    command_cause: salida.command?.cause ?? null, command_on: salida.command?.on ?? null,
    reported_on: salida.reported?.on ?? null,
  } : null,
  estado_equipo: equipo ? {
    id: equipo.id, mode: equipo.mode, commands: equipo.commands, entidad: ENTIDAD,
    valor: equipo.entities?.[ENTIDAD] ?? null,
  } : null,
  nodo: nodo || null,
  roles,
  reglas: (post.rules || []).map(r => ({ id: r.id, output: r.do?.[0]?.output, on: r.do?.[0]?.on })),
  respaldo: respaldo ? { format: respaldo.format, version: respaldo.version, archivo: 'canopilot-config.json' } : null,
  historial: { archivos, filas: filas.length, actions: filas.filter(f => f.kind === 'action').length },
  timing: { http_command: http.length, ticks: ticks.length, tick_interval_us_max: ticks.reduce((m, f) => Math.max(m, f.interval_us), 0) },
  atajo: {
    id: 'pausa',
    equipo: equipoAtajo,
    orden: offAtajo ? { ts: offAtajo.ts, kind: offAtajo.kind, id: offAtajo.id, value: offAtajo.value, cause: offAtajo.cause, archivo: offAtajo.archivo } : null,
    mientras: salidaAtajo ? {
      cause: salidaAtajo.command?.cause ?? null,
      origin: salidaAtajo.command?.origin ?? null,
      origin_id: salidaAtajo.command?.origin_id ?? null,
      on: salidaAtajo.command?.on ?? null,
    } : null,
    bloqueada: bloqueada ? { ts: bloqueada.ts, value: bloqueada.value, cause: bloqueada.cause } : null,
    vencido: stateDespues ? stateDespues.shortcut?.active === false : false,
    vuelta: vuelta ? { ts: vuelta.ts, kind: vuelta.kind, id: vuelta.id, value: vuelta.value, cause: vuelta.cause } : null,
    despues: salidaDespues ? {
      cause: salidaDespues.command?.cause ?? null,
      origin: salidaDespues.command?.origin ?? null,
      origin_id: salidaDespues.command?.origin_id ?? null,
      on: salidaDespues.command?.on ?? null,
    } : null,
  },
  enlaces: {
    post_salida: pedido?.do?.[0]?.output === SALIDA,
    orden_es_esa_salida: orden?.id === SALIDA && orden?.cause === CAUSA,
    master_repite_la_causa: salida?.command?.cause === CAUSA,
    equipo_prendido: equipo?.entities?.[ENTIDAD] === 1,
    historial_state: estadoHist?.id === SALIDA,
    respaldo: respaldo?.format === 'canopilot-config',
  },
};

writeFileSync(join(dir, 'traza.json'), JSON.stringify(traza, null, 2) + '\n');
if (fallos.length) {
  for (const f of fallos) console.error('traza: ' + f);
  process.exit(1);
}
console.log('traza: ' + CAUSA + ' → ' + ENTIDAD + ' en ' + (orden ? orden.archivo : '?'));
