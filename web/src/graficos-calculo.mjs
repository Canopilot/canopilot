/* eslint no-unused-vars: "off" -- Fragmento del modulo concatenado: sus funciones se usan en los siguientes archivos de ORDEN.txt. */
/* global diaDeGrafico, horaRangoGrafico, minutoDeReloj, moduloPositivo */
function contextosHistoricos(contextos) {
  if (!Array.isArray(contextos)) return [];
  const validos = contextos.filter((c) => c && Number.isFinite(c.at)).map((c) => {
    // El snapshot persistido conserva el contenedor de /controllers; también se aceptan los arrays históricos.
    const controllers = Array.isArray(c.controllers) ? c.controllers : c.controllers?.controllers;
    return {...c, controllers, aplicable: c.ambiguous !== true && Number.isInteger(c.utc_offset_s) && Math.abs(c.utc_offset_s) <= 86400 &&
      c.phase && typeof c.phase === "object" && typeof c.phase.name === "string" && c.phase.name.length > 0 && Array.isArray(controllers)};
  }).sort((a, b) => a.at - b.at);
  const unicos = [];
  for (const c of validos) {
    if (unicos.length && unicos[unicos.length - 1].at === c.at) {
      const anterior = unicos[unicos.length - 1];
      unicos[unicos.length - 1] = {...c,
        boundary_ambiguous: anterior.boundary_ambiguous === true || c.boundary_ambiguous === true};
    }
    else unicos.push(c);
  }
  return unicos;
}
function contextoHistoricoEn(contextos, epoch) {
  const cs = contextosHistoricos(contextos);
  let vigente = null;
  for (const c of cs) { if (c.at > epoch) break; vigente = c; }
  if (vigente?.boundary_ambiguous === true && epoch < vigente.at + 1) return null;
  return vigente && vigente.aplicable ? vigente : null;
}
// Una sola lectura viva después del último balde; nunca reemplaza ni modifica los promedios del historial.
function serieConLectura(serie, lectura, tiempo) {
  if (!tiempo.valid || !Number.isFinite(tiempo.epoch) || !lectura || !Number.isFinite(lectura.value) || !Number.isFinite(lectura.age_s) || lectura.age_s < 0) return serie;
  const epoch = tiempo.epoch - lectura.age_s;
  if (serie.length && epoch <= Math.max(...serie.map((p) => p[0]))) return serie;
  return [...serie, [epoch, lectura.value, "vivo"]];
}
// El contexto es efectivo desde at hasta el siguiente snapshot. Sin uno aplicable, o sin fase/offset válidos, el tramo queda desconocido.
function cicloDeContextos(contextos, d) {
  const cs = contextosHistoricos(contextos), limites = [...new Set([d.from, ...cs.flatMap((c) => [c.at, ...(c.boundary_ambiguous === true ? [c.at + 1] : [])]).filter((at) => at > d.from && at < d.to), d.to])].sort((a, b) => a - b);
  const segmentos = [];
  const agregar = (desde, hasta, dia, snapshot) => {
    if (!(hasta > desde)) return;
    const anterior = segmentos[segmentos.length - 1];
    if (anterior && anterior.hasta === desde && anterior.dia === dia && anterior.snapshot === snapshot) anterior.hasta = hasta;
    else segmentos.push({desde, hasta, dia, snapshot});
  };
  for (let i = 0; i + 1 < limites.length; i++) {
    const desde = limites[i], hasta = limites[i + 1], snapshot = contextoHistoricoEn(cs, desde);
    if (!snapshot) { agregar(desde, hasta, null, null); continue; }
    const comienzo = minutoDeReloj(snapshot.phase.lights_on), minutos = snapshot.phase.light_minutes, offset = snapshot.utc_offset_s;
    if (comienzo === null || !Number.isInteger(minutos) || minutos < 0 || minutos > 1440) { agregar(desde, hasta, null, snapshot); continue; }
    if (minutos === 0 || minutos === 1440) { agregar(desde, hasta, minutos === 1440, snapshot); continue; }
    const cortes = [desde, hasta], primerDia = Math.floor((desde + offset) / 86400) - 1, ultimoDia = Math.floor((hasta + offset) / 86400) + 1;
    for (let dia = primerDia; dia <= ultimoDia; dia++) {
      const prende = dia * 86400 + comienzo * 60 - offset, apaga = prende + minutos * 60;
      if (prende > desde && prende < hasta) cortes.push(prende);
      if (apaga > desde && apaga < hasta) cortes.push(apaga);
    }
    cortes.sort((a, b) => a - b);
    for (let j = 0; j + 1 < cortes.length; j++) {
      const a = cortes[j], b = cortes[j + 1], medioLocal = moduloPositivo((a + b) / 2 + offset, 86400);
      const transcurrido = moduloPositivo(medioLocal - comienzo * 60, 86400);
      agregar(a, b, transcurrido < minutos * 60, snapshot);
    }
  }
  const cambios = [];
  for (let i = 1; i < segmentos.length; i++) {
    const a = segmentos[i - 1], b = segmentos[i];
    if (a.dia !== null && b.dia !== null && a.dia !== b.dia) cambios.push({epoch: b.desde, dia: b.dia});
  }
  return {segmentos, cambios};
}
// El objetivo que regía en un tramo: el propio del ambiente que maneja la variable, como en Estado; si no fija uno, el de la fase
// guardada (la humedad y el VPD que la franja no fija salen derivados del otro). Sin fase o sin objetivo, null.
const controlDeTramo = (variable, tramo) => (tramo.snapshot?.controllers || []).find((c) => c && c.enabled === true && c.variable === variable) || null;
function objetivoDeTramo(variable, tramo) {
  const fase = tramo.dia === null ? null : tramo.snapshot?.phase;
  if (!fase || (variable === "co2" && !tramo.dia)) return null;  // de noche no se inyecta: no hay objetivo de CO₂
  const franja = tramo.dia ? "day" : "night", deFase = fase[franja] || {}, control = controlDeTramo(variable, tramo);
  const propio = Array.isArray(control?.targets) ? control.targets.find((x) => x && x.phase === fase.name)?.[franja] : null;
  return [propio, deFase[variable], deFase["derived_" + variable]].find(Number.isFinite) ?? null;
}
// Los objetivos del rango como líneas: tramos seguidos con el mismo valor son una sola.
function objetivosDeRango(variable, ciclo) {
  const out = [];
  for (const s of ciclo.segmentos) {
    const valor = objetivoDeTramo(variable, s), u = out[out.length - 1];
    if (valor === null) continue;
    if (u && u.hasta === s.desde && u.valor === valor) u.hasta = s.hasta; else out.push({desde: s.desde, hasta: s.hasta, valor});
  }
  return out;
}
// Los objetivos distintos que rigieron de día o de noche en el rango, de menor a mayor.
const objetivosDeFranja = (variable, ciclo, dia) => [...new Set(ciclo.segmentos.filter((s) => s.dia === dia).map((s) => objetivoDeTramo(variable, s)))].filter((x) => x !== null).sort((a, b) => a - b);
// Porcentaje de promedios de la franja a ±banda/2 del objetivo que regía en ese momento; null sin puntos o sin ambiente que la maneje.
function enObjetivoFranja(serie, ciclo, dia, variable) {
  if (!Array.isArray(serie)) return null;
  const tramos = ciclo.segmentos.filter((s) => s.dia === dia).map((s) => ({desde: s.desde, hasta: s.hasta, objetivo: objetivoDeTramo(variable, s), banda: controlDeTramo(variable, s)?.band}))
    .filter((s) => s.objetivo !== null && Number.isFinite(s.banda) && s.banda > 0);
  let total = 0, dentro = 0;
  for (const p of serie) {
    if (!Array.isArray(p) || !Number.isFinite(p[0]) || !Number.isFinite(p[1])) continue;
    const tramo = tramos.find((s) => p[0] >= s.desde && p[0] < s.hasta);
    if (!tramo) continue;
    total++;
    if (Math.abs(p[1] - tramo.objetivo) <= tramo.banda / 2 + 1e-9) dentro++;
  }
  return total ? Math.round(100 * dentro / total) : null;
}
// El color es de la medición; con varios puntos los separa el trazo. El que representa la sala va sólido y los demás siguen en el
// orden de la sala.
function trazosPuntosGrafico(puntos, lugares, general) {
  const orden = (p) => p === general ? -1 : lugares.indexOf(p);
  return new Map([...puntos].sort((a, b) => orden(a) - orden(b)).map((p, i) => [p, i]));
}
// La banda total del control en cada tramo de día o noche, del snapshot que regía: objetivo ± banda/2.
// Para bajar prende en el borde superior y para en el inferior; para subir hace lo inverso, conservando el estado dentro.
// Con dos controles de la misma variable no hay una banda única y no se dibuja.
// La humedad derivada (la franja fija la otra) no tiene control.
function tramosHisteresis(variable, ciclo) {
  const out = [];
  for (const s of ciclo.segmentos) {
    if (s.dia === null || !s.snapshot) continue;
    const p = s.snapshot.phase || {}, franja = s.dia ? "day" : "night", sp = p[franja] || {};
    const activos = (s.snapshot.controllers || []).filter((c) => c && c.enabled === true && c.variable === variable && Number.isFinite(c.band) && c.band > 0);
    if (activos.length !== 1) continue;
    const c = activos[0], propio = Array.isArray(c.targets) ? c.targets.find((x) => x && x.phase === p.name) : null;
    const explicito = propio && Number.isFinite(propio[franja]) ? propio[franja] : null;
    if (variable === "co2" && (!s.dia || explicito === null)) continue;
    const objetivo = explicito !== null ? explicito : Number.isFinite(sp[variable]) ? sp[variable] : null;
    if (objetivo === null) continue;
    const dirs = new Set((c.outputs || []).map((o) => o && o.direction)), baja = dirs.has("lowers"), sube = dirs.has("raises");
    if (!baja && !sube) continue;
    const r = (v) => Math.round(v * 1e6) / 1e6;  // 1,1 − 0,2 es 0,9 y no 0,9000000000000001
    out.push({desde: s.desde, hasta: s.hasta, abajo: r(objetivo - c.band / 2), arriba: r(objetivo + c.band / 2),
      objetivo, baja, sube, dia: s.dia, roles: [...new Set((c.outputs || []).map((o) => o && o.role).filter(Boolean))],
      fuente: c.source && Array.isArray(c.source.points) ? c.source.points.filter((x) => typeof x === "string") : []});
  }
  return out;
}
// El total prendido de un carril dentro del rango; los tramos desconocidos no suman.
const prendidoEn = (tramos, d) => tramos.filter((t) => !t.desconocido).reduce((s, t) => s + Math.max(0, Math.min(t.hasta, d.to) - Math.max(t.desde, d.from)), 0);
// La muestra del balde que contiene el instante. El t de la serie es el inicio del balde: a las 12:03, con baldes
// de 5 min, corresponde el de las 12:00 y no el de las 12:05 (que es el más cercano, pero todavía no empezó).
function muestraEn(samples, epoch, bucket) {
  let mejor = null;
  for (const p of samples) if (p[0] <= epoch && epoch < p[0] + bucket && (!mejor || p[0] > mejor[0])) mejor = p;
  return mejor;
}
function deltaHistoryExactoGrafico({L, variableDe}, series, keyA, unitA, keyB, unitB) {
  if (!unitA || !unitB) return {ok: false, reason: L("unidad desconocida", "unknown unit")};
  if (unitA !== unitB) return {ok: false, reason: L("unidades distintas", "different units")};
  if (keyA === keyB) return {ok: false, reason: L("elegir dos puntos distintos", "pick two different points")};
  if (variableDe(keyA) !== variableDe(keyB)) return {ok: false, reason: L("variables distintas", "different variables")};
  const indexar = (key) => new Map(((series || {})[key] || []).filter((r) => Array.isArray(r) &&
    Number.isFinite(r[0])).map((r) => [r[0], Number.isFinite(r[1]) ? r[1] : null]));
  const a = indexar(keyA), b = indexar(keyB), epochs = [...new Set([...a.keys(), ...b.keys()])].sort((x, y) => x - y);
  const pairs = [], missingA = [], missingB = [];
  for (const epoch of epochs) {
    if (!a.has(epoch) || !Number.isFinite(a.get(epoch))) missingA.push(epoch);
    if (!b.has(epoch) || !Number.isFinite(b.get(epoch))) missingB.push(epoch);
    if (a.has(epoch) && b.has(epoch) && Number.isFinite(a.get(epoch)) && Number.isFinite(b.get(epoch)))
      pairs.push({epoch, a: a.get(epoch), b: b.get(epoch), delta: a.get(epoch) - b.get(epoch)});
  }
  return {ok: true, pairs, missingA, missingB};
}

