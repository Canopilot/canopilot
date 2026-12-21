function latidosTrasDibujar(gen, raiz) {
  if (gen !== latidos.gen) { latidos.gen = gen; latidos.desde = Date.now(); latidos.dibujo = 0; latidos.vistos.clear(); }
  latidos.dibujo++;
  for (const marca of raiz.querySelectorAll(".marca-problema:not([hidden])")) {
    const clave = claveLatido(marca), visto = latidos.vistos.get(clave);
    if (latidos.dibujo > 1 && (visto === undefined || visto < latidos.dibujo - 1)) latir(marca);
    latidos.vistos.set(clave, latidos.dibujo);
  }
}
const SCREENS = {camara, estado, riego: pantallaRiego, "riego-config": pantallaRiegoConfig, dispositivos, fases, luces, graficos, ajustes, aire: pantallaAire};
let timer = null, timerQuien = null, generation = 0, cabeceraControl = null;
// Lo arman iniciarCanopilot (arranque.js) cuando carga cada módulo ES.
let pintarCamara = async () => {};
function camara(gen) { return pintarCamara(gen); }
let pintarGraficos = async () => {};
function graficos(gen = generation) { return pintarGraficos(gen); }
let STATE_MS = 2000;
// Equipos conserva los nodos que está editando: ni siquiera se desmontan al refrescar sus vecinos.
function conservarHijos(raiz, hijos) {
  for (const el of [...raiz.childNodes]) if (!hijos.includes(el)) el.remove();
  hijos.forEach((el, i) => { if (raiz.childNodes[i] !== el) raiz.insertBefore(el, raiz.childNodes[i] || null); });
}
const BLOQUEOS_SONDEO = [
  "[data-confirmar]", "[data-quitar-panel]:not([hidden])", "[data-atajo-pulsando]", "[data-editor-salidas]:not([hidden])",
  "[data-editor-app]:not([hidden])", ".tareas-editor:not([hidden])",
  "details[open]:is(.editor, .alta-editor, .editar-equipo, [data-shortcut-editor])",
].join(", ");
// Se está escribiendo en `raiz` si el foco está en un control editable. Un botón o un summary enfocado no cuenta: el
// repintado le devuelve el foco (conservarVistaApp).
const editandoEn = (raiz) => raiz.contains(document.activeElement) && document.activeElement.matches("input, select, textarea, [contenteditable=true]");
function sondeoPuedeRepintar(gen = generation, editando = editandoEn) {
  const app = $("#app");
  if (gen !== generation || editando(app)) return false;
  return ![...app.querySelectorAll(BLOQUEOS_SONDEO)].some((el) => el.getClientRects().length);
}

const CLAVES_VISTA = ["data-device-id", "data-portada", "data-key", "data-output-key", "data-control",
  "data-fase-editor", "data-shortcut", "data-task-id", "data-atajos-agregar", "data-regla", "data-shortcut-editor",
  "data-draft", "data-campo", "data-metrica", "data-virtual-id", "data-motivo", "id"];
function claveVista(el, app) {
  const partes = [];
  for (let nodo = el; nodo && nodo !== app; nodo = nodo.parentElement) {
    const attr = CLAVES_VISTA.find((a) => nodo.hasAttribute(a) && (a !== "id" || !/^campo-\d+$/.test(nodo.id)));
    if (attr) partes.push([nodo.tagName, attr, nodo.getAttribute(attr)]);
    else if (nodo.matches("details")) partes.push(["DETAILS", nodo.classList[0] || nodo.querySelector("summary")?.textContent.trim()]);
    // Un summary se reconoce por su details: su texto cambia con el estado («último contacto hace 5 s»).
    else if (nodo === el) partes.push([nodo.tagName, nodo.tagName === "SUMMARY" ? "" : nodo.getAttribute("aria-label") ?? nodo.getAttribute("name") ?? nodo.labels?.[0]?.firstChild?.textContent ?? nodo.textContent.trim()]);
  }
  return JSON.stringify(partes);
}

function conservarVistaApp(app) {
  const foco = app.contains(document.activeElement) ? document.activeElement : null;
  const campos = "input, select, textarea, button, summary, a[href], [tabindex], [contenteditable=true]";
  const claveFoco = foco && claveVista(foco, app);
  const indiceFoco = foco && [...app.querySelectorAll(campos)].filter((el) => claveVista(el, app) === claveFoco).indexOf(foco);
  const seleccion = Number.isInteger(foco?.selectionStart) ? [foco.selectionStart, foco.selectionEnd, foco.selectionDirection] : null;
  const pliegues = new Map();
  for (const el of app.querySelectorAll("details")) {
    const clave = claveVista(el, app);
    pliegues.set(clave, pliegues.has(clave) ? null : el.open);
  }
  const motivos = new Set([...app.querySelectorAll("[data-motivo][aria-expanded=true]")].map((el) => claveVista(el, app)));
  const {scrollX, scrollY} = window;
  const filas = 'details.equipo[data-device-id]';
  const anclas = [...app.querySelectorAll(filas)].flatMap((el) => {
    const {top, bottom} = el.getBoundingClientRect();
    return bottom > 0 && top < innerHeight ? [[el.dataset.deviceId, top]] : [];
  });
  return () => {
    for (const el of app.querySelectorAll("details")) {
      const abierto = pliegues.get(claveVista(el, app));
      if (typeof abierto === "boolean") el.open = abierto;
    }
    for (const el of app.querySelectorAll("[data-motivo][aria-expanded=false]")) {
      if (motivos.has(claveVista(el, app))) el.click();
    }
    if (foco) {
      const destino = foco.isConnected ? foco : [...app.querySelectorAll(campos)].filter((el) => claveVista(el, app) === claveFoco)[indiceFoco];
      if (destino) {
        if (document.activeElement !== destino) destino.focus({preventScroll: true});
        if (seleccion && Number.isInteger(destino.selectionStart)) destino.setSelectionRange(...seleccion);
      }
    }
    const nuevas = new Map([...app.querySelectorAll(filas)].map((el) => [el.dataset.deviceId, el]));
    const ancla = anclas.find(([id]) => nuevas.has(id));
    const y = ancla ? window.scrollY + nuevas.get(ancla[0]).getBoundingClientRect().top - ancla[1] : scrollY;
    window.scrollTo({left: scrollX, top: y, behavior: "instant"});
  };
}

