// Unidad y nombre por sufijo de la clave (clima1/clima/temp es temp); lo que no se conoce se muestra tal cual.
const VARS = {
  temp: {nombre: L("temperatura", "temperature"), unidad: "°C", dec: 1}, rh: {nombre: L("humedad", "humidity"), unidad: "%", dec: 1},
  vpd: {nombre: "VPD", unidad: "kPa", dec: 2}, co2: {nombre: "CO₂", unidad: "ppm", dec: 0}, lux: {nombre: L("luz", "light"), unidad: "lx", dec: 0}
};
const WHY = {
  disabled: L("apagado", "off"), no_target: L("sin objetivo", "no target"), bad_band: L("banda inválida", "invalid band"), no_data: L("sin dato", "no data"), in_band: L("en objetivo", "on target"), out_of_band: L("fuera del objetivo", "off target"),
  phase_by_vpd: L("la fase controla por VPD", "the phase controls by VPD"), phase_by_rh: L("la fase controla por HR", "the phase controls by RH"),
  demand: L("pide", "calling"), co2_lights_off: L("luces apagadas, sin CO₂", "lights off, no CO₂"), co2_exhaust: L("extractor prendido, sin CO₂", "exhaust fan on, no CO₂"), co2_wait: L("Mezclando", "Mixing")
};
const variableDe = (key) => key.slice(key.lastIndexOf("/") + 1);
function puntosConParTempRh(devices, room) {
  const pairs = new Map(), owners = new Map();
  for (const d of devices || []) {
    if (d.status !== "confirmed" || d.room !== room || typeof d.id !== "string" || !d.id) continue;
    if (!pairs.has(d.id)) pairs.set(d.id, new Map());
    for (const link of d.links || []) {
      if (!link || (link.role && link.role !== "") || typeof link.key !== "string") continue;
      const slash = link.key.lastIndexOf("/");
      if (slash < 1) continue;
      const variable = link.key.slice(slash + 1);
      if (variable !== "temp" && variable !== "rh") continue;
      const point = link.key.slice(0, slash);
      const byPoint = pairs.get(d.id);
      const pair = byPoint.get(point) || {temp: false, rh: false};
      pair[variable] = true;
      byPoint.set(point, pair);
      if (!owners.has(point)) owners.set(point, new Set());
      owners.get(point).add(d.id);
    }
  }
  const ambiguous = new Set();
  for (const [, devicesForPoint] of owners) {
    if (devicesForPoint.size > 1) for (const id of devicesForPoint) ambiguous.add(id);
  }
  const groups = [];
  for (const [device, byPoint] of pairs) {
    if (ambiguous.has(device)) continue;
    const points = [...byPoint].filter(([point, pair]) => owners.get(point)?.size === 1 && pair.temp && pair.rh)
      .map(([point]) => point).sort();
    if (points.length === 2) groups.push({device, points});
  }
  return groups.sort((a, b) => a.device.localeCompare(b.device));
}
function slotsVisiblesTempRh(groups, saved) {
  const visible = Object.create(null);
  let needsSave = false;
  for (const group of groups) {
    const existing = group.points.map((point) => Object.hasOwn(saved, point) ? saved[point] : null);
    if (existing.some((assignment) => assignment && assignment.device !== group.device)) continue;
    const forDevice = Object.entries(saved).filter(([, assignment]) => assignment && assignment.device === group.device);
    if (forDevice.some(([point]) => !group.points.includes(point)) || forDevice.length > 2) continue;
    const count = existing.filter(Boolean).length;
    if (count === 2) {
      const [a, b] = existing.map((assignment) => assignment && assignment.slot);
      if ((a === "A" && b === "B") || (a === "B" && b === "A")) {
        visible[group.points[0]] = a; visible[group.points[1]] = b;
      }
      continue;
    }
    if (count === 1) {
      const index = existing[0] ? 0 : 1, savedSlot = existing[index].slot;
      if ((savedSlot !== "A" && savedSlot !== "B") || forDevice.length !== 1) continue;
      visible[group.points[index]] = savedSlot;
      visible[group.points[1 - index]] = savedSlot === "A" ? "B" : "A";
      needsSave = true;
      continue;
    }
    if (forDevice.length !== 0 || group.points.some((point) => Object.hasOwn(saved, point))) continue;
    visible[group.points[0]] = "A"; visible[group.points[1]] = "B";
    needsSave = true;
  }
  return {visible, needsSave};
}
function motivoAire(a) {
  if (a.idle === "apagado_forzado") return L("Apagado forzado. Tocar Retomar control para reanudar el control y la emergencia.", "Forced off. Tap Resume control to resume control and emergency cooling.");
  if (a.emergency) return L("Emergencia: el master pide Frío con la consigna mínima del equipo. Revisar que esté prendido y enfriando.", "Emergency: the master requests Cool at the equipment’s minimum setpoint. Check that it is on and cooling.");
  if (a.idle === "sin_respuesta") {
    // En la mínima el master da los datos; la señal sólo se nombra tras una baja de la consigna.
    if (/^El aire está en su mínima, /.test(a.text)) return avisoEnIdioma(a.text);
    if (Number.isFinite(a.outlet_c) && Number.isFinite(a.mean)) {
      const enfriamiento = a.mean - a.outlet_c;
      if (enfriamiento >= AIRE_SALIDA_ENFRIANDO_C) return L("El aire está enfriando pero no le alcanza la potencia", "The air conditioner is cooling, but it does not have enough capacity");
      if (enfriamiento < AIRE_SALIDA_SIN_FRIO_C) return L("El aire no está enfriando: revisar que reciba la señal (prendido, en Frío, LED)", "The air conditioner is not cooling: check that it receives the signal (on, in Cool mode, LED)");
    }
    return L("El aire no logra bajar la temperatura. Puede que no reciba la señal (revisar que esté prendido, en Frío, y la posición del LED) o que no le alcance la potencia", "The air conditioner cannot lower the temperature. It may not be receiving the signal (check that it is on, in Cool mode, and the LED position), or it may not have enough capacity");
  }
  if (a.idle === "sin_canopy") return L("Sin dato de la canopia: el aire quedó en ", "No canopy data: the air conditioner stayed at ") +
    (Number.isFinite(a.setpoint) ? fmt(a.setpoint, 1) + " °C" : "—");
  const parado = {
    apagado: L("El control del aire está apagado.", "Air conditioner control is off."),
    sin_configurar: L("Falta confirmar el protocolo. Completar el asistente.", "The protocol needs confirmation. Complete the setup assistant."),
    buscando: L("El nodo está buscando el protocolo. Detener la búsqueda para seguir.", "The node is searching for the protocol. Stop the search to continue."),
    sin_aire: L("No hay un aire para manejar: en Equipos abrir el equipo Aire, tocar «Configurar salidas» y elegir «Aire» como función de su salida.", "There is no air conditioner to drive: in Devices open the Air device, tap “Configure outputs” and choose “Air” as the function of its output."),
    sin_contacto: L("El aire no responde: el master no llega a su nodo (señal débil o nodo bloqueado). No le envía nada hasta que vuelva; si no vuelve solo, reiniciarlo.", "The air conditioner is not answering: the master cannot reach its node (weak signal or hung). It sends nothing until it comes back; if it does not come back on its own, restart it.")};
  if (a.idle) return parado[a.idle] || a.idle;
  return a.door_open ? L("Puerta abierta: no cuenta para la media de control.", "Door open: excluded from the control average.") : "";
}
// Causas de ventilación que trae /state: Control y el detalle de Estado (y Riego, por la misma fila) las dicen igual, en la lengua de la web.
const CAUSA_VENTILACION = new Map([
  ["ventilación", L("Ventilación permanente", "Permanent ventilation")],
  ["ventilación omitida: salida CO2 o riego", L("Ventilación omitida: la salida es de CO₂ o riego", "Ventilation skipped: the output is CO₂ or irrigation")],
  ["fin de ventilación", L("Ventilación quitada", "Ventilation removed")],
]);
// Una regla se nombra por su descripción (el campo «Descripción» de Reglas); sin descripción, por su id.
function nombreRegla(id, reglas = []) {
  const r = (reglas || []).find((x) => x.id === id);
  return r && r.name && r.name !== r.id ? inicial(nombreFabrica(r.name)) : id;
}
function causa(t, controladores = [], reglas = []) {
  if (CAUSA_VENTILACION.has(t)) return CAUSA_VENTILACION.get(t);
  const nombres = nombresControladores(controladores), porId = new Map(controladores.map((c, i) => [c.id, nombrePropio(c) ? L("ambiente «", "climate «") + nombres[i] + "»" : L("ambiente de ", "") + bajo(nombres[i]) + L("", " climate")]));
  return t
    // El master agrega el nombre al final de la causa ("controlador:hr (demand) Humedad del clima"): se lee por el nombre de la web, no dos veces.
    .replace(/controlador:(\S+) [(](\w+)[)]( [^\n]*)?/g, (m, id, w) => porId.has(id) ? porId.get(id) + " · " + (WHY[w] || w) : m)
    .replace(/[(](\w+)[)]/g, (m, w) => WHY[w] ? "(" + WHY[w] + ")" : m)
    .replace(/regla:(.*)/g, (m, id) => L("regla «", "rule «") + nombreRegla(id, reglas) + "»")
    .replace(/luz:horario/g, L("horario de luz", "light schedule"))
    .replace(/riego:zona(\d+)/g, L("riego de la zona $1", "zone $1 irrigation"));
}
// Lo que dice quién manda una salida: la causa ya nombra al dueño cuando es un controlador, una regla, la luz, el riego o lo manual.
const quienManda = (o, controladores, reglas = []) => !o.owner ? T.sinOrdenes
  : !o.cause ? inicial(DUENO[o.owner] || o.owner)
  : CAUSA_PROPIA.test(o.cause) || CAUSA_VENTILACION.has(o.cause) ? inicial(causa(o.cause, controladores, reglas))
  : inicial(DUENO[o.owner] || o.owner) + " · " + causa(o.cause, controladores, reglas);
