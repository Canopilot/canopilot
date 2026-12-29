const ETAPAS_RIEGO = {idle: L("Detenido", "Stopped"), valve_open: L("Abriendo zona", "Opening zone"), pumping: L("Regando", "Irrigating"), pump_stopped: L("Parando bomba", "Stopping pump"), valve_closed: L("Cerrando zona", "Closing zone"),
  pause_requested: L("Pausa solicitada", "Pause requested"), pausing: L("Apagando y cerrando", "Turning off and closing"), paused: L("Pausado", "Paused"), resume_requested: L("Reanudando", "Resuming")};
let bombaAbierta = false;
// Primero lo que pide atención (el equipo dice otra cosa) y lo manual; después el resto, en su orden.
function ordenarSalidas(outputs) {
  const prioridad = (o) => o.observed !== null && o.observed !== o.on ? 0 : o.owner === "manual" ? 1 : 2;
  return outputs.map((o, i) => [o, i]).sort((a, b) => prioridad(a[0]) - prioridad(b[0]) || a[1] - b[1]).map(([o]) => o);
}

// ---- Riego: tarjeta de ahora (controles), tarjeta chica de la portada y la pantalla Riego ----
const programaDefecto = (n) => ({zone: n, enabled: false, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 4, amount: 120, start_min: 120, every_min: 120}]});
const minutoDelDia = (hhmm) => { const m = /^(\d{1,2}):(\d{2})$/.exec(hhmm || ""); return m ? Number(m[1]) * 60 + Number(m[2]) : null; };
const horaDelDia = (min) => String(Math.floor(min / 60)).padStart(2, "0") + ":" + String(min % 60).padStart(2, "0");
const nombreZona = (n) => L("Zona ", "Zone ") + n;
const cantidadTxt = (v, ml) => fmt(v, 0) + " " + (ml ? "ml" : "s");

// Portada: sólo estado y próximo riego, sin controles.
// Próximo riego de ir.next, o null si no hay. Lo usan la portada y la tarjeta Riego detenida.
const textoProximo = (ir) => {
  const prox = (ir.next || [])[0];
  // Con programas por fase, de cuál sale (lo dice el master); sin ellos todo es el general y no se dice.
  const origen = ir.program_source === "phase" ? L(" · programa de la fase", " · phase program")
    : ir.program_source === "general_fallback" ? L(" · programa general: la fase no tiene uno propio", " · general program: the phase has none of its own") : "";
  return prox ? L("Próximo riego: zona ", "Next irrigation: zone ") + prox.zone + L(" a las ", " at ") + prox.at + " · " + dur(prox.s) + (prox.ml != null ? " · " + cantidadTxt(prox.ml, true) : "") + origen : null;
};
// Última corrida de hoy (ir.today): su fin confirmado o incierto. ir.last sólo recuerda el pedido manual para repetirlo.
const textoUltimoRiego = (ir) => {
  const u = (ir.today || []).at(-1);
  if (!u || ir.running) return null; // en curso lo dice la etapa
  return L("Último: ", "Last: ") + nombreZona(u.zone) + L(" a las ", " at ") + u.at + " · " + (u.uncertain ? L("fin incierto", "uncertain end")
    : u.stopped ? L("detenido", "stopped") : u.interrupted ? L("interrumpido", "interrupted") : u.completed ? L("hecho", "done") : L("fin sin confirmar", "end not confirmed"));
};
// Compara un valor tipeado con el guardado: como número si los dos lo son ("5.0" es 5), si no como texto. Vacío cuenta como distinto.
const distinto = (a, b) => {
  const x = a === "" ? NaN : Number(a), y = Number(b);
  return Number.isFinite(x) && Number.isFinite(y) ? x !== y : String(a) !== String(b);
};
// Forma canónica de un programa de zona: la que se manda al servidor y con la que se compara lo tipeado (sin borradores).
const canonico = (q) => ({zone: Number(q.zone), enabled: !!q.enabled, unit: q.unit === "ml" ? "ml" : "s", flow_ml_min: Number(q.flow_ml_min) || 0, prime_s: Math.round(Number(q.prime_s) || 0),
  blocks: (q.blocks || []).map((b) => ({count: Number(b.count), amount: Number(b.amount), start_min: Math.round(Number(b.start_min) || 0), every_min: Math.round(Number(b.every_min) || 0)}))});