let vistaMontada = null;
function renderApp(gen, ...children) {
  if (gen !== generation) return;
  const app = $("#app");
  const restaurar = conservarVistaApp(app);
  if (typeof children[0] === "function") children = children[0]();
  const hijos = [cabeceraControl, ...children].filter(Boolean);
  if (app.dataset.pantalla === "dispositivos") conservarHijos(app, hijos);
  else app.replaceChildren(...hijos);
  vistaMontada = hijos.find((el) => el !== cabeceraControl) || null;
  $("#app").querySelectorAll("[data-requiere-master]").forEach(pintarDisponibilidadMaster);
  pintarContenidoSinMaster();
  latidosTrasDibujar(gen, $("#app"));
  restaurar();
  if (recien) {
    // Un equipo se busca por su ID (data-device-id): su título es el nombre visible («clima1» se titula «Clima 1»).
    const id = recien, titulo = recien.toLowerCase();
    recien = null;
    const tarjeta = [...document.querySelectorAll("#app .card")].find((c) => { const t = c.querySelector(":scope > h2, :scope > summary h2"); return c.dataset.deviceId === id || (t && t.textContent.trim().toLowerCase() === titulo); });
    if (tarjeta) added(tarjeta);
  }
}

// Barra inferior del celular: tres tareas de todos los días y "Más", que abre el menú completo (#nav) como hoja desde abajo.
const ATAJOS = [["estado", "estado"], ["control", "control"], ["graficos", "grafico"]];
$("#atajos").replaceChildren(...ATAJOS.map(([k, ic]) => h("a", {href: "#" + k, "data-k": k, onclick: () => menu(false)}, icono(ic), T[k])),
  h("button", {id: "menu", type: "button", "aria-expanded": "false", "aria-controls": "nav"}, icono("mas"), L("Más", "More")));
function pintarAtajos(name) {
  document.querySelectorAll("#atajos a").forEach((a) => { if (a.dataset.k === name) a.setAttribute("aria-current", "page"); else a.removeAttribute("aria-current"); });
  $("#menu").classList.toggle("activo", !ATAJOS.some(([k]) => k === name));
}
// La respuesta del master y el contacto con sus equipos se informan por separado.
function pintarFrescura() {
  const el = $("#frescura");
  if (!ultimoOk) { el.hidden = true; return; }
  const edad = Math.max(0, Math.round((Date.now() - ultimoOk) / 1000));
  const [clase, texto] = sinConexion ? ["error", textoSinConexionMaster(), "alerta"] : errorActualizacion
    ? ["error", L("Falló la actualización", "Update failed"), "alerta"] : edad < 15 ? ["live", L("Master responde", "Master responding"), "check"] : ["", L("Master · hace ", "Master · ") + segs(edad) + L("", " ago"), "reloj"];
  if (clase !== "live") document.querySelectorAll(".toast-cabecera").forEach((t) => t.remove());
  const total = equiposEnLinea?.total;  // el master ya excluye los nuevos
  const mudos = equiposEnLinea?.silent?.length || 0;
  const confirmados = equiposEnLinea?.responding;
  const esperando = equiposEnLinea?.pending?.length;
  // Punto verde = master y equipos responden; rojo = algo no. El texto sólo nombra lo que falla. El detalle va en el title.
  const detalle = [texto,
    esperando ? confirmados + L(" de ", " of ") + total + L(" equipos confirmados", " devices confirmed") : null,
    mudos ? null : total > 0 ? L("Equipos responden", "Devices responding") : !Number.isFinite(total) ? L("Sin datos de equipos", "No device data") : L("Sin equipos monitoreados", "No monitored devices")
  ].filter(Boolean).join(" · ");
  const caidos = clase === "live" && mudos ? equiposEnLinea.silent.map((id) => equipoVisible(id)).join(", ") + L(" sin respuesta", " not responding") : "";
  el.hidden = false;
  const sinConfirmados = clase === "live" && Number.isFinite(total) && total === 0;
  const todoBien = clase === "live" && !mudos && !sinConfirmados;
  el.className = "chip" + (todoBien ? " bueno" : sinConfirmados ? "" : " bad");
  el.classList.toggle("solo-punto", todoBien);
  el.title = caidos ? caidos + " · " + detalle : detalle;
  el.setAttribute("aria-label", el.title);
  el.replaceChildren(clase !== "live" ? texto : sinConfirmados ? L("Sin equipos", "No devices") : caidos);
}
setInterval(() => {
  pintarFrescura(); pintarCuentas(); pintarReloj(); pintarEdades();
  // Las pantallas que no sondean /state igual recuperan sus controles cuando vuelve el master.
  if (!timer && !$("#interfaz").hidden && Date.now() - ultimoSondeoMaster >= 6000) api("state").catch(() => {});
}, 1000);

// Menú colapsable: en el celular no entran 7 pestañas, así que las pantallas viven en un cajón.
function menu(open) {
  const estaba = document.body.classList.contains("menu-open");
  document.body.classList.toggle("menu-open", open);
  $("#menu").setAttribute("aria-expanded", String(open));
  // El foco va al menú al abrirlo y vuelve al botón al cerrarlo.
  if (open && !estaba) { const a = $("#nav a.on") || $("#nav a"); if (a) a.focus(); }
  else if (!open && estaba) $("#menu").focus();
}
$("#menu").addEventListener("click", () => menu(!document.body.classList.contains("menu-open")));
// Con el teclado abierto la barra inferior estorba: se retira mientras un campo tiene el foco.
const esCampo = (e) => e && e.matches && e.matches("input:not([type=checkbox]):not([type=radio]),select,textarea");
document.addEventListener("focusin", (e) => { if (esCampo(e.target)) document.body.classList.add("teclado"); });
document.addEventListener("focusout", () => setTimeout(() => { if (!esCampo(document.activeElement)) document.body.classList.remove("teclado"); }, 0));
$("#velo").addEventListener("click", () => menu(false));
document.addEventListener("keydown", (e) => { if (e.key === "Escape") menu(false); });