const FUENTES = {average: L("Promedio", "Average"), single: L("Un sensor", "One sensor"), first: L("Principal con respaldo", "Main with backup"), min: L("Mínimo", "Minimum"), max: L("Máximo", "Maximum"), diff: L("Diferencia A−B", "Difference A−B")};
// Contrato de luces en el último /state. Sin `light` (o sin ser objeto) queda null y Operar sigue como hoy.
let luzVigente = null;
// La alimentación de una luz regulable («Lámparas») no va en las listas de salidas (Estado y la tarjeta del equipo):
// se corta desde Luces, y el corte lo dice la fila de la luz. Sin luz regulable, la alimentación sí se muestra.
function sinAlimentacionDeLuz(s, salidas) {
  const key = s?.light?.power?.key;
  const hayRegulable = (s?.outputs || []).some((o) => o.dimmable === true && o.key !== key);
  return hayRegulable ? salidas.filter((o) => o.key !== key) : salidas;
}
const rhParaVpdHoja = (t, vpd, off) => (svp(t + off) - vpd) / svp(t) * 100;
// qué le falta a un ambiente para regular, en el orden de la cadena (ambiente, lectura, salida) y con
// la ruta para arreglarlo. Estado y Control dicen lo mismo. Vacía: el control es efectivo.
// Qué salidas toma de verdad lo publica el master en `takes` (rol -> claves, ya con `keys` y sin el aire del módulo):
// un rol no regula si no toma ninguna o si todas las que toma están en manual. Sin `takes` no se dice nada de salidas.
// `lugares` son los puntos a la vista: la fuente se nombra igual que en el resto de la pantalla («Sensor A (Clima 1)»).
function motivosAmbiente(cfg, vivo, outputs, devices, {lugares = []} = {}) {
  if (!cfg) return [];
  const abrir = "#control/ambiente/" + encodeURIComponent(cfg.id);
  if (cfg.enabled === false || vivo?.why === "disabled") return [{clave: "apagado", texto: L("Ambiente apagado", "Climate off"),
    accion: L("Abrir el ambiente", "Open the climate"), destino: abrir}];
  const motivos = [];
  if (vivo && (vivo.no_data || vivo.why === "no_data")) {
    const puntos = cfg.source?.points || [], vistos = [...new Set([...lugares, ...puntos])];
    const equipo = devices.find((d) => (d.links || []).some((l) => puntos.some((p) => l.key.startsWith(p + "/"))));
    motivos.push({clave: "lectura", texto: L("Sin lectura de ", "No reading from ") + (puntos.length ? puntos.map((p) => nombrePunto(p, vistos)).join(" + ") : L("su fuente", "its source")),
      accion: L("Revisar el equipo", "Check the device"), destino: equipo ? hashAncla("dispositivos", equipo.id) : "#dispositivos"});
  }
  const takes = vivo?.takes && typeof vivo.takes === "object" && !Array.isArray(vivo.takes) ? vivo.takes : null;
  if (!takes) return motivos;
  const porClave = new Map(outputs.map((o) => [o.key, o]));
  for (const [rol, claves] of Object.entries(takes)) {
    if (!rol || !Array.isArray(claves)) continue;
    if (!claves.length) {
      const delRol = devices.flatMap((d) => (d.links || []).filter((l) => l.role === rol).map((l) => l.key));
      // Con salidas del rol que este ambiente no toma (su lista de salidas), se arregla en el ambiente; sin ninguna, en Equipos.
      motivos.push({clave: "salida", texto: L("Sin salida ", "No output ") + nombreClave(rol), ...(delRol.length
        ? {accion: L("Abrir el ambiente", "Open the climate"), destino: abrir} : {accion: L("Asignar en Equipos", "Assign in Devices"), destino: "#dispositivos"})});
      continue;
    }
    const manuales = claves.map((k) => porClave.get(k)).filter((o) => o?.manual);
    if (manuales.length < claves.length) continue;
    for (const o of manuales) {
      const nombre = nombreSalidaVisible(o.key, devices);
      motivos.push({clave: "manual", key: o.key, nombre, texto: nombre + L(" en manual", " in manual"), accion: L("Ver la salida", "See the output"), destino: hashSalida(o.key)});
    }
  }
  return motivos;
}
