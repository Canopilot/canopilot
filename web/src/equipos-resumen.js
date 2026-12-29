// IP y puerto como se configuran: la tarjeta y la conexión muestran lo mismo.
const hostPuerto = (d) => d.host + (d.port != null ? ":" + d.port : "");

// El ícono de su fila: lo que mide o maneja.
function iconoEquipo(d) {
  const familia = String({"canopilot.aire": "aire", "canopilot.co2": "co2"}[d.firmware?.project] || familiaDe(d) || d.kind || "").toLowerCase();
  const propio = {potencia: "rayo", riego: "gota", aire: "aire", co2: "co2", clima: "termometro"}[familia];
  return propio || (d.links.some((l) => esSalidaEntidad(l.entity, d.driver)) ? "enchufe" : "equipo");
}

// Lo que el equipo ofrece. Con salidas maneja algo; sin salidas, sólo mide: así se agrupan en la lista.
function salidasQueOfrece(d) {
  const ajustes = new Set((d.settings || []).map((s) => s.entity));
  return d.inventory?.known
    ? (d.seen || []).filter((entity) => tipoFilaSalida(entity, d.driver, ajustes) !== null).length
    : d.links.filter((l) => esSalidaEntidad(l.entity, d.driver) && salidaDisponible(l, d)).length;
}
const medicionesDe = (d) => d.links.filter((l) => {
  const tipo = l.entity.split("/")[0];
  if (l.present === false || esSenalTecnica(l.key || "")) return false;
  if (esTercero(d)) return !esSalidaEntidad(l.entity, d.driver);
  if (tipo !== "sensor" && tipo !== "binary_sensor") return false;
  return tipo !== "sensor" || magnitudSensor(tipo, l.entity, d.units?.[l.entity])?.medicion !== false;
});

// La fila cerrada dice lo que el equipo ofrece y si responde; cuándo contestó por última vez, sólo si ahora no responde.
function resumenEquipo(d) {
  const edad = typeof d.last_seen_age_s === "number" ? d.last_seen_age_s : null;
  const salidas = salidasQueOfrece(d), sensores = medicionesDe(d).length;
  const pausa = pausaTexto(d);
  const [estado, clase] = d.update?.installing ? [L("Actualizando…", "Updating…"), "espera"] : edad === null ? [L("Sin contacto", "No contact"), "mudo"]
    : d.silent === true ? [L("Sin respuesta", "No response"), "mudo"] : d.silent === false ? [L("En línea", "Online"), ""] : [L("Sin dato", "No data"), "espera"];
  const ofrece = [salidas ? salidas + (salidas === 1 ? L(" salida", " output") : L(" salidas", " outputs")) : null,
    sensores ? sensores + (sensores === 1 ? " sensor" : L(" sensores", " sensors")) : null].filter(Boolean).join(", ") || L("Sin señales enlazadas", "No linked signals");
  const chips = [d.rssi_dbm < -75 ? senalTexto(d) : null, pausa ? h("span", {class: "chip paused"}, pausa) : null].filter(Boolean);
  return [h("span", {class: "fila-sub equipo-ofrece"}, ofrece + (clase === "mudo" && edad !== null ? L(" · último contacto ", " · last contact ") + hace(segs(edad)) : "")),
    h("span", {class: "equipo-estado " + clase, "data-vigente-master": ""}, estado), chips.length ? h("div", {class: "chips-equipo"}, chips) : null].filter(Boolean);
}