// ---- Cambios sin guardar: el editor abierto dice si hay (pendiente) y se pinta su aviso (pintarPendiente) ----
let pantallaActual = "estado", rutaActual = "estado", idActual = null, pendiente = null, pintarPendiente = null;
// Control es una familia con 4 sub-pestañas. #control abre la última usada en este dispositivo; las rutas viejas redirigen.
const SUBS_ORDEN = ["ambiente", "reglas", "atajos", "tareas"];
const RUTAS_VIEJAS = {controladores: "control/ambiente", reglas: "control/reglas", atajos: "control/atajos"};
const CLAVE_SUB = "cp.control.sub";
function subGuardada() { try { const s = localStorage.getItem(CLAVE_SUB); return SUBS_ORDEN.includes(s) ? s : "ambiente"; } catch { return "ambiente"; } }
function guardarSub(s) { try { localStorage.setItem(CLAVE_SUB, s); } catch { /* sin almacenamiento, la sub-pestaña dura lo que la página */ } }
// Ruta canónica: "estado", "riego", "control/reglas" o "control/reglas/<id>" (el id resalta ese ítem).
// Equipos, Riego y Ajustes suman /<objeto> y /<objeto>/<campo>. Cada segmento va con encodeURIComponent:
// una barra o un % del id no parte la ruta ni se lee como rótulo visible.
const PANTALLAS_ANCLA = {dispositivos: 1, riego: 1, "riego-config": 1, ajustes: 1, aire: 1, fases: 1};
// Riego para operar tiene nota, ahora y hoy; zonas, ajustes y probar viven en riego-config.
// Un ancla vieja o una ref del master (#riego/<zona>/<campo>) va a donde está ese objeto.
const VISTA_RIEGO = new Set(["nota", "ahora", "hoy"]);
function segmentoDe(s) { try { return decodeURIComponent(s); } catch { return undefined; } }
function segmentoCanon(s) { const v = segmentoDe(s); return v === undefined ? s : encodeURIComponent(v); }
function rutaDe(hash) {
  let [head, ...resto] = (hash || "#estado").slice(1).split("?")[0].split("/");
  if (!head) return "estado";
  if (head === "ajustes" && resto[0] === "aire") {
    head = "aire"; resto[0] = "control";
    if (resto[1]?.startsWith("aire.")) resto[1] = resto[1].slice(5);
  }
  if (head === "riego" && resto[0] && !VISTA_RIEGO.has(segmentoDe(resto[0]))) head = "riego-config";
  if (Object.hasOwn(RUTAS_VIEJAS, head)) return [RUTAS_VIEJAS[head], ...resto].join("/");
  if (head === "control") {
    const valida = SUBS_ORDEN.includes(resto[0]);
    return "control/" + (valida ? resto[0] : subGuardada()) + (valida && resto[1] ? "/" + resto[1] : "");
  }
  if (!SCREENS[head]) return "estado";
  if (!PANTALLAS_ANCLA[head]) return head;
  const ancla = [];
  for (const s of resto) {
    if (s === "" || ancla.length === 2) break;
    ancla.push(segmentoCanon(s));
  }
  return ancla.length ? [head, ...ancla].join("/") : head;
}
const SUB_PANTALLA = {ambiente: controladores, reglas, atajos, tareas: pantallaTareas};
// Pestañas de Control y resumen de quién maneja las salidas en Ambiente.
function armarCabecera(sub) {
  const tabs = SUBS_ORDEN.map((s) => h("button", {type: "button", role: "tab", id: "ctl-tab-" + s, "aria-selected": String(s === sub), "aria-controls": "app", tabindex: s === sub ? "0" : "-1", onclick: () => irSub(s)}, T[s]));
  const quien = h("details", {class: "quien-salidas"}, h("summary", {}, L("Quién maneja cada salida ahora", "Who drives each output now"), h("span", {class: "quien-manual"})),
    h("p", {class: "mute quien-uso", hidden: true}, L("Tiempo encendido en 24 h", "On time in 24 h")),
    h("ul", {class: "quien-lista"}, h("li", {class: "mute"}, L("Leyendo las salidas…", "Reading the outputs…"))));
  const tablist = h("div", {class: "pestanas-vista", role: "tablist", "aria-label": "Control", onkeydown: (e) => teclasSub(e, sub)}, ...tabs);
  const explicacion = sub === "reglas" ? ayuda(
    L("Cuando ocurre un evento, si se cumplen las condiciones, se ejecutan las acciones.", "When an event happens, if the conditions hold, the actions run."), T.reglas) : null;
  return h("div", {class: "control-cab" + (explicacion ? " con-ayuda" : "")}, tablist, explicacion, sub === "ambiente" ? quien : null);
}
// Quién maneja una salida, con el dueño y la causa que /state ya trae: devuelve el texto y, si hay, a dónde lleva.
// El ambiente va con el nombre que le puso el usuario (s.controllers con conNombres) y la regla con su descripción.
function quienDe(o, s, reglas = []) {
  const cs = s.controllers || [], causaTxt = o.cause || "", regla = causaTxt.match(/^regla:(.*)/), ctl = causaTxt.match(/^controlador:(\S+)/);
  if (aireDedicado(s.aire, o.key)) {
    const a = s.aire;
    const texto = a.idle === "apagado_forzado" ? L("Apagado forzado", "Forced off") : MODOS_AIRE[a.mode];
    const consigna = !a.idle && Number.isFinite(a.setpoint) ? fmt(a.setpoint, 1) + " °C" : null;
    return {texto: [texto, consigna].filter(Boolean).join(" · "), href: "#aire"};
  }
  if (!o.owner) return {texto: L("Nadie", "Nobody")};
  if (o.owner === "manual") {
    const pedido = o.manual_cmd?.on;
    const ultimo = (o.last_reported || o.reported)?.on ?? o.observed;
    const texto = ["Manual",
      typeof pedido === "boolean" ? (pedido ? L("Pidió prender", "Requested on") : L("Pidió apagar", "Requested off")) : null,
      typeof ultimo === "boolean" ? L("Último reporte: ", "Last report: ") + prendidoApagado(variableDe(o.key), ultimo).toLowerCase() : null];
    return {texto: texto.filter(Boolean).join(" · "), href: "#dispositivos"};
  }
  if (o.owner === "atajo") return {texto: L("Atajo «", "Shortcut «") + causaTxt + "»", href: s.shortcut?.id && s.shortcut.name === causaTxt ? "#control/atajos/" + s.shortcut.id : "#control/atajos"};
  if (o.owner === "riego") return {texto: L("Riego", "Irrigation"), href: "#riego"};
  if (o.owner === "respaldo") return {texto: L("Respaldo: presostato", "Backup: pressure switch"), href: "#riego"};
  if (causaTxt === "luz:horario") return {texto: L("Horario de la fase", "Phase schedule"), href: "#fases"};
  if (o.owner === "controlador" && ctl) {
    const i = cs.findIndex((c) => c.id === ctl[1]);
    if (i >= 0) return {texto: L("Ambiente «", "Climate «") + nombresControladores(cs)[i] + "»", href: "#control/ambiente/" + ctl[1]};
  }
  if (o.owner === "regla" && regla) return {texto: L("Regla «", "Rule «") + nombreRegla(regla[1], reglas) + "»", href: hashControl("reglas", regla[1])};
  if (o.owner === "base" && o.cause === "ventilación") return {texto: CAUSA_VENTILACION.get(o.cause), ajuste: L("Función Ventilador en Equipos", "Fan role in Devices")};
  if (o.owner === "base" && o.cause === "ventilación omitida: salida CO2 o riego") return {texto: CAUSA_VENTILACION.get(o.cause), href: "#dispositivos"};
  if (o.owner === "base" && o.cause === "fin de ventilación") return {texto: CAUSA_VENTILACION.get(o.cause), href: "#dispositivos"};
  if (o.owner === "base") return regla ? {texto: L("Orden puntual · Regla «", "One-off command · Rule «") + nombreRegla(regla[1], reglas) + "»", href: hashControl("reglas", regla[1])} : {texto: L("Orden puntual", "One-off command"), ajuste: esSalidaDeIluminacion({key: o.key}, null, s.light?.power?.key) || o.dimmable ? L("Ajustes en Luces", "Settings in Lights") : L("Control manual en Equipos", "Manual control in Devices")};
  return {texto: quienManda(o, cs, reglas)};
}
// Relee /state y pinta una fila por salida. Sólo lo hace si la ruta sigue siendo esta (gen) y la cabecera está en pantalla.
// Una respuesta se aplica si es más nueva que la última pintada: la que llega tarde no devuelve «Quién maneja» atrás.
// /state no trae nombres: los ambientes los toman de /controllers y las reglas de /rules (si fallan, quedan el nombre de la variable y el id).
let quienSerial = 0, quienAplicado = 0;
async function pintarQuien(gen) {
  const solicitud = ++quienSerial;
  const [s, config, reglas] = await Promise.all([api("state"), api("controllers").catch(() => null), api("rules").catch(() => null)]);
  const lista = cabeceraControl?.querySelector(".quien-lista");
  if (gen !== generation || !lista || solicitud <= quienAplicado) return;
  quienAplicado = solicitud;
  if (config) s.controllers = conNombres(s.controllers, config.controllers);
  const salidas = s.outputs || [], nombres = nombresSalidas(salidas);
  // Las salidas forzadas a mano son las que es fácil olvidarse: el resumen plegado dice cuántas hay.
  const manuales = salidas.filter((o) => o.owner === "manual").length, cuenta = lista.parentElement.querySelector(".quien-manual");
  if (cuenta) cuenta.textContent = manuales ? " · " + manuales + L(" en manual", " in manual") : "";
  let hayUso = false;
  const previas = new Map([...lista.children].map((fila) => [fila.dataset.salida, fila]));
  const filas = salidas.map((o) => {
    const q = quienDe(o, s, reglas?.rules || []);
    const fila = previas.get(o.key) || h("li", {"data-salida": o.key},
      h("div", {class: "quien-fila"}, h("span", {}, h("span", {"data-nombre-salida": ""}), document.createTextNode(""), h("span", {class: "mute"}))));
    const [cabecera] = fila.children;
    const [nombre, causa, ajuste] = cabecera.firstElementChild.childNodes;
    nombre.textContent = nombres.get(o.key) || o.key;
    causa.textContent = " · " + q.texto;
    ajuste.textContent = q.ajuste ? " · " + q.ajuste : "";
    let enlace = cabecera.querySelector("a");
    if (q.href) {
      if (!enlace) { enlace = h("a", {class: "enlace"}, L("Ver origen", "View source")); cabecera.append(enlace); }
      enlace.setAttribute("href", q.href);
    } else enlace?.remove();
    const uso = o.manual || aireDedicado(s.aire, o.key) ? null : barrasUso24h(o.duty_24h, false);
    if (uso) hayUso = true;
    conservarHijos(fila, uso ? [cabecera, uso] : [cabecera]);
    return fila;
  });
  conservarHijos(lista, filas.length ? filas : [h("li", {class: "mute"}, L("Sin salidas en el estado todavía", "No outputs in the status yet"))]);
  lista.parentElement.querySelector(".quien-uso").hidden = !hayUso;
}
function teclasSub(e, sub) {
  const n = SUBS_ORDEN.length, i = SUBS_ORDEN.indexOf(sub);
  const destino = {ArrowRight: (i + 1) % n, ArrowLeft: (i + n - 1) % n, Home: 0, End: n - 1}[e.key];
  if (destino === undefined) return;
  e.preventDefault();
  irSub(SUBS_ORDEN[destino]);
}
const irSub = (s) => { location.hash = "#control/" + s; };
// Tareas guardadas: el editor vive acá (mismo componente que tenía Estado). Cada visita pide la lista al master;
// #control/tareas/<id> abre el editor de esa tarea.
async function pantallaTareas(gen = generation) {
  for (const k of Object.keys(drafts)) if (k.startsWith("tarea:")) delete drafts[k];
  const [s, tareas, dispositivos] = await Promise.all([api("state"), api("tasks").then((data) => ({data}), (error) => ({error})), api("devices").then((data) => data.devices || [], () => [])]);
  if (gen !== generation) return;
  tasksLoaded = true;
  tasksError = tareas.error || null;
  const listaTareas = tareas.error || !Array.isArray(tareas.data?.tasks) ? [] : tareas.data.tasks;
  if (!tasksError && listaTareas.some((task) => !task || typeof task !== "object" || Array.isArray(task)))
    tasksError = new Error(L("El master no devolvió una lista de tareas.", "The master did not return a task list."));
  tasksSnapshot = tasksError ? [] : listaTareas;
  editarTareaId = tasksSnapshot.some((t) => t.id === idActual) ? idActual : null; tareaEditorAbierto = false;
  const dibujar = async () => { if (gen === generation) renderApp(gen, tareasGuardadasCard(s, tasksSnapshot, tasksError, savingTasks, dibujar, () => recargarTareas(dibujar), dispositivos)); };
  await dibujar();
  if (gen === generation && editarTareaId) $("#app [data-task-replacement]")?.focus();
  if (gen === generation) pendiente = tareaSucia;  // un borrador a medio escribir frena la salida, como en las demás pantallas
}
// #control/<sub>/<id>: resalta el ítem (regla, controlador o atajo) con ese id, si la sub-pestaña lo dibujó.
function resaltarItem(gen, id) {
  if (!id || gen !== generation) return;
  const atributos = ["data-regla", "data-control", "data-shortcut-editor", "data-task-id"];
  const el = [...$("#app").querySelectorAll(atributos.map((a) => "[" + a + "]").join(","))].find((e) => atributos.some((a) => e.getAttribute(a) === id));
  if (!el) return;
  if (el.hasAttribute("data-shortcut-editor")) abrirPlegados(el);
  el.classList.add("resaltado");
  const destino = el.hasAttribute("data-task-id") ? $("#app .tareas-editor:not([hidden])") || el : el;
  destino.scrollIntoView?.({block: "center"});
}
// Ancla de Equipos, Riego o Ajustes: abre el plegado del objeto y, si vino un campo, lo enfoca.
// Compara el atributo en JS: un id con comillas o barra no entra a un selector. No aprieta botones.
function anclaDesdeRuta(ruta) {
  if (ruta === "riego-config/instalacion") return null;
  const partes = ruta.split("/");
  if (!PANTALLAS_ANCLA[partes[0]] || partes.length < 2) return null;
  const objeto = segmentoDe(partes[1]);
  if (objeto === undefined) return {ausente: true};
  if (partes.length < 3) return {objeto, campo: null};
  const campo = segmentoDe(partes[2]);
  return campo === undefined ? {ausente: true} : {objeto, campo};
}
function conDato(sel, attr, valor) {
  return [...document.querySelectorAll("#app " + sel)].find((e) => e.getAttribute(attr) === valor) || null;
}
function buscarTarjeta(name, objeto) {
  if (name === "dispositivos") return conDato("[data-device-id]", "data-device-id", objeto);
  if (name === "ajustes") return conDato("[data-seccion-ajustes]", "data-seccion-ajustes", objeto);
  if (name === "aire") return conDato("[data-aire-seccion]", "data-aire-seccion", objeto);
  if (name === "fases") return conDato("[data-fase-editor]", "data-fase-editor", objeto);
  if (name === "riego" || name === "riego-config") return conDato("[data-zona]", "data-zona", objeto) || conDato(".equipo-riego[data-device-id]", "data-device-id", objeto) || conDato("[data-riego]", "data-riego", objeto);
  return null;
}
function abrirPlegados(el) {
  for (let d = el.closest("details"); d; d = d.parentElement && d.parentElement.closest("details")) d.open = true;
}
function marcarAusente() {
  if ($("#app .destino-ausente")) return;
  $("#app").append(h("p", {class: "mute destino-ausente", role: "status"}, L("Ese destino no está.", "That destination is not there.")));
}
function ubicarAncla(gen, ruta) {
  if (gen !== generation) return;
  const ancla = anclaDesdeRuta(ruta);
  if (!ancla) return;
  if (ancla.ausente) { marcarAusente(); return; }
  const tarjeta = buscarTarjeta(ruta.split("/")[0], ancla.objeto);
  const campo = tarjeta && ancla.campo ? [...tarjeta.querySelectorAll("[data-campo]")].find((e) => e.getAttribute("data-campo") === ancla.campo) : null;
  if (!tarjeta || (ancla.campo && !campo)) { marcarAusente(); return; }
  document.querySelectorAll("#app .resaltado").forEach((e) => e.classList.remove("resaltado"));
  tarjeta.classList.add("resaltado");
  if (campo && /^(INPUT|SELECT|TEXTAREA)$/.test(campo.tagName)) { irAlCampo(campo); return; }
  const interno = tarjeta.querySelector("[data-abrir]");
  const destino = interno || tarjeta;
  abrirPlegados(destino);
  destino.scrollIntoView?.({block: "center"});
  if (destino.tagName === "BUTTON") return;
  if (!/^(INPUT|SELECT|TEXTAREA|A)$/.test(destino.tagName) && !destino.hasAttribute("tabindex")) destino.setAttribute("tabindex", "-1");
  destino.focus?.({preventScroll: true});
}
// ¿Está en `suyo` todo lo de `mio`? El master devuelve campos de más y calla los vacíos.
const contiene = (suyo, mio) => mio && typeof mio === "object"
  ? Object.keys(mio).every((k) => contiene(suyo?.[k], mio[k])) && (!Array.isArray(mio) || (suyo?.length || 0) === mio.length)
  : (mio || null) === (suyo || null);