function payloadHistoriaAgrupadoGrafico({variableDe, VARS}, datos, selection, roomId, seriesNames = {}) {
  if (!datos || !selection || !Number.isInteger(selection.from) || !Number.isInteger(selection.to) ||
      selection.to <= selection.from || !Number.isInteger(datos.bucket_s) || datos.bucket_s <= 0) return null;
  const bucketS = datos.bucket_s, count = Math.ceil((selection.to - selection.from) / bucketS);
  const buckets = Array.from({length: count}, (_, index) => {
    const from = selection.from + index * bucketS, to = Math.min(selection.to, from + bucketS);
    return {index, from_epoch_s: from, to_epoch_s: to, duration_s: to - from, partial: to - from < bucketS};
  });
  return {format: "canopilot-history-grouped-v1", room_id: roomId,
    selection: {mode: selection.mode, from_epoch_s: selection.from, to_epoch_s: selection.to,
      from_utc: new Date(selection.from * 1000).toISOString(), to_utc: new Date(selection.to * 1000).toISOString(),
      bucket_s: bucketS, bucket_count: count, buckets},
    series: Object.entries(datos.series || {}).sort(([a], [b]) => a.localeCompare(b)).map(([key, rows]) => {
      const variable = variableDe(key);
      return {key, name: seriesNames[key] || (VARS[variable] && VARS[variable].nombre) || null,
        unit: VARS[variable] ? VARS[variable].unidad : null,
        tuples: Array.isArray(rows) ? rows.map((row) => Array.isArray(row) ? row.slice() : row) : []};
    }),
    events: (datos.events || []).map((e) => ({epoch: e[0], id: e[1], value: e[2], cause: e[3],
      source: e[4], observed_state: typeof e[5] === "boolean" ? e[5] : null})),
    contexts: Array.isArray(datos.contexts) ? JSON.parse(JSON.stringify(datos.contexts)) : [],
    selection_stats: datos.selection_stats ? JSON.parse(JSON.stringify(datos.selection_stats)) : {}};
}

