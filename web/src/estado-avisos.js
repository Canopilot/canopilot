// El orden guardado se respeta, también con avisos activos. El de fábrica ya deja Avisos después de Equipos.
function aplicarPortada(cards, room) {
  const portada = leerPreferencias(room).portada, visibles = new Set(portada.visibles), grupos = new Map(), secuencia = [];
  const orden = portada.orden;
  for (const card of cards) {
    const id = card?.dataset?.portada;
    if (!id || !IDS_PORTADA.includes(id)) { secuencia.push({fijo: card}); continue; }
    if (!grupos.has(id)) { grupos.set(id, {id, nodos: []}); secuencia.push({id}); }
    grupos.get(id).nodos.push(card);
  }
  const ordenados = orden.map((id) => grupos.get(id)).filter((g) => g && visibles.has(g.id));
  let cursor = 0;
  return secuencia.flatMap((parte) => {
    if (Object.hasOwn(parte, "fijo")) return [parte.fijo];
    const grupo = ordenados[cursor++];
    return grupo ? grupo.nodos : [];
  });
}
let observadorColumnasEstado, cuadroColumnasEstado = 0;
const COLUMNA_DERECHA_ESTADO = new Set(["objetivo", "atajos", "avisos", "riego"]);
// y: la altura de la página antes del redibujo; el reemplazo de las tarjetas ya pudo subirla.
function distribuirColumnasEstado(y = scrollY) {
  const app = $("#app");
  if (!app || app.dataset.pantalla !== "estado") { observadorColumnasEstado?.disconnect(); return; }
  if (!matchMedia("(min-width:960px)").matches) {
    for (const tarjeta of app.children) { tarjeta.style.gridColumn = ""; tarjeta.style.gridRow = ""; tarjeta.style.alignSelf = ""; }
    return;
  }
  const tarjetas = [...app.children].filter((tarjeta) => {
    const estilo = getComputedStyle(tarjeta);
    return estilo.display !== "none" && !["absolute", "fixed"].includes(estilo.position);
  });
  const completaDe = (tarjeta) => !tarjeta.dataset.portada || ["mediciones", "sensores", "notas"].includes(tarjeta.dataset.portada);
  const completas = tarjetas.filter(completaDe), columnas = tarjetas.filter((tarjeta) => !completaDe(tarjeta));
  // Anchos primero: el alto depende de cuánto texto entra. La copia se mide fuera de la grilla
  // para que la fila de Salidas (min-height del test) no estire a la vecina.
  for (const tarjeta of tarjetas) tarjeta.style.gridRow = "";
  for (const tarjeta of completas) tarjeta.style.gridColumn = "1 / -1";
  for (const tarjeta of columnas) tarjeta.style.gridColumn = "1";
  app.offsetHeight;
  const medir = (tarjeta) => {
    const estilo = getComputedStyle(tarjeta);
    const clon = tarjeta.cloneNode(true);
    clon.style.position = "fixed";
    clon.style.left = "0";
    clon.style.top = "0";
    clon.style.visibility = "hidden";
    clon.style.pointerEvents = "none";
    clon.style.height = "max-content";
    clon.style.maxHeight = "none";
    clon.style.margin = "0";
    clon.style.width = tarjeta.getBoundingClientRect().width + "px";
    clon.style.gridColumn = "auto";
    clon.style.gridRow = "auto";
    document.body.append(clon);
    const alto = Math.max(1, Math.ceil(clon.offsetHeight + parseFloat(estilo.marginTop) + parseFloat(estilo.marginBottom)));
    clon.remove();
    tarjeta.style.alignSelf = "start";
    return alto;
  };
  // Cada tarjeta de columna va a la suya, en el orden del DOM: En objetivo hoy, Atajos, Avisos y Riego a la derecha, el resto
  // a la izquierda. Una tarjeta a todo el ancho corta las dos: lo que sigue arranca debajo de la más larga.
  const libres = [1, 1];
  for (const tarjeta of tarjetas) {
    const alto = medir(tarjeta);
    if (completaDe(tarjeta)) {
      const fila = Math.max(libres[0], libres[1]);
      tarjeta.style.gridColumn = "1 / -1";
      tarjeta.style.gridRow = fila + " / span " + alto;
      libres[0] = libres[1] = fila + alto;
      continue;
    }
    const columna = COLUMNA_DERECHA_ESTADO.has(tarjeta.dataset.portada) ? 1 : 0;
    tarjeta.style.gridColumn = String(columna + 1);
    tarjeta.style.gridRow = libres[columna] + " / span " + alto;
    libres[columna] += alto;
  }
  // Mientras se mide, la grilla de filas de 1 px queda sin alto y el navegador sube la página: vuelve donde estaba.
  if (scrollY !== y) scrollTo(scrollX, y);
}
function observarColumnasEstado(y = scrollY) {
  observadorColumnasEstado?.disconnect();
  distribuirColumnasEstado(y);
  observadorColumnasEstado ||= new ResizeObserver(() => {
    if (!cuadroColumnasEstado) cuadroColumnasEstado = requestAnimationFrame(() => {
      cuadroColumnasEstado = 0;
      distribuirColumnasEstado();
    });
  });
  for (const nodo of [$("#app"), ...$("#app").children]) observadorColumnasEstado.observe(nodo);
}
const marcarTarjetaPortada = (id, card) => { if (card) card.dataset.portada = id; return card; };
// Una fila por variable y franja con datos («VPD de día 74 %»). Menos de la mitad del tiempo en objetivo va en ámbar.
function tarjetaObjetivoHoy(controles) {
  const filas = controles.flatMap(([v, cfg]) => [["day", cfg?.today?.day_in, cfg?.today?.day_total, L(" de día", " by day")], ["night", cfg?.today?.night_in, cfg?.today?.night_total, L(" de noche", " at night")]]
    .filter(([, , total]) => total >= MIN_MINUTOS_BANDA).map(([franja, dentro, total, cuando]) => {
      const p = Math.max(0, Math.min(100, 100 * dentro / total)), nombre = inicial(VARS[v].nombre) + cuando;
      return h("div", {class: "en-banda-fila", "data-franja": franja, "data-variable": v, "data-estado": p < 50 ? "warn" : "ok"}, h("span", {}, nombre),
        h("div", {class: "barra-banda", role: "progressbar", "aria-label": nombre + L(", tiempo en objetivo hoy", ", time on target today"), "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": String(Math.round(p))},
          h("i", {style: "width:" + p.toFixed(1) + "%"})), h("b", {}, fmt(p, 0) + "\u00a0%"));
    }));
  return filas.length ? h("div", {class: "card objetivo-hoy", "data-en-banda": ""}, h("h2", {}, L("En objetivo hoy", "On target today")), filas) : null;
}
// null: no hay un objeto identificable. No se inventa una pantalla ni se lee el texto del aviso.
function destinoDeAviso(aviso, devices) {
  if (!aviso || typeof aviso.key !== "string" || !aviso.key) return null;
  const key = claveAviso(aviso.key);
  const href = refDe(aviso.ref, devices);
  if (href) return href;
  if (Array.isArray(aviso.ref) && aviso.ref.length) return null;
  return destinoDeClave(key, devices);
}
let guardandoSlotsPunto = false;
const textoEdadLectura = (s) => s === 0 ? L("ahora", "now") : hace(segs(s));
function edadLectura(s, recibido = performance.now()) {
  if (!Number.isFinite(s) || s < 0) return null;
  return h("span", {class: "edad-lectura", "data-edad": s, "data-recibido": recibido}, textoEdadLectura(s));
}
// El control trae value (lo que decide el mando, promediado si tiene avg_s) y reading (la lectura cruda, si difiere): se muestra la
// cruda y el color sale de value, así cambia cuando cambia lo que hace el control y no con cada vaivén.
const lecturaDe = (c) => Number.isFinite(c?.reading) ? c.reading : c?.value;
function colorLectura(variable, valor, objetivo, control) {
  if (variable === "co2" && Number.isFinite(valor) && (valor < CO2_LECTURA_MIN || valor > CO2_LECTURA_MAX))
    return {clase: "bad", texto: valor < CO2_LECTURA_MIN ? L("Menos de ", "Less than ") + CO2_LECTURA_MIN + " ppm" : L("Más de ", "More than ") + CO2_LECTURA_MAX + " ppm"};
  // Sin lectura de CO₂ es amarillo aunque no haya objetivo: el aviso de salud dice por qué.
  if (!Number.isFinite(valor) && (variable === "co2" || Number.isFinite(objetivo))) return {clase: "warn", texto: L("Sin lectura", "No reading")};
  if (variable === "co2" && !Number.isFinite(objetivo)) return {clase: "ok", texto: L("Nivel normal", "Normal level")};
  if (!Number.isFinite(objetivo)) return {clase: "neutral", texto: null};
  const banda = control?.band / 2;
  // Si falta la banda del control, no se inventa una categoría de desvío.
  if (!Number.isFinite(banda) || banda <= 0) return {clase: "neutral", texto: null};
  // Se juzga el número que se ve: con la banda «1,2 a 1,4», un 1,404 que se lee «1,4» está en objetivo.
  const ver = (x) => redondo(x, VARS[variable]?.dec ?? 1), visto = ver(valor), diferencia = visto - ver(objetivo);
  const dentro = (ancho) => visto >= ver(objetivo - ancho) && visto <= ver(objetivo + ancho);
  // Temperatura: verde hasta ±1 °C inclusive, con cualquier banda. Amarillo hasta 3 °C o el
  // triple del medio ancho, el que sea mayor, para que una banda chica no salte de verde a rojo.
  const verdeHasta = variable === "temp" ? 1 : banda;
  const topeAmarillo = variable === "temp" ? Math.max(3, MULTIPLICADOR_AVISO_ESTADO * banda) : MULTIPLICADOR_AVISO_ESTADO * banda;
  // CO₂ fuera del verde es amarillo: su rojo es el límite absoluto de arriba.
  const clase = dentro(verdeHasta) ? "ok" : variable === "co2" || dentro(topeAmarillo) ? "warn" : "bad";
  const desvio = conUnidad(Math.abs(diferencia), variable) + (diferencia < 0 ? L(" bajo", " below") : L(" sobre", " above")) + L(" el objetivo", " the target");
  return {clase, desvio: clase !== "ok", texto: clase === "ok" ? L("En objetivo", "On target") : desvio};
}
// El color de una lectura en Estado y en Control: decide es el valor que usa el control y visto, el número que se muestra. Con las
// luces apagadas no se inyecta: el CO₂ va en neutro, salvo fuera de los límites absolutos, que tampoco esperan al promedio.
function veredictoLectura(variable, decide, objetivo, control, dia, why, visto = decide) {
  const ahora = colorLectura(variable, visto, objetivo, control);
  const e = variable === "co2" && ahora.clase === "bad" ? ahora : colorLectura(variable, decide, objetivo, control);
  if (variable === "co2" && (!dia || why === "co2_lights_off") && Number.isFinite(decide) && e.clase !== "bad") return {clase: "neutral", texto: null};
  // Si el número que se ve daría otro color, el desvío aclara que es el del promedio.
  return ahora.clase === e.clase ? ahora : e.desvio ? {...e, texto: L("En promedio, ", "On average, ") + e.texto} : e;
}
// Un sensor de CO₂ sin calibrar es un aviso más, cerrable, y no un triángulo fijo en la tarjeta: con varios, uno por equipo.
function avisosCalibracionCo2(equipos) {
  const avisos = (equipos || []).flatMap((d) => (d.diagnostics || []).filter((x) => x.name === "Calibracion CO2" && x.value !== "ok").map((x) => ({id: d.id, nombre: nombreEquipo(d), texto: TEXTO_CALIBRACION_CO2[x.value] || L("Calibración de CO₂: ", "CO₂ calibration: ") + x.value})));
  return avisos.map((a) => avisos.length === 1 ? a : {...a, texto: a.nombre + ": " + a.texto});
}
// Lo mismo en dos palabras junto al número: sigue ahí aunque el aviso se cierre. Sólo si el sensor sin calibrar es el que se muestra.
const co2SinCalibrar = (equipos, puntos) => (equipos || []).some((d) => (d.diagnostics || []).some((x) => x.name === "Calibracion CO2" && TEXTO_CALIBRACION_CO2[x.value])
  && (d.links || []).some((l) => variableDe(l.key) === "co2" && puntos.includes(lugarDe(l.key))));