// El master reemplaza la lista entera: lo que cambié o agregué va como lo dejé, lo que no toqué como está ahora (no como
// estaba al abrir), lo que quité no va y lo que agregó otro queda al final.
function fusionarPorId(base, mia, ahora) {
  const foto = new Map(base.map((x) => [x.id, JSON.stringify(x)])), actual = new Map(ahora.map((x) => [x.id, x]));
  const mios = new Set(mia.map((x) => x.id));
  // Los IDs se proponen solos (regla3, cam2): dos pantallas pueden dar el mismo a cosas distintas. Si es el mismo alta que ya entró, se repite.
  const chocado = mia.find((x) => !foto.has(x.id) && actual.has(x.id) && !contiene(actual.get(x.id), x));
  if (chocado) throw new Error(L("Otra pantalla ya usó el ID «" + chocado.id + "»: recargá antes de guardar.", "Another screen already used the ID “" + chocado.id + "”: reload before saving."));
  return [...mia.flatMap((x) => foto.get(x.id) !== JSON.stringify(x) ? [x] : actual.has(x.id) ? [actual.get(x.id)] : []),
    ...ahora.filter((x) => !mios.has(x.id) && !foto.has(x.id))];
}
// `partes` ({nombre: recolectar}) sigue varias secciones a la vez: pendiente vale si cambió cualquiera y cada aviso(parte) se enciende sólo por la suya.
function vigilar(recolectar, partes = null) {
  const fotoDe = (r) => { try { return JSON.stringify(r()); } catch { return "?"; } };
  // Las partes entran y salen (equipos que aparecen o se quitan): por eso sus claves se leen al momento.
  const claves = () => partes ? Object.keys(partes) : [""], de = (k) => partes ? partes[k] : recolectar;
  const base = Object.fromEntries(claves().map((k) => [k, fotoDe(de(k))]));
  let avisos = [], observadores = [];
  const hayEn = (k) => fotoDe(de(k)) !== base[k];
  const hay = () => claves().some(hayEn);
  pendiente = hay;
  pintarPendiente = () => { const x = hay(); avisos.forEach(({el, parte}) => { el.hidden = !(parte === undefined ? x : hayEn(parte)); }); observadores.forEach((fn) => fn()); };
  return {hay, sucio: hayEn, base: (parte = "") => JSON.parse(base[parte]), observar: (fn) => observadores.push(fn), aviso: (parte) => { const a = h("p", {class: "sin-guardar", role: "status", hidden: true}, L("Cambios sin guardar", "Unsaved changes")); avisos.push({el: a, parte}); return a; }, guardado: (parte, foto = fotoDe(de(parte))) => { base[parte] = foto; pintarPendiente(); },
    // Un equipo que aparece toma como base lo que tiene ahora; uno que se va se olvida, con su aviso.
    poner: (parte, r) => { partes[parte] = r; base[parte] = fotoDe(r); },
    // Un rename conserva el colector/aviso del borrador, pero cambia su identidad confirmada y la foto A enviada.
    reubicar: (anterior, actual, foto) => {
      if (!partes || !partes[anterior]) return;
      if (anterior !== actual) {
        partes[actual] = partes[anterior];
        delete partes[anterior];
        delete base[anterior];
        avisos.forEach((a) => { if (a.parte === anterior) a.parte = actual; });
      }
      base[actual] = foto;
      pintarPendiente();
    },
    soltar: (parte) => { delete partes[parte]; delete base[parte]; avisos = avisos.filter((a) => a.parte !== parte); }};
}
for (const ev of ["input", "change", "click"]) $("#app").addEventListener(ev, () => setTimeout(() => { if (pintarPendiente) pintarPendiente(); }, 0), true);
window.addEventListener("beforeunload", (e) => { if (pendiente && pendiente()) { e.preventDefault(); e.returnValue = ""; } });
// Guardar conserva la foto enviada: un cambio posterior al toque sigue pendiente.
function barraGuardar(vig, guardar, valido = () => true, validador = null, rotulo = L("Guardar cambios", "Save changes"), descartar = null) {
  let enVuelo = false;
  const boton = requiereMaster(h("button", {type: "button", onclick: async () => {
    if (enVuelo || !vig.hay() || !valido()) return;
    enVuelo = true; actualizar();
    try { await guardar(); quitarErrorJunto(barra); } catch (e) { errorJunto(barra, e, aplicadoSinGuardar(e)); }
    finally { enVuelo = false; actualizar(); }
  }}, rotulo));
  if (validador) validador.guard(boton);
  const cancelar = descartar ? h("button", {type: "button", class: "ghost", onclick: () => { if (!enVuelo) descartar(); }}, L("Descartar", "Discard")) : null;
  const barra = h("div", {class: "barra-guardar", hidden: true, role: "group", "aria-label": L("Cambios pendientes", "Pending changes")}, vig.aviso(), boton, cancelar);
  const actualizar = () => {
    barra.hidden = !vig.hay();
    boton._bloqueo = enVuelo;
    boton.disabled = enVuelo || !valido();
    pintarDisponibilidadMaster(boton);
    if (cancelar) cancelar.disabled = enVuelo;
    boton.setAttribute("aria-busy", String(enVuelo));
    boton.textContent = enVuelo ? T.guardando : rotulo;
  };
  vig.observar(actualizar);
  return barra;
}
function confirmarSalida(hash) {
  document.querySelector(".aviso-salida")?.remove();
  const barra = h("div", {class: "aviso-salida", role: "alertdialog", "aria-label": L("Cambios sin guardar", "Unsaved changes")},
    h("b", {}, L("Hay cambios sin guardar en ", "There are unsaved changes in ") + T[rutaActual.startsWith("control/") ? rutaActual.split("/")[1] : rutaActual.split("/")[0]] + "."), h("p", {class: "mute"}, L("Si salís ahora se pierden.", "If you leave now, they are lost.")),
    h("div", {class: "row"}, h("button", {class: "ghost", onclick: () => barra.remove()}, L("Seguir editando", "Keep editing")),
      h("button", {class: "danger", onclick: () => { barra.remove(); pendiente = null; location.hash = hash; }}, L("Descartar y salir", "Discard and leave"))));
  document.body.append(barra);
  barra.querySelector("button").focus();
}
// Estado, Control y Gráficos ya viven en la barra principal.
const GRUPOS_MENU = [
  [L("Operar", "Operate"), ["riego", "camara"]],
  [L("Cultivo", "Crop"), ["fases", "luces", "aire"]],
  [L("Equipos", "Devices"), ["dispositivos"]],
  [L("Sistema", "System"), ["ajustes"]]];
