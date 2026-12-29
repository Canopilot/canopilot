
// Nombres para leer: la clave de una salida o de un punto (potencia/deshumidificador, riego/zona1) sale como "Deshumidificador", "Zona 1".
const NOMBRES = {co2: "CO₂", luz: L("Luz", "Light"), deshumidificador: L("Deshumidificador", "Dehumidifier"), humidificador: L("Humidificador", "Humidifier"), aire: L("Aire", "Air conditioner"), calefactor: L("Calefactor", "Heater"), extractor: L("Extractor", "Exhaust fan"), ventilador: L("Ventilador", "Fan"), bomba: L("Bomba", "Pump"), flujo: L("Flujo", "Flow"), riego: L("Riego", "Irrigation"), co2_valvula: L("Válvula de CO₂", "CO₂ valve"), luz_sensor: L("Sensor de luz", "Light sensor"),
  rssi: L("Señal WiFi (dBm)", "WiFi signal (dBm)"), wifi_senal: L("Señal WiFi (dBm)", "WiFi signal (dBm)")};
NOMBRES.otro = L("Otro", "Other");
NOMBRES.alarma_co2 = L("Alarma CO₂", "CO₂ alarm");
const nombreClave = (c) => /^clima[0-9]*$/.test(c) ? L("Clima", "Climate sensor") + (c.slice(5) ? " " + c.slice(5) : "") : NOMBRES[c] || inicial(c.replace(/_/g, " ").replace(/([a-z])([0-9])/g, "$1 $2").replace(/^zona /, L("zona ", "zone ")));
// Género en castellano por rol: deshumidificador, aire, CO₂ y demás equipos son masculinos (prendido); bomba, zona, luz, válvula, femeninos (prendida).
// Un rol que no se conoce es una "salida": femenino.
const MASCULINOS = new Set(["deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador", "co2", "flujo"]);
// «salida_5» lleva el nombre del equipo que maneja: «Deshu 30 L, prendido».
const esFemenino = (c) => !MASCULINOS.has(c) && !c.startsWith("salida");
const prendidoApagado = (c, on) => on ? (esFemenino(c) ? L("Prendida", "On") : L("Prendido", "On")) : (esFemenino(c) ? L("Apagada", "Off") : L("Apagado", "Off"));
// La configuración reportada confirma parámetros del nodo, no el efecto físico del equipo.
const modosReportados = {cool: L("Frío", "Cool"), heat: L("Calor", "Heat"), dry: L("Secado", "Drying"), fan: L("Ventilación", "Fan only"), fan_only: L("Ventilación", "Fan only"), auto: L("Automático", "Automatic"), heat_cool: L("Automático", "Automatic"), off: L("Apagado", "Off")};
// Lo que se lee sin abrir la fila. La pastilla sigue siendo la orden; este texto es la observación.
const CLAVE_AVISOS_CERRADOS = "cp:avisos-cerrados";
const avisosCerrados = () => { try { return JSON.parse(localStorage.getItem(CLAVE_AVISOS_CERRADOS)) || []; } catch { return []; } };
const guardarAvisosCerrados = (lista) => { try { localStorage.setItem(CLAVE_AVISOS_CERRADOS, JSON.stringify(lista)); } catch { /* sin almacenamiento el aviso no se cierra */ } };
// El aire lo maneja su módulo (lo mantiene prendido y le mueve la consigna): en Equipos tiene su fila, sin ON/AUTO/OFF, que
// lleva a su pantalla. Para forzarlo apagado está la pantalla Aire. El canopy ya está arriba, en Mediciones.
const MODOS_AIRE = {phase: L("Dinámico", "Dynamic"), fixed: L("Fijo", "Fixed"), manual: L("Manual", "Manual")};
// El aire del módulo: el nodo Aire con su asistente, o un aire por IR sin nodo (climate/ o IRHVAC) con el módulo
// prendido: en Manual el aire por IR es una salida más y vuelve a Salidas con su ON/AUTO/OFF.
const aireIr = (a) => ["climate", "irhvac"].includes(a?.equipment?.via);
const aireDedicado = (a, key = a?.output) => (!!a?.equipment?.assistant || (aireIr(a) && !!a.enabled)) && !!key && a.output === key;
const hayTarjetaAire = (a) => !!a?.enabled || aireDedicado(a);
function filaAire(s) {
  const a = s.aire;
  if (!hayTarjetaAire(a)) return null;
  const o = (s.outputs || []).find((x) => x.key === a.output), forzado = a.idle === "apagado_forzado", grados = (v) => fmt(v, 0) + "\u00a0°C";
  const [clase, estado] = forzado ? ["off", L("Apagado forzado", "Forced off")]
    : a.emergency ? ["bad", L("Emergencia", "Emergency")]
    : a.idle && !AIRE_MANDA.has(a.idle) ? ["warn", L("Parado", "Stopped")]
    : !o || typeof o.observed !== "boolean" ? ["warn", CONFIRMACION_PENDIENTE]
    : [o.observed ? "ok" : "off", prendidoApagado("aire", o.observed)];
  const pide = Number.isFinite(a.setpoint) ? grados(a.setpoint) : "—";
  const texto = a.emergency || a.idle || a.door_open ? motivoAire(a)
    : a.mode === "manual" ? L("manual, en ", "manual, at ") + pide
    : a.mode === "phase" && Number.isFinite(a.target) ? L("objetivo ", "target ") + grados(a.target) + L(", aire en ", ", air at ") + pide
    // La fija es la elegida para esta franja; «ahora» es lo que el equipo tiene pedido, que puede tardar en alcanzarla.
    : a.mode === "fixed" && Number.isFinite(a.fixed) ? L("fijo, en ", "fixed, at ") + grados(a.fixed) +
      (Number.isFinite(a.setpoint) && Math.abs(a.setpoint - a.fixed) >= 0.5 ? L(", ahora en ", ", now at ") + pide : "")
    : (a.mode === "fixed" ? L("fijo, ", "fixed, ") : "") + L("en ", "at ") + pide;
  return h("a", {class: "fila-salida", href: "#aire", "data-aire": "", "data-modo": a.mode || null},
    icono("aire"), h("span", {class: "salida-texto"}, h("span", {class: "nombre"}, T.aire), forzado ? null : h("span", {class: "salida-sub"}, texto)),
    h("span", {class: "salida-estado " + clase, "data-aire-estado": ""}, estado), flechaMarca());
}