const salidasDeLuz = (s, devices) => {
  const claves = new Set(devices.flatMap((d) => d.links.filter((l) => l.role === "luz").map((l) => l.key)));
  return s.outputs.filter((o) => claves.has(o.key) || variableDe(o.key) === "luz");
};
// Cuánto falta para el próximo cambio de luz, con el horario del master. En manual o por un atajo el horario no manda: no se anuncia.
function proximaLuz(s, devices) {
  if (salidasDeLuz(s, devices).some((o) => o.manual || o.owner === "atajo")) return null;
  const prendidas = s.light.state === "on", falta = prendidas ? s.light.next_off_s : s.light.state === "off" ? s.light.next_on_s : null;
  return Number.isFinite(falta) && falta >= 0 ? h("p", {"data-proxima-luz": ""}, cuenta(falta, prendidas ? L("Las luces se apagan en ", "Lights turn off in ") : L("Las luces prenden en ", "Lights turn on in "))) : null;
}
// Fotoperíodo «12:12» (luz:oscuridad, en horas, sin unidad). Sólo donde hay ciclo que dibujar.
const fotoperiodoDe = (s, fase) => {
  const largo = fase?.light_minutes;
  if (s.light.mode !== "schedule" || !/^\d\d:\d\d/.test(fase?.lights_on || "") || !(largo > 0)) return null;
  const cifra = (m) => (Math.round(m / 6) / 10 + "").replace(".", ",");
  return cifra(largo) + ":" + cifra(1440 - largo);
};
function cicloDeLuz(s, fase) {
  if (s.light.mode === "schedule" && (!s.time.valid || s.time.est)) return null;
  const hm = (t) => { const m = /^(\d\d):(\d\d)/.exec(t || ""); return m ? Number(m[1]) * 60 + Number(m[2]) : null; };
  const desde = fase ? hm(fase.lights_on) : null, largo = fase ? fase.light_minutes : null;
  if (s.light.mode !== "schedule" || desde === null || !(largo > 0)) return h("p", {class: "meta"}, L("Luces ", "Lights ") + (s.light.mode === "schedule" ? L("sin horario en esta fase", "with no schedule in this phase") : L("por sensor", "by sensor")));
  const hasta = (desde + largo) % 1440, pct = (m) => (m / 14.4).toFixed(2) + "%";
  const tramos = desde + largo <= 1440 ? [[desde, desde + largo]] : [[desde, 1440], [0, desde + largo - 1440]];
  const ahora = relojMaster(s.time);
  const clamp = (m) => Math.min(92, Math.max(8, m / 14.4));
  let a = clamp(desde), b = clamp(hasta);
  if (Math.abs(a - b) < 17) { if (a <= b) { b = Math.min(92, a + 17); a = b - 17; } else { a = Math.min(92, b + 17); b = a - 17; } }
  const hhmmDe = (m) => p2(Math.floor(m / 60) % 24) + ":" + p2(m % 60);
  return h("div", {class: "cycle"},
    h("div", {class: "cycle-track", role: "img", "aria-label": L("Ciclo de 24 horas: luces de ", "24-hour cycle: lights from ") + hhmmDe(desde) + L(" a ", " to ") + hhmmDe(hasta)},
      ...tramos.map(([x, y]) => h("span", {class: "cycle-day", style: "left:" + pct(x) + ";width:" + pct(y - x)})),
      ahora ? h("span", {class: "cycle-now", style: "left:" + pct(Number(ahora[1]) * 60 + Number(ahora[2]))}) : null),
    h("div", {class: "cycle-times"},
      h("span", {class: "cycle-punta " + (a <= b ? "izq" : "der") + bordePunta(a), style: "left:" + a + "%"}, hhmmDe(desde)),
      h("span", {class: "cycle-punta " + (a <= b ? "der" : "izq") + bordePunta(b), style: "left:" + b + "%"}, hhmmDe(hasta))));
}
function avisoLuz(s, fase, devices) {
  if (s.light.mode === "schedule" && (!s.time.valid || s.time.est)) {
    const restante = s.light.next_off_s;
    const texto = Number.isFinite(restante) && restante >= 0
      ? L("Apagado de luces en ", "Lights turn off in ") + segs(restante)
      : L("Luces en espera de hora confiable", "Lights waiting for a reliable clock");
    return h("span", {class: "chip warning luz-aviso"}, icono("alerta", "small"), texto);
  }
  const salidas = salidasDeLuz(s, devices);
  const hora = relojMaster(s.time), match = /^(\d\d):(\d\d)$/.exec(fase?.lights_on || "");
  let esperada = null;
  if (hora && match && Number.isFinite(fase.light_minutes)) {
    const minuto = Number(hora[1]) * 60 + Number(hora[2]), desde = Number(match[1]) * 60 + Number(match[2]);
    esperada = (minuto - desde + 1440) % 1440 < fase.light_minutes;
  }
  const forzada = salidas.find((o) => o.owner === "atajo" && !o.on);
  const enGracia = salidas.some((o) => o.command_pending);
  const transicion = salidas.some((o) => o.command_pending && o.observed !== o.on);
  const sinRespuesta = salidas.some((o) => !o.command_pending && typeof o.observed === "boolean" && o.observed !== o.on);
  const sinConfirmar = salidas.some((o) => !o.command_pending && typeof o.observed !== "boolean") || (s.light.state === "unknown" && !enGracia);
  const distinta = esperada !== null && (salidas.length ? salidas.some((o) => !o.command_pending && o.observed !== esperada) : (s.light.state === "on") !== esperada);
  const texto = s.light.power?.maintenance ? estadoCorteLuz(s.light.power)
    : forzada ? L("Luces apagadas por ", "Lights off by ") + forzada.cause
      : sinRespuesta ? L("Luces sin respuesta", "Lights not responding") : sinConfirmar ? L("Luces sin confirmar", "Lights unconfirmed") : transicion ? CONFIRMACION_PENDIENTE : s.light.mode !== "schedule" ? L("Luces por sensor", "Lights by sensor")
        : distinta ? salidas.some((o) => o.manual) ? L("Luces en manual", "Lights in manual") : L("Luces fuera del horario", "Lights off schedule") : null;
  return texto ? h("span", {class: "chip warning luz-aviso"}, icono("alerta", "small"), texto) : null;
}
// Rótulos actuales, indexados por identidad literal; nunca se usan como valores de API.
let equiposRotulos = [];
let nombresPuntosVisibles = Object.create(null);
const rotulo = (x) => typeof x?.label === "string" ? x.label.trim() : "";
const nombreEquipo = (d) => rotulo(d) || d.display_name || d.id;
const equipoVisible = (id) => nombreEquipo(equiposRotulos.find((d) => d.id === id) || {id});
const enlaceVisible = (key, devices = equiposRotulos) => devices.flatMap((d) => d.links || []).find((l) => l.key === key);
const rotuloEntidad = (key, devices = equiposRotulos) => rotulo(enlaceVisible(key, devices));
function nombreMedicionDeTercero(entidad, driver) {
  if (driver === "tasmota" && /(?:^|\.)Temperature$/i.test(entidad)) return L("Temperatura", "Temperature");
  if (driver === "tasmota" && /(?:^|\.)Humidity$/i.test(entidad)) return L("Humedad", "Humidity");
  if (driver === "shelly" && /^switch:\d+\/apower$/i.test(entidad)) return L("Potencia", "Power");
  if (driver === "shelly" && /^switch:\d+\/energy$/i.test(entidad)) return L("Energía", "Energy");
  return "";
}
function puertoVisible(puerto) {
  const shelly = /^switch:(\d+)$/.exec(puerto), tasmota = /^POWER(\d*)$/.exec(puerto);
  if (shelly) return L("Salida ", "Output ") + (Number(shelly[1]) + 1);
  if (tasmota) return L("Salida ", "Output ") + (tasmota[1] || 1);
  return puerto;
}
function nombreMedicion(key, devices = equiposRotulos, variable = variableDe(key)) {
  for (const d of devices) {
    const enlace = (d.links || []).find((l) => l.key === key);
    if (!enlace) continue;
    const nombre = rotulo(enlace) || nombreMedicionDeTercero(enlace.entity, d.driver);
    if (nombre) return nombre;
    break;
  }
  return VARS[variable] ? inicial(VARS[variable].nombre) : nombreClave(variable);
}
// El enlace es sólo navegación: no aprieta un botón ni repite un POST.
function causaAviso(aviso, devices) {
  const href = destinoDeAviso(aviso, devices);
  if (!href) return null;
  const reasignar = aviso.ref?.[0] === "reasignar";
  // el botón dice adónde lleva; «Ver la causa» que abre el formulario del equipo prometía una explicación.
  const texto = reasignar ? L("Reasignar", "Reassign") : href.startsWith("#dispositivos") ? L("Ver el equipo", "See the device")
    : href.startsWith("#ajustes") ? L("Ver el ajuste", "See the setting") : L("Ver la causa", "See the cause");
  return h("a", {class: "causa-aviso btn ghost chico", "data-reasignar-aviso": reasignar ? "" : null, href}, texto);
}
// Avisos de Estado: lo activo con su antigüedad y el historial plegado. Sin activos lo dice; el panel no desaparece.
// En PC va a la derecha de Salidas, arriba de Riego. Cada fila es como las de las listas: el texto, abajo cuándo y la
// causa, y el botón chico a la derecha.
// El master escribe en español el evento de arranque (key master-arranque); acá se dice en el idioma de la web.
// «X · WiFi senal sin lectura hace 196 min» se lee «X · WiFi señal sin lectura hace 3 h 16 min»: el master manda el nombre
// de la entidad sin ñ y los minutos crudos; acá sólo se reformatea al mostrarlo.
const minutosLegibles = (min) => {
  const n = Number(min);
  return n > 60 ? Math.floor(n / 60) + " h" + (n % 60 ? " " + n % 60 + " min" : "") : n + " min";
};
function sinLecturaLegible(texto) {
  return texto.replace(/\bsenal\b/g, L("señal", "signal")).replace(/\bSenal\b/g, L("Señal", "Signal"))
    .replace(/(sin lectura hace|no reading for) (\d+) min$/, (_, frase, min) => frase + " " + minutosLegibles(min));
}
function textoAviso(a) {
  if (typeof a.key === "string" && a.key.startsWith("sin-lectura:") && typeof a.text === "string") return sinLecturaLegible(avisoEnIdioma(a.text, a.key));
  const m = a.key === "master-arranque" && /^El master arrancó a las (\d\d:\d\d)(?:( y estuvo sin control desde |; último registro )(ayer a las |(?:a )?las )(\d\d:\d\d))?$/.exec(a.text);
  if (!m) return avisoEnIdioma(a.text, a.key);
  const hoy = m[3] !== "ayer a las ", registro = m[2] === "; último registro ";
  return L("El master arrancó a las ", "The master started at ") + m[1] +
    (m[4] ? (registro ? (hoy ? L("; último registro a las ", "; last record at ") : L("; último registro ayer a las ", "; last record yesterday at "))
      : hoy ? L(" y estuvo sin control desde las ", " and was out of control since ") : L(" y estuvo sin control desde ayer a las ", " and was out of control since yesterday ")) + m[4] : "");
}
// El master puede volver con un registro parcial después de reiniciar. La vista conserva los eventos que
// ya recibió, sin inventar avisos activos ni volver a notificarlos, hasta el mismo tope de la API.
function conservarHistorialAvisos(actual, previo) {
  const vistos = new Set(), history = [];
  for (const a of [...(actual.history || []), ...(previo?.history || [])]) {
    const id = JSON.stringify([a.key, a.epoch, a.text]);
    if (!vistos.has(id)) { vistos.add(id); history.push(a); }
  }
  history.sort((a, b) => (b.epoch || 0) - (a.epoch || 0));
  return {...actual, history: history.slice(0, Number.isInteger(actual.capacity) && actual.capacity > 0 ? actual.capacity : 128)};
}
// Si el aviso salió por Telegram, el master dice si llegó (y cuándo) o no; mientras espera la respuesta no dice nada.
const horaEntrega = (epoch) => new Date(epoch * 1000).toLocaleTimeString(L("es-AR", "en-US"), {hour: "2-digit", minute: "2-digit", ...HORA_24});
function entregaAviso(a) {
  const e = a.delivery;
  if (!e || typeof e !== "object") return null;
  return h("span", {class: "entrega-aviso", "data-entrega": e.ok === true ? "ok" : "falla"},
    e.ok === true ? L("entregado", "delivered") + (Number.isFinite(e.epoch) ? " " + horaEntrega(e.epoch) : "") : L("sin entregar", "not delivered"));
}
function filaAviso(a, devices, historial = false, limpiar = null) {
  const meta = [historial ? (a.epoch ? fechaAviso(a) : null) : hace(segs(a.age_s)), historial ? null : entregaAviso(a), causaAviso(a, devices)].filter(Boolean);
  const reasignar = a.ref?.[0] === "reasignar";
  const quitar = limpiar && !reasignar ? h("button", {class: "ghost", type: "button", onclick: () => limpiar([{key: a.key, occurrence: a.occurrence}])}, L("Limpiar aviso", "Clear alert")) : null;
  return h("li", {class: reasignar && !historial ? "aviso-reasignar" : "", "data-aviso": a.key}, h("div", {class: "fila-texto"}, h("span", {}, textoAviso(a)), meta.length ? h("small", {}, meta.flatMap((x, i) => i ? [" · ", x] : [x])) : null), quitar);
}
// es-AR da 12 h sin a. m./p. m. en algunos navegadores; el ciclo de 24 h va explícito.
const HORA_24 = {hourCycle: L("h23", "h12")};
const fechaAviso = (a) => new Date(a.epoch * 1000).toLocaleString(L("es-AR", "en-US"), HORA_24);
// El historial llega más nuevo primero. Se recorre de viejo a nuevo: un active:true se suma al grupo abierto de su key
// (aunque haya otras keys en el medio); un active:false se suma a ese grupo y lo cierra; la próxima falla abre otro.
function gruposHistorial(historial) {
  const grupos = [], abiertos = new Map();
  historial.slice().reverse().forEach((a, i) => {
    let g = abiertos.get(a.key);
    if (!g) grupos.push(g = {filas: [], ultimo: i});
    g.filas.push(a); g.ultimo = i;
    if (a.active === true) abiertos.set(a.key, g); else abiertos.delete(a.key);
  });
  return grupos.sort((x, y) => y.ultimo - x.ultimo);
}
// Avisos sueltos idénticos (mismo texto, mismo minuto), como «El master arrancó a las 01:39» repetido, van en un solo
// grupo con ×N, igual que los demás. Los grupos llegan del más nuevo al más viejo.
function juntarIdenticos(grupos) {
  const porFirma = new Map(), out = [];
  for (const g of grupos) {
    const a = g.filas[0];
    const firma = g.filas.length === 1 && Number.isFinite(a.epoch) && a.epoch > 0 ? JSON.stringify([textoAviso(a), Math.floor(a.epoch / 60)]) : null;
    const previo = firma ? porFirma.get(firma) : null;
    if (previo) { previo.filas.unshift(a); continue; }
    if (firma) porFirma.set(firma, g);
    out.push(g);
  }
  return out;
}
// Estado redibuja la tarjeta en cada sondeo: lo abierto del historial se recuerda acá (cada grupo por su primer aviso).
let historialAvisosAbierto = false;
const gruposAvisosAbiertos = new Set();
function grupoHistorial(g, devices) {
  const ult = g.filas[g.filas.length - 1], n = g.filas.length;
  const id = g.filas[0].key + ":" + (g.filas[0].occurrence ?? g.filas[0].epoch);
  return h("details", {class: "aviso-grupo", "data-key": id, open: gruposAvisosAbiertos.has(id),
    ontoggle: (e) => {
      // Al sacar el nodo viejo, Chrome dispara toggle con open en false. Si se anota, el próximo refresco cierra el grupo.
      if (!e.currentTarget.isConnected) return;
      if (e.currentTarget.open) gruposAvisosAbiertos.add(id); else gruposAvisosAbiertos.delete(id);
    }}, sumFlecha(h("span", {}, textoAviso(ult)), h("small", {}, [ult.epoch ? fechaAviso(ult) : "", n > 1 ? "×" + n : ""].filter(Boolean).join(" · "))),
    h("ul", {}, g.filas.slice().reverse().map((a) => filaAviso(a, devices, true))));
}
const avisosActivos = (datos) => Array.isArray(datos?.active) ? datos.active.filter((a) => a.dismissed !== true) : [];
// vigilando=false (sala sin ninguna lectura todavía): nada que vigilar, así que no afirma «Sin avisos activos» y, sin
// nada que mostrar, no hay tarjeta.
// Qué vigila cada aviso y adónde sale: lo dice el master (GET /alerts, watch y notify); sin esos campos no se afirma nada.
// conApagados: Ajustes también lista los apagados, que se prenden ahí mismo.
const NOMBRE_VIGILANCIA = {temp_high: L("Temperatura alta", "High temperature"), temp_low: L("Temperatura baja", "Low temperature"),
  rh_high: L("Humedad alta", "High humidity"), light_night: L("Luz en la noche", "Light at night"), door: L("Puerta abierta", "Door open"), fault: L("Falla", "Fault"),
  temp_relative: L("Temperatura lejos del objetivo", "Temperature off target"), rh_relative: L("Humedad lejos del objetivo", "Humidity off target"),
  co2_relative: L("CO₂ lejos del objetivo", "CO₂ off target"), no_reading: L("Sensor sin lectura", "Sensor without reading"),
  pairs: L("Sensores pares que no coinciden", "Paired sensors that disagree"), manual_long: L("Manual hace más de 12 h", "Manual for over 12 h"),
  duty_high: L("Equipo prendido casi todo el día", "Device on almost all day"), room_down: L("Se cayó la sala", "Room down"), lamp_drop: L("Lámpara caída", "Lamp down"),
  co2_no_rise: L("CO₂ que no sube", "CO₂ not rising"), device_silent: L("Equipo sin señal", "Device without signal"),
  failures: L("Fallas de riego, aire y órdenes", "Irrigation, air and command failures")};