const ICONOS_MENU = {camara: "camara", riego: "gota", luces: "lampara", aire: "termometro", dispositivos: "equipo", fases: "brote", ajustes: "ajustes"};
function pintarMenu(name) {
  const activa = name === "riego-config" ? "riego" : name;
  $("#nav").replaceChildren(...GRUPOS_MENU.flatMap(([titulo, claves]) => [h("div", {class: "nav-grupo"}, titulo),
    ...claves.filter((k) => k !== "camara" || camarasDisponibles).map((k) => h("a", {href: "#" + k, class: activa === k ? "on" : "", "aria-current": activa === k ? "page" : null,
      onclick: () => menu(false)}, icono(ICONOS_MENU[k]), T[k]))]));
}
// Topes del master (GET /cp/api/limits), cargados al arrancar: la web no tiene copias. Sin ellos, los campos dicen SIN_LIMITES.
let LIM = null;
const SIN_LIMITES = L("límites no disponibles", "limits not available");
const topeVistas = () => LIM ? LIM.vistas_max : Infinity;
const topeSenales = () => LIM ? LIM.senales_max : Infinity;
const entreLim = (min, max, unidad) => min == null || max == null ? () => SIN_LIMITES : RULE.entre(min, max, unidad);
let hashActual = "", atenderConsulta = null, cargaFallida = null;
const consultaHash = (hash) => hash.includes("?") ? hash.slice(hash.indexOf("?")) : "";
function normalizarHash(hash) {
  if (location.hash !== hash) history.replaceState(null, "", location.pathname + location.search + hash);
}
function recuperarTrasEstado() {
  reintentarLimites();
  if (cargaFallida === generation && sondeoPuedeRepintar(generation)) go();
}