const NODO_SIN_RESPUESTA = L("Nodo: sin respuesta", "Node: no response");
const CONFIRMACION_PENDIENTE = L("Sin confirmar", "Unconfirmed");
function textoArranque(segundos) {
  const n = Number(segundos);
  return Number.isFinite(n) && n > 0 ? L("Arranca en ", "Starts in ") + n + " s" : "";
}

const ORDEN_DISTINTA = L("Estado reportado distinto de la orden", "Reported state differs from command");
// La evidencia de la orden de una salida, la misma en Estado, Equipos y Avisos:
// - orden: quién manda y qué («Auto · ON», «Manual · OFF»; el de un manual es lo pedido). Corta a propósito: con
//   «Automático · Prendida» el nombre de la salida se partía en el celular.
// - problema: por qué el equipo no confirma la orden, o null. Dentro de la gracia de 10 s del master (command_pending)
//   no hay problema todavía: la orden sigue «Sin confirmar».
// - confirmada: el equipo informa lo ordenado. pastilla: la orden si se confirma o si el equipo informa otra cosa
//   (el desacuerdo se dice aparte); si no, «Sin confirmar». clase: ok/off confirmada; si no, warn.
// - edad: hace cuántos segundos informó el equipo el estado (null: sin dato).
// - bloqueo: la causa por la que el master no cumple la orden (un manual que no puede, interlock, sin válvula, atajo), o "".
// Sin dueño y sin orden (apagar_sin_dueno:false; el master publica command:null) no hay orden que confirmar: ni «Auto» ni
// desacuerdo, sólo lo que informa el equipo. Un desacuerdo se pinta en rojo.
const SIN_ESTADO_REPORTADO = L("Salida: sin estado reportado", "Output: no state reported");
const CONFIGURACION_DISTINTA = L("Configuración distinta", "Different configuration");
const sinOrden = (o) => !o.manual && !o.owner && o.command === null;
function evidenciaSalida(o, sinSenal = false) {
  const parametros = diferenciaParametros(o), observada = typeof o.observed === "boolean";
  const edad = (o.last_reported || o.reported)?.on_age_s;
  if (sinOrden(o)) return {orden: "", problema: sinSenal ? NODO_SIN_RESPUESTA : observada ? null : SIN_ESTADO_REPORTADO,
    confirmada: false, desacuerdo: false, pastilla: observada ? (o.observed ? "ON" : "OFF") : L("Sin dato", "No data"),
    clase: observada && !sinSenal ? (o.observed ? "ok" : "off") : "warn", edad: Number.isFinite(edad) ? edad : null, bloqueo: ""};
  const enGracia = !!o.command_pending && (sinSenal || !observada || o.observed !== o.on || parametros.distinta || parametros.falta);
  const problema = enGracia ? null : sinSenal ? NODO_SIN_RESPUESTA
    : !observada ? SIN_ESTADO_REPORTADO
      : o.observed !== o.on ? ORDEN_DISTINTA
        : parametros.distinta ? CONFIGURACION_DISTINTA
          : parametros.nivelPendiente ? L("Nivel pendiente", "Level pending")
            : parametros.falta ? CONFIRMACION_PENDIENTE : null;
  const confirmada = !enGracia && !problema, desacuerdo = problema === ORDEN_DISTINTA;
  const on = o.manual && typeof o.manual_cmd?.on === "boolean" ? o.manual_cmd.on : o.on;
  const orden = (o.manual ? "Manual · " : "Auto · ") + (on ? "ON" : "OFF");
  const cause = o.command?.cause || "";
  // El bloqueo lo publica el master (command.block); un manual que no se cumple también se explica con la causa.
  const bloqueado = cause && (o.command?.block || o.manual && o.manual_cmd && o.effective_command && o.manual_cmd.on !== o.effective_command.on);
  return {orden, problema, confirmada, desacuerdo, pastilla: confirmada || desacuerdo ? orden : CONFIRMACION_PENDIENTE,
    clase: confirmada ? (o.observed ? "ok" : "off") : desacuerdo || problema === CONFIGURACION_DISTINTA ? "bad" : "warn",
    edad: Number.isFinite(edad) ? edad : null, bloqueo: bloqueado ? cause.replace(/^interlock /i, L("Bloqueo de ", "Interlock ")) : ""};
}
// La evidencia de una salida a la vista: la pastilla, el problema, hace cuánto informó y el bloqueo. La usan Equipos,
// Avisos y la fila abierta de Estado; la fila cerrada de Estado muestra sólo la pastilla y el problema.
// Un aire confirmado dice además el modo que informa («Frío»): la pastilla sólo dice ON.
function chipEvidenciaSalida(o, {sinSenal = false, recibido} = {}) {
  const ev = evidenciaSalida(o, sinSenal), rojo = ev.clase === "bad";
  const modo = ev.confirmada && o.climate && o.reported?.mode ? L("Modo reportado: ", "Reported mode: ") + (modosReportados[o.reported.mode] || o.reported.mode) : null;
  const partes = [ev.problema && ev.problema !== ev.pastilla ? h("span", {class: rojo ? "desacuerdo" : "mute"}, ev.problema) : null, modo,
    ev.edad !== null ? [L("informado ", "reported "), edadLectura(ev.edad, recibido)] : null,
    ev.bloqueo ? L("Motivo: ", "Reason: ") + ev.bloqueo : null].filter(Boolean);
  const piezas = partes.map((x) => x instanceof Node ? x : h("span", {class: "mute"}, x));
  return h("span", {class: "evidencia-salida", "data-evidencia-salida": o.key},
    h("span", {class: "pill " + ev.clase}, ev.pastilla), ...piezas.flatMap((x) => [h("span", {class: "mute separa"}, " · "), x]));
}
function diferenciaParametros(o) {
  const expected = o.effective_command, reported = o.reported;
  const result = {distinta: false, falta: false, nivelPendiente: false};
  if (!expected) return result;
  for (const key of ["mode", "temp", "level"]) {
    const value = expected[key];
    if (key === "mode" ? typeof value !== "string" || !value : !Number.isFinite(value)) continue;
    const actual = reported && reported[key];
    if (key === "mode" ? typeof actual !== "string" || !actual : !Number.isFinite(actual)) {
      result.falta = true;
      if (key === "level") result.nivelPendiente = true;
    }
    else if (key === "mode" ? actual !== value : Math.abs(actual - value) > (key === "temp" ? 0.0001 : 0.01)) result.distinta = true;
  }
  return result;
}
function textoOrdenSalida(value, o) {
  const parts = [];
  if (typeof value.on === "boolean" && !value.on) parts.push(prendidoApagado(variableDe(o.key), false));
  else if (value.mode) parts.push(modosReportados[value.mode] || L("Modo ", "Mode ") + value.mode);
  else if (typeof value.on === "boolean") parts.push(prendidoApagado(variableDe(o.key), value.on));
  if (Number.isFinite(value.temp)) parts.push(fmt(value.temp, 2) + "\u00a0°C");
  if (Number.isFinite(value.level)) parts.push(fmt(value.level, 1) + "\u00a0%");
  return parts.join(" · ");
}
// Lo que se lee de una salida sin abrirla: «Prendido» o «Apagado», lo que el equipo informa; sin confirmar, eso.
const estadoVisibleSalida = (o, evidencia) => typeof o.observed === "boolean" && (evidencia.confirmada || evidencia.desacuerdo || sinOrden(o))
  ? prendidoApagado(variableDe(o.key), o.observed) : evidencia.pastilla;
