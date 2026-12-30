// Master falso de la muestra (sitio/): contesta /cp/api como el master real, sin red. Lo que casi no cambia sale de
// GRABADO (lo que contestó el master del simulador a su web, tools/sitio_grabar.mjs); lo vivo (estado, historial,
// controladores, equipos) sale de la sala simulada (cuarto.js). Las órdenes y los cambios de configuración se aplican
// a la sala y a la grabación en memoria: nada se guarda, y al recargar vuelve a empezar.
// Va antes que la web del master (tools/sitio.mjs lo pone al principio del <head>), así la web usa este fetch. Si la
// página está adentro de la portada, le cuenta cada segundo de la sala y recibe sus órdenes por postMessage.
(() => {
'use strict';
const G = structuredClone(GRABADO.get);
const clon = (x) => structuredClone(x);
const dos = (n) => String(n).padStart(2, '0');
const fecha = (ms) => { const d = new Date(ms); return `${d.getFullYear()}-${dos(d.getMonth() + 1)}-${dos(d.getDate())}`; };
const DIA = 86400e3;

// El tema lo puede pedir la portada (?tema=claro|oscuro) antes de que la web lea el suyo.
const pedido = new URLSearchParams(location.search).get('tema');
if (pedido === 'claro' || pedido === 'oscuro') try { localStorage.setItem('cp-tema', pedido); } catch { /* sin almacenamiento */ }

// Las fechas grabadas se corren a hoy: el ciclo empezó hace tantos días como cuando se grabó.
const grabadoEl = new Date(G.state.time.local.slice(0, 10) + 'T12:00').getTime();
const corrimiento = Math.round((new Date(fecha(Date.now()) + 'T12:00').getTime() - grabadoEl) / DIA);
(function correr(x) {
  for (const [k, v] of Object.entries(x)) {
    if (typeof v === 'string' && /^\d{4}-\d{2}-\d{2}$/.test(v)) x[k] = fecha(new Date(v + 'T12:00').getTime() + corrimiento * DIA);
    else if (v && typeof v === 'object') correr(v);
  }
})(G);
// Las luces prendieron hace unas horas: la muestra se ve de día a cualquier hora (todas las fases prenden a la misma hora).
const prenden = dos((new Date().getHours() + 19) % 24) + ':00';
for (const p of G.phases.phases) p.lights_on = prenden;
// Como la tendría armada alguien: «Estoy en la sala» con la mano y, en Estado, las luces y el deshumidificador a la
// vista (las demás, en «Más salidas»).
for (const a of G.shortcuts.shortcuts) if (a.id === 'presencia') a.icon ??= 'mano';
G.views.pantalla.salidas ??= ['potencia/luces', 'potencia/deshumidificador'];

const salidas = {};
for (const d of G.devices.devices) for (const l of d.links || []) if (l.role && G.state.outputs.some((o) => o.key === l.key)) salidas[l.key] = l.role;
const cuarto = Cuarto.crear({salidas, controladores: G.controllers, fases: G.phases, programas: G['irrigation/programs'],
  primeS: G.room.prime_s, atajos: G.shortcuts, ahora: Date.now()});
const reconfigurar = () => cuarto.configurar({controladores: G.controllers.controllers, fases: G.phases,
  programas: G['irrigation/programs'].zones, primeS: G.room.prime_s, atajos: G.shortcuts.shortcuts});
const ahoraS = () => Math.floor(cuarto.t / 1000);
// Lo que se provoca desde la portada se ve en segundos: la sala corre a ×RAPIDO hasta que se ve qué hizo el master
// (minutos de sala medidos en cada orden) y después vuelve a tiempo real. Su reloj queda adelantado lo que se aceleró.
const RAPIDO = 10;
let adelanto = 0, rapidoHasta = 0, ultimoReal = Date.now();
const ahora = () => {
  const real = Date.now();
  if (cuarto.t < rapidoHasta) adelanto += (real - ultimoReal) * (RAPIDO - 1);
  ultimoReal = real;
  return real + adelanto;
};
const acelerar = (minutos) => { ahora(); rapidoHasta = Math.max(rapidoHasta, cuarto.t + minutos * 60e3); };
const hoy = () => Cuarto.diaLocal(cuarto.t);

// ------------------------------------------------------------------------------------------------- GET /state
const redondeo = (k, v) => k.endsWith('/co2') ? Math.round(v) : k.endsWith('/vpd') ? Math.round(v * 1000) / 1000 : Math.round(v * 100) / 100;
const minutosDesde = (min) => cuarto.minutos.filter((m) => m.m >= Math.floor(cuarto.t / 60e3) - min);
function duty24(clave) {
  const lado = () => ({on_s: 0, covered_s: 0, pct: null}), out = {day: lado(), night: lado(), unknown: lado()};
  for (const m of minutosDesde(1440)) {
    const x = out[m.dia ? 'day' : 'night'];
    x.on_s += m.on[clave] || 0;
    x.covered_s += m.n;
  }
  for (const x of Object.values(out)) x.pct = x.covered_s ? Math.round(x.on_s / x.covered_s * 100) : null;
  return out;
}
function dutyHora(clave) {
  const ms = minutosDesde(60), n = ms.reduce((a, m) => a + m.n, 0);
  return n ? Math.round(ms.reduce((a, m) => a + (m.on[clave] || 0), 0) / n * 1000) / 10 : null;
}
function salidasEstado() {
  const t = cuarto.t, edad = cuarto.edad();
  return G.state.outputs.map((tpl) => {
    const o = cuarto.salidas.get(tpl.key);
    if (!o) return tpl;
    const m = cuarto.manuales.get(tpl.key), manual = !!m && (m.hasta === null || m.hasta > t);
    const quedan = manual && m.hasta !== null ? Math.ceil((m.hasta - t) / 1000) : null;
    const modo = o.on ? m?.cmd?.mode || 'cool' : 'off';
    const reportado = {...tpl.reported, on: o.on, on_age_s: edad};
    if (tpl.climate) Object.assign(reportado, {mode: modo, mode_age_s: edad});
    if (tpl.dimmable) Object.assign(reportado, {level: o.on ? 100 : 0, level_age_s: edad});
    const id = o.owner === 'atajo' ? o.atajo : null;
    // Contrato del master: si la última orden fue de un atajo que ya no rige, command y effective_command son null.
    const retirada = !!o.atajo && o.owner !== 'atajo';
    return {...tpl, on: o.on, owner: o.owner, cause: o.cause, since_s: Math.round((t - o.desde) / 1000), manual,
      manual_remaining_s: quedan, manual_until_s: quedan === null ? null : ahoraS() + quedan, observed: o.on,
      duty_24h: duty24(tpl.key), starts_today: o.arranques, manual_cmd: manual ? m.cmd : null, reported: reportado,
      command: retirada ? null : o.owner ? {...tpl.command, on: o.on, cause: id ? 'atajo:' + id : o.cause,
        ...(id ? {origin: 'shortcut', origin_id: id} : {})} : tpl.command,
      effective_command: retirada ? null : o.owner ? {...tpl.effective_command, on: o.on, ...(tpl.climate ? {mode: modo} : {})} : tpl.effective_command};
  });
}
const flujo = (z) => G['irrigation/programs'].zones.find((x) => x.zone === z)?.flow_ml_min || 0;
const ml = (z, s) => flujo(z) > 0 ? s * flujo(z) / 60 : null;
function riego() {
  const r = cuarto.riego, de = cuarto.corridas.filter((x) => x.dia === hoy()), m = Cuarto.minutoDelDia(cuarto.t);
  const porZona = {};
  for (const x of de) porZona[x.zone] = (porZona[x.zone] || 0) + x.s;
  const ultima = cuarto.corridas.findLast((x) => x.completed);
  const corridos = new Set(de.filter((x) => x.origin === 'programa').map((x) => x.zone + '|' + x.at));
  return {...G.state.irrigation, running: !!r, zone: r ? r.zona : 0, queued: cuarto.cola.length, stage: r ? r.etapa : 'idle',
    pausa_s: null, minutes: r ? r.s / 60 : null, remaining_s: r ? cuarto.restanteRiego() : 0,
    total_remaining_s: cuarto.restanteRiego() + cuarto.cola.reduce((a, p) => a + p.s + 4, 0), test: null,
    queue: cuarto.cola.map((p) => ({zone: p.zona, minutes: p.s / 60})),
    last: ultima ? {zone: ultima.zone, seconds: ultima.s} : null,
    today_zones: Object.entries(porZona).map(([z, s]) => ({zone: Number(z), s, ml: ml(Number(z), s)})),
    today: de.map((x) => ({zone: x.zone, at: x.at, s: x.s, ml: ml(x.zone, x.s), origin: x.origin, completed: x.completed})),
    next: cuarto.turnos().filter(([min, z]) => min > m && !corridos.has(z + '|' + Cuarto.hhmm(min)))
      .map(([min, z, s]) => ({zone: z, at: Cuarto.hhmm(min), s, ml: ml(z, s)})),
    program_note: null};
}
function progreso() {
  const dias = (desde) => Math.round((new Date(fecha(cuarto.t) + 'T12:00') - new Date(desde + 'T12:00')) / DIA);
  const activa = G.phases.phases.find((p) => p.name === G.phases.active);
  const entradas = G.phases.cycle || [];
  const fase = activa?.started_on ? {started_on: activa.started_on, day: dias(activa.started_on) + 1, week: Math.floor(dias(activa.started_on) / 7) + 1}
    : {started_on: null, day: null, week: null};
  const ciclo = entradas.length ? {started_on: entradas[0].started_on, day: dias(entradas[0].started_on) + 1,
    week: Math.floor(dias(entradas[0].started_on) / 7) + 1,
    entries: entradas.map((e, i) => ({...e, days: i + 1 < entradas.length ? dias(e.started_on) - dias(entradas[i + 1].started_on) : dias(e.started_on) + 1}))}
    : {started_on: null, day: null, week: null, entries: []};
  return {fase, ciclo};
}
function estado() {
  cuarto.hasta(ahora());
  const s = clon(G.state), t = cuarto.t, lz = cuarto.luz(), a = cuarto.atajoActivo && cuarto.atajoActivo.hasta > t ? cuarto.atajoActivo : null;
  const d = new Date(t), {fase, ciclo} = progreso();
  s.time = {valid: true, est: false, epoch: ahoraS(), local: `${fecha(t)} ${dos(d.getHours())}:${dos(d.getMinutes())}`};
  s.room = G.room.id;
  s.sd = true;
  s.storage = {kind: 'sd', ok: true, last_error: null};
  s.phase = G.phases.active;
  s.phase_progress = fase;
  s.cycle = ciclo;
  s.light = {mode: 'schedule', state: lz.on ? 'on' : 'off', next_on_s: lz.proxOn, next_off_s: lz.proxOff};
  s.sensors = s.sensors.map((x) => {
    if (x.key.endsWith('_duty')) return {...x, value: dutyHora(x.key.slice(0, -5)), age_s: 0};
    const v = cuarto.lecturas[x.key];
    return v === undefined ? x : {...x, value: redondeo(x.key, v), age_s: x.derived ? 0 : cuarto.edad()};
  });
  s.outputs = salidasEstado();
  s.controllers = cuarto.controles.map((k) => ({id: k.id, variable: k.variable, active: k.active, why: k.why,
    no_data: k.why === 'no_data', value: k.value, target: k.target}));
  s.irrigation = riego();
  s.shortcut = a ? {active: true, id: a.id, name: a.name, actions: a.actions, until_epoch: Math.floor(a.hasta / 1000),
    remaining_s: Math.ceil((a.hasta - t) / 1000)} : {active: false, id: '', name: '', actions: [], until_epoch: null, remaining_s: 0};
  s.co2_guard = {...s.co2_guard, max_ppm: G.settings.co2_max_ppm, rise_ppm_min: G.settings.co2_rise_ppm_min};
  return s;
}

// ----------------------------------------------------------------------------------------------- GET /history
// Lo que guarda la sala por minuto se reparte en los baldes que pide el gráfico, con las mismas estadísticas que
// master_historial.cpp: [inicio, promedio, mín, máx, n, muestras, cobertura, peso, derivadas].
const CORRIDO = {'clima1/sht4x_44/temp': 0.165, 'clima2/sht4x_44/temp': -0.165, 'clima1/sht4x_44/rh': -0.85, 'clima2/sht4x_44/rh': 0.85};
function deMinuto(clave, m) {
  const [lugar, variable] = [clave.slice(0, clave.lastIndexOf('/')), clave.slice(clave.lastIndexOf('/') + 1)];
  if (variable === 'co2') return m.v['clima/co2'];
  const base = lugar === 'clima' ? '' : lugar;
  const t = m.v['clima/temp'], rh = m.v['clima/rh'];
  if (!t || !rh) return null;
  const ct = CORRIDO[base + '/temp'] || 0, crh = CORRIDO[base + '/rh'] || 0;
  if (variable === 'temp') return t.map((x) => x + ct);
  if (variable === 'rh') return rh.map((x) => x + crh);
  if (variable === 'vpd') return [Cuarto.vpd(t[0] + ct, rh[0] + crh), Cuarto.vpd(t[1] + ct, rh[2] + crh), Cuarto.vpd(t[2] + ct, rh[1] + crh)];
  return null;
}
const estad = () => ({avg: null, min: null, max: null, n: 0, samples: 0, coverage_s: 0, suma: 0});
function sumar(e, [avg, min, max]) {
  e.suma += avg; e.n++; e.samples++; e.coverage_s += 60;
  e.min = e.min === null ? min : Math.min(e.min, min);
  e.max = e.max === null ? max : Math.max(e.max, max);
}
const cerrar = (e) => { const {suma, ...r} = e; return {...r, avg: e.n ? suma / e.n : null}; };
function historia(q) {
  cuarto.hasta(ahora());
  const claves = (q.get('keys') || '').split(',').filter(Boolean).slice(0, 16);
  const stats = q.get('stats') === '1', observadas = q.get('observed') === '1';
  const fijo = q.has('from') && q.has('to'), horas = fijo ? 0 : Number(q.get('hours')) || 24;
  const to = fijo ? Number(q.get('to')) : ahoraS(), from = fijo ? Number(q.get('from')) : to - horas * 3600;
  const ancho = fijo ? Math.max(60, Math.ceil((to - from) / 360)) : (to - from) / 360;
  const minutos = cuarto.minutos.filter((m) => m.m * 60 >= from && m.m * 60 + 60 <= to);
  const series = {}, seleccion = {}, ciclo = {};
  for (const k of claves) {
    const baldes = new Map(), sel = estad(), cic = {day: estad(), night: estad(), unknown: estad()};
    for (const m of minutos) {
      const v = deMinuto(k, m);
      if (!v) continue;
      const i = Math.floor((m.m * 60 - from) / ancho);
      if (!baldes.has(i)) baldes.set(i, estad());
      sumar(baldes.get(i), v); sumar(sel, v); sumar(cic[m.dia ? 'day' : 'night'], v);
    }
    const derivada = k.split('/').length === 2;
    series[k] = [...baldes].sort((a, b) => a[0] - b[0]).map(([i, b]) => {
      const inicio = Math.round(from + i * ancho), x = cerrar(b);
      return stats ? [inicio, x.avg, x.min, x.max, x.n, x.samples, x.coverage_s, x.coverage_s, derivada ? x.samples : 0] : [inicio, x.avg];
    });
    const s = cerrar(sel);
    seleccion[k] = {...s, weight: s.coverage_s, derived_samples: derivada ? s.samples : 0};
    ciclo[k] = Object.fromEntries(Object.entries(cic).map(([lado, e]) => [lado, cerrar(e)]));
  }
  const eventos = cuarto.eventos.filter((e) => e[0] >= from && e[0] <= to && (observadas || e[4] !== 'observed'));
  const out = {hours: horas, from, to, bucket_s: Math.round(ancho), events: eventos, series};
  if (!stats) return out;
  const fase = G.phases.phases.find((p) => p.name === G.phases.active);
  const controles = G.controllers.controllers.map((c) => { const x = {...c}; delete x.today; return x; });
  return {...out, contexts: [{at: from, utc_offset_s: -new Date(cuarto.t).getTimezoneOffset() * 60, phase: fase, controllers: {controllers: controles}}],
    cycle_stats: ciclo, selection_stats: seleccion};
}

// ------------------------------------------------------------------------------------------------ otras lecturas
function controladores() {
  return {controllers: G.controllers.controllers.map((c) => {
    const k = cuarto.controles.find((x) => x.id === c.id), h = k?.hoy;
    return {...c, today: h ? {day_in: h.day_in, day_total: h.day_total, night_in: h.night_in, night_total: h.night_total} : c.today};
  })};
}
const SENAL = {clima1: -58, clima2: -63, co2: -55, potencia: -61, riego: -67};
function dispositivos() {
  const d = clon(G.devices), s = ahoraS();
  for (const x of d.devices) Object.assign(x, {last_seen_age_s: cuarto.edad(), last_seen_epoch: s - cuarto.edad(),
    rssi_dbm: SENAL[x.id] ?? -60, rssi_age_s: 20 + cuarto.edad()});
  return d;
}
function datos(clave) {
  return {key: clave, samples: cuarto.minutos.slice(-360).map((m) => [m.m * 60, deMinuto(clave, m)?.[0]]).filter((x) => Number.isFinite(x[1]))};
}
// Los segundos de válvula de hoy, de lo observado; sin caudal ni tubo anotados, como un master recién configurado.
function usoCo2() {
  const clave = Object.entries(cuarto.config.salidas).find(([, rol]) => rol === 'co2_valvula')?.[0];
  const hoy = new Date(cuarto.t).setHours(0, 0, 0, 0) / 1000;
  let desde = null, abierta = 0;
  for (const e of cuarto.eventos) {
    if (e[1] !== clave || e[4] !== 'observed') continue;
    if (e[2] === 'on') desde ??= Math.max(e[0], hoy);
    else if (desde !== null) { abierta += Math.max(0, e[0] - desde); desde = null; }
  }
  return {gas: !!clave, flow_l_min: null, today: {valve_s: abierta, liters: null}, tube: null};
}
function leer(ruta, q) {
  if (ruta === 'state') return [200, estado()];
  if (ruta === 'history') return [200, historia(q)];
  if (ruta === 'controllers') return [200, controladores()];
  if (ruta === 'devices') return [200, dispositivos()];
  if (ruta === 'data' && q.has('key')) return [200, datos(q.get('key'))];
  if (ruta === 'time') return [200, estado().time];
  if (ruta === 'co2/usage') return [200, usoCo2()];
  if (ruta === 'ping') return [200, {ok: true}];
  if (ruta === 'backup') return [200, {version: G.state.version, ...Object.fromEntries(['controllers', 'rules', 'phases', 'virtuals', 'shortcuts', 'tasks', 'views', 'room'].map((k) => [k, G[k]]))}];
  const grabada = G[ruta + (q.toString() ? '?' + q : '')] ?? G[ruta];
  if (grabada !== undefined) return [200, clon(grabada)];
  console.warn('[muestra] GET sin grabar: ' + ruta);
  return [404, {ok: false, error: 'La muestra no tiene ' + ruta}];
}

// ----------------------------------------------------------------------------------------------------- POST
const ok = (extra) => [200, {ok: true, ...extra}];
const es = (t) => 0.61094 * Math.exp(17.625 * t / (t + 243.04));
// Lo que el master deriva de cada lado de una fase: la HR de un VPD o el VPD de una HR.
function derivar(lado) {
  if (!lado || !Number.isFinite(lado.temp)) return lado;
  if (Number.isFinite(lado.vpd)) return {...lado, derived_rh: Math.round(1000 * (1 - lado.vpd / es(lado.temp))) / 10};
  if (Number.isFinite(lado.rh)) return {...lado, derived_vpd: Math.round(100 * Cuarto.vpd(lado.temp, lado.rh)) / 100};
  return lado;
}
function escribir(ruta, b = {}) {
  switch (ruta) {
    case 'manual':
      if (!cuarto.salidas.has(b.output)) return [400, {ok: false, error: 'salida desconocida'}];
      cuarto.manual(b.output, !!b.on, Number(b.minutes) || 0, Object.fromEntries(['mode', 'temp', 'level'].filter((k) => b[k] !== undefined).map((k) => [k, b[k]])));
      return ok();
    case 'manual/extend': {
      cuarto.extender(b.key, Number(b.minutes) || 15);
      const m = cuarto.manuales.get(b.key), quedan = m && m.hasta ? Math.ceil((m.hasta - cuarto.t) / 1000) : null;
      return ok({key: b.key, manual_remaining_s: quedan, manual_until_s: quedan === null ? null : ahoraS() + quedan});
    }
    case 'auto': cuarto.auto(b.output); return ok();
    case 'irrigate': return ok(cuarto.regar(Number(b.zone) || 1, Number(b.seconds) || 60, 'manual'));
    case 'irrigate/stop': cuarto.pararRiego(); return ok();
    case 'shortcut': return cuarto.atajo(b.id, b.minutes) ? ok() : [404, {ok: false, error: 'atajo desconocido'}];
    case 'shortcut/stop': cuarto.finAtajo(); return ok();
    case 'controllers': G.controllers = {controllers: b.controllers || []}; reconfigurar(); return ok();
    case 'phases': {
      const antes = new Map(G.phases.phases.map((p) => [p.name, p]));
      G.phases.phases = (b.phases || []).map((p) => ({...p, started_on: antes.get(p.name)?.started_on ?? null, day: derivar(p.day), night: derivar(p.night)}));
      reconfigurar();
      return ok();
    }
    case 'phases/activate': {
      const p = G.phases.phases.find((x) => x.name === b.name);
      if (!p) return [404, {ok: false, error: 'fase desconocida'}];
      G.phases.active = p.name; p.started_on = fecha(cuarto.t);
      G.phases.cycle = b.new_cycle ? [{phase: p.name, started_on: p.started_on}] : [...(G.phases.cycle || []), {phase: p.name, started_on: p.started_on}];
      reconfigurar();
      return ok();
    }
    case 'phases/schedule': G.phases.scheduled = b.scheduled === null ? null : b; return ok();
    case 'phases/rename': {
      // Como el master: el nombre nuevo pasa a todo lo que nombra la fase.
      const de = b.from, a = String(b.to ?? '').trim(), fases = G.phases.phases;
      if (!fases.some((p) => p.name === de)) return [404, {ok: false, error: 'no existe esa fase'}];
      if (!a) return [400, {ok: false, error: 'falta el nombre nuevo'}];
      if (a !== de && fases.some((p) => p.name === a)) return [409, {ok: false, error: 'ya hay una fase con ese nombre'}];
      const n = (x) => x === de ? a : x;
      for (const p of fases) { p.name = n(p.name); if (p.next) p.next = n(p.next); }
      G.phases.active = n(G.phases.active);
      if (G.phases.scheduled) G.phases.scheduled.name = n(G.phases.scheduled.name);
      for (const e of G.phases.cycle || []) e.phase = n(e.phase);
      for (const c of G.controllers.controllers || []) for (const t of c.targets || []) t.phase = n(t.phase);
      for (const r of G.rules?.rules || []) {
        for (const c of r.if || []) if (c.kind === 'phase') c.phase = n(c.phase);
        for (const x of r.do || []) if (x.kind === 'target' && x.phase) x.phase = n(x.phase);
      }
      const programas = G['irrigation/programs']?.phase_programs;
      if (programas && de in programas && a !== de) { programas[a] = programas[de]; delete programas[de]; }
      reconfigurar();
      return ok();
    }
    case 'phases/order': {
      const nombres = Array.isArray(b.names) ? b.names : [], porNombre = new Map(G.phases.phases.map((p) => [p.name, p]));
      if (nombres.length !== porNombre.size || new Set(nombres).size !== nombres.length || !nombres.every((x) => porNombre.has(x)))
        return [409, {ok: false, error: 'la lista no coincide con las fases guardadas'}];
      G.phases.phases = nombres.map((x) => porNombre.get(x));
      return ok();
    }
    case 'cycle':
      G.phases.cycle = b.new ? [{phase: G.phases.active, started_on: b.started_on || fecha(cuarto.t)}] : b.entries || G.phases.cycle;
      return ok();
    case 'irrigation/programs': G['irrigation/programs'] = {zones: b.zones || []}; G.room.programs = G['irrigation/programs'].zones; reconfigurar(); return ok();
    case 'shortcuts': G.shortcuts = {shortcuts: b.shortcuts || []}; reconfigurar(); return ok();
    case 'tasks': G.tasks = {tasks: b.tasks || []}; return ok({tasks: G.tasks.tasks});
    case 'views': G.views = {views: b.views || []}; return ok({views: G.views.views});
    case 'rules/enable': for (const r of G.rules.rules) if (r.id === b.id) r.enabled = !!b.enabled; return ok();
    case 'point-name': G.state.point_names[b.point] = b.name || undefined; return ok({point: b.point, name: b.name || ''});
    case 'backup': return ok({message: 'En la muestra el respaldo no se guarda'});
    case 'tasks/run': {
      // Como el master: la tarea guardada tiene que coincidir (nombre, path y body, sin importar el orden de las claves) con lo que se pide correr.
      const t = b.task || {}, guardada = (G.tasks?.tasks || []).find((x) => x.id === t.id);
      if (!guardada) return [409, {ok: false, error: 'la tarea ya no está', campo: 'task'}];
      const igual = (x, y) => x === y || (!!x && !!y && typeof x === 'object' && typeof y === 'object' &&
        Object.keys(x).length === Object.keys(y).length && Object.keys(x).every((k) => k in y && igual(x[k], y[k])));
      if (guardada.name !== t.name || guardada.path !== t.path || !igual(guardada.body, t.body))
        return [409, {ok: false, error: 'la tarea cambió', campo: 'task'}];
      if (guardada.path === 'manual') return escribir('manual', b.minutes === undefined ? guardada.body : {...guardada.body, minutes: b.minutes});
      if (guardada.path === 'irrigate') return escribir('irrigate', guardada.body);
      return [400, {ok: false, error: 'tarea no admitida en la muestra'}];
    }
    default:
      // rules, virtuals, room, settings, telegram, cameras y los ajustes de riego: se guardan tal cual en memoria.
      if (G[ruta] && typeof G[ruta] === 'object' && !Array.isArray(G[ruta]) && b && typeof b === 'object') Object.assign(G[ruta], b);
      return ok();
  }
}

// ------------------------------------------------------------------------------------------------------ fetch
const fetchReal = window.fetch.bind(window);
window.fetch = async (entrada, opciones = {}) => {
  const url = new URL(typeof entrada === 'string' ? entrada : entrada.url, location.href);
  const i = url.pathname.indexOf('/cp/api/');
  if (i < 0) return fetchReal(entrada, opciones);
  const ruta = url.pathname.slice(i + '/cp/api/'.length), metodo = (opciones.method || 'GET').toUpperCase();
  await new Promise((r) => setTimeout(r, 30 + Math.random() * 60));  // lo que tarda un master en la LAN
  if (opciones.signal?.aborted) throw new DOMException('Cortado', 'AbortError');
  let cuerpo;
  try { cuerpo = opciones.body ? JSON.parse(opciones.body) : undefined; } catch { return new Response('{"ok":false,"error":"JSON inválido"}', {status: 400}); }
  const [status, obj] = metodo === 'GET' ? leer(ruta, url.searchParams) : escribir(ruta, cuerpo);
  return new Response(JSON.stringify(obj), {status, headers: {'Content-Type': 'application/json'}});
};

// --------------------------------------------------------------------------------------------- la portada
// Cada segundo nuevo de la sala va a la portada (si la hay) con un resumen de lo que mira cada controlador.
const padre = window.parent !== window ? window.parent : null;
const aPadre = (m) => padre && padre.postMessage({fuente: 'cp-muestra', ...m}, '*');
const resumen = () => ({
  luz: cuarto.luz(), riego: !!cuarto.riego, atajo: cuarto.atajoActivo ? {id: cuarto.atajoActivo.id, nombre: cuarto.atajoActivo.name, hasta: cuarto.atajoActivo.hasta} : null,
  controles: cuarto.controles.map((k) => ({id: k.id, variable: k.variable, why: k.why, active: k.active, value: k.value, target: k.target,
    band: k.cfg.band, wait_s: k.cfg.wait_s, pulse_s: k.cfg.pulse_s, pulse_max_s: k.cfg.pulse_max_s, roles: k.cfg.outputs.map((o) => o.role)})),
  puerta: cuarto.puertaHasta > cuarto.t, deshuManual: cuarto.manuales.has('potencia/deshumidificador'),
  rapido: cuarto.t < rapidoHasta ? RAPIDO : 0,
});
let enviado = cuarto.t;
setInterval(() => {
  cuarto.hasta(ahora());
  const nuevos = cuarto.segundos.filter((x) => x.t > enviado);
  if (!nuevos.length) return;
  enviado = nuevos.at(-1).t;
  aPadre({tipo: 'segundos', segundos: nuevos, resumen: resumen()});
}, 500);
cuarto.alCambiar((aviso) => aPadre({tipo: 'aviso', aviso}));
window.addEventListener('message', (e) => {
  const m = e.data;
  if (!padre || e.source !== padre || !m || m.fuente !== 'cp-portada') return;
  if (m.tipo === 'hola') aPadre({tipo: 'todo', segundos: cuarto.segundos, avisos: cuarto.avisos, resumen: resumen()});
  else if (m.tipo === 'tema') document.documentElement.dataset.theme = m.tema === 'oscuro' ? 'dark' : 'light';
  else if (m.tipo === 'idioma' && (m.idioma === 'es' || m.idioma === 'en')) {
    if (document.documentElement.lang !== m.idioma) {
      try { localStorage.setItem('cp-web:idioma', JSON.stringify(m.idioma)); } catch { return; /* sin almacenamiento */ }
      location.reload();
    }
  }
  else if (m.orden === 'puerta') { cuarto.puerta(60); acelerar(4); }
  else if (m.orden === 'deshu') {
    const output = 'potencia/deshumidificador', prender = !cuarto.manuales.has(output);
    escribir(prender ? 'manual' : 'auto', prender ? {output, on: true} : {output});
    acelerar(3);
  }
  else if (m.orden === 'calor') { cuarto.calor(5, 15); acelerar(7); }
  // La orden se contesta ya: a ×10 la puerta dura 6 s, y en un equipo cargado puede pasar entera entre dos envíos.
  if (m.tipo === 'orden') aPadre({tipo: 'segundos', segundos: [], resumen: resumen()});
});
// master.html suelto (sin la portada): un panel chico para mover el aire de la sala y ver qué hace el master. Lo usan
// los recorridos de guias/ («Probalo antes de comprar»). En el idioma de la web: cp-web:idioma o el del navegador.
if (!padre) {
  let en = false;
  try { const i = JSON.parse(localStorage.getItem('cp-web:idioma')); en = i ? i === 'en' : !/^es\b/i.test(navigator.language || ''); } catch { /* sin almacenamiento */ }
  const poner = () => {
    const panel = document.createElement('div');
    panel.id = 'simulador';
    panel.setAttribute('role', 'group');
    panel.setAttribute('aria-label', en ? 'Simulated room' : 'Sala simulada');
    panel.style.cssText = 'position:fixed;right:8px;bottom:calc(env(safe-area-inset-bottom) + 76px);z-index:60;display:flex;' +
      'flex-wrap:wrap;gap:4px;align-items:center;max-width:150px;padding:4px 6px;border:1px solid var(--line, #888);' +
      'border-radius:10px;background:var(--surface, #fff);font-size:12px;box-shadow:0 2px 8px rgba(0,0,0,.25)';
    // Tocar el título pliega los botones: en un celular el panel no tapa la pantalla que se está mirando.
    const titulo = document.createElement('button');
    titulo.type = 'button';
    titulo.textContent = (en ? 'Simulator' : 'Simulador') + ' ▾';
    titulo.setAttribute('aria-expanded', 'true');
    titulo.style.cssText = 'width:100%;min-height:0;padding:2px;border:0;background:none;color:inherit;font:inherit;font-weight:700;text-align:left';
    titulo.addEventListener('click', () => {
      const abierto = titulo.getAttribute('aria-expanded') !== 'true';
      titulo.setAttribute('aria-expanded', String(abierto));
      titulo.textContent = (en ? 'Simulator' : 'Simulador') + (abierto ? ' ▾' : ' ▸');
      for (const b of panel.querySelectorAll('[data-simular]')) b.hidden = !abierto;
    });
    // la vuelta al sitio: master.html suelto no tiene otra
    const volver = document.createElement('a');
    volver.href = 'index.html';
    volver.textContent = '← Canopilot';
    volver.style.cssText = 'width:100%;padding:2px;color:inherit;font-weight:700;text-decoration:none';
    panel.append(titulo, volver);
    for (const [texto, variable, delta] of [[(en ? 'RH' : 'HR') + ' +5\u00a0%', 'rh', 5], [(en ? 'RH' : 'HR') + ' −5\u00a0%', 'rh', -5],
      ['T +1\u00a0°C', 't', 1], ['T −1\u00a0°C', 't', -1]]) {
      const b = document.createElement('button');
      b.type = 'button';
      b.className = 'ghost';
      b.style.cssText = 'min-height:0;padding:4px 6px;font-size:12px';
      b.textContent = texto;
      b.dataset.simular = variable + (delta > 0 ? '+' : '-');
      b.addEventListener('click', () => cuarto.cambiar(variable, delta));
      panel.append(b);
    }
    document.body.append(panel);
    if (matchMedia('(max-width:899px)').matches) titulo.click();   // en un celular arranca plegado
  };
  if (document.body) poner(); else document.addEventListener('DOMContentLoaded', poner);
}
window.cpMuestra = {cuarto, G};
})();