function go() {
  const gen = ++generation;
  cargaFallida = null; vistaMontada = null; atenderConsulta = null;
  const ruta = rutaDe(location.hash), partes = ruta.split("/"), name = partes[0];
  const sub = name === "control" ? partes[1] : undefined;
  const idCrudo = name === "control" ? partes[2] : undefined;
  const id = idCrudo === undefined ? undefined : (segmentoDe(idCrudo) ?? idCrudo);
  // Una ruta vieja o #control sin sub-pestaña se reescribe (replaceState no dispara hashchange) y se conserva el ?query.
  hashActual = "#" + ruta + consultaHash(location.hash);
  normalizarHash(hashActual);
  const teniaFoco = !!document.activeElement?.closest?.('[role="tablist"]');
  const screen = name === "control" ? SUB_PANTALLA[sub] : SCREENS[name];
  pantallaActual = name; rutaActual = ruta; idActual = id; pendiente = null; pintarPendiente = null;
  // Una salida recién guardada se ve en la primera entrada a Estado; al salir de Estado se olvida. Reintentar dentro de Estado conserva la visita.
  if (name !== "estado") salidasVisita = null; else if (salidasRecien) { salidasVisita = salidasRecien; salidasRecien = null; }
  if (name === "control") guardarSub(sub);
  document.querySelector(".aviso-salida")?.remove();
  menu(false);
  $("#seccion").textContent = T[name];
  $("#app").dataset.pantalla = name;
  pintarReloj();
  pintarAtajos(name);
  // El nombre de la sala va en la cabecera de todas las pantallas, no sólo en Estado.
  if (!$("#titulo").textContent) api("state").then((s) => { $("#titulo").textContent = s.room; pintarFrescura(); }).catch(() => {});
  pintarMenu(name);
  clearInterval(timer);
  timer = null;
  clearInterval(timerQuien);
  timerQuien = null;
  graficosApp?.salir();
  cabeceraControl = name === "control" ? armarCabecera(sub) : null;
  $("#app").replaceChildren(...[cabeceraControl, h("p", {class: "mute cargando", role: "status"}, L("Cargando ", "Loading ") + T[name] + "…")].filter(Boolean));
  if (cabeceraControl && teniaFoco) cabeceraControl.querySelector('[aria-selected="true"]').focus();
  if (cabeceraControl) { $("#app").setAttribute("role", "tabpanel"); $("#app").setAttribute("aria-labelledby", "ctl-tab-" + sub); }
  else { $("#app").removeAttribute("role"); $("#app").removeAttribute("aria-labelledby"); }
  // Una falla que no se arregla sola se queda en pantalla con su salida: Reintentar.
  screen(gen).then(async () => {
    if (gen !== generation) return;
    resaltarItem(gen, id); ubicarAncla(gen, ruta);
  }).catch((e) => {
    if (gen !== generation) return;
    cargaFallida = gen;
    renderApp(gen, h("div", {class: "notice error", role: "alert"}, h("h2", {}, T.noResponde), h("p", {class: "mute"}, e.message),
      h("button", {onclick: () => go()}, L("Reintentar", "Retry"))));
  }).finally(() => {
    // La subpantalla de Control ya pidió el catálogo que nombra las salidas de la cabecera.
    if (gen !== generation || !cabeceraControl?.querySelector(".quien-lista")) return;
    const quien = () => pintarQuien(gen).catch(() => {});
    quien();
    timerQuien = setInterval(quien, 5000);
  });
}
window.addEventListener("hashchange", () => {
  if ($("#interfaz").hidden) return;
  const destino = rutaDe(location.hash), consulta = consultaHash(location.hash);
  const hash = "#" + destino + consulta;
  const params = new URLSearchParams(consulta), anteriores = new URLSearchParams(consultaHash(hashActual));
  const cambia = (...claves) => claves.some((k) => params.get(k) !== anteriores.get(k));
  const mismaVista = destino === rutaActual && vistaMontada?.isConnected && cargaFallida === null;
  const requiereCarga = (destino === "graficos" && cambia("salida", "senal")) ||
    (destino.startsWith("riego-config") && cambia("campo", "parte")) ||
    (destino.startsWith("dispositivos") && cambia("alta"));
  const operacionEquipos = atenderConsulta && ["reasignar", "configurar-salidas", "salida", "rol"].some((k) => params.has(k));
  if (mismaVista && !requiereCarga && (!operacionEquipos || !pendiente?.())) {
    hashActual = hash;
    normalizarHash(hash);
    if (operacionEquipos) atenderConsulta(params);
    return;
  }
  if (pendiente?.()) { normalizarHash(hashActual); confirmarSalida(hash); return; }
  go();
});