// Firmware que el nodo dice al contestar el latido. Entre nodos del mismo proyecto (los tres Clima), el que tiene
// una compilación más vieja que otro va en warning: es el que quedó sin actualizar. Un nodo con la entidad update
// (d.update) dice él mismo si hay uno más nuevo: ahí manda «Actualizar a X» (actualizacionDelEquipo).
let firmwareMasNuevo = new Map();
const dosCifras = (n) => String(n).padStart(2, "0");
function fechaCompilado(epoch, conAnio = false) {
  const f = new Date(epoch * 1000);
  return dosCifras(f.getDate()) + "/" + dosCifras(f.getMonth() + 1) + (conAnio ? "/" + f.getFullYear() : "") + " " + dosCifras(f.getHours()) + ":" + dosCifras(f.getMinutes());
}
function firmwareChip(d) {
  const fw = d.firmware;
  if (!fw || !Number.isFinite(fw.built)) return null;
  const texto = "firmware " + fechaCompilado(fw.built);
  return !d.update && fw.project && fw.built < (firmwareMasNuevo.get(fw.project) || 0)
    ? h("span", {class: "chip warning firmware-viejo", title: L("Otro equipo del mismo tipo tiene un firmware más nuevo", "Another device of the same type has newer firmware")}, texto + L(" (hay uno más nuevo)", " (there is a newer one)"))
    : h("span", {class: "chip etiqueta"}, texto);
}
function firmwareTexto(d) {
  const fw = d.firmware;
  if (!fw) return null;
  return h("div", {class: "mute firmware-equipo"}, "Firmware " + [[fw.project, fw.version].filter(Boolean).join(" "),
    fw.esphome ? "ESPHome " + fw.esphome : "", Number.isFinite(fw.built) ? "compilado " + fechaCompilado(fw.built, true) : ""].filter(Boolean).join(" · "));
}

// Reinicios del nodo (sensor Prendido y Motivo reinicio del paquete base). Con reinicios en la última hora, cuántos;
// si no, cuánto lleva prendido. Así se distingue un nodo que se reinicia de uno que sólo pierde la WiFi.
function reiniciosChip(d) {
  if (d.restarts_hour > 0)
    return h("span", {class: "chip warning reinicios-chip"}, d.restarts_hour + (d.restarts_hour === 1 ? L(" reinicio en la última hora", " restart in the last hour") : L(" reinicios en la última hora", " restarts in the last hour")));
  return typeof d.uptime_s === "number" ? h("span", {class: "chip etiqueta reinicios-chip"}, L("prendido hace ", "on for ") + segs(d.uptime_s)) : null;
}
function reiniciosTexto(d) {
  const chip = reiniciosChip(d);
  const lista = (d.restarts || []).slice().reverse();
  const partes = [d.restarts_hour > 0 && typeof d.uptime_s === "number" ? L("Prendido hace ", "On for ") + segs(d.uptime_s) : null,
    typeof d.chip_temp_c === "number" ? L("chip a ", "chip at ") + fmt(d.chip_temp_c, 1) + " °C" : null,
    d.reset_reason ? L("motivo del último arranque: ", "reason for the last start: ") + d.reset_reason : null].filter(Boolean);
  if (!chip && !partes.length && !lista.length) return null;
  return h("div", {class: "reinicios-equipo", "data-reinicios": ""}, chip, partes.length ? h("p", {class: "mute"}, partes.join(" · ")) : null,
    lista.length ? h("details", {}, sumFlecha(L("Reinicios vistos (", "Restarts seen (") + lista.length + ")"),
      h("ul", {}, ...lista.map((r) => h("li", {}, (Number.isFinite(r.epoch) ? fechaCompilado(r.epoch, true) : hace(segs(r.age_s))) + " · " + (r.reason || L("sin motivo", "no reason")))))) : null);
}