const offsetContextoEnGrafico = (contexts, epoch, fallback, L) => {
  const context = contextoHistoricoEn(contexts, epoch);
  return context
    ? {offset: context.utc_offset_s, base: L("contexto histórico", "historical context")}
    : {offset: fallback, base: L("offset conocido del Master", "known offset of the Master")};
};

const conMarcaRetiradaGrafico = (key, nombre, salidasRetiradas, L) => salidasRetiradas.has(key) ? nombre + " · " + L("retirada", "retired") : nombre;
// Lo que pasó en las salidas, la luz y la fase, en carriles. Una salida (y la luz) que se prende y se apaga es un tramo de "prendido"
// (una barra de ON a OFF); un ON sin OFF llega hasta ahora. Un OFF sin ON antes no dice que estuvo prendido: el tramo anterior es "desconocido"
// (barra de línea punteada) y un OFF repetido no dibuja nada. La fase y los dim/IR son marcas.
// Nombre humano y causa legible (la misma que en Estado). En una historia, el nombre del control sale del snapshot vigente en ese momento.
function carrilesDeGrafico({L, IDIOMA, causa, nombresSalidas, enlacesDeSalidas, nombreSalidaVisible, variableDe, nombreFase, prendidoApagado, segs, p2}, salidasRetiradas, eventos, salidas, controladores, d, off, contextos = null) {
  const historicas = eventos.filter((e) => typeof e[1] === "string" && e[1].includes("/")).map((e) => ({key: e[1]}));
  const nombres = nombresSalidas([...salidas, ...historicas, ...enlacesDeSalidas()]), carriles = new Map();
  for (const k of salidasRetiradas) if (nombres.has(k)) nombres.set(k, conMarcaRetiradaGrafico(k, nombres.get(k), salidasRetiradas, L));
  const cuando = (t) => (d.hours > 24 ? diaDeGrafico(t, off, p2) + " " : "") + horaRangoGrafico(t, off, d, p2);
  const carril = (n, variable, source = "event") => {
    const nombre = source === "command" ? n + L(" (orden enviada)", " (command sent)") : source === "observed" ? n + L(" (estado observado)", " (observed state)") : n;
    if (!carriles.has(nombre)) carriles.set(nombre, {cambios: [], marcas: [], variable, source});
    return carriles.get(nombre);
  };
  for (const [epoch, id, valor, porque, source0, observado] of [...eventos].sort((a, b) => a[0] - b[0])) {
    if (epoch < d.from || epoch > d.to) continue;
    const configEnEvento = contextos === null ? controladores : (contextoHistoricoEn(contextos, epoch)?.controllers || []);
    const c = porque ? causa(porque, configEnEvento) : "";
    if (id === "luz" && (valor === "prendida" || valor === "apagada")) carril(L("Luces", "Lights"), "luz").cambios.push({epoch, on: valor === "prendida", causa: c});
    else if (id === "fase") carril(L("Fase", "Phase"), "fase").marcas.push({epoch, clase: "neutra", texto: L("Fase · ", "Phase · ") + nombreFase(valor) + (c ? " · " + c : ""), cuando: cuando(epoch)});
    else if (id.includes("/") && (valor === "on" || valor === "off" || (valor === "unknown" && source0 === "observed"))) {
      // Un ON de command registra una orden, no un estado físico. Sólo las filas observadas alimentan la pista observada.
      const source = source0 === "observed" ? "observed" : source0 === "command" || !source0 ? "command" : null;
      const unknown = source === "observed" && valor === "unknown" && observado === null;
      if (!source || (valor === "unknown" && !unknown) || (source === "observed" && !unknown && typeof observado !== "boolean")) continue;
      const on = unknown ? null : source === "observed" ? observado : valor === "on";
      carril(nombres.get(id) || nombreSalidaVisible(id), variableDe(id), source).cambios.push({epoch, on, causa: c, source});
    } else if (id.includes("/") && /^(dim|ir) /.test(valor)) {
      const n = nombres.get(id) || nombreSalidaVisible(id);
      carril(n, variableDe(id)).marcas.push({epoch, clase: "neutra", texto: n + " · " + valor + (c ? " · " + c : ""), cuando: cuando(epoch)});
    }
  }
  const out = [];
  for (const [nombre, {cambios, marcas, variable, source}] of carriles) {
    const prendido = nombre === L("Luces", "Lights") ? L("prendidas", "on") : prendidoApagado(variable, true).toLowerCase();
    const tramos = [];
    let abierto = null, desconocido = null;
    for (const c of cambios) {
      if (c.on === null) {
        if (abierto) { abierto.hasta = c.epoch; tramos.push(abierto); abierto = null; }
        if (!desconocido) desconocido = {desde: c.epoch, desconocido: true, perdida: true, causa: c.causa};
        continue;
      }
      if (desconocido) { desconocido.hasta = c.epoch; tramos.push(desconocido); desconocido = null; }
      if (c.on) { if (!abierto) abierto = {desde: c.epoch, causa: c.causa}; }
      else if (abierto) { abierto.hasta = c.epoch; tramos.push(abierto); abierto = null; }
      else if (c === cambios[0]) tramos.push({desde: d.from, hasta: c.epoch, desconocido: true, causa: ""});
    }
    if (abierto) { abierto.hasta = d.to; abierto.sinFin = true; tramos.push(abierto); }
    if (desconocido) { desconocido.hasta = d.to; desconocido.sinFin = true; tramos.push(desconocido); }
    for (const t of tramos) {
      const dur = segs(Math.max(0, t.hasta - t.desde));
      t.cuando = cuando(t.desde);
      t.texto = t.desconocido ? t.perdida
        ? nombre + L(": sin observación vigente de ", ": no current observation from ") + cuando(t.desde) + L(" a ", " to ") + cuando(t.hasta) + (t.causa ? " · " + t.causa : "")
        : nombre + L(": estado desconocido hasta las ", ": state unknown until ") + cuando(t.hasta) + L(" (sin registro anterior)", " (no earlier record)")
        : nombre + " " + prendido + (t.sinFin ? L(" desde las ", " since ") + cuando(t.desde) + L(" (sigue así)", " (still so)")
        : L(" de ", " from ") + cuando(t.desde) + L(" a ", " to ") + cuando(t.hasta) + " (" + dur + ")") + (t.causa ? " · " + t.causa : "");
    }
    out.push([nombre, {tramos, marcas, source}]);
  }
  const orden = (n) => n.startsWith("Luces") ? 2 : n === "Fase" ? 3 : n.includes("estado observado") ? 0 : 1;
  return out.sort((a, b) => orden(a[0]) - orden(b[0]) || a[0].localeCompare(b[0], IDIOMA));
}