// unavailable: configurado pero no se puede evaluar ahora; el master dice por qué.
const MOTIVO_VIGILANCIA = {no_clock: L("sin hora", "no clock"), light_mode: L("las luces no van por horario", "lights are not on a schedule"),
  no_night: L("la fase no tiene noche", "the phase has no night")};
// Controles que intervienen (GET /alerts, controls): si están armados, sobre qué salidas actúan y su última acción
// desde que arrancó el master. Sin el campo (master anterior) no se dice nada.
const NOMBRE_CONTROL = {co2_guard: L("Guardia de CO₂", "CO₂ guard"), door_cut: L("Corte por puerta", "Door cut-off")};
const CAUSA_CONTROL = {alto: L("CO₂ en el tope", "CO₂ at the limit"), sube_cerrada: L("sube con la válvula cerrada", "rises with the valve closed"),
  congelado: L("sensor congelado", "frozen sensor"), erratico: L("sensor errático", "erratic sensor"), puerta: L("puerta abierta", "door open"),
  puerta_sin_lectura: L("puerta sin lectura", "door without reading")};
function lineaControl(c) {
  const salidas = (Array.isArray(c.outputs) ? c.outputs : []).map((k) => nombreSalidaVisible(k) || k).join(", ");
  const u = c.last;
  const ultima = u ? (u.action === "block" ? L("cortó el gas", "cut the gas") : L("soltó el gas", "released the gas")) +
    " (" + (CAUSA_CONTROL[u.cause] || u.cause) + ") " + hace(dur(Number(u.age_s) || 0)) : null;
  return h("p", {class: "mute", "data-avisos-control": c.id, "data-armado": c.armed ? "" : null}, [NOMBRE_CONTROL[c.id] || c.id,
    c.armed ? L("armado", "armed") : L("sin armar", "not armed"), salidas || null, ultima].filter(Boolean).join(" · ") + ".");
}
function lineasVigilancia(datos, conApagados = false) {
  const controles = Array.isArray(datos?.controls) ? datos.controls.map(lineaControl) : [];
  const watch = Array.isArray(datos?.watch) ? datos.watch : [];
  const nombres = (estado) => watch.filter((w) => w.state === estado).map((w) => NOMBRE_VIGILANCIA[w.id] || w.id).join(", ");
  const linea = (estado, rotulo, marca) => nombres(estado) ? h("p", {class: "mute", [marca]: ""}, rotulo + nombres(estado) + ".") : null;
  const sinEvaluar = watch.filter((w) => w.state === "unavailable")
    .map((w) => (NOMBRE_VIGILANCIA[w.id] || w.id) + (w.reason ? " (" + (MOTIVO_VIGILANCIA[w.reason] ?? w.reason) + ")" : "")).join(", ");
  const tg = datos?.notify;
  const locales = (Array.isArray(tg?.local_only) ? tg.local_only : []).map((id) => NOMBRE_CONTROL[id] || id).join(", ");
  return [linea("on", L("Vigila: ", "Watching: "), "data-avisos-cobertura"),
    linea("no_source", L("Sin lectura: ", "No reading: "), "data-avisos-sin-fuente"),
    sinEvaluar ? h("p", {class: "mute", "data-avisos-sin-evaluar": ""}, L("No se evalúa: ", "Not evaluated: ") + sinEvaluar + ".") : null,
    conApagados ? linea("off", L("Apagados: ", "Off: "), "data-avisos-apagados") : null,
    !tg || conApagados ? null : tg.telegram === false
      ? h("p", {class: "mute", "data-avisos-destino": "sin"}, L("Sin Telegram: los avisos quedan sólo aquí. ", "No Telegram: alerts stay only here. "), h("a", {href: "#ajustes"}, L("Configurarlo", "Set it up")))
      : tg.failed === true ? h("p", {class: "mute", "data-avisos-destino": "fallo"}, L("Falló el último envío a Telegram. ", "The last Telegram send failed. "), h("a", {href: "#ajustes"}, L("Revisar", "Check")))
        : h("p", {class: "mute", "data-avisos-destino": "telegram"}, locales ? L("Salen por Telegram, salvo ", "Sent by Telegram, except ") + locales + "." : L("Salen por Telegram.", "Sent by Telegram.")), ...controles];
}
// En la tarjeta queda a la vista sólo lo que falla (sin lectura, sin Telegram, no se evalúa); lo que anda, plegado.
let vigilanciaAbierta = false;
function queVigila(datos) {
  const lineas = lineasVigilancia(datos).filter(Boolean);
  const anda = ({dataset: d}) => d.avisosCobertura !== undefined || d.avisosDestino === "telegram" || d.armado !== undefined;
  const plegadas = lineas.filter(anda);
  return [...lineas.filter((p) => !anda(p)), plegadas.length ? h("details", {class: "secundario", "data-avisos-vigila": "", open: vigilanciaAbierta,
    ontoggle: (e) => { if (e.currentTarget.isConnected) vigilanciaAbierta = e.currentTarget.open; }}, sumFlecha(L("Qué vigila", "What it watches")), plegadas) : null];
}
function avisosCard(datos, pausados = [], devices = [], limpiar = null, pendientes = null, locales = [], vigilando = true) {
  const activos = avisosActivos(datos);
  const historial = Array.isArray(datos.history) ? datos.history : [];
  const visibles = activos.filter((a) => a.ref?.[0] !== "reasignar").map((a) => ({key: a.key, occurrence: a.occurrence}));
  // el aviso de sin señal sale tras unos minutos; mientras, la cabecera ya marca al equipo y acá no se dice «sin avisos».
  const caidos = devices.filter((d) => d.silent === true && !activos.some((a) => a.key === "sin-senal:" + d.id));
  const esperando = caidos.length ? h("p", {class: "mute", "data-avisos-esperando": "", "data-vigente-master": ""}, caidos.map(nombreEquipo).join(", ") +
    L(" sin respuesta: si sigue así unos minutos, sale el aviso.", " not responding: if it stays that way for a few minutes, the alert goes out.")) : null;
  if (!vigilando && !activos.length && !locales.length && !esperando && !pausados.length && !historial.length && (!pendientes || pendientes.hidden)) return null;
  return h("div", {class: "card avisos col-der"}, h("h2", {}, L("Avisos", "Alerts")), pendientes, esperando,
    pausados.length ? h("ul", {class: "avisos-pausados", "data-vigente-master": ""}, pausados.map((d) => h("li", {}, h("span", {},
      h("a", {class: "causa-aviso btn ghost chico", href: hashAncla("dispositivos", d.id)}, nombreEquipo(d)), " · " + pausaTexto(d))))) : null,
    locales.length ? h("ul", {class: "avisos-activos", "data-avisos-locales": ""}, locales) : null,
    // «Limpiar todos» sólo con dos o más: con uno haría lo mismo que el botón de su fila.
    activos.length ? [h("ul", {class: "avisos-activos", "data-vigente-master": ""}, activos.map((a) => filaAviso(a, devices, false, limpiar))),
      limpiar && visibles.length ? h("div", {class: "avisos-pie", "data-vigente-master": ""}, h("small", {class: "mute"}, L("Limpiar los saca de esta vista. No borra el historial ni corrige la causa.", "Clearing takes them out of this view. It does not delete the history or fix the cause.")),
        visibles.length > 1 ? h("button", {class: "ghost", type: "button", onclick: () => limpiar(visibles)}, L("Limpiar todos", "Clear all")) : null) : null]
      : locales.length || esperando || !vigilando ? null : h("p", {class: "empty", "data-vigente-master": ""}, datos.unavailable ? L("Avisos no disponibles.", "Alerts unavailable.") : L("Sin alarmas activas", "No active alarms")),
    vigilando ? queVigila(datos) : null,
    historial.length ? h("details", {class: "avisos-historial secundario", open: historialAvisosAbierto,
      ontoggle: (e) => { if (e.currentTarget.isConnected) historialAvisosAbierto = e.currentTarget.open; }}, sumFlecha(L("Historial", "History"), h("small", {class: "mute"}, String(historial.length))),
      juntarIdenticos(gruposHistorial(historial)).map((g) => grupoHistorial(g, devices))) : "");
}
// Notas de Estado: las 3 más nuevas a la vista y el resto plegado. Cada una dice cuándo, en qué fase y día iba el
// cultivo al escribirla, y quién la escribió si no fue la web.
let notasAnterioresAbiertas = false;
const fechaNota = (epoch) => new Date(epoch * 1000).toLocaleString(L("es-AR", "en-US"),
  {weekday: "short", day: "2-digit", month: "2-digit", hour: "2-digit", minute: "2-digit", ...HORA_24});