// Señal bajo -75 dBm: chip warning con senal-debil y "(débil)"; -75 justo es normal.
function senalTexto(d) {
  if (typeof d.rssi_dbm !== "number") return null;
  const texto = L("señal ", "signal ") + Math.round(d.rssi_dbm) + " dBm";
  return d.rssi_dbm < -75 ? h("span", {class: "chip warning senal-debil"}, texto + L(" (débil)", " (weak)")) : h("span", {class: "chip etiqueta"}, texto);
}
// Cruce del equipo con sus señales, salidas, ambientes y reglas: lo usan la ficha de referencias y la confirmación de Quitar.
function coincidenciasDelEquipo(d, contexto, soloAusentes = false) {
  const links = (d.links || []).filter((l) => l && typeof l.key === "string" && l.key &&
    (!soloAusentes || l.present === false || d.inventory?.missing?.includes(l.entity)));
  const sensores = links.filter((l) => /^(sensor|binary_sensor)\//.test(l.entity || ""));
  const salidas = links.filter((l) => esSalidaEntidad(l.entity || "", d.driver));
  const incluyePunto = (puntos, buscado, visitados = new Set()) => puntos.some((p) => {
    if (p === buscado) return true;
    if (visitados.has(p)) return false;
    visitados.add(p);
    const v = contexto.virtuals?.find((v) => v.id === p);
    return v && incluyePunto(v.points || v.source?.points || [], buscado, visitados);
  });
  const controllerHits = contexto.controllers.filter((c) => {
    const puntos = Array.isArray(c.source?.points) ? c.source.points : [];
    const salidasControl = Array.isArray(c.outputs) ? c.outputs : [];
    return sensores.some((l) => incluyePunto(puntos, lugarDe(l.key)) && (!soloAusentes ||
      c.variable === variableDe(l.key) || (c.variable === "vpd" && ["temp", "rh"].includes(variableDe(l.key))))) ||
      salidas.some((l) => l.role && salidasControl.some((o) => o.role === l.role));
  });
  const idsControl = new Set(controllerHits.map((c) => c.id));
  const partesRegla = (r) => [r.when, ...(Array.isArray(r.if) ? r.if : []), ...(Array.isArray(r.do) ? r.do : [])].filter(Boolean);
  const ruleHits = contexto.rules.filter((r) => {
    const partes = partesRegla(r);
    const directo = partes.some((p) => sensores.some((l) => {
      if (p.key === l.key) return true;
      const variable = variableDe(l.key), usada = variableDe(p.key || "");
      return soloAusentes && !!p.key && !!variable && (usada === variable || (usada === "vpd" && ["temp", "rh"].includes(variable))) &&
        incluyePunto([lugarDe(p.key)], lugarDe(l.key));
    }) ||
      salidas.some((l) => p.output === l.key || p.key === l.key + "_duty") ||
      (p.kind === "irrigate" && Number.isInteger(Number(p.zone)) && salidas.some((l) => l.role === "zona" + Number(p.zone))));
    const porControl = partes.some((p) => p.kind === "target" && idsControl.has(p.controller));
    return directo || porControl;
  });
  return {sensores, salidas, controllerHits, ruleHits};
}
// Quitar: nombres de los ambientes y reglas que dependen del equipo. null si no se pudieron consultar.
function dependientesDelEquipo(d, contexto) {
  if (!contexto?.state || !Array.isArray(contexto.controllers) || !Array.isArray(contexto.rules)) return null;
  const {controllerHits, ruleHits} = coincidenciasDelEquipo(d, contexto);
  const nombresControl = nombresControladores(contexto.controllers);
  return {
    ambientes: contexto.controllers.map((c, i) => (controllerHits.includes(c) ? nombresControl[i] : null)).filter(Boolean),
    reglas: ruleHits.map((r) => nombreFabrica(r.name || r.id)),
  };
}
function referenciasDelEquipo(d, contexto, soloAusentes = false) {
  if (!contexto?.state || !Array.isArray(contexto.controllers) || !Array.isArray(contexto.rules))
    return h("details", {class: "device-references", "data-device-references": d.id}, sumFlecha(L("Referencias · sin consultar", "References · not checked")),
      h("p", {class: "mute"}, L("No se pudieron consultar las reglas y los ambientes; las referencias quedan desconocidas.", "The rules and the climates could not be checked; the references stay unknown.")));
  const {sensores, salidas, controllerHits, ruleHits} = coincidenciasDelEquipo(d, contexto, soloAusentes);
  const nombresControl = nombresControladores(contexto.controllers);
  const controlNames = new Map(contexto.controllers.map((c, i) => [c.id, nombresControl[i]]));
  const ambientes = controllerHits.map((c) => h("div", {"data-referencia-control": c.id},
    h("a", {href: hashControl("ambiente", c.id)}, controlNames.get(c.id) || c.id)));
  const reglas = ruleHits.map((r) => h("div", {"data-referencia-regla": r.id},
    h("a", {href: hashControl("reglas", r.id)}, nombreFabrica(r.name || r.id))));
  const lista = (titulo, filas) => filas.length ? h("div", {}, h("b", {}, titulo), h("div", {class: "list"}, filas)) : null;
  if (soloAusentes) return ambientes.length || reglas.length ? h("section", {class: "sub", "data-revision-impacto": d.id},
    h("h3", {}, L("Reglas y ambientes afectados", "Affected rules and climates")),
    lista(L("Ambientes", "Climates"), ambientes), lista(L("Reglas", "Rules"), reglas)) : null;
  const state = contexto.state, keysHistoria = new Set([...(state.sensors || []).map((s) => s.key), ...contexto.keys]);
  const outputs = state.outputs || [];
  const hayPuntoGrafico = (state.sensors || []).some((s) => VARIABLES_UNIFICADO.includes(variableDe(s.key)));
  const nombreSensor = nombresSensores([...new Set([...keysHistoria, ...sensores.map((l) => l.key)])]);
  const nombreSalida = nombresSalidas([...outputs, ...salidas], [...equiposRotulos.filter((x) => x.id !== d.id), d]);
  const senales = sensores.length ? sensores.map((l) => {
    const disponible = keysHistoria.has(l.key);
    const historial = disponible ? h("span", {class: "mute"}, L("con historial", "with history"))
        : h("span", {class: "mute"}, L("Sin lectura ni historial publicado", "No reading or published history"));
    return h("div", {class: "device-reference-signal", "data-device-signal": l.key}, h("b", {}, nombreSensor.get(l.key) || l.key), " · ", historial);
  }) : [h("p", {class: "mute"}, L("Este equipo no tiene señales enlazadas.", "This device has no linked signals."))];
  const historialSalidas = salidas.length ? salidas.map((l) => {
    const o = outputs.find((x) => x.key === l.key);
    const falta = l.present === false || d.inventory?.missing?.includes(l.entity);
    const titulo = h("b", {}, (nombreSalida.get(l.key) || l.key) + (falta ? L(" (no existe)", " (does not exist)") : ""));
    const attrs = {class: "device-reference-signal", "data-device-output": l.key};
    if (esSalidaDeIluminacion(l, d.driver, state.light?.power?.key)) return h("div", attrs, titulo);
    const href = o && !o.climate && hayPuntoGrafico ? "#graficos?salida=" + encodeURIComponent(l.key) : null;
    const accion = href ? h("a", {class: "btn ghost chico", href}, L("Ver historial y detalle", "See history and detail"))
      : h("span", {class: "mute"}, o && !o.climate ? L("Detalle binario no disponible desde Gráficos en esta sala", "Binary detail not available from Charts in this room") : L("Sin detalle binario publicado", "No published binary detail"));
    return h("div", attrs, titulo, " · ", accion);
  }) : [h("p", {class: "mute"}, L("Este equipo no tiene salidas enlazadas.", "This device has no linked outputs."))];
  const vacios = [!sensores.length ? L("señales", "signals") : null, !salidas.length ? L("salidas", "outputs") : null, !controllerHits.length ? L("ambientes", "climates") : null, !ruleHits.length ? L("reglas", "rules") : null].filter(Boolean);
  return h("details", {class: "device-references", "data-device-references": d.id},
    sumFlecha(L("Referencias · ", "References · ") + ([
      controllerHits.length ? controllerHits.length + (controllerHits.length === 1 ? L(" ambiente", " climate controller") : L(" ambientes", " climate controllers")) : null,
      ruleHits.length ? ruleHits.length + (ruleHits.length === 1 ? L(" regla", " rule") : L(" reglas", " rules")) : null
    ].filter(Boolean).join(" · ") || L("ningún ambiente ni regla", "no climate controller or rule"))),
    h("p", {class: "mute"}, L("Coincidencias de configuración por señal, punto o función. No indican que una regla esté activa ni confirman un efecto físico.", "Configuration matches by signal, point or function. They do not mean that a rule is active, nor do they confirm a physical effect.")),
    sensores.length ? h("div", {}, h("b", {}, L("Señales", "Signals")), h("div", {class: "list"}, senales)) : null,
    salidas.length ? h("div", {}, h("b", {}, L("Salidas", "Outputs")), h("div", {class: "list"}, historialSalidas)) : null,
    lista(L("Ambientes", "Climates"), ambientes), lista(L("Reglas", "Rules"), reglas),
    vacios.length ? h("p", {class: "mute referencias-vacias"}, L("Sin referencias de ", "No references from ") + vacios.join(", ") + ".") : null);
}
// Catálogo de Clima: el mismo contrato que el master (familia, dirección o puerto, y dato). No mira el nombre
// anunciado ni el rótulo, y no asigna rol. Una entidad que se parece y no entra queda sin propuesta.
const SLOTS_CLIMA = new Set(["sht3x_44", "sht3x_45", "sht4x_44", "sht4x_45", "sht4x_46", "ahtx_38", "ht21_40", "bme280_76", "bme280_77", "bmp280_76", "bmp280_77", "bh1750_23", "bh1750_5c", "dht_1", "dht_2", "dht_3", "scd4x_62", "scd30_61", "mhz19_uart", "s8_uart"]);
const CANALES_CLIMA = [
  ["Temperatura clima_", "temp", "\u00b0C", () => L("Temperatura", "Temperature")],
  ["Humedad clima_", "rh", "%", () => L("Humedad", "Humidity")],
  ["Presion clima_", "pressure", "hPa", () => L("Presi\u00f3n", "Pressure")],
  ["Luz clima_", "lux", "lx", () => L("Luz", "Light")],
  ["CO2 clima_", "co2", "ppm", () => L("CO2", "CO2")],
];
// «WiFi senal» es el nombre de la entidad del firmware: a la vista va con eñe (o en inglés).
const nombreEntidadVisible = (n) => /^wifi se[nñ]al$/i.test(n) ? L("WiFi señal", "WiFi signal") : n;
// El chip de un canal del Clima a la vista: sht3x_44 se lee «SHT3x 44».
const chipVisible = (slot) => { const [modelo, resto] = slot.split("_"); return modelo.toUpperCase().replace(/X$/, "x") + (resto ? " " + resto : ""); };
function canalClima(entity, unit) {
  if (!entity.startsWith("sensor/")) return null;
  const nombre = entity.slice("sensor/".length);
  if (!nombre || nombre.includes("/")) return null;
  let parece = false;
  for (const [prefijo, sufijo, unidad, nombreCanal] of CANALES_CLIMA) {
    if (!nombre.startsWith(prefijo)) continue;
    parece = true;
    const slot = nombre.slice(prefijo.length);
    if (!SLOTS_CLIMA.has(slot)) continue;
    const luz = slot.startsWith("bh1750_");
    if (luz !== (sufijo === "lux")) continue;
    // Presión: BME280 y BMP280. Humedad: no la mide el BMP280. CO₂: sólo los sensores de CO₂.
    if (sufijo === "pressure" && !/^bm[ep]280_/.test(slot)) continue;
    if (sufijo === "rh" && slot.startsWith("bmp280_")) continue;
    if ((sufijo === "co2") !== /^(scd4x|scd30|mhz19|s8)_/.test(slot)) continue;
    if (unit !== undefined && unit !== "" && unit !== unidad) return {contradictorio: true};
    return {key: slot + "/" + sufijo, nombre: nombreCanal()};
  }
  return parece ? {contradictorio: true} : null;
}
// Lectura de CO₂ y la alarma: se miran y no llevan rol.
function canalCo2(entity, unit) {
  // La lectura la propone el clasificador: si hay dos ppm, no se elige sensor/CO2 por el nombre.
  // Una unidad que no es ppm no cae en esa propuesta. La alarma no la conoce el clasificador.
  if (entity === "sensor/CO2") {
    if (unit !== undefined && unit !== "" && unit !== "ppm") return {contradictorio: true};
    return null;
  }
  if (entity === "binary_sensor/Alarma CO2") return {key: "alarma_co2", nombre: L("Alarma CO₂", "CO₂ alarm")};
  return null;
}
function nombreDeSufijo(sufijo) {
  const variable = sufijo.slice(sufijo.lastIndexOf("/") + 1);
  if (variable === "temp") return L("Temperatura", "Temperature");
  if (variable === "rh") return L("Humedad", "Humidity");
  if (variable === "lux") return L("Luz", "Light");
  if (variable === "co2") return "CO₂";
  if (variable === "pressure") return L("Presi\u00f3n", "Pressure");
  return inicial(variable);
}
function mismosEnlaces(a, b) {
  const firma = (l) => [l?.entity || "", l?.key || "", l?.role || "", l?.label || ""].join("\0");
  const A = (a || []).map(firma).sort(), B = (b || []).map(firma).sort();
  return A.length === B.length && A.every((x, i) => x === B[i]);
}
// Roles de una señal según tipo y magnitud. La corrección sólo va en mediciones.
// El riel de 5 V es diagnóstico aunque la unidad sea V; otra tensión sí se corrige.
// Un sensor numérico que no se reconoce conserva la corrección y no ofrece roles de actuador.
function magnitudSensor(tipo, entidad, unidad) {
  const i = entidad.indexOf("/");
  const nombre = (i < 0 ? entidad : entidad.slice(i + 1)).toLowerCase();
  const u = String(unidad || "");
  if (tipo === "binary_sensor" && /co2|co₂/.test(nombre)) return {medicion: false, roles: [""]};
  if (tipo === "binary_sensor") return /flujo|flow/.test(nombre) ? {medicion: false, roles: ["", "puerta", "falla", "flujo"]} : {medicion: false, roles: ["", "puerta", "falla"]};
  if (tipo !== "sensor") return null;
  if (/wifi|rssi|señal|senal|signal/.test(nombre) || u.toLowerCase() === "dbm") return {medicion: false, roles: [""]};
  if (/duty/.test(nombre)) return {medicion: false, roles: [""]};
  if (/riel|rail|5\s*v/.test(nombre)) return {medicion: false, roles: [""]};
  if (u === "V" || u === "v") return {medicion: true, roles: [""]};
  if (u === "lx" || /lux|luz/.test(nombre)) return {medicion: true, roles: ["", "luz_sensor"]};
  if (/flujo|flow/.test(nombre)) return {medicion: true, roles: ["", "flujo"]};
  if (u === "°C" || u === "°F" || u === "C" || u === "F" || /temp/.test(nombre)) return {medicion: true, roles: [""]};
  if (u === "%" || /humedad|(^|[^a-z])rh([^a-z]|$)/.test(nombre)) return {medicion: true, roles: [""]};
  if (u.toLowerCase() === "ppm" || /co2/.test(nombre)) return {medicion: true, roles: [""]};
  if (u === "kPa" || /vpd/.test(nombre)) return {medicion: true, roles: [""]};
  if (u === "hPa" || /presi[oó]n|pressure/.test(nombre)) return {medicion: true, roles: [""]};
  return {medicion: true, roles: [""]};
}
// Señales que no se muestran en Editar: diagnósticos del nodo (el master usa el arranque para ver reinicios) y la apertura de
// la válvula, que va en su fila. Si alguna ya está enlazada, se ve igual: el guardado no la pierde.
const SENALES_OCULTAS = ["sensor/Prendido", "sensor/Temperatura chip", "sensor/CO2 valvula ultima hora"];
// La corrección va sólo en mediciones con unidad conocida; el «?» da un ejemplo en esa unidad.
const UNIDADES_CORREGIBLES = ["°C", "°F", "%", "ppm", "lx", "kPa", "hPa", "V"];
function ayudaCorreccion(unidad) {
  if (unidad === "°C" || unidad === "°F") return L(`Si marca 25 ${unidad} y la referencia es 24 ${unidad}, ingresar −1.`, `If it reads 25 ${unidad} and your reference is 24 ${unidad}, enter −1.`);
  if (unidad === "%") return L("Si marca 60 % y la referencia es 57 %, ingresar −3.", "If it reads 60% and your reference is 57%, enter −3.");
  if (unidad === "ppm") return L("Si marca 650 ppm y la referencia es 700 ppm, ingresar +50.", "If it reads 650 ppm and your reference is 700 ppm, enter +50.");
  return L(`El valor se suma a la lectura en ${unidad}.`, `The value is added to the reading in ${unidad}.`);
}
const AYUDA_PROTECCION = L("Prendida, el compresor no vuelve a arrancar hasta 3 min después de apagarse: si el nodo no sabe protegerlo, lo hace cumplir el master. Quitarla sólo si el equipo ya se protege solo.", "On, the compressor does not start again until 3 min after it stopped: if the node cannot protect it, the master enforces it. Turn it off only if the equipment already protects itself.");
const AYUDA_REGULABLE = L("Marcada, el master le envía brillo: rampas, luz al % de un atajo y nivel manual. Sin marcar, sólo la prende y la apaga.", "With the tick, the master sends it brightness: ramps, a shortcut's light at % and manual level. Without the tick, it only turns it on and off.");

// Rol que sugiere el nombre de una salida del firmware de riego: «Bomba» o «Zona 1»/«zona_1». Vacío si no lo dice.
function sugerenciaRiego(entidad) {
  const n = entidad.slice(entidad.indexOf("/") + 1).normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim();
  if (n === "bomba") return "bomba";
  const m = /^zona[ _-]?([1-8])$/.exec(n);
  return m ? "zona" + m[1] : "";
}