// Cuenta regresiva legible: 1 h 05 min, 12 min, 1 min 40 s, 45 s.
function dur(s) {
  s = Math.max(0, Math.ceil(s));
  if (s >= 3600) return Math.floor(s / 3600) + "\u00a0h " + String(Math.floor(s % 3600 / 60)).padStart(2, "0") + "\u00a0min";
  if (s >= 600) return Math.ceil(s / 60) + "\u00a0min";
  if (s >= 60) return Math.floor(s / 60) + "\u00a0min " + String(s % 60).padStart(2, "0") + "\u00a0s";
  return s + "\u00a0s";
}
const POR_VENCER_S = 120;  // desde acá un manual pide atención: es un umbral de la pantalla, no de control
// Un texto con cuenta regresiva (data-hasta es el instante en que llega a cero); el reloj de la página lo refresca cada segundo.
function cuenta(segundos, antes, despues = "") {
  const e = h("span", {class: "cuenta", "data-hasta": String(Date.now() + segundos * 1000), "data-antes": antes, "data-despues": despues});
  e.textContent = antes + dur(segundos) + despues;
  return e;
}
function pintarCuentas() {
  document.querySelectorAll(".cuenta[data-hasta]").forEach((e) => {
    if (e.closest("details.equipo")?._enEdicion?.()) return;
    const resto = (Number(e.dataset.hasta) - Date.now()) / 1000;
    e.textContent = resto <= 0 ? L("Venciendo…", "Expiring…") : e.dataset.antes + dur(resto) + e.dataset.despues;
    const fila = e.closest("[data-vence]");
    if (fila) fila.classList.toggle("por-vencer", resto <= POR_VENCER_S);
  });
  document.querySelectorAll(".cuenta-atajo[data-hasta]").forEach((e) => {
    if (e.closest("details.equipo")?._enEdicion?.()) return;
    e.textContent = tiempoAtajo((Number(e.dataset.hasta) - Date.now()) / 1000);
  });
}
const aviso = (clase, contenido) => h("div", {class: "notice " + clase}, icono("alerta", "small"), h("div", {}, contenido));
let medicionesAbiertas = false, salidasNormalesAbiertas = false;
// Parámetros de presentación: no alteran los objetivos ni las decisiones del master.
// CO₂: fuera de este rango la lectura es roja; dentro es verde sin objetivo o decide la banda del objetivo.
const CO2_LECTURA_MIN = 400;
const CO2_LECTURA_MAX = 1500;
// X provisorio: una investigación con datos va a fijar su valor definitivo.
const MULTIPLICADOR_AVISO_ESTADO = 3;
// Diagnóstico "Calibracion CO2" de cualquier equipo distinto de "ok": un triángulo en la métrica; si son varios, el title nombra cada equipo.
const TEXTO_CALIBRACION_CO2 = {"sin calibrar": L("Sensor de CO₂ sin calibrar: Avanzado del equipo → Calibrar CO2", "CO₂ sensor not calibrated: the device's Advanced → Calibrar CO2"), "no tomo": L("La última calibración no tomó: la lectura no fue a ~400 ppm", "The last calibration did not take: the reading did not go to ~400 ppm")};
// Un ⚠ en una tarjeta de métrica: tocarlo abre (o cierra) el motivo en el pie de esa tarjeta, con un botón opcional.
function alertaTocable(texto, clase, accion = null) {
  const b = h("button", {type: "button", class: "co2-cal " + clase, "data-motivo": clase, title: texto, "aria-label": texto, "aria-expanded": "false"}, icono("alerta", "small"));
  b.addEventListener("click", (e) => {
    e.preventDefault();
    const tarjeta = b.closest(".metric"), pie = tarjeta?.querySelector(".pie-metrica");
    if (!pie) return;
    const abierto = pie.querySelector(":scope > .motivo-alerta");
    abierto?.remove();
    if (abierto && abierto._de === b) { b.setAttribute("aria-expanded", "false"); return; }
    tarjeta.querySelectorAll(".co2-cal").forEach((x) => x.setAttribute("aria-expanded", "false"));
    const ir = accion ? h("button", {type: "button", class: "ghost"}, accion.texto) : null;
    ir?.addEventListener("click", () => { location.hash = accion.destino; });
    const motivo = h("div", {class: "motivo-alerta", "data-motivo-alerta": ""}, h("p", {}, texto), ir);
    motivo._de = b;
    pie.prepend(motivo);
    b.setAttribute("aria-expanded", "true");
  });
  return b;
}

// Ciclo de 24 h: la luz en color sol, la noche oscura y un marcador "ahora". Sin horario (luces por sensor) no hay ciclo que dibujar.
// Una punta a menos de 8 % de un borde no se centra: se saldría de la tarjeta.
const bordePunta = (pct) => pct < 8 ? " borde-izq" : pct > 92 ? " borde-der" : "";


const tiempoAtajo = (segundos) => {
  const s = Math.max(0, Math.ceil(segundos));
  return String(Math.floor(s / 60)).padStart(2, "0") + ":" + String(s % 60).padStart(2, "0");
};