function metaNota(n) {
  const fase = n.phase ? nombreFase(n.phase) + (Number.isFinite(n.phase_day) ? L(", día ", ", day ") + n.phase_day : "") : null;
  return [Number.isFinite(n.epoch) ? fechaNota(n.epoch) : L("sin hora", "no time"), fase,
    Number.isFinite(n.cycle_day) ? L("ciclo día ", "cycle day ") + n.cycle_day : null,
    n.actor && n.actor !== "web" ? n.actor : null].filter(Boolean).join(" · ");
}
const filaNota = (n) => h("li", {}, h("div", {class: "fila-texto"}, h("span", {class: "nota-texto"}, n.text), h("small", {}, metaNota(n))));
function pintarNotas(caja, notas) {
  const resto = notas.slice(3);
  caja.replaceChildren(
    notas.length ? h("ul", {}, notas.slice(0, 3).map(filaNota)) : h("p", {class: "mute"}, L("Todavía no hay notas.", "No notes yet.")),
    resto.length ? h("details", {class: "secundario", open: notasAnterioresAbiertas, ontoggle: (e) => { notasAnterioresAbiertas = e.currentTarget.open; }},
      sumFlecha(L("Anteriores (", "Earlier (") + resto.length + ")"), h("ul", {}, resto.map(filaNota))) : "");
}
// Flecha de tendencia de T, HR, VPD y CO₂: pendiente de Theil-Sen (mediana de las pendientes entre todo par de minutos)
// sobre los promedios por minuto de la ventana. La ventana tapa el ciclado del control si dura uno o más ciclos, y la
// mediana ignora lecturas sueltas malas. Aparece con el umbral (por hora) y se va con la mitad: sin eso, una rampa
// cerca del umbral prende y apaga la flecha decenas de veces por hora. Con menos de 5 minutos con dato no hay flecha.
// Umbrales = 0,3 °C, 2 %, 0,05 kPa y 50 ppm en 15 min. Ventana y umbrales, a afinar con las primeras semanas de datos.
const TENDENCIA_UMBRAL_H = {temp: 1.2, rh: 8, vpd: 0.2, co2: 200};
const TENDENCIA_VENTANA_MS = 900000, TENDENCIA_SALIDA = 0.5;
// puntos: [{t, v}] con t en ms de este navegador; previo: lo que devolvió la llamada anterior para esta clave.
function tendenciaDe(puntos, variable, ahora, previo = null) {
  const minutos = new Map();
  for (const p of puntos) if (p.t > ahora - TENDENCIA_VENTANA_MS && p.t <= ahora) {
    const k = Math.floor(p.t / 60000), m = minutos.get(k) || {t: 0, v: 0, n: 0};
    m.t += p.t; m.v += p.v; m.n++; minutos.set(k, m);
  }
  const b = [...minutos.values()].map((m) => ({t: m.t / m.n, v: m.v / m.n}));
  if (b.length < 5) return null;
  const pendientes = [];
  for (let i = 0; i < b.length; i++) for (let j = i + 1; j < b.length; j++) pendientes.push((b[j].v - b[i].v) / (b[j].t - b[i].t));
  pendientes.sort((x, y) => x - y);
  const n = pendientes.length, tasa = (n % 2 ? pendientes[(n - 1) / 2] : (pendientes[n / 2 - 1] + pendientes[n / 2]) / 2) * 3600000;
  const umbral = TENDENCIA_UMBRAL_H[variable], salida = umbral * TENDENCIA_SALIDA;
  const sentido = previo?.sentido === "subiendo" && tasa > salida || tasa >= umbral ? "subiendo"
    : previo?.sentido === "bajando" && tasa < -salida || tasa <= -umbral ? "bajando" : null;
  return {sentido, tasa};
}
function flechaTendencia(tendencia, variable) {
  if (!tendencia?.sentido) return null;
  const {sentido, tasa} = tendencia;
  return h("span", {class: "tendencia " + sentido, role: "img", "aria-label": sentido,
    title: inicial(sentido) + " " + fmt(Math.abs(tasa), VARS[variable].dec) + " " + VARS[variable].unidad + "/h"}, sentido === "subiendo" ? "↑" : "↓");
}
// Una salida que ya confirmó su orden marca el fin de la guía de puesta en marcha.
const CLAVE_HITOS = "cp-web:hitos-arranque";
// Con el acceso deshabilitado no hay usuario ni clave que mostrar. null: no se sabe (todavía no se leyó o el master no lo
// dijo) y «Cambiar clave» se muestra. Se lee al cargar la app; Ajustes lo actualiza al abrir.
let accesoConClave = null, cargaAcceso = null;
function cargarAcceso() {
  cargaAcceso ||= api("settings").then((c) => { tomarAcceso(c?.web_password_enabled); }).catch(() => {}).finally(() => { cargaAcceso = null; });
  return cargaAcceso;
}
function tomarAcceso(valor) {
  accesoConClave = typeof valor === "boolean" ? valor : null;
  for (const el of document.querySelectorAll("[data-arranque-identidad] [data-usuario-admin]")) el.hidden = accesoConClave === false;
}
// Se lee del almacenamiento en cada pintada (no se cachea al cargar): borrarlo lo reinicia sin recargar la página.
const hitosEnMemoria = {};
const hitosArranque = () => {
  try { const g = JSON.parse(localStorage.getItem(CLAVE_HITOS)); return g && typeof g === "object" && !Array.isArray(g) ? g : {}; } catch { return hitosEnMemoria; }
};
function anotarHito(room, datos) {
  const todos = hitosArranque();
  todos[room] = {...todos[room], ...datos};
  hitosEnMemoria[room] = todos[room];
  try { localStorage.setItem(CLAVE_HITOS, JSON.stringify(todos)); } catch { /* sin almacenamiento el hito dura lo que la página */ }
}
const variableDeClima = (v) => ["temp", "rh", "lux", "co2", "pressure"].includes(v);