function tarjetaRiegoPortada(s, devices) {
  const ir = s.irrigation, claves = new Set((devices || []).flatMap((d) => (d.links || []).filter((l) => ROL_RIEGO.test(l.role || "")).map((l) => l.key)));
  const regando = zonasRegando(s, devices);
  return h("div", {class: "card irrigation col-der"},
    h("div", {class: "card-head"}, h("h2", {}, T.riego), marcaProblema(problemaRiego(s, (s.outputs || []).filter((o) => claves.has(o.key)), devices)),
      chipRiego(ir, regando), cuadrosZonas(regando)),
    h("p", {class: "mute"}, textoProximo(ir) || L("Sin riegos próximos.", "No upcoming irrigation.")),
    textoUltimoRiego(ir) ? h("p", {class: "mute", "data-ultimo-riego": ""}, textoUltimoRiego(ir)) : null,
    h("div", {class: "acciones"}, h("a", {class: "btn", href: "#riego"}, L("Ver riego", "See irrigation"))));
}

// El chip dice qué pasa: la etapa del programa; sin programa, «Prueba» o «Manual» si hay algo abierto fuera de él.
let pedidoRiego = null, arranqueRiego = null, pedidoRiegoDesde = 0, corridasVistas = [], corridasAlPedir = null, zonaPedida = null;
const PEDIDO_RIEGO_MS = 3000; // un arranque aceptado que el estado no muestra (cola, corrida ya terminada) deja de decir «Arrancando»
function estadoRiego(ir, regando = []) {
  if (pedidoRiego === "stop" || ir.stopping) return L("Parando", "Stopping");
  if (pedidoRiego === "start") return L("Arrancando", "Starting");
  if (ir.running) {
    if (ir.stage === "pumping") return ir.confirmed === true || (ir.confirmed == null && regando.length) ? L("Regando", "Irrigating") : L("Arrancando", "Starting");
    return ETAPAS_RIEGO[ir.stage] || L("Arrancando", "Starting");
  }
  if (ir.test || regando.length) return ir.test ? L("Prueba", "Test") : "Manual";
  if ((ir.queue || []).length) return L("En cola", "Queued");
  return ir.confirmed === false ? L("Esperando confirmación", "Waiting for confirmation") : L("Detenido", "Stopped"); // sin campo = master anterior
}
function reconciliarPedidoRiego(ir) {
  const corridas = ir.today || [];
  if (!pedidoRiego) corridasVistas = corridas;
  if (arranqueRiego || pendingOrders.has("riego-stop")) return;
  // Una corrida nueva en el diario ya dice cómo terminó: no queda «Arrancando» hasta el plazo. Con el id que da el
  // master (today[].id) se reconoce también tras el cambio de día, que vacía el diario; sin id, se cuentan. Sólo cuenta
  // la que pidió el usuario: manual y de la zona pedida (un turno del programa en el medio no es la suya).
  const conId = corridas.length && corridas.every((r) => Number.isFinite(r.id));
  const propia = (r) => r.origin !== "programa" && (zonaPedida === null || Number(r.zone) === zonaPedida);
  const corrio = corridasAlPedir !== null && (conId ? corridas.some((r) => propia(r) && !corridasAlPedir.some((v) => v.id === r.id))
    : corridas.filter(propia).length > corridasAlPedir.filter(propia).length);
  if (pedidoRiego === "start" && (ir.running || corrio || (pedidoRiegoDesde && Date.now() - pedidoRiegoDesde > PEDIDO_RIEGO_MS))) pedidoRiego = null;
  if (pedidoRiego === "stop" && !ir.running && ir.confirmed !== false) pedidoRiego = null;
}
// El pedido cambia el rótulo antes del ACK. Parar tiene su propio bloqueo y espera
// el resultado del arranque para que el servidor no reciba la parada primero.
function pintarPedidoRiego() {
  for (const el of document.querySelectorAll("[data-chip-riego], [data-etapa-riego]")) if (pedidoRiego) el.textContent = pedidoRiego === "stop" ? L("Parando", "Stopping") : L("Arrancando", "Starting");
  for (const el of document.querySelectorAll("[data-parar-riego]")) {
    if (pedidoRiego) el.hidden = false;
    el.disabled = pedidoRiego === "stop";
  }
  for (const el of document.querySelectorAll("[data-tiempo-riego]")) if (pedidoRiego) el.textContent = L("Esperando al equipo", "Waiting for the device");
}
async function enviarRiegoConfirmado(path, body, draw, message) {
  const stop = path === "irrigate/stop", key = stop ? "riego-stop" : "riego";
  if (pendingOrders.has(key) || (stop ? pedidoRiego === "stop" : !!pedidoRiego)) return;
  pedidoRiego = stop ? "stop" : "start";
  if (!stop) { pedidoRiegoDesde = 0; corridasAlPedir = corridasVistas; zonaPedida = Number.isFinite(Number(body?.zone)) ? Number(body.zone) : null; }
  lockOrder(key, true);
  pintarPedidoRiego();
  const previo = arranqueRiego;
  let resolver;
  if (!stop) arranqueRiego = new Promise((resolve) => { resolver = resolve; });
  let aceptado = false;
  let puedeParar = false;
  try {
    if (stop && previo && !await previo) return;
    const res = await api(path, body);
    aceptado = true;
    puedeParar = true; // Un pedido en cola también debe poder cancelarse con stop.
    if (!stop && res && res.queued) aceptado = false; // quedó en cola: no hay arranque en curso que mostrar
    toast(typeof message === "function" ? message(res) : message);
  } catch (e) {
    aceptado = !!e.uncertain;
    puedeParar = aceptado;
    toast(e.message);
  } finally {
    if (!stop) { resolver(puedeParar); arranqueRiego = null; }
    if (!aceptado && (stop || pedidoRiego === "start")) pedidoRiego = null;
    else if (!stop && aceptado) pedidoRiegoDesde = Date.now();
    lockOrder(key, false);
    try { await draw(); } catch { /* el pedido sigue pendiente hasta recibir estado nuevo */ }
  }
}
function chipRiego(ir, regando) {
  reconciliarPedidoRiego(ir);
  const attrs = {"data-chip-riego": ""};
  return h("span", {class: "chip" + (ir.running || pedidoRiego || ir.test || regando.length ? " live" : ""), ...attrs}, estadoRiego(ir, regando));
}
function aplicarChipRiego(chip, ir, regando) {
  reconciliarPedidoRiego(ir);
  chip.textContent = estadoRiego(ir, regando);
  chip.classList.toggle("live", !!(ir.running || pedidoRiego || ir.test || regando.length));
}

