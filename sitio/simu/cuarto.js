// Sala simulada de la muestra (sitio/): el clima de una sala chica y lo que decide el master, segundo a segundo y en
// tiempo real. Los controladores son los de components/cp_core/controller.cpp: higrostato y termostato con la banda
// como histéresis, y CO₂ por pulsos con espera de mezcla (pulso proporcional entre pulse_s y pulse_max_s); además, la
// consigna del aire (ver AIRE). La física
// es inventada: alcanza para que cada causa muestre su efecto en un par de minutos, no para predecir una sala real.
// No toca el DOM: lo usa el master falso (master.js), que lo arma con la configuración grabada del master real.
const Cuarto = (() => {
'use strict';

// Por segundo. Con luces, las lámparas calientan, las plantas transpiran (sube la HR) y consumen CO₂; de noche,
// respiran. El aire de afuera tira todo hacia lo suyo, y mucho más rápido con la puerta abierta.
const F = {
  tAfuera: [22, 22.5], rhAfuera: 50, co2Afuera: 420,
  tau: {t: 1500, rh: 2000, co2: 3600}, tauPuerta: {t: 90, rh: 90, co2: 40},
  luces: 0.0038,                // °C/s
  aire: 0.02, aireSeca: 0.019,  // °C/s y %HR/s con el aire enfriando
  aireHist: 0.15,               // el termostato propio del aire: enfría desde su consigna + 0,15 y corta en − 0,15
  aireSensor: [0.3, 0.3, 0.3],  // el canopy, más caliente que el sensor del aire: base, + con luces, + por °C de afuera sobre 21
  calorTarde: 1.5,              // °C que suma afuera a las 16 h (y resta a las 4 h)
  transpira: [0.009, 0.028],    // %HR/s de noche y de día
  deshumidificador: 0.105,                 // %HR/s
  riego: 0.03, riegoTau: 900,   // %HR/s que evapora el sustrato recién regado, y en cuánto se va
  acople: 1.8,                  // %HR que baja cuando la temperatura sube 1 °C
  consume: 0.2, respira: 0.1,   // ppm/s de día (a ~1000 ppm) y de noche
  inyecta: 20, mezcla: 11,      // ppm/s con la válvula abierta, y segundos que tarda en mezclarse
};
// El tope propio de la Potencia (co2_tope_hora, 120 s de fábrica): suma lo abierto en 61 baldes de 1 min y, al
// llegar, cierra la válvula aunque el master la pida.
const CO2_TOPE_HORA_S = 120;
const CO2_AFUERA = 400;  // kCo2AmbientPpm de cp_core: el pulso proporcional llega al máximo acá
// La consigna del aire (el nodo Aire): la regla de components/cp_core/aire_setpoint. Con la media del canopy fuera del
// objetivo de la franja ± banda, mueve la consigna de 1 a 2 °C, entre min y max; nunca apaga el aire. Los tiempos van
// acortados para la muestra (el master real revisa cada 30 min con la media de 15 y espera 30 a que se asiente la
// franja). Aprende el error de cada consigna por franja, no vuelve a una que no mejore al menos `mejora` y la vuelve a
// probar si el error crece más de `deriva`; sin emergencia ni vencimiento. Si el canopy está frío y el aire no enfrió
// en la ventana, subirla no cambia nada y la deja (NO_RESPONSE).
// Arranca en 24, como el aire cuando le vuelve la corriente.
const AIRE = {paso_s: 180, ventana_s: 120, puerta_s: 60, asentar_s: 600, banda: 0.4, mejora: 0.2, deriva: 0.3, pasoMax: 2,
  min: 20, max: 27, arranque: 24};
const SENSOR_S = 5;      // los nodos publican cada 5 s
// Cada sensor lee la sala con su corrimiento: los dos Clima no dan lo mismo.
const SENSORES = {
  'clima1/sht4x_44/temp': ['t', 0.18, 0.04], 'clima1/sht4x_44/rh': ['rh', -0.9, 0.25],
  'clima2/sht4x_44/temp': ['t', -0.15, 0.04], 'clima2/sht4x_44/rh': ['rh', 0.8, 0.25],
  'clima1/scd4x_62/co2': ['co2', 0, 4],
};
const ATAJO_ROL = {co2: 'co2_valvula', luz: 'luz', extractor: 'extractor', ventilador: 'ventilador'};

const vpd = (t, rh) => 0.61094 * Math.exp(17.625 * t / (t + 243.04)) * (1 - rh / 100);
const minutoDelDia = (ms) => { const d = new Date(ms); return d.getHours() * 60 + d.getMinutes(); };
const hhmm = (min) => String(Math.floor(min / 60) % 24).padStart(2, '0') + ':' + String(min % 60).padStart(2, '0');
const aMin = (s) => { const [h, m] = String(s).split(':').map(Number); return h * 60 + m; };
const diaLocal = (ms) => { const d = new Date(ms); return d.getFullYear() * 400 + d.getMonth() * 32 + d.getDate(); };

// Ruido reproducible (xorshift): con la misma semilla, la misma sala.
function azar(semilla) {
  let s = (semilla >>> 0) || 1;
  return () => { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; return (s >>> 0) / 4294967296; };
}

function crear({salidas, controladores, fases, programas, primeS, atajos, ahora, semilla = 7, historiaH = 30}) {
  const rnd = azar(semilla), ruido = () => rnd() + rnd() + rnd() - 1.5;
  const c = {
    t: ahora - historiaH * 3600e3, arranque: ahora, rolOn: {}, salidas: new Map(), controles: [], eventos: [], minutos: [], segundos: [],
    verdad: {t: 24.6, rh: 61, co2: 900}, nube: 0, co2Baldes: new Array(61).fill(0), co2Minuto: 0, humedadRiego: 0, puertaHasta: 0, calor: 0, calorHasta: 0,
    aire: {consigna: AIRE.arranque, frio: false, muestras: [], proximo: 0, aprendido: {}, reprueba: 0, quietaDesde: 0, franja: null, franjaDesde: 0},
    manuales: new Map(), atajoActivo: null, riego: null, cola: [], corridas: [], avisos: [],
    lecturas: {}, publicado: -1, config: null,
  };
  const oyentes = [];
  const avisar = (e) => { c.avisos.push(e); if (c.avisos.length > 200) c.avisos.shift(); oyentes.forEach((f) => f(e)); };

  // ---- configuración: la de GET /controllers, /phases y /irrigation/programs del master real
  function configurar(cfg) {
    c.config = {...c.config, ...cfg};
    const viejos = new Map(c.controles.map((x) => [x.id, x]));
    c.controles = c.config.controladores.map((k) => {
      const v = viejos.get(k.id);
      return {cfg: k, id: k.id, variable: k.variable, on: k.outputs.map(() => false), etapa: v?.etapa || 'idle', desde: v?.desde || 0,
        pulso: v?.pulso || 0, hoy: v?.hoy || {dia: diaLocal(c.t), day_in: 0, day_total: 0, night_in: 0, night_total: 0},
        why: 'no_data', active: false, value: null, target: null, minuto: -1};
    });
  }
  configurar({controladores: controladores.controllers, fases, programas: programas.zones, primeS, atajos: atajos.shortcuts, salidas});
  for (const clave of Object.keys(salidas)) c.salidas.set(clave, {on: false, owner: '', cause: '', atajo: null, desde: c.t, arranques: 0, diaArranques: diaLocal(c.t)});

  const faseActiva = () => c.config.fases.phases.find((p) => p.name === c.config.fases.active) || c.config.fases.phases[0];
  function luz(ms = c.t) {
    const f = faseActiva(), on0 = aMin(f.lights_on), dur = f.light_minutes, m = minutoDelDia(ms);
    const desde = (m - on0 + 1440) % 1440;
    const on = dur >= 1440 || (dur > 0 && desde < dur);
    const s = new Date(ms).getSeconds();
    const proxOn = dur <= 0 || dur >= 1440 ? null : ((1440 - desde) % 1440 || 1440) * 60 - s;
    const proxOff = dur <= 0 || dur >= 1440 ? null : on ? (dur - desde) * 60 - s : ((1440 - desde + dur) % 1440) * 60 - s;
    return {on, proxOn, proxOff};
  }
  // Objetivo de un controlador: el propio de la fase activa o, si no tiene, el de la fase. El CO₂ sólo usa el de día.
  function objetivo(k, luzOn) {
    const f = faseActiva(), propio = (k.cfg.targets || []).find((x) => x.phase === f.name);
    const lado = luzOn ? 'day' : 'night';
    // CO2 de noche (sólo llega acá con co2_night): el objetivo de noche y, vacío, el de día.
    if (propio && k.variable === 'co2') return Number.isFinite(propio[lado]) ? propio[lado] : propio.day;
    if (propio) return propio[lado];
    const d = f[lado] || {};
    return k.variable === 'temp' ? d.temp : k.variable === 'rh' ? d.rh ?? d.derived_rh : k.variable === 'vpd' ? d.vpd ?? d.derived_vpd : null;
  }

  // ---- lo que leen los sensores (cada nodo publica cada 5 s, con su ruido)
  function publicar() {
    const v = c.verdad;
    for (const [clave, [var_, corr, r]] of Object.entries(SENSORES)) c.lecturas[clave] = v[var_] + corr + r * ruido();
    for (const n of ['clima1', 'clima2']) c.lecturas[`${n}/sht4x_44/vpd`] = vpd(c.lecturas[`${n}/sht4x_44/temp`], c.lecturas[`${n}/sht4x_44/rh`]);
    const l = c.lecturas;
    l['clima/temp'] = (l['clima1/sht4x_44/temp'] + l['clima2/sht4x_44/temp']) / 2;
    l['clima/rh'] = (l['clima1/sht4x_44/rh'] + l['clima2/sht4x_44/rh']) / 2;
    l['clima/vpd'] = vpd(l['clima/temp'], l['clima/rh']);
    l['clima/co2'] = l['clima1/scd4x_62/co2'];
    l['riego/flujo'] = c.riego?.etapa === 'pumping' && c.t - c.riego.desde > 2000 ? 1 : 0;
  }
  const valor = (k) => c.lecturas[`${k.cfg.source.points[0]}/${k.variable}`];

  const puertaAbierta = () => c.puertaHasta > c.t;

  // ---- controladores: el mismo paso que Controller::step
  function controlar(luzOn) {
    for (const k of c.controles) {
      const co2 = k.variable === 'co2';
      const apagar = (why) => { k.why = why; k.active = false; k.on.fill(false); k.etapa = 'idle'; };
      k.value = valor(k);
      k.target = objetivo(k, luzOn);
      if (k.cfg.enabled === false) { apagar('disabled'); continue; }
      if (co2 && !luzOn && !k.cfg.co2_night) { apagar('co2_lights_off'); continue; }
      if (!Number.isFinite(k.target)) { apagar('no_target'); continue; }
      if (!Number.isFinite(k.value)) { apagar('no_data'); continue; }
      k.active = true;
      const v = k.value, obj = k.target, mediaBanda = k.cfg.band / 2;
      const inferior = obj - mediaBanda, superior = obj + mediaBanda;
      const enBanda = v >= inferior && v <= superior;
      contarMinuto(k, luzOn, enBanda);
      const quieto = enBanda ? 'in_band' : 'out_of_band';  // sin nada que lo empuje; uno sin salidas sólo vigila
      // La Potencia con «Puerta corta CO2»: con la puerta abierta no da gas, y al cerrarla vuelve a empezar.
      if (co2 && puertaAbierta()) { k.on.fill(false); k.etapa = 'idle'; k.why = quieto; continue; }
      if (co2 && k.cfg.pulse_s > 0) {
        const pasado = c.t - k.desde;
        let abierta = false;
        const abrir = () => {
          const lo = k.cfg.pulse_s * 1000, hi = (k.cfg.pulse_max_s || 0) * 1000;
          const span = obj - CO2_AFUERA, f = Math.min(1, Math.max(0, span > 0 ? (obj - v) / span : 1));
          k.etapa = 'pulse'; k.desde = c.t; k.pulso = hi <= lo ? lo : lo + Math.round(f * (hi - lo)); abierta = true;
        };
        if (k.etapa === 'idle') { if (v <= inferior) abrir(); }
        else if (k.etapa === 'pulse') { if (pasado >= k.pulso) { k.etapa = 'wait'; k.desde = c.t; } else abierta = true; }
        else if (pasado >= k.cfg.wait_s * 1000) { if (v < obj) abrir(); else k.etapa = 'idle'; }
        k.why = abierta ? 'demand' : k.etapa === 'wait' ? 'co2_wait' : quieto;
        k.on = k.cfg.outputs.map((o) => abierta && o.direction === 'raises');
        continue;
      }
      k.on = k.cfg.outputs.map((o, i) => {
        const on = k.on[i];
        if (o.direction === 'lowers') return on ? v > inferior : v >= superior;
        return on ? v < superior : v <= inferior;
      });
      k.why = k.on.some(Boolean) ? 'demand' : quieto;
    }
  }
  function contarMinuto(k, luzOn, enBanda) {
    const m = Math.floor(c.t / 60e3);
    if (m === k.minuto) return;
    k.minuto = m;
    if (k.hoy.dia !== diaLocal(c.t)) k.hoy = {dia: diaLocal(c.t), day_in: 0, day_total: 0, night_in: 0, night_total: 0};
    const lado = luzOn ? 'day' : 'night';
    k.hoy[lado + '_total']++;
    if (enBanda) k.hoy[lado + '_in']++;
  }

  // ---- riego: válvula, bomba (cebado + lo pedido), corte de bomba y válvula; uno por vez, el resto en cola
  // Como el master: con válvula abre la zona, bombea, para la bomba y cierra; sólo con la bomba, bombea y la suelta.
  const ETAPAS_VALVULA = [['valve_open', 2], ['pumping', null], ['pump_stopped', 1], ['valve_closed', 1]];
  const ETAPAS_BOMBA = [['pumping', null], ['valve_closed', 0]];
  function regar(zona, segundos, origen = 'manual') {
    const pedido = {zona, s: segundos, origen};
    if (c.riego) { c.cola.push(pedido); return {queued: true}; }
    arrancarRiego(pedido);
    return {queued: false};
  }
  function arrancarRiego(p) {
    const cebado = c.config.primeS?.[p.zona - 1] || 0;
    const etapas = Object.values(c.config.salidas).includes('zona' + p.zona) ? ETAPAS_VALVULA : ETAPAS_BOMBA;
    c.riego = {...p, etapas, etapa: etapas[0][0], i: 0, desde: c.t, cebado, inicio: c.t};
    c.corridas.push({zone: p.zona, at: hhmm(minutoDelDia(c.t)), s: p.s, origin: p.origen === 'manual' ? 'manual' : 'programa', completed: false, dia: diaLocal(c.t)});
    avisar({tipo: 'riego', zona: p.zona, s: p.s, origen: p.origen, t: c.t});
  }
  function pasoRiego() {
    const r = c.riego;
    if (!r) return;
    const largo = (r.etapas[r.i][1] ?? (r.cebado + r.s)) * 1000;
    if (c.t - r.desde < largo) return;
    r.i++;
    if (r.etapa === 'pumping') c.humedadRiego = F.riego;
    if (r.i >= r.etapas.length) {
      const hecha = c.corridas.findLast((x) => x.zone === r.zona && !x.completed);
      if (hecha) hecha.completed = true;
      c.riego = null;
      if (c.cola.length) arrancarRiego(c.cola.shift());
      return;
    }
    r.etapa = r.etapas[r.i][0];
    r.desde = c.t;
  }
  function pararRiego() {
    c.cola = [];
    const r = c.riego;
    if (!r) return;
    const i = r.etapas.findIndex(([e]) => e === 'pump_stopped');
    r.i = i >= 0 ? i : r.etapas.length - 1; r.etapa = r.etapas[r.i][0]; r.desde = c.t;
  }
  // Segundos que le quedan a la corrida en curso, de la etapa actual en adelante.
  function restanteRiego() {
    const r = c.riego;
    if (!r) return 0;
    const largo = (i) => r.etapas[i][1] ?? (r.cebado + r.s);
    let s = largo(r.i) - (c.t - r.desde) / 1000;
    for (let i = r.i + 1; i < r.etapas.length; i++) s += largo(i);
    return Math.max(0, Math.ceil(s));
  }
  // Turnos del programa de hoy: [minuto, zona, segundos].
  function turnos() {
    const out = [];
    for (const z of c.config.programas || []) {
      if (!z.enabled) continue;
      for (const b of z.blocks || []) for (let i = 0; i < b.count; i++) {
        const m = b.start_min + i * b.every_min;
        if (m < 1440) out.push([m, z.zone, b.amount]);
      }
    }
    return out.sort((a, b) => a[0] - b[0]);
  }
  function programar() {
    if (new Date(c.t).getSeconds() !== 0) return;
    const m = minutoDelDia(c.t);
    for (const [min, zona, s] of turnos()) if (min === m && !(c.atajoActivo && c.atajoActivo.hasta > c.t)) regar(zona, s, 'programa');
  }

  // ---- quién manda en cada salida: atajo, manual, riego, horario de luces o controlador
  function decidir(clave, rol, luzOn) {
    const a = c.atajoActivo && c.atajoActivo.hasta > c.t ? c.atajoActivo : null;
    if (a && a.actions.some((x) => x.do === 'off' && ATAJO_ROL[x.target] === rol)) return [false, 'atajo', a.name];
    const m = c.manuales.get(clave);
    if (m && (m.hasta === null || m.hasta > c.t)) return [m.on, 'manual', 'manual'];
    if (m) c.manuales.delete(clave);
    if (rol === 'luz') return [luzOn, 'controlador', 'luz:horario'];
    if (rol === 'bomba' || /^zona\d$/.test(rol)) {
      const r = c.riego;
      if (!r) return [false, '', ''];
      const on = rol === 'bomba' ? r.etapa === 'pumping' : Number(rol.slice(4)) === r.zona && r.etapa !== 'valve_closed';
      return [on, 'riego', `riego:zona${r.zona} ${r.origen}`];
    }
    for (const k of c.controles) {
      const i = k.cfg.outputs.findIndex((o) => o.role === rol);
      if (i >= 0) return [k.on[i], 'controlador', `controlador:${k.id} (${k.why})`];
    }
    return [false, '', ''];
  }
  function aplicarSalidas(luzOn) {
    const ts = Math.floor(c.t / 1000);
    c.rolOn = {};
    for (const [clave, rol] of Object.entries(c.config.salidas)) {
      const o = c.salidas.get(clave), [on, owner, cause] = decidir(clave, rol, luzOn);
      o.owner = owner; o.cause = cause;
      // Id del atajo si su orden es la última que recibió la salida: se conserva hasta que otra orden la reemplaza.
      if (owner === 'atajo') o.atajo = c.atajoActivo.id;
      else if (on !== o.on) o.atajo = null;
      c.rolOn[rol] = c.rolOn[rol] || on;
      if (on === o.on) continue;
      o.on = on; o.desde = c.t;
      if (diaLocal(c.t) !== o.diaArranques) { o.diaArranques = diaLocal(c.t); o.arranques = 0; }
      if (on) o.arranques++;
      c.eventos.push([ts, clave, on ? 'on' : 'off', cause, 'command', null], [ts + 1, clave, on ? 'on' : 'off', '', 'observed', on]);
      avisar({tipo: 'salida', clave, rol, on, cause, t: c.t, valor: valorDeRol(rol)});
    }
  }
  const valorDeRol = (rol) => {
    const k = c.controles.find((x) => x.cfg.outputs.some((o) => o.role === rol));
    return k ? {variable: k.variable, value: k.value, target: k.target, band: k.cfg.band, id: k.id,
      pulso_s: k.etapa === 'pulse' ? k.pulso / 1000 : null} : null;
  };

  // ---- la consigna del aire, cada segundo: junta la media del canopy y cada AIRE.paso_s decide (ver AIRE)
  function controlarAire(luzOn) {
    const a = c.aire, s = AIRE.ventana_s * 1000, franja = luzOn ? 'dia' : 'noche';
    if (franja !== a.franja) { a.franja = franja; a.franjaDesde = c.t; }
    if (c.t >= c.puertaHasta + AIRE.puerta_s * 1000) a.muestras.push([c.t, c.lecturas['clima/temp'], a.frio]);
    while (a.muestras.length && a.muestras[0][0] <= c.t - s) a.muestras.shift();
    if (c.t < a.proximo) return;
    a.proximo = c.t + AIRE.paso_s * 1000;
    const f = faseActiva(), objetivo = (luzOn ? f.day : f.night)?.temp;
    if (!Number.isFinite(objetivo) || a.muestras.length < AIRE.ventana_s / 2) return;
    // Como aire_setpoint: err > 0 es canopy caliente. Aprende (media con lo anterior) sólo con la consigna quieta un
    // paso entero y la franja asentada.
    const canopy = a.muestras.reduce((x, m) => x + m[1], 0) / a.muestras.length, err = canopy - objetivo;
    const aprende = c.t - a.quietaDesde >= AIRE.paso_s * 1000 && c.t - a.franjaDesde >= (AIRE.asentar_s + AIRE.ventana_s) * 1000;
    const clave = (x) => franja + x, antes = aprende ? a.aprendido[clave(a.consigna)] : undefined;
    if (aprende) a.aprendido[clave(a.consigna)] = antes === undefined ? err : (antes + err) / 2;
    if (Math.abs(err) <= AIRE.banda || (err < 0 && !a.muestras.some((m) => m[2]))) { a.reprueba = 0; return; }
    const paso = Math.min(AIRE.pasoMax, Math.max(1, Math.round(Math.abs(err))));
    const nueva = Math.min(AIRE.max, Math.max(AIRE.min, a.consigna + (err > 0 ? -paso : paso)));
    if (nueva === a.consigna) { a.reprueba = 0; return; }
    // No vuelve a una consigna que en esta franja no mejora al menos AIRE.mejora; salvo que el error de la actual
    // haya crecido más de AIRE.deriva dos revisiones seguidas: algo cambió, y la vuelve a probar.
    const vecino = a.aprendido[clave(nueva)];
    if (vecino !== undefined && Math.abs(err) - Math.abs(vecino) < AIRE.mejora) {
      const deriva = antes === undefined ? 0 : (err > 0 ? err - antes : antes - err);
      a.reprueba = deriva > AIRE.deriva ? a.reprueba + 1 : 0;
      if (a.reprueba < 2) return;
      delete a.aprendido[clave(nueva)];
    }
    a.reprueba = 0;
    avisar({tipo: 'aire', de: a.consigna, a: nueva, canopy, objetivo, t: c.t});
    a.consigna = nueva; a.quietaDesde = c.t;
  }

  // ---- física
  const afuera = (L) => F.tAfuera[L] + F.calorTarde * Math.sin(2 * Math.PI * (minutoDelDia(c.t) / 60 - 10) / 24) +
    (c.calorHasta > c.t ? c.calor : 0);
  function co2EnLaHora() {
    const m = Math.floor(c.t / 60e3);
    for (let i = 0; i < 61 && c.co2Minuto < m; i++) c.co2Baldes[++c.co2Minuto % 61] = 0;
    c.co2Minuto = m;
    return c.co2Baldes.reduce((x, y) => x + y, 0);
  }
  function fisica(dt) {
    const v = c.verdad, on = c.rolOn;
    const L = on.luz ? 1 : 0, tau = c.puertaHasta > c.t ? F.tauPuerta : F.tau;
    const deshumidificador = on.deshumidificador, valvula = on.co2_valvula && !puertaAbierta() && co2EnLaHora() < CO2_TOPE_HORA_S;
    if (valvula) c.co2Baldes[c.co2Minuto % 61] += dt;
    c.co2Abierta = valvula;
    // El aire enfría con su termostato, que mide donde está el equipo: más fresco que el canopy, y más con luces y calor.
    const tAfuera = afuera(L), tEquipo = v.t - (F.aireSensor[0] + F.aireSensor[1] * L + F.aireSensor[2] * (tAfuera - 21));
    if (tEquipo >= c.aire.consigna + F.aireHist) c.aire.frio = true;
    else if (tEquipo <= c.aire.consigna - F.aireHist) c.aire.frio = false;
    const dT = F.luces * L + (tAfuera - v.t) / tau.t - (c.aire.frio ? F.aire : 0);
    const dRH = F.transpira[L] + c.humedadRiego - (deshumidificador ? F.deshumidificador : 0) - (c.aire.frio ? F.aireSeca : 0) + (F.rhAfuera - v.rh) / tau.rh - F.acople * dT;
    const mezcla = c.nube / F.mezcla;
    const dC = (L ? -F.consume * Math.min(1.3, Math.max(0, (v.co2 - 250) / 800)) : F.respira) + (F.co2Afuera - v.co2) / tau.co2 + mezcla;
    c.nube += ((valvula ? F.inyecta : 0) - mezcla) * dt;
    c.humedadRiego *= Math.exp(-dt / F.riegoTau);
    v.t += (dT + 0.0015 * ruido()) * dt;
    v.rh = Math.min(95, Math.max(25, v.rh + (dRH + 0.004 * ruido()) * dt));
    v.co2 = Math.max(380, v.co2 + dC * dt);
  }

  // ---- historia: por minuto (lo que grafica el master) y por segundo los últimos 15 min (la portada)
  let minuto = null;
  function anotar(luzOn) {
    const m = Math.floor(c.t / 60e3), l = c.lecturas;
    if (!minuto || minuto.m !== m) {
      if (minuto) c.minutos.push(cerrar(minuto));
      minuto = {m, dia: luzOn, n: 0, suma: {}, min: {}, max: {}, on: {}};
    }
    minuto.n++;
    for (const k of ['clima/temp', 'clima/rh', 'clima/co2']) {
      const x = l[k];
      minuto.suma[k] = (minuto.suma[k] || 0) + x;
      minuto.min[k] = Math.min(minuto.min[k] ?? x, x);
      minuto.max[k] = Math.max(minuto.max[k] ?? x, x);
    }
    for (const [clave, o] of c.salidas) if (o.on) minuto.on[clave] = (minuto.on[clave] || 0) + 1;
    if (c.t < c.arranque - 900e3) return;
    const on = c.rolOn;
    c.segundos.push({t: c.t, temp: l['clima/temp'], rh: l['clima/rh'], vpd: l['clima/vpd'], co2: l['clima/co2'],
      deshumidificador: !!on.deshumidificador, co2v: !!c.co2Abierta, luz: !!on.luz, riego: !!c.riego});
    if (c.segundos.length > 900) c.segundos.shift();
  }
  const cerrar = (x) => ({m: x.m, dia: x.dia, n: x.n, on: x.on,
    v: Object.fromEntries(Object.keys(x.suma).map((k) => [k, [x.suma[k] / x.n, x.min[k], x.max[k]]]))});

  // ---- un segundo
  let luzAntes = null, puertaAntes = false;
  function paso() {
    const lz = luz();
    if (luzAntes !== null && lz.on !== luzAntes) {
      c.eventos.push([Math.floor(c.t / 1000), 'luz', lz.on ? 'prendida' : 'apagada', 'horario', 'event', null]);
      avisar({tipo: 'luz', on: lz.on, t: c.t});
    }
    luzAntes = lz.on;
    if (puertaAntes && !puertaAbierta()) avisar({tipo: 'puerta', on: false, t: c.t});
    puertaAntes = puertaAbierta();
    if (c.atajoActivo && c.atajoActivo.hasta <= c.t) finAtajo();
    const s = Math.floor(c.t / 1000);
    if (Math.floor(s / SENSOR_S) !== c.publicado) { c.publicado = Math.floor(s / SENSOR_S); publicar(); }
    programar();
    pasoRiego();
    controlar(lz.on);
    controlarAire(lz.on);
    aplicarSalidas(lz.on);
    fisica(1);
    anotar(lz.on);
    c.t += 1000;
  }
  function hasta(ms) {
    while (c.t + 1000 <= ms) paso();
    if (c.eventos.length > 30000) c.eventos.splice(0, c.eventos.length - 30000);
    if (c.minutos.length > 7 * 1440) c.minutos.splice(0, c.minutos.length - 7 * 1440);
  }

  function finAtajo() {
    if (!c.atajoActivo) return;
    avisar({tipo: 'atajo', id: c.atajoActivo.id, nombre: c.atajoActivo.name, on: false, t: c.t});
    c.atajoActivo = null;
    aplicarSalidas(luz().on);
  }

  // Arranca la sala: cerca del equilibrio, con un día y pico de historia ya andado.
  publicar();
  hasta(ahora);

  return Object.assign(c, {
    hasta, luz, configurar, turnos, regar, pararRiego, restanteRiego, finAtajo,
    edad: () => Math.floor(c.t / 1000) % SENSOR_S,
    alCambiar: (f) => oyentes.push(f),
    manual(clave, on, minutos, cmd = {}) {
      c.manuales.set(clave, {on, hasta: minutos > 0 ? c.t + minutos * 60e3 : null, cmd: {on, ...cmd}, desde: c.t});
      aplicarSalidas(luz().on);
    },
    extender(clave, minutos) { const m = c.manuales.get(clave); if (m && m.hasta !== null) m.hasta += minutos * 60e3; },
    auto(clave) { c.manuales.delete(clave); aplicarSalidas(luz().on); },
    atajo(id, minutos) {
      const a = c.config.atajos.find((x) => x.id === id);
      if (!a) return false;
      c.atajoActivo = {...a, hasta: c.t + (minutos || a.minutes) * 60e3, desde: c.t};
      aplicarSalidas(luz().on);
      avisar({tipo: 'atajo', id, nombre: a.name, on: true, t: c.t});
      return true;
    },
    puerta(segundos) {
      if (!puertaAbierta()) avisar({tipo: 'puerta', on: true, t: c.t});
      c.puertaHasta = c.t + segundos * 1000;
      puertaAntes = true;
    },
    // Un rato de calor afuera (la portada): el canopy se calienta más que el sensor del aire y el master le baja la consigna.
    calor(grados, minutos) { c.calor = grados; c.calorHasta = c.t + minutos * 60e3; avisar({tipo: 'calor', grados, min: minutos, t: c.t}); },
    // Mueve el aire a mano (el panel de master.html): la física lo vuelve a tirar hacia su equilibrio en unos minutos.
    cambiar(variable, delta) {
      const tope = {t: [10, 40], rh: [20, 95], co2: [300, 3000]}[variable];
      if (tope) c.verdad[variable] = Math.min(tope[1], Math.max(tope[0], c.verdad[variable] + delta));
    },
  });
}

return {crear, vpd, hhmm, minutoDelDia, diaLocal, F};
})();
if (typeof module !== 'undefined') module.exports = Cuarto;