function identidadArranque(s) {
  const clave = h("a", {href: "#ajustes/acceso"}, L("Cambiar clave", "Change password"));
  const saltar = h("button", {type: "button", class: "ghost", onclick: () => {
    anotarHito(s.room, {nombre: true});
    if (accesoConClave !== false) clave.focus({preventScroll: true});
    nombre.remove();
  }}, L("Ahora no", "Not now"));
  const nombre = hitosArranque()[s.room]?.nombre ? null : h("div", {class: "acciones", "data-arranque-nombre": ""},
    h("span", {class: "mute"}, L("Nombre de la sala (opcional)", "Room name (optional)")),
    h("a", {href: "#ajustes/sala/id"}, L("Elegir nombre", "Choose a name")), saltar);
  const usuario = h("p", {class: "mute", "data-usuario-admin": "", hidden: accesoConClave === false}, L("Usuario: admin", "User: admin"), " · ", clave);
  if (accesoConClave === null) cargarAcceso();
  return h("div", {"data-arranque-identidad": ""}, nombre, usuario);
}

// sin lectura vigente, la fase sin inicio lleva a preparar el plan. Con lectura, «Empezar ciclo hoy»
// muestra antes la fecha, el próximo cambio y la luz, y recién al confirmar manda el pedido. La revisión abierta
// sobrevive al sondeo de Estado (se guarda la fase que se está revisando).
let inicioEnRevision = null;
function inicioDeCiclo(s, fasesData, fp, alTerminar) {
  if (!s.sensors.some((x) => Number.isFinite(x.value))) return h("div", {class: "acciones"},
    h("a", {class: "btn ghost", href: "#fases", "data-preparar-plan": ""}, L("Preparar el plan", "Prepare the plan")));
  const hoy = s.time?.valid && typeof s.time.local === "string" ? s.time.local.slice(0, 10) : "";
  const luz = fotoperiodoDe(s, fp);
  const resumen = h("div", {class: "nota", "data-iniciar-resumen": "", hidden: inicioEnRevision !== s.phase},
    ...efectoDeIniciar(fasesData, s.phase, hoy).map((t) => h("p", {"data-efecto-inicio": ""}, t)),
    luz ? h("p", {}, L("Luz ", "Light ") + luz + ".") : null,
    h("div", {class: "row"},
      requiereMaster(h("button", {type: "button", "data-iniciar-confirmar": "", disabled: !hoy, onclick: () => {
        inicioEnRevision = null;
        save("phases/activate", {name: s.phase, new_cycle: true}, alTerminar);
      }}, L("Empezar", "Start"))),
      h("button", {type: "button", class: "ghost", onclick: () => { inicioEnRevision = null; resumen.hidden = true; }}, T.cancelar)));
  const empezar = requiereMaster(h("button", {type: "button", class: "ghost", "data-empezar-ciclo": "", onclick: () => {
    inicioEnRevision = resumen.hidden ? s.phase : null;
    resumen.hidden = !resumen.hidden;
  }}, L("Empezar ciclo hoy", "Start cycle today")));
  return [h("div", {class: "acciones"}, empezar), resumen];
}
function pasoArranque(s, devices, salidas, sinSenal, verSalida) {
  const confirmados = devices.filter((d) => d.status === "confirmed");
  const enlacesClima = (d) => (d.links || []).filter((l) => variableDeClima(variableDe(l.key)) && !esSalidaEntidad(l.entity || "", d.driver));
  const climas = confirmados.filter((d) => d.kind === "clima" || enlacesClima(d).length);
  const sinContacto = (d) => d.silent || d.alive === false || s.devices.silent?.includes(d.id);
  const claves = new Set(climas.filter((d) => !sinContacto(d)).flatMap((d) => enlacesClima(d).map((l) => l.key)));
  // La primera lectura de Clima es la temperatura si la hay: la luz de un nodo sola no dice cómo está la sala.
  const lecturas = s.sensors.filter((x) => claves.has(x.key) && Number.isFinite(x.value));
  const lectura = lecturas.find((x) => variableDe(x.key) === "temp") || lecturas[0];
  const enlazadas = new Set(enlacesDeSalidas(confirmados).filter((l) => l.role).map((l) => l.key));
  const asignadas = salidas.filter((o) => enlazadas.has(o.key) && !o.co2 && !o.riego);
  const verifica = (o) => {
    if (!o.command || typeof o.observed !== "boolean" || o.effective_command?.on !== o.observed || sinSenal(o)) return false;
    const {distinta, falta} = diferenciaParametros(o);
    return !distinta && !falta;
  };
  const hito = hitosArranque()[s.room] || {};
  const verificada = asignadas.find(verifica);
  // Con la primera orden verificada la guía terminó: un Clima que después calla es una falla (Estado la muestra
  // en «Sin señal»), no un paso de arranque.
  if ((lectura || climas.length) && asignadas.length && (hito.fin || hito.key || verificada)) {
    if (verificada && !hito.key) anotarHito(s.room, {key: verificada.key});
    return null;
  }

  const linkEquipo = (texto, equipo) => h("a", {class: "btn", href: equipo ? hashAncla("dispositivos", equipo.id) : "#dispositivos"}, texto);
  const filasSalida = (d) => {
    const ajustes = new Set((d.settings || []).map((a) => a.entity));
    return [...(d.seen || []), ...(d.links || []).map((l) => l.entity)].some((e) => e && tipoFilaSalida(e, d.driver, ajustes));
  };
  if (!lectura) {
    const anteriores = climas.flatMap((d) => enlacesClima(d).map((l) => {
      const sensor = s.sensors.find((x) => x.key === l.key);
      return {d, sensor, valor: sensor?.last_value ?? sensor?.value, edad: sensor?.last_value_age_s ?? sensor?.age_s};
    })).filter((x) => Number.isFinite(x.valor));
    anteriores.sort((a, b) => (a.edad ?? Infinity) - (b.edad ?? Infinity));
    const ultima = anteriores[0], caido = ultima ? (sinContacto(ultima.d) ? ultima.d : null) : climas.find(sinContacto);
    if (ultima || caido) {
      const equipo = ultima?.d || caido;
      const contacto = caido && Number.isFinite(caido.last_seen_age_s)
        ? L("Último contacto ", "Last contact ") + hace(segs(caido.last_seen_age_s)) + ". " : "";
      const valor = ultima ? L("Última lectura: ", "Last reading: ") + conUnidad(ultima.valor, variableDe(ultima.sensor.key)) +
        (Number.isFinite(ultima.edad) ? " · " + hace(segs(ultima.edad)) : "") : L("Todavía no hay lecturas de este equipo.", "There are no readings from this device yet.");
      return ["lectura", nombreEquipo(equipo) + (caido ? L(" sin contacto", " is offline") : L(" sin lectura vigente", " has no current reading")),
        contacto + valor, linkEquipo(L("Revisar Clima", "Check Climate node"), equipo)];
    }
    const clima = devices.find((d) => d.status === "new" && !filasSalida(d) &&
      (d.kind === "clima" || (d.seen || []).some((e) => canalClima(e, d.units?.[e])?.key) ||
        clasificarAlta(d).proposals.some((p) => variableDeClima(p.variable))));
    if (clima && !climas.length) return ["confirmar", L("Confirmar el primer Clima", "Confirm your first Climate node"),
      L("El master detectó ", "The master detected ") + nombreEquipo(clima) +
        L(". Revisar las señales propuestas y tocar «Registrar las marcadas».", ". Review the suggested signals and tap «Register the ticked ones»."),
      linkEquipo(L("Revisar Clima", "Check Climate node"), clima)];
    if (climas.length) return ["lectura", L("Esperar la primera lectura", "Wait for the first reading"),
      L("La lectura aparece en Estado cuando el Clima publica un dato vigente. Si no llega, revisar que el equipo responda y tenga señales vinculadas.",
        "The reading appears in Status when the Climate node publishes a current value. If it does not arrive, check that the device is responding and has linked signals."),
      linkEquipo(L("Revisar Clima", "Check Climate node"), climas[0])];
    return ["detectar", L("Conectar el primer Clima", "Connect your first Climate node"),
      L("Conectarlo a la misma red que el master. Si no aparece en Equipos, usar «Agregar equipo» para agregarlo por IP.",
        "Connect it to the same network as the master. If it does not appear in Devices, use «Add device» to add it by IP."),
      h("a", {class: "btn", href: "#dispositivos?alta=clima"}, L("Abrir Equipos", "Open Devices"))];
  }
  if (!asignadas.length) {
    const potencia = devices.find((d) => filasSalida(d) && (!d.kind || d.kind === "potencia"));
    const fuente = climas.find((d) => enlacesClima(d).some((l) => l.key === lectura.key));
    return ["asignar", L("Asignar un equipo a una salida", "Assign a device to an output"),
      [L("Primera lectura", "First reading") + (fuente ? L(" de ", " from ") + nombreEquipo(fuente) : L(" de Clima", " from Climate")), " · ",
        conUnidad(lectura.value, variableDe(lectura.key)), Number.isFinite(lectura.age_s) ? " · " + hace(segs(lectura.age_s)) : "", ". ",
        potencia ? L("En ", "In ") + nombreEquipo(potencia) + L(", abrir «Configurar salidas», elegir una función y revisar antes de guardar.", ", open «Configure outputs», choose a function and review before saving.")
          : L("Conectar un nodo Potencia y elegir la función de una salida en «Configurar salidas».", "Connect a Power node and choose an output function in «Configure outputs».")],
      potencia ? linkEquipo(L("Seguir con la instalación", "Continue the installation"), potencia)
        : h("a", {class: "btn", href: "#dispositivos?alta=potencia"}, L("Agregar el Potencia", "Add the Power node"))];
  }
  const o = asignadas[0];
  const nombre = nombreSalidaVisible(o.key, devices);
  const estadoOrden = sinSenal(o) ? NODO_SIN_RESPUESTA
    : o.command ? chipEvidenciaSalida(o) : L("Todavía no hay una orden registrada.", "There is no recorded command yet.");
  return ["verificar", L("Verificar una orden", "Verify a command"),
    [nombre, " · ", estadoOrden, " ", L("Abrir la salida, usar su control y comparar la orden con el estado reportado.",
      "Open the output, use its control and compare the command with the reported state.")],
    h("button", {type: "button", onclick: () => verSalida(o.key)}, L("Ver salida", "See output"))];
}