// Roles de salida de riego (bomba y zonaN): un solo criterio para la web. Sin flag g: es seguro compartirlo.
const ROL_RIEGO = /^(bomba|zona\d+)$/;
// Zonas regando ahora: la del riego en curso (no en pausa) o en prueba y cada zona con su válvula prendida, así dos abiertas a mano dicen «1 2».
function zonasRegando(s, devices) {
  const mudos = new Set((s.devices || {}).silent || []);
  // Sólo lo que está regando de verdad. Abrir (pedida y todavía no vista) o cerrar no.
  // Una válvula que el equipo ve abierta pero el master pidió cerrada es un problema, no un cuadradito.
  // Una orden prendida con el nodo mudo tampoco: no salió agua.
  const abiertas = new Set((s.outputs || []).filter((o) => o.on === true && o.observed === true).map((o) => o.key));
  const zonas = new Set();
  for (const d of devices || []) {
    if (mudos.has(d.id)) continue;
    for (const l of d.links || []) {
      const m = /^zona(\d+)$/.exec(l.role || "");
      if (m && abiertas.has(l.key)) zonas.add(Number(m[1]));
    }
  }
  return [...zonas].sort((a, b) => a - b);
}
// Máximo de la zona en 0 s confirmado: bloquea Regar 1 min y el riego a mano. El texto va en el aviso de máximo.
// «Máximo sin dato» no bloquea: el master todavía no publicó el número y no es un 0.
const textoMaxCero = () => L("Máximo de la zona: 0 s, no riega.", "Zone maximum: 0 s, it does not irrigate.");
const textoSinValvula = () => L("Esta zona no tiene válvula.", "This zone has no valve.");
const textoMudo = () => L("Equipo de la zona sin respuesta.", "The zone's device has no response.");
const textoAtajo = () => L("Riego pausado por atajo.", "Irrigation is paused by a shortcut.");
const textoPrueba = () => L("Hay una prueba en curso.", "There is a test in progress.");
const textoEnCurso = () => L("Ya hay un riego en curso.", "An irrigation is already in progress.");
// El equipo de la zona está mudo en el estado.
const mudoEn = (z, s) => !!z?.deviceId && new Set((s.devices || {}).silent || []).has(z.deviceId);
// Pausa de atajo sobre riego: el estado la publica en shortcut, y el master responde 409.
function riegoPausadoPorAtajo(s) {
  const sc = s?.shortcut;
  return !!(sc?.active && (sc.actions || []).some((a) => a.target === "riego" && a.do === "off"));
}
// Corrida (también pausada: running sigue en verdadero) o cola. Si hay queue, manda la lista.
function riegoOcupado(s) {
  const ir = s?.irrigation || {};
  reconciliarPedidoRiego(ir);
  const cola = Array.isArray(ir.queue) ? ir.queue.length > 0 : Number(ir.queued) > 0;
  return !!pedidoRiego || !!ir.running || cola;
}
// Motivos visibles, sin el texto del máximo 0 (ese va en el aviso, una sola vez).
// exigirValvula: la tarjeta de la zona cuando no hay salida. En Ahora, sin zona elegida, no se dice «sin válvula».
// El programa apagado no entra: un riego a mano sigue siendo válido. El 409 del master cubre el hueco entre este estado y el clic.
function motivosBloqueo(z, s, exigirValvula = false) {
  const motivos = [];
  if (!z?.l) { if (exigirValvula) motivos.push(textoSinValvula()); }
  else if (mudoEn(z, s)) motivos.push(textoMudo());
  if (riegoPausadoPorAtajo(s)) motivos.push(textoAtajo());
  if (s?.irrigation?.test) motivos.push(textoPrueba());
  if (riegoOcupado(s)) motivos.push(textoEnCurso());
  return motivos;
}
// Un solo cálculo para Regar 1 min y para Ahora. aviso (si viene) recibe el aviso de máximo; el motivo no lo repite.
function aplicarBloqueoRegar(boton, motivo, aviso, z, s, exigirValvula = false) {
  const motivos = motivosBloqueo(z, s, exigirValvula);
  const maxTxt = z?.maxCero ? textoMaxCero() : "";
  const bloqueos = [...motivos, maxTxt].filter(Boolean);
  boton._bloqueo = bloqueos.length > 0;
  if (motivo) { motivo.hidden = motivos.length === 0; motivo.textContent = motivos.join(" "); }
  if (aviso) aviso.replaceChildren(...[avisoMaximo(z, s)].filter(Boolean));
  if (boton._validator) boton._validator.refresh();
  else boton.disabled = !!boton._bloqueo || pendingOrders.has(boton.dataset.order || "riego");
  boton.title = bloqueos.join(" ");
}
// Zona max abierta del equipo. null o ausente es sin dato, no 0 (Number(null) === 0 engañaría).
function ajusteZonaMax(d) {
  const max = (d.settings || []).find((x) => String(x.name || "").toLowerCase() === "zona max abierta");
  const valor = max && max.value != null ? Number(max.value) : NaN;
  const sinDato = !Number.isFinite(valor);
  // El master guarda el máximo que se le pidió al equipo: 0 reportado con otro valor pedido es un límite perdido (corte, reinicio).
  const pedido = d.zone_max_configured_s != null ? Number(d.zone_max_configured_s) : NaN;
  return {sinDato, maxCero: valor === 0, maxS: sinDato ? 0 : valor, entidadMax: max ? max.entity : null,
    perdioLimite: valor === 0 && Number.isFinite(pedido) && pedido > 0, pedidoS: Number.isFinite(pedido) ? pedido : 0};
}
// Válvula efectiva de cada zona. Si irrigation.outputs nombra una candidata, es la que usa el master.
// Si no, la primera en el orden de equipos: el mismo first_of del master (confirmados, en orden de registro).
function elegirZonas(devices, outputs) {
  const grupos = new Map();
  for (const d of devices || []) {
    if (d.status === "new") continue;
    const max = ajusteZonaMax(d);
    for (const l of d.links || []) {
      const m = /^zona(\d+)$/.exec(l.role || "");
      if (!m || !salidaDisponible(l, d)) continue;
      const n = Number(m[1]);
      if (!grupos.has(n)) grupos.set(n, []);
      grupos.get(n).push({n, l, deviceId: d.id, equipo: nombreEquipo(d), ...max});
    }
  }
  const claves = new Set((outputs || []).filter((k) => typeof k === "string"));
  const salidaDe = new Map();
  for (const [n, lista] of grupos) {
    const publicada = claves.size ? lista.find((z) => claves.has(z.l.key)) : null;
    salidaDe.set(n, publicada || lista[0]);
  }
  return salidaDe;
}
// Aviso del máximo de la zona (Zona max abierta, en segundos): 0 s confirmado, o sin dato. «Cambiar máximo» abre el campo de ESE equipo.
const enlaceMaximoZona = (deviceId) => "#riego-config/instalacion?campo=zona-max&equipo=" + encodeURIComponent(deviceId);
// «Calibrar» desde el selector de ml: la calibración de la zona (su pliegue) queda abierta y enfocada al llegar.
const enlaceCalibracionZona = (zona) => "#riego-config/instalacion?zona=" + encodeURIComponent(zona) + "&parte=calibracion";
const alcanceMaximoZona = (z) => L("Compartido por todas las zonas de ", "Shared by all zones of ") + z.equipo + ".";
const textoTopeZona = (z) => L("Máximo de la zona: ", "Zone maximum: ") + dur(z.maxS) + ". " + alcanceMaximoZona(z);
const segundosDisponiblesZona = (z, cebado) => z && !z.sinDato ? Math.max(0, z.maxS - cebado) : null;
// El máximo que se pidió y el equipo perdió (corte, reinicio): un dato que la preparación de la zona no da.
const avisoLimitePerdido = (z) => z?.perdioLimite ? h("p", {class: "notice error", role: "alert", "data-limite-perdido": ""},
  L("El riego perdió su límite", "Irrigation lost its limit") + L(": el equipo reporta 0 s y el máximo pedido era ", ": the device reports 0 s and the requested maximum was ") + dur(z.pedidoS) + ".") : null;