// compacto: lo que cabe en una línea del resumen; el detalle completo (último estado, edad, reconexión) va en la fila abierta.
// salida de un equipo sin respuesta: lo reportado es el último dato, con su edad, no un estado actual.
function chipSalidaSinContacto(o) {
  const ultimo = o.last_reported || o.reported, dato = typeof ultimo?.on === "boolean" ? ultimo.on : o.observed;
  return h("span", {"data-salida-sin-contacto": o.key}, h("span", {class: "pill warn"}, L("Sin respuesta", "No response")),
    typeof dato === "boolean" ? h("span", {class: "mute"}, " · " + L("Último reporte: ", "Last report: ") + prendidoApagado(variableDe(o.key), dato).toLowerCase(),
      Number.isFinite(ultimo?.on_age_s) ? " · " : null, edadLectura(ultimo?.on_age_s)) : null);
}
// conEvidencia (Equipos): la fila abierta suma, como chipEvidenciaSalida, hace cuánto informó (sin confirmar ya lo dice
// «Último estado») y el motivo si el master no puede cumplirlo.
function estadoManualSalida(o, sinContacto, recibido = performance.now(), compacto = false, enControl = false, conEvidencia = false) {
  const pedido = o.manual_cmd || {on: o.on};
  const esperado = o.owner === "manual" && o.effective_command?.on === pedido.on ? o.effective_command : pedido;
  const parametros = diferenciaParametros({...o, effective_command: esperado});
  const ultimo = o.last_reported || o.reported;
  const dato = typeof ultimo?.on === "boolean" ? ultimo.on : o.observed;
  const edad = ultimo?.on_age_s;
  const valor = dato ? "ON" : "OFF";
  const sinRespuesta = !o.command_pending && (sinContacto || typeof o.observed !== "boolean");
  const {bloqueo} = conEvidencia ? evidenciaSalida(o) : {};
  const el = h(enControl ? "div" : "span", {class: "manual-confirmacion", "data-confirmacion-manual": ""});
  el._pintar = () => {
    if (sinConexion) {
      el.replaceChildren(h("span", {class: "pill dato-sin-master", "data-salida-estado": o.key}, textoUltimoDatoMaster()));
      return;
    }
    const confirmado = !sinContacto && !sinConexion && o.observed === pedido.on && !parametros.falta && !parametros.distinta;
    const textoEstado = confirmado ? L("Orden confirmada", "Command confirmed")
      : sinRespuesta && !sinConexion ? L("Sin respuesta", "No response") : CONFIRMACION_PENDIENTE;
    if (enControl) {
      const fila = (rotulo, ...valor) => h("div", {}, h("dt", {class: "mute"}, rotulo), h("dd", {}, ...valor));
      el.replaceChildren(h("dl", {class: "manual-datos"},
        fila(L("Pedido", "Requested"), pedido.on ? L("Prender", "Turn on") : L("Apagar", "Turn off")),
        fila(L("Último reporte", "Last report"), typeof dato === "boolean" ? prendidoApagado(variableDe(o.key), dato) : L("Sin dato", "No data"),
          typeof dato === "boolean" && Number.isFinite(edad) ? h("span", {class: "mute"}, " · ", edadLectura(edad, recibido)) : null)),
        h("span", {class: "pill " + (confirmado ? "ok" : "warn")}, textoEstado));
      return;
    }
    // Compacta (resumen de la fila): «Prendida»; sin confirmar, lo pedido con la aclaración y lo que reporta.
    if (compacto) {
      el.replaceChildren(
        h("span", {class: "salida-estado " + (confirmado ? (dato ? "ok" : "off") : "warn"), "data-salida-estado": o.key, title: textoEstado},
          prendidoApagado(variableDe(o.key), pedido.on) + (confirmado ? "" : " (" + textoEstado.toLowerCase() + ")")),
        !confirmado && !sinContacto && typeof o.observed === "boolean" ?
          h("span", {class: "mute"}, " · " + L("reporta ", "reports ") + prendidoApagado(variableDe(o.key), o.observed).toLowerCase()) : "");
      return;
    }
    // Abierta: si lo pedido y lo reportado coinciden, «Orden confirmada» una vez; si no, dos líneas (pedido y estado).
    el.replaceChildren(
      confirmado ? "" : h("span", {class: "manual-linea"}, h("span", {class: "pill"}, L("Pedido ", "Requested ") + (pedido.on ? "ON" : "OFF"))),
      h("span", {class: confirmado ? "pill " + (dato ? "ok" : "off") : "pill warn"}, textoEstado),
      typeof dato === "boolean" && !confirmado ? h("span", {class: "mute"},
        L("Último estado ", "Last state ") + valor,
        Number.isFinite(edad) ? " · " : null,
        Number.isFinite(edad) ? edadLectura(edad, recibido) : null) : "",
      sinRespuesta && !sinConexion ? h("span", {class: "mute manual-reconexion"},
        L("El equipo puede aplicar el pedido cuando vuelva, si sigue vigente.", "The device may apply the request when it reconnects if it is still active.")) : "",
      conEvidencia && confirmado && Number.isFinite(edad) ? h("span", {class: "mute"}, L("informado ", "reported "), edadLectura(edad, recibido)) : "",
      conEvidencia && bloqueo ? h("span", {class: "mute"}, L("Motivo: ", "Reason: ") + bloqueo) : "");
  };
  el._pintar();
  return el;
}
function detalleObservacionSalida(o, recibido) {
  const r = o.reported;
  if (!r || typeof r !== "object") return null; // API anterior: conservar la vista ya existente.
  const field = (key, label, value, known) => h("p", {"data-reported-field": key}, label + ": ",
    known && Number.isFinite(r[key + "_age_s"]) ? [value, " · ", edadLectura(r[key + "_age_s"], recibido)] : L("sin dato", "no data"));
  const fields = [field("on", o.climate ? L("Configuración activa", "Active configuration") : L("Estado reportado", "Reported state"),
    o.climate && r.on ? L("Modo habilitado", "Mode enabled") : prendidoApagado(variableDe(o.key), r.on), typeof r.on === "boolean")];
  if (o.climate || r.mode || (o.effective_command && o.effective_command.mode))
    fields.push(field("mode", L("Modo reportado", "Reported mode"), modosReportados[r.mode] || L("Modo ", "Mode ") + r.mode, typeof r.mode === "string" && !!r.mode));
  if (o.climate || Number.isFinite(r.temp) || (o.effective_command && Number.isFinite(o.effective_command.temp)))
    fields.push(field("temp", L("Consigna reportada", "Reported setpoint"), Number.isFinite(r.temp) ? fmt(r.temp, 2) + "\u00a0°C" : "", Number.isFinite(r.temp)));
  if (Number.isFinite(r.level) || (o.effective_command && Number.isFinite(o.effective_command.level)))
    fields.push(field("level", L("Nivel reportado", "Reported level"), Number.isFinite(r.level) ? fmt(r.level, 1) + "\u00a0%" : "", Number.isFinite(r.level)));
  const {bloqueo} = evidenciaSalida(o);
  return h("div", {class: "mute detalle observacion-salida"},
    o.manual && o.manual_cmd ? h("p", {class: "pedido-salida"}, L("Pedido manual: ", "Manual request: ") + textoOrdenSalida(o.manual_cmd, o)) : null,
    o.command && o.effective_command ? h("p", {class: "orden-salida"}, L("Orden del master: ", "Master command: ") + textoOrdenSalida(o.effective_command, o)) : null,
    bloqueo ? h("p", {class: "causa-salida"}, L("Motivo: ", "Reason: ") + bloqueo) : null,
    fields);
}
// Un punto de sensores es "equipo/punto" (clima1/clima) o sólo "punto". Si el equipo es el punto con un número (clima1), se llama
// "Clima 1"; si dos equipos tienen el mismo punto (riego1/suelo, riego2/suelo), se distinguen por equipo.
// Un punto que es un chip de luz del Clima (clima1/bh1750_5c) se llama «Luz», no por el chip y su dirección I2C.
// El equipo de un punto, por su nombre visible; sin rótulo ni nombre del master, «clima1» se lee «Clima 1».
const equipoPunto = (id) => { const n = equipoVisible(id); return n === id ? nombreClave(id) : n; };
const CHIP_LUZ = /^(bh1750|tsl25[69]1|veml\d+|max44009|ltr\d+)_[0-9a-f]{2}$/;
// Un punto que es un chip del Clima se nombra por lo que mide; el chip queda para el detalle del equipo.
const CHIP_MAGNITUD = [[/^(sht[34]x|ahtx|ht21|dht|bme280|hdc\d+|si70\d\d)_[0-9a-z]+$/, () => L("Temperatura y humedad", "Temperature and humidity")],
  [/^bmp280_[0-9a-f]{2}$/, () => L("Temperatura y presión", "Temperature and pressure")],
  [/^(scd4x|scd30|mhz19|s8)_[0-9a-z]+$/, () => "CO₂"]];