function metaDeClaveGrafico(key, catalogo) {
  return (Array.isArray(catalogo) ? catalogo : []).find((e) => e && e.key === key) || null;
}
function puntoDeClaveGrafico(key, catalogo, lugarDe) {
  const m = metaDeClaveGrafico(key, catalogo);
  return m && typeof m.point === "string" && m.point ? m.point : lugarDe(key);
}
function variableDeClaveGrafico(key, catalogo, VARIABLES_UNIFICADO, variableDe) {
  const m = metaDeClaveGrafico(key, catalogo);
  if (m && VARIABLES_UNIFICADO.includes(m.variable)) return m.variable;
  return VARIABLES_UNIFICADO.includes(variableDe(key)) ? variableDe(key) : "";
}
function claveSenalGrafico(p, v, claves, catalogo) {
  const hit = (Array.isArray(catalogo) ? catalogo : []).find((e) => e && e.point === p && e.variable === v && typeof e.key === "string");
  if (hit && (!claves || claves.includes(hit.key))) return hit.key;
  const sufijo = p + "/" + v;
  return !claves || claves.includes(sufijo) ? sufijo : null;
}

function seleccionValidaGrafico(sel, lugares, claves, eventos, {puntoDeClave, variableGrafico, topeSenales, familiaPunto}, MAX_PUNTOS_GRAFICO, VARIABLES_UNIFICADO) {
  const lista = (x) => sel && Array.isArray(sel[x]) ? sel[x].filter((v) => typeof v === "string") : [];
  // El tope es por familia: comparar varios Clima no saca del gráfico al CO₂ ni a la luz.
  const porFamilia = {};
  const puntos = [...new Set(lista("puntos").filter((p) => lugares.includes(p)))].filter((p) => {
    const f = familiaPunto(p, claves);
    porFamilia[f] = (porFamilia[f] || 0) + 1;
    return porFamilia[f] <= MAX_PUNTOS_GRAFICO;
  });
  const keys = [...new Set(lista("keys").filter((k) => puntos.includes(puntoDeClave(k)) && VARIABLES_UNIFICADO.includes(variableGrafico(k)) && claves.includes(k)))].slice(0, topeSenales());
  const ev = [...new Set(lista("eventos").filter((e) => eventos.includes(e)))];
  return {puntos, keys, eventos: ev, proyectada: sel && ev.includes(sel.proyectada) && sel.proyectada !== "luz" ? sel.proyectada : null};
}

// Una vista vieja (una variable y sus claves) se abre como los puntos de esas claves con esas señales.
const seleccionDeVistaGrafico = (v, eventosActuales, puntoDeClave) => Array.isArray(v.puntos)
  ? {puntos: v.puntos, keys: v.keys, eventos: Array.isArray(v.eventos) ? v.eventos : eventosActuales, proyectada: v.proyectada}
  : {puntos: [...new Set(v.keys.filter((k) => typeof k === "string").map(puntoDeClave))], keys: v.keys, eventos: eventosActuales, proyectada: null};