function avisoMaximo(z, s, incluirLectura = false) {
  if (!z?.l || !(incluirLectura || z.maxCero || z.sinDato)) return null;
  const problema = z.maxCero || z.sinDato;
  const texto = z.maxCero
    ? textoMaxCero() + " " + L("Subir el máximo para poder regar.", "Raise the maximum to be able to irrigate.")
    : z.sinDato ? L("Máximo sin dato", "Maximum: no data") + (mudoEn(z, s) ? L(": aparece cuando el equipo responda", ": shows up once the device responds") : "") + "."
      : textoTopeZona(z);
  return h("div", {class: "acciones", "data-aviso-max": ""}, avisoLimitePerdido(z),
    h("p", {class: problema ? "notice" : "mute"}, texto + (problema ? " " + alcanceMaximoZona(z) : "")),
    z.entidadMax ? h("a", {class: "btn ghost", href: enlaceMaximoZona(z.deviceId)}, L("Cambiar máximo", "Change maximum")) : null);
}
// Preparación de la zona: la publica el master (GET /irrigation/zones: zones, pump y pressure_switch) y se ve igual en
// Hoy, Programas e Instalación. Sin la ruta (master anterior) no se muestra; una zona que no figura no tiene nada preparado.
const FALTA_ZONA = {valve: L("válvula", "valve"), device_silent: L("que el equipo conteste", "the device to respond"),
  max_unknown: L("que el equipo informe el máximo", "the device to report its maximum"), max_zero: L("subir el máximo, está en 0 s", "raising the maximum, it is 0 s")};