// los puntos de un equipo con temperatura y humedad, los que «Comparar» de Gráficos pone lado a lado.
// Un virtual (un cálculo, no una fuente física) no entra.
function puntosComparables(claves, devices) {
  const vars = new Map();
  for (const k of claves) {
    const v = k.slice(k.lastIndexOf("/") + 1), p = lugarDe(k);
    if ((v === "temp" || v === "rh") && p) vars.set(p, (vars.get(p) || new Set()).add(v));
  }
  return [...vars].filter(([p, vs]) => vs.size === 2 && (devices || []).some((d) => (d.links || []).some((l) => l.key === p + "/temp" || l.key === p + "/rh")))
    .map(([p]) => p).sort();
}
// El punto que representa la sala, entre los que miden temperatura y humedad: el promedio virtual que junta más sensores (Clima
// General); si no hay, el que se llama «clima»; si no, el primero.
function puntoGeneral(puntos, virtuales) {
  const porId = new Map((virtuales || []).map((v) => [v.id, v]));
  const sensores = (id, vistos) => {
    if (vistos.has(id)) return 0;
    vistos.add(id);
    const v = porId.get(id);
    return v ? (v.points || []).reduce((n, p) => n + sensores(p, vistos), 0) : 1;
  };
  const promedios = puntos.filter((p) => porId.get(p)?.op === "average" && (porId.get(p).points || []).length > 1);
  return promedios.sort((a, b) => sensores(b, new Set()) - sensores(a, new Set()))[0] || puntos.find((p) => p.toLowerCase() === "clima")
    || puntos.find((p) => /^clima/i.test(p)) || puntos[0];
}
function partesDePunto(lugar) {
  const partes = lugar.split("/"), punto = partes[partes.length - 1], equipo = partes.length > 1 ? partes[0] : "";
  const propio = equipo !== "" && equipo.replace(/[0-9]+$/, "") === punto;
  const magnitud = CHIP_LUZ.test(punto) ? L("Luz", "Light") : CHIP_MAGNITUD.find(([re]) => re.test(punto))?.[1]();
  return {equipo, propio, chip: !!magnitud, punto, base: magnitud || nombreClave(propio ? equipo : punto)};
}
// Un binary_sensor llega como 0/1 y se lee con palabras: la puerta, abierta o cerrada; el resto, sí o no.
function lecturaEnPalabras(x, enlace) {
  if (variableDe(x.key) === "flujo" && x.value === 0) return L("Sin flujo", "No flow");
  if (!/^binary_sensor\//.test(enlace?.entity || "") || enlace.role === "flujo") return conUnidad(x.value, variableDe(x.key));
  if (enlace.role === "puerta") return x.value > 0.5 ? L("Abierta", "Open") : L("Cerrada", "Closed");
  return x.value > 0.5 ? L("Sí", "Yes") : "No";
}
function nombrePunto(lugar, lugares) {
  if (!lugar) return L("Sueltos", "Unplaced");
  if (nombresPuntosVisibles[lugar]) return nombresPuntosVisibles[lugar];
  const guardado = String(nombresPuntosGuardados[lugar] || "").trim();
  if (guardado) return guardado;
  const slot = String(slotsPuntosVisibles[lugar] || "").trim();
  if (slot === "A" || slot === "B") {
    // Con sensores A/B de más de un equipo a la vista, cada uno lleva su equipo: «Sensor A (Clima 2)».
    const equipoDe = (l) => (slotsPuntosGuardados[l] && slotsPuntosGuardados[l].device) || partesDePunto(l).equipo;
    const equipo = equipoDe(lugar);
    const otro = lugares.some((l) => l && l !== lugar && slotsPuntosVisibles[l] === slot && equipoDe(l) !== equipo);
    return "Sensor " + slot + (otro && equipo ? " (" + equipoPunto(equipo) + ")" : "");
  }
  const p = partesDePunto(lugar);
  const iguales = lugares.filter((l) => l && partesDePunto(l).base === p.base);
  // Dos chips de la misma magnitud en el mismo equipo: el número del chip los separa.
  const mismoEquipo = p.chip && iguales.filter((l) => partesDePunto(l).equipo === p.equipo).length > 1;
  const base = mismoEquipo ? p.base + " " + (p.punto.match(/_([0-9a-z]+)$/)?.[1] || "") : p.base;
  return p.equipo && !p.propio && iguales.some((l) => partesDePunto(l).equipo !== p.equipo) ? base + " (" + equipoPunto(p.equipo) + ")" : base;
}
// Un controlador se llama por su nombre si lo tiene; si no, por lo que controla (Humedad, VPD), y si hay dos de la misma variable sin nombre se
// numeran. El id no se muestra.
const nombrePropio = (c) => String(c.name || "").trim();
function nombresControladores(cs) {
  const nombre = (c) => VARS[c.variable] ? inicial(VARS[c.variable].nombre) : nombreClave(c.variable);
  const total = new Map(), visto = new Map();
  for (const c of cs) if (!nombrePropio(c)) total.set(nombre(c), (total.get(nombre(c)) || 0) + 1);
  return cs.map((c) => {
    if (nombrePropio(c)) return nombrePropio(c);
    const n = nombre(c); visto.set(n, (visto.get(n) || 0) + 1);
    return total.get(n) > 1 ? n + " " + visto.get(n) : n;
  });
}
// El estado del master no trae el nombre de los controladores: se lo pone la configuración (GET /controllers), por id.
// Sin nombre en la configuración queda el que ya traía (nadie, en el master real).
const conNombres = (vivos, config) => (vivos || []).map((c) => ({...c, name: ((config || []).find((x) => x.id === c.id) || {}).name || c.name || ""}));
function esSalidaEntidad(entity, driver) {
  if (driver === "tasmota") return /^POWER\d*$/.test(entity);
  if (driver === "shelly") return /^switch:\d+$/.test(entity);
  const tipo = entity.split("/")[0];
  return tipo === "switch" || tipo === "light" || tipo === "fan" || tipo === "climate";
}
const esTercero = (d) => d.driver === "tasmota" || d.driver === "shelly";
const salidaDisponible = (l, d) => l.no_use !== true && l.present !== false && !d.inventory?.missing?.includes(l.entity);
function filtrarSalidasDisponibles(outputs, devices) {
  const ocultas = new Set(devices.flatMap((d) => (d.links || []).filter((l) => !salidaDisponible(l, d)).map((l) => l.key)));
  return (outputs || []).filter((o) => !ocultas.has(o.key));
}
function avisoFirmwareSalidas(d, reasignar) {
  const inv = d.inventory;
  if (!inv?.known || inv.collecting || reflasheoDe(d)) return null;  // si cambió de tipo, avisa avisoReflasheo
  const faltan = (inv.missing || []).filter((e) => esSalidaEntidad(e, d.driver)).length;
  if (!faltan) return null;
  const nuevas = (inv.new_outputs || inv.added || []).filter((e) => esSalidaEntidad(e, d.driver)).length;
  const texto = L("Cambió el firmware: ", "Firmware changed: ") + faltan + " " +
    (faltan === 1 ? L("salida ya no existe", "output is gone") : L("salidas ya no existen", "outputs are gone")) + ", " + nuevas + " " +
    (nuevas === 1 ? L("es nueva", "new") : L("son nuevas", "new"));
  return h("p", {class: "notice error", "data-firmware-outputs": d.id, role: "alert"}, texto, " · ", reasignar ||
    h("a", {class: "btn ghost chico", href: hashReasignar(d.id)}, L("Reasignar", "Reassign")));
}
// reflasheado con otro tipo de firmware en la misma IP. «accion» es el botón Reasignar. «dependientes» (la ficha lo sabe;
// Estado no carga virtuales ni reglas) son los ambientes y reglas que usaban sus puntos: undefined no los muestra, null no se pudieron consultar.
function avisoReflasheo(d, accion, dependientes) {
  const cambio = reflasheoDe(d);
  if (!cambio) return null;
  const lista = (nombres, ninguno) => nombres.join(", ") || ninguno;
  return h("div", {class: "notice error", "data-reflasheo": d.id, role: "alert"},
    h("p", {}, h("b", {}, nombreEquipo(d) + L(" ahora es ", " is now ") + cambio.ahora), L(" (antes era ", " (was ") + cambio.antes + ")"),
    dependientes === undefined ? null : dependientes === null
      ? h("p", {class: "mute", "data-reflasheo-dependientes": ""}, L("No se pudieron consultar los ambientes ni las reglas que dependían de sus puntos.", "The climates and rules that depended on its points could not be checked."))
      : h("p", {"data-reflasheo-dependientes": ""}, L("Dependían de sus puntos · ambientes: ", "Depended on its points · climates: ") + lista(dependientes.ambientes, L("ninguno", "none")) +
        L(" · reglas: ", " · rules: ") + lista(dependientes.reglas, L("ninguna", "none"))),
    h("div", {class: "row"}, accion));
}
const enlacesDeSalidas = (devices = equiposRotulos) => devices.flatMap((d) => (d.links || []).filter((l) => !l.entity || esSalidaEntidad(l.entity, d.driver)));
// Sólo presentación: label > rol > entidad. La clave literal sigue identificando órdenes e historia.
function nombresSalidas(outputs, devices = equiposRotulos) {
  const nombres = new Map(), grupos = new Map(), roles = new Map(), enlaces = new Map();
  const pedidas = new Set(outputs.map((o) => o.key));
  // Una salida mantiene su rótulo aunque el selector filtre a otras salidas del equipo.
  const claves = new Set([...pedidas, ...enlacesDeSalidas(devices).map((l) => l.key)]);
  for (const d of devices) for (const l of d.links || []) {
    if (!enlaces.has(l.key)) enlaces.set(l.key, {d, l});
  }
  const entidadDe = (l, key) => l?.entity ? nombreFabrica(l.entity.slice(l.entity.indexOf("/") + 1)) : nombreClave(variableDe(key));
  for (const key of claves) {
    const l = enlaces.get(key)?.l;
    if (l?.role && l.role !== "otro" && !rotulo(l)) roles.set(l.role, (roles.get(l.role) || 0) + 1);
  }
  for (const key of claves) {
    const {d, l} = enlaces.get(key) || {}, otro = l?.role === "otro", rol = otro ? "" : l?.role;
    const entidad = entidadDe(l, key);
    const base = rotulo(l) || (rol ? nombreClave(rol) + (roles.get(rol) > 1 ? " · " + entidad : "") : entidad);
    const id = d?.id || lugarDe(key), equipo = nombreEquipo(d || {id});
    const detalle = l?.entity ? (entidad === base ? l.entity : entidad) : key;
    nombres.set(key, base);
    if (!grupos.has(base)) grupos.set(base, []);
    grupos.get(base).push({key, id, equipo, detalle, otro});
  }
  for (const [base, grupo] of grupos) {
    if (grupo.length < 2) continue;
    for (const {key, id, equipo, detalle, otro} of grupo) {
      const locales = grupo.filter((x) => x.id === id);
      if (!id || (otro && locales.length === 1)) continue;
      const aliasRepetido = grupo.some((x) => x.equipo === equipo && x.id !== id);
      let nombre = base + " (" + equipo + (aliasRepetido ? " · " + id : "") + ")";
      if (locales.length > 1) {
        const detalles = new Set(locales.map((x) => x.detalle));
        nombre += " · " + (detalles.size === locales.length ? detalle : key);
      }
      nombres.set(key, nombre);
    }
  }
  return new Map([...pedidas].map((key) => [key, nombres.get(key)]));
}
// Para un control aislado o una salida sólo histórica, conserva la desambiguación de los enlaces actuales.
function nombreSalidaVisible(key, devices = equiposRotulos) {
  return nombresSalidas([{key}], devices).get(key);
}
// El estado contiene las salidas confirmadas de la sala; el título exacto agrupa sólo las de rol Otro.
function gruposDeSalidasOtro(outputs, devices) {
  const claves = new Set(outputs.map((o) => o.key)), grupos = new Map();
  for (const d of devices) for (const l of d.links || []) {
    const titulo = rotulo(l);
    if (l.role !== "otro" || !titulo || !claves.has(l.key)) continue;
    if (!grupos.has(titulo)) grupos.set(titulo, []);
    grupos.get(titulo).push(l.key);
  }
  return grupos;
}