function preparacionZona(ir, n) {
  ir = ir || {};
  const z = Array.isArray(ir.zones) ? ir.zones.find((x) => Number(x.zone) === Number(n)) : null;
  if (!z) return null;
  const faltan = Array.isArray(z.missing) ? z.missing : [];
  const enlace = (href, texto) => h("a", {href}, texto);
  const item = (id, ok, texto, extra = null) => h("li", {"data-prep": id, "data-ok": ok ? "si" : "no"}, texto, extra ? [" · ", extra] : null);
  const agua = ir.pressure_switch ? L("Agua presurizada (presostato)", "Pressurized water (pressure switch)")
    : ir.pump ? L("Bomba: ", "Pump: ") + (nombreSalidaVisible(ir.pump) || ir.pump) : L("Sin bomba", "No pump");
  // El máximo es un ajuste del equipo, no de la zona: se dice una vez, acá, que lo comparten todas sus zonas.
  const max = (z.max_s == null ? L("Máximo: sin dato", "Maximum: no data") : L("Máximo: ", "Maximum: ") + dur(Number(z.max_s)))
    + (z.device ? L(" · compartido por todas las zonas de ", " · shared by all zones of ") + equipoVisible(z.device) : "");
  const flujo = Number(z.flow_ml_min) > 0;
  return h("div", {class: "preparacion-zona", "data-preparacion-zona": String(n)},
    h("p", {"data-prep-estado": z.ready ? "lista" : "falta"}, z.ready ? L("Lista para regar.", "Ready to irrigate.")
      : L("Falta ", "Missing: ") + faltan.map((f) => FALTA_ZONA[f] || f).join(", ") + "."),
    h("ul", {class: "mute"},
      item("agua", true, agua),
      item("valvula", !!z.valve, z.valve ? L("Válvula: ", "Valve: ") + (nombreSalidaVisible(z.valve) || z.valve) : L("Sin válvula", "No valve"),
        z.valve ? null : enlace("#dispositivos", L("Asignar", "Assign"))),
      item("maximo", Number(z.max_s) > 0, max, z.device ? enlace(enlaceMaximoZona(z.device), L("Cambiar", "Change")) : null),
      item("caudal", flujo, flujo ? L("Caudal: ", "Flow rate: ") + fmt(Number(z.flow_ml_min), 1) + " ml/min" : L("Caudal sin medir: ml no disponible", "Flow rate not measured: ml unavailable"),
        enlace(enlaceCalibracionZona(n), flujo ? L("Medir de nuevo", "Measure again") : L("Medir", "Measure")))));
}
// Cada zona regando en su cuadradito, en orden.
const cuadrosZonas = (zs) => zs.length ? h("span", {class: "zonas-regando", role: "img", "aria-label": (zs.length === 1 ? L("Regando zona ", "Irrigating zone ") : L("Regando zonas ", "Irrigating zones ")) + zs.join(L(" y ", " and "))},
  zs.map((z) => h("span", {class: "zona-num"}, String(z)))) : null;
// Problema de riego: el equipo de la bomba o de una válvula sin señal, o una salida que el equipo informa al revés de lo pedido.
function problemaRiego(s, salidas, devices) {
  const mudos = new Set((s.devices || {}).silent || []);
  const sinSenal = (devices || []).filter((d) => mudos.has(d.id) && (d.links || []).some((l) => ROL_RIEGO.test(l.role || ""))).length;
  if (sinSenal) return sinSenal === 1 ? L("Equipo de riego sin respuesta", "Irrigation device with no response") : sinSenal + L(" equipos de riego sin respuesta", " irrigation devices with no response");
  const n = salidas.filter((o) => o.observed != null && o.observed !== o.on).length;
  return n ? (n === 1 ? L("Una salida de riego no hace lo pedido", "An irrigation output is not doing what was asked") : n + L(" salidas de riego no hacen lo pedido", " irrigation outputs are not doing what was asked")) : null;
}
