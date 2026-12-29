function guardarPortada(room, portada) {
  const pref = leerPreferencias(room);
  pref.portada = normalizarPortada(portada);
  return escribirPreferencias(room, pref);
}
const temaVigente = () => document.documentElement.dataset.theme || (matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light");
function elegirTema(tema) {
  try { localStorage.setItem("cp-tema", tema); } catch { /* sin almacenamiento: vale hasta recargar */ }
  aplicarTema(tema);
}
// Copiar al portapapeles: en http (la web del master en la red de casa) no hay navigator.clipboard; ahí, execCommand.
async function copiarTexto(texto) {
  try { if (navigator.clipboard && window.isSecureContext) { await navigator.clipboard.writeText(texto); return true; } } catch { /* sigue abajo */ }
  const ta = h("textarea", {style: "position:fixed;opacity:0;left:0;top:0", readonly: true});
  ta.value = texto;
  document.body.append(ta);
  ta.select();
  let ok = false;
  try { ok = document.execCommand("copy"); } catch { ok = false; }
  ta.remove();
  return ok;
}
let TG_MS = 1000;  // cada cuánto se consulta si Telegram contestó (los tests lo acortan)
// Espera a que Telegram conteste la prueba que se mandó en t0 y dice cómo salió (null si se cambió de pantalla).
async function tgResultado(gen, t0) {
  // La espera la pone el master (telegram_espera_s); la web suma sólo un margen de red. Sin límites no sabe cuánto esperar.
  if (!LIM) return "Telegram: " + SIN_LIMITES + L(", sin confirmar si contestó.", ", it is unknown whether it answered.");
  const esperaMs = (LIM.telegram_espera_s + 2) * 1000;
  let t;
  do { await new Promise((r) => setTimeout(r, TG_MS)); if (gen !== generation) return null; t = await api("telegram"); } while (t.pending && Date.now() - t0 < esperaMs);
  return t.pending || !t.test ? L("Telegram no contestó todavía.", "Telegram has not answered yet.") : t.test.ok ? L("Prueba: llegó.", "Test: it arrived.") : L("Prueba: no salió (", "Test: it did not go out (") + [t.test.status > 0 ? t.test.status : "", t.test.detail].filter(Boolean).join(" ") + ").";
}
const tgTexto = (t) => !t.configured ? L("Sin configurar: pegar el token del bot y tocar «Buscar el chat».", "Not set up: paste the bot token and tap «Find the chat».")
  : (!t.last ? L("Todavía no se envió ningún aviso. Se puede probar con el botón.", "No alert has been sent yet. Try it with the button.")
  : t.last.ok ? L("Último aviso: llegó, ", "Last alert: it arrived ") + hace(segs(t.last.age_s))
  : L("Último aviso: no salió (", "Last alert: it did not go out (") + [t.last.status > 0 ? t.last.status : "", t.last.detail].filter(Boolean).join(" ") + "), " + hace(segs(t.last.age_s)))
    + (t.sin_enviar > 0 ? ". " + (t.sin_enviar === 1 ? L("1 aviso sin enviar", "1 alert not sent") : t.sin_enviar + L(" avisos sin enviar", " alerts not sent")) + L(" desde el arranque", " since startup") : "");
const textoResumenAvisos = (t) => t.configured ? L("Telegram activo", "Telegram on") : L("Sin Telegram", "No Telegram");
// Buscar el chat de Telegram: qué dice cada error y qué hacer. El token mal escrito, sin mensajes y el webhook, aparte.
const TG_ERROR = {
  token_vacio: L("Falta el token del bot. Copiarlo de @BotFather y tocar «Buscar el chat».", "The bot token is missing. Paste it from @BotFather and tap «Find the chat»."),
  token: L("Telegram no reconoce ese token. Copiarlo de nuevo de @BotFather, entero, y tocar «Buscar el chat».", "Telegram does not recognize that token. Copy it again from @BotFather, whole, and tap «Find the chat»."),
  sin_mensajes: L("Todavía nadie le escribió al bot. Abrirlo en Telegram, enviarle cualquier mensaje (por ejemplo /start) y tocar «Buscar de nuevo».", "Nobody has written to the bot yet. Open it in Telegram, send it anything (for example /start) and tap «Search again»."),
  webhook: L("Este bot tiene un webhook, y con eso Canopilot no ve sus mensajes. Si ninguna otra app usa este bot, quitarlo: la que lo use deja de recibir mensajes.", "This bot has a webhook, and with it Canopilot cannot see its messages. If no other app uses this bot, remove it: the one using it stops receiving messages."),
  sin_conexion: L("El master no llegó a Telegram. Revisar que tenga internet y tocar «Buscar de nuevo».", "The master did not reach Telegram. Check that it has internet and tap «Search again»."),
  telegram: L("Telegram no aceptó la búsqueda. Revisar el token y tocar «Buscar de nuevo».", "Telegram did not accept the search. Check the token and tap «Search again»."),
};
const TIPO_CHAT = {private: L("chat privado", "private chat"), group: L("grupo", "group"), supergroup: L("grupo", "group"), channel: L("canal", "channel")};
// Diagnóstico para pedir ayuda: sólo lo de esta lista, aunque el master mande más. Nada de claves, tokens, chats ni datos
// de la red (IP, host, puerto, usuario, nombre del equipo en la red, WiFi): del equipo, su nombre, tipo, estado,
// conexión, señal y firmware. Queda aparte del respaldo, que sí lleva credenciales.
function textoDiagnostico(st, dev, al) {
  const ahora = new Date(), dos = (n) => String(n).padStart(2, "0");
  const fecha = `${ahora.getFullYear()}-${dos(ahora.getMonth() + 1)}-${dos(ahora.getDate())} ${dos(ahora.getHours())}:${dos(ahora.getMinutes())}`;
  const sg = st.storage || {};
  const historial = sg.kind === "disk" ? L("en el disco del master", "on the master's disk") : sg.kind === "sd" ? L("en la SD", "on the SD card") : L("sin historial", "no history");
  const lineas = [L("Canopilot · diagnóstico · ", "Canopilot · diagnostics · ") + fecha,
    L("Versión: ", "Version: ") + (st.version || "dev") + L(" · master: ", " · master: ") + ({esp32: "ESP32-S3", windows: L("PC con Windows", "Windows PC"), linux: "Linux"}[st.platform] || (st.wifi === true ? "ESP32-S3" : L("PC con Windows", "Windows PC"))) +
      " · " + L("historial ", "history ") + historial + (sg.ok === false ? L(" (con falla)", " (failing)") : "")];
  if (st.mqtt && st.mqtt.supported) lineas.push(L("Zigbee2MQTT: ", "Zigbee2MQTT: ") + (st.mqtt.connected ? L("conectado", "connected") : L("sin conexión", "not connected")));
  const equipos = Array.isArray(dev && dev.devices) ? dev.devices : [];
  lineas.push("", L("Equipos", "Devices") + ` (${equipos.length}):`);
  equipos.forEach((d, i) => {
    const fw = d.firmware && typeof d.firmware === "object" ? d.firmware : null;
    lineas.push("- " + [d.status === "confirmed" && d.name ? d.name : L("equipo ", "device ") + (i + 1), d.driver, fw && fw.project,
      d.status === "confirmed" ? L("dado de alta", "added") : L("nuevo", "new"),
      d.silent || d.alive === false ? L("sin señal", "no signal") : L("con señal", "with signal"),
      Number.isFinite(d.last_seen_age_s) ? L("visto hace ", "seen ") + segs(d.last_seen_age_s) + L("", " ago") : L("nunca visto", "never seen"),
      Number.isFinite(d.rssi_dbm) ? d.rssi_dbm + " dBm" : null, fw && fw.version ? "fw " + fw.version : null].filter(Boolean).join(" · "));
  });
  const sensores = Array.isArray(st.sensors) ? st.sensors : [];
  lineas.push("", L("Sensores", "Sensors") + ` (${sensores.length}):`);
  for (const x of sensores) lineas.push("- " + x.key + ": " + (x.value === null || x.value === undefined ? L("sin lectura", "no reading") : L("con lectura", "reading")) +
    (Number.isFinite(x.age_s) ? L(", hace ", ", ") + segs(x.age_s) + L("", " ago") : ""));
  const avisos = Array.isArray(al && al.active) ? al.active : [];
  lineas.push("", L("Avisos activos", "Active alerts") + ` (${avisos.length}):`);
  for (const a of avisos) lineas.push("- " + avisoEnIdioma(a.text) + (Number.isFinite(a.age_s) ? L(" (hace ", " (") + segs(a.age_s) + L(")", " ago)") : ""));
  return lineas.join("\n") + "\n";
}
// Lo que trae un respaldo, antes de cargarlo: equipos, ambientes, fases y reglas. null si no es un respaldo de Canopilot.
function resumenRespaldo(obj) {
  if (!obj || obj.format !== "canopilot-config" || !obj.config || typeof obj.config !== "object") return null;
  const c = obj.config, lista = (x, k) => Array.isArray(x && x[k]) ? x[k] : [];
  const equipos = lista(c.devices, "devices"), ambientes = lista(c.controllers, "controllers"), fases = lista(c.phases, "phases"), reglas = lista(c.rules, "rules");
  const nombres = (xs, k) => xs.map((x) => x && (x[k] || x.id || x.name)).filter(Boolean).slice(0, 8).join(", ") + (xs.length > 8 ? "…" : "");
  return [
    [L("Equipos", "Devices"), equipos.length, nombres(equipos, "name")],
    [L("Ambientes", "Climates"), ambientes.length, nombres(ambientes, "id")],
    [L("Fases", "Phases"), fases.length, nombres(fases, "name") + (c.phases && c.phases.active ? L(" · activa: ", " · active: ") + c.phases.active : "")],
    [L("Reglas", "Rules"), reglas.length, ""],
    [L("Sala", "Room"), null, c.room && c.room.id ? c.room.id : ""],
  ];
}
// Campo de clave con "Ver" al lado: alterna password/text sin tocar el valor. El botón va después del input, porque campo() lo busca como hermano.
function campoClave(label, input) {
  const ver = h("button", {type: "button", class: "enlace", "aria-pressed": "false", onclick: () => {
    const mostrar = input.type === "password";
    input.type = mostrar ? "text" : "password";
    ver.setAttribute("aria-pressed", String(mostrar));
    ver.textContent = mostrar ? L("Ocultar", "Hide") : L("Ver", "Show");
  }}, L("Ver", "Show"));
  const grupo = field(label, input);
  input.after(ver);
  grupo.classList.add("con-ver");
  return grupo;
}
function editorPortada(room) {
  const guardado = leerPreferencias(room).portada;
  let orden = [...guardado.orden], visibles = new Set(guardado.visibles);
  const filas = h("ol", {class: "portada-editor-list", "aria-label": L("Orden de tarjetas de Estado", "Order of the Status cards")});
  const estado = h("p", {class: "mute", role: "status", "data-portada-status": ""});
  const dibujar = (foco = null) => {
    filas.replaceChildren(...orden.map((id, i) => {
      const nombre = TARJETAS_PORTADA.find(([clave]) => clave === id)[1];
      const visible = h("input", {type: "checkbox", checked: visibles.has(id), "data-portada-visible": id,
        onchange: (e) => { if (e.currentTarget.checked) visibles.add(id); else visibles.delete(id); }});
      const subir = h("button", {type: "button", class: "ghost", disabled: i === 0, "aria-label": L("Subir ", "Move up ") + nombre, "data-portada-up": id,
        onclick: () => mover(id, -1)}, "↑");
      const bajar = h("button", {type: "button", class: "ghost", disabled: i === orden.length - 1, "aria-label": L("Bajar ", "Move down ") + nombre, "data-portada-down": id,
        onclick: () => mover(id, 1)}, "↓");
      return h("li", {class: "portada-editor-item"}, h("label", {class: "chk"}, visible, nombre), h("div", {class: "portada-mover"}, subir, bajar));
    }));
    if (foco) filas.querySelector(`button[data-portada-${foco.dir}="${foco.id}"]`)?.focus({preventScroll: true});
  };
  const mover = (id, delta) => {
    const i = orden.indexOf(id), destino = i + delta;
    if (i < 0 || destino < 0 || destino >= orden.length) return;
    [orden[i], orden[destino]] = [orden[destino], orden[i]];
    dibujar({id, dir: delta < 0 ? "up" : "down"});
  };
  dibujar();
  return h("section", {class: "portada-editor", "data-portada-editor": ""},
    h("h3", {class: "subtitulo"}, L("Portada", "Home layout")),
    h("p", {class: "mute"}, L("Elegir y ordenar las tarjetas de Estado. Se guardan en el master para todos los dispositivos.", "Pick and order the Status cards. They are saved in the master for all devices.")),
    filas,
    h("div", {class: "row"}, h("button", {type: "button", "data-portada-save": "", onclick: () => {
      estado.textContent = guardarPortada(room, {visibles: [...visibles], orden})
        ? L("Portada elegida; guardando en el master…", "Home layout chosen; saving in the master…") : L("Este navegador no pudo guardar la copia local de la portada.", "This browser could not save the local copy of the home layout.");
    }}, L("Guardar portada", "Save home layout"))), estado);
}
// Sistema / Claro / Oscuro y el color de acento: se aplican al tocar y quedan en este dispositivo.
// Cada idioma con su nombre en ese idioma.
const IDIOMAS = {es: "Español", en: "English"};
const NOMBRES_ACENTO = {verde: L("Verde", "Green"), azul: L("Azul", "Blue"), violeta: L("Violeta", "Violet"), naranja: L("Naranja", "Orange"),
  rojo: L("Rojo", "Red"), grafito: L("Grafito", "Graphite"), amarillo: L("Amarillo", "Yellow")};
const nombreAcento = (clave) => NOMBRES_ACENTO[clave] || inicial(clave);
function apariencia(room, resumen) {
  const botones = Object.entries(TEMAS).map(([clave, nombre]) => h("button", {type: "button", "data-tema": clave, onclick: () => { elegirTema(clave); marcar(); }}, nombre));
  const acentoGuardado = () => { try { return localStorage.getItem("cp-acento") || "verde"; } catch { return "verde"; } };
  const elegirAcento = (v) => { try { localStorage.setItem("cp-acento", v); } catch { /* vale hasta recargar */ } aplicarAcento(); marcar(); };
  const muestras = Object.keys(ACENTOS).map((clave) => h("button", {type: "button", "data-acento": clave, onclick: () => elegirAcento(clave)}, h("i", {class: "muestra-acento"}), nombreAcento(clave)));
  // Idioma de esta web, como el tema: queda en este dispositivo (cp-web:idioma, la misma preferencia del sitio y de las
  // guías de los nodos) y recarga, porque los textos se arman una vez.
  const botonesIdioma = Object.entries(IDIOMAS).map(([clave, nombre]) => h("button", {type: "button", lang: clave, "data-idioma": clave,
    "aria-pressed": String(clave === IDIOMA), ...(clave === IDIOMA ? {} : {class: "ghost"}), onclick: () => {
      if (clave === IDIOMA) return;
      try { localStorage.setItem("cp-web:idioma", JSON.stringify(clave)); } catch { toast(L("Este navegador no guarda la elección.", "This browser does not keep the choice.")); return; }
      location.reload();
    }}, nombre));
  const libre = h("input", {type: "color", class: "color-libre", "aria-label": L("Otro color", "Other color"), onchange: () => elegirAcento(libre.value)});
  const otro = h("label", {class: "otro-color"}, libre, L("Otro", "Other"));
  const marcar = () => {
    botones.forEach((b) => { const on = b.dataset.tema === temaGuardado(); b.setAttribute("aria-pressed", String(on)); b.classList.toggle("ghost", !on); });
    const actual = acentoGuardado(), oscuro = temaVigente() === "dark";
    muestras.forEach((b) => { const on = b.dataset.acento === actual; b.setAttribute("aria-pressed", String(on)); b.classList.toggle("ghost", !on);
      b.firstChild.style.background = ACENTOS[b.dataset.acento][oscuro ? 1 : 0]; });
    libre.value = ACENTOS[actual] ? ACENTOS[actual][oscuro ? 1 : 0] : actual;
    otro.classList.toggle("elegido", !ACENTOS[actual]);
    resumen.textContent = TEMAS[temaGuardado()] + " · " + (ACENTOS[actual] ? nombreAcento(actual) : L("Otro", "Other")) + " · " + (IDIOMAS[IDIOMA] || IDIOMA);
  };
  marcar();
  return h("div", {class: "card"}, h("h2", {}, L("Apariencia", "Appearance")), h("p", {class: "mute"}, L("Oscuro es el de fábrica; Sistema sigue al dispositivo. La elección queda guardada en este dispositivo.", "Dark is the factory default; System follows the device. The choice is saved on this device.")),
    h("div", {class: "row rangos seg", role: "group", "aria-label": L("Tema", "Theme")}, botones),
    h("h3", {}, L("Idioma", "Language")), h("div", {class: "row rangos seg", role: "group", "aria-label": L("Idioma", "Language")}, botonesIdioma),
    h("h3", {}, L("Color", "Color")), h("div", {class: "row rangos acentos", role: "group", "aria-label": L("Color de acento", "Accent color")}, muestras, otro),
    h("p", {class: "mute"}, L("Un color libre se ajusta solo para que se lea en los dos temas.", "A free color adjusts itself so it reads well in both themes.")),
    editorPortada(room));
}
// «Cambiarla» del aviso de fábrica (comun-base.js, fuera de este archivo) abre Acceso y pone el foco en la clave nueva.
// Si Ajustes todavía no está en pantalla, el foco queda pendiente y lo toma el render.
let claveNuevaPendiente = false;
function enfocarClaveNueva() {
  const seccion = document.querySelector('[data-seccion-ajustes="acceso"]');
  const campo = document.querySelector('#app [data-campo="web_password"]');
  if (!seccion || !campo) return false;
  seccion.open = true;
  campo.focus();
  return true;
}
document.addEventListener("click", (e) => {
  if (!(e.target.closest && e.target.closest("#clave-fabrica a"))) return;
  claveNuevaPendiente = true;
  setTimeout(() => { if (enfocarClaveNueva()) claveNuevaPendiente = false; }, 0);
});
function seccionAjustes(card, resumen, clave) {
  const titulo = card.querySelector(":scope > h2");
  titulo.remove();
  return h("details", {class: "card ajustes-seccion", "data-seccion-ajustes": clave},
    h("summary", {class: "con-flecha"}, h("span", {class: "sum-texto"}, titulo), resumen ? h("span", {class: "fila-valor"}, resumen) : null, flechaMarca()), ...card.childNodes);
}
// El master pone su nombre en Content-Disposition y eso gana sobre el atributo download: el nombre con la fecha
// lo arma el cliente, con la descarga hecha por fetch y un enlace temporal.
async function descargarRespaldoAjustes(ancla, errorJunto) {
  try {
    const r = await fetch("/cp/api/backup");
    if (!r.ok) throw new Error(L("El master no devolvió el respaldo.", "The master did not return the backup."));
    const f = new Date(), dos = (n) => String(n).padStart(2, "0");
    const nombre = "canopilot-config-" + f.getFullYear() + "-" + dos(f.getMonth() + 1) + "-" + dos(f.getDate()) + "-" + dos(f.getHours()) + dos(f.getMinutes()) + ".json";
    const url = URL.createObjectURL(await r.blob());
    const enlace = h("a", {href: url, download: nombre});
    document.body.append(enlace); enlace.click(); enlace.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  } catch (e) { errorJunto(ancla, e); }
}
// restaurar, mudar un equipo («Corregir dirección») o reemplazarlo guardan enseguida; el contacto, el inventario
// y las salidas se confirman después. El master deja la revisión pendiente (GET views «revision») para todos los navegadores
// hasta «Listo»: lo guardado, los equipos sin contacto, las diferencias de inventario, lo que se puede recuperar de un equipo
// quitado, las salidas sin informe y las reglas y tareas en revisión, cada uno con su enlace. Se relee al abrir Ajustes y
// cada REVISION_REFRESCO_MS mientras espera algo (un equipo, un inventario, una salida o una lectura que falló). Cada línea
// sale de su propia lectura: si una falla, sólo esa línea lo dice.
let REVISION_REFRESCO_MS = 5000;
function revisionPendiente(gen = generation) {
  // Sin la marca hasta saber que hay revisión: un hueco vacío no la anuncia.
  const card = h("div", {class: "card", hidden: true});
  const leer = (ruta) => api(ruta).then((data) => ({data}), (error) => ({error}));
  const fallo = (que, e) => que + L(": no se pudo leer (", ": could not be read (") + e.message + ")";
  const linea = (clave, pendiente, texto, href, ir) => pendiente
    ? h("p", {class: "nota warn", [clave]: ""}, texto, " ", h("a", {class: "btn ghost chico", href}, ir)) : h("p", {class: "mute", [clave]: ""}, texto);
  const listo = h("button", {type: "button", class: "ghost", "data-revision-listo": "", onclick: async () => {
    listo.disabled = true;
    try { await api("views", {revision: null}); card.remove(); }
    catch (e) { listo.disabled = false; toast(e.message); }
  }}, L("Listo", "Done"));
  // Devuelve si hay que volver a mirar.
  const pintar = async () => {
    const vistas = await leer("views");
    if (gen !== generation || !card.isConnected) return false;
    if (vistas.error) {
      card.replaceChildren(h("p", {class: "nota warn"}, fallo(L("La revisión pendiente", "The pending review"), vistas.error)));
      card.hidden = false;
      return true;
    }
    const revision = vistas.data.revision;
    if (!revision?.kind) { card.remove(); return false; }
    const [dv, st, rg, tr] = await Promise.all(["devices", "state", "rules", "tasks"].map(leer));
    if (gen !== generation || !card.isConnected) return false;
    // Repintar con el foco adentro lo perdería: se reintenta en la próxima vuelta.
    if (card.contains(document.activeElement)) return true;
    const devices = dv.data?.devices || [], equipo = devices.find((d) => d.id === revision.device);
    const nombre = equipo ? nombreEquipo(equipo) : revision.device || "";
    // Mudar o reemplazar revisa ese equipo; restaurar, todos.
    const alcance = revision.kind === "restore" ? devices : devices.filter((d) => d.id === revision.device);
    const claves = new Set(alcance.flatMap((d) => (d.links || []).map((l) => l.key)));
    const mudos = alcance.filter((d) => d.status === "confirmed" && (d.silent === true || typeof d.last_seen_age_s !== "number"));
    const leyendo = alcance.filter((d) => d.status === "confirmed" && d.inventory && d.inventory.known !== true);
    // Diferencia: un enlace que el equipo ya no muestra o una salida que antes no tenía (new_outputs, contra el inventario anterior).
    const difieren = alcance.filter((d) => d.status === "confirmed" && d.inventory?.known === true && ((d.inventory.missing || []).length || (d.inventory.new_outputs || []).length));
    const propuestas = devices.filter((d) => d.status === "new" && ((d.restore_outputs || []).length || (d.replace_references || []).length));
    const salidas = st.data?.outputs || [], nombres = nombresSalidas(salidas, devices);
    const sinInforme = salidas.filter((o) => (revision.kind === "restore" || claves.has(o.key)) && typeof o.reported?.on !== "boolean" && typeof o.observed !== "boolean");
    const reglas = (rg.data?.rules || []).filter((r) => r.review === true).length, tareas = (tr.data?.tasks || []).filter((t) => t.review === true).length;
    const titulo = revision.kind === "move" ? L("Revisión tras cambiar la dirección", "Review after changing the address")
      : revision.kind === "replace" ? L("Revisión tras reemplazar un equipo", "Review after replacing a device") : L("Revisión tras restaurar", "Review after restoring");
    const guardado = revision.kind === "move" ? nombre + L(" en ", " at ") + (equipo ? equipo.host + ":" + equipo.port : "?")
      : revision.kind === "replace" ? nombre + L(" en lugar del equipo quitado", " in place of the removed device") : L("respaldo restaurado", "backup restored");
    const diferencia = (d) => nombreEquipo(d) + ": " + [(d.inventory.missing || []).length ? L("falta ", "missing ") + d.inventory.missing.join(", ") : "",
      (d.inventory.new_outputs || []).length ? L("salida nueva ", "new output ") + d.inventory.new_outputs.join(", ") : ""].filter(Boolean).join(L("; ", "; "));
    // Equipos, inventario y propuestas salen de la misma lectura (GET devices): si falla, lo dice la línea de equipos.
    const deEquipos = dv.error ? [linea("data-revision-equipos", true, fallo(L("Equipos", "Devices"), dv.error), "#dispositivos", L("Ir a Equipos", "Go to Devices"))] : [
      linea("data-revision-equipos", mudos.length, mudos.length ? L("Sin contacto todavía: ", "No contact yet: ") + mudos.map(nombreEquipo).join(", ")
        : L("Todos los equipos contestaron", "Every device answered"), "#dispositivos", L("Ir a Equipos", "Go to Devices")),
      ...difieren.map((d) => linea("data-revision-inventario", true, L("Inventario distinto, ", "Inventory differs, ") + diferencia(d), "#dispositivos/" + encodeURIComponent(d.id), L("Revisar bornes", "Check terminals"))),
      ...(leyendo.length ? [h("p", {class: "mute", "data-revision-inventario": ""}, L("Inventario sin leer todavía: ", "Inventory not read yet: ") + leyendo.map(nombreEquipo).join(", "))]
        : difieren.length ? [] : [h("p", {class: "mute", "data-revision-inventario": ""}, L("Inventario sin diferencias", "Inventory matches"))]),
      ...propuestas.map((d) => linea("data-revision-propuesta", true, nombreEquipo(d) + L(" puede tomar ", " can take ")
        + [(d.restore_outputs || []).length ? L("las salidas de ", "the outputs of ") + d.restore_outputs.map(nombreEquipo).join(", ") : "",
          (d.replace_references || []).length ? L("las señales de ", "the signals of ") + d.replace_references.map(nombreEquipo).join(", ") : ""].filter(Boolean).join(L(" y ", " and ")),
        "#dispositivos/" + encodeURIComponent(d.id), L("Revisar", "Review")))];
    card.replaceChildren(h("h2", {}, titulo), h("p", {"data-revision-guardado": ""}, L("Guardado: ", "Saved: ") + guardado), ...deEquipos,
      st.error ? linea("data-revision-salidas", true, fallo(L("Salidas", "Outputs"), st.error), "#estado", L("Ir a Estado", "Go to Status"))
        : linea("data-revision-salidas", sinInforme.length, sinInforme.length ? L("Salidas sin informe: ", "Outputs not reported: ") + sinInforme.map((o) => nombres.get(o.key) || o.key).join(", ")
          : L("Todas las salidas informaron", "Every output reported"), "#estado", L("Ir a Estado", "Go to Status")),
      ...(rg.error || reglas ? [linea("data-revision-reglas", true, rg.error ? fallo(L("Reglas", "Rules"), rg.error) : L("Reglas en revisión: ", "Rules to review: ") + reglas,
        "#control/reglas", L("Ir a Reglas", "Go to Rules"))] : []),
      ...(tr.error || tareas ? [linea("data-revision-tareas", true, tr.error ? fallo(L("Tareas", "Tasks"), tr.error) : L("Tareas en revisión: ", "Tasks to review: ") + tareas,
        "#control/tareas", L("Ir a Tareas", "Go to Tasks"))] : []),
      listo);
    card.hidden = false; card.setAttribute("data-revision-restauracion", "");
    return Boolean(dv.error || st.error || rg.error || tr.error || mudos.length || leyendo.length || sinInforme.length);
  };
  (async () => {
    while (await pintar()) {
      await new Promise((r) => setTimeout(r, REVISION_REFRESCO_MS));
      if (gen !== generation || !card.isConnected) return;
    }
  })().catch((e) => { card.replaceChildren(h("p", {class: "nota warn"}, e.message)); card.hidden = false; });
  return [card];
}

function construirSeccionRespaldoAjustes({api, toast, go, quitarErrorJunto, errorJunto}) {
  const estado = {respaldoElegido: null, generacion: 0};
  const archivo = h("input", {type: "file", hidden: true, accept: "application/json,.json", "aria-label": L("Archivo de respaldo", "Backup file")});
  const nombreArchivo = h("span", {class: "mute", role: "status"}, L("Ningún archivo elegido", "No file chosen"));
  const elegirArchivo = h("button", {class: "ghost", type: "button", onclick: () => archivo.click()}, L("Elegir archivo", "Choose file"));
  const etiquetaRestaurar = L("Restaurar respaldo", "Restore backup");
  const resumen = h("div", {class: "resumen-respaldo", role: "status", hidden: true});
  const cerrarConfirmacion = () => {
    const panel = restaurar.nextElementSibling;
    if (panel?.matches("[data-confirmar]")) panel._cerrar(false);
  };
  const restaurar = h("button", {type: "button", class: "ghost", disabled: true, onclick: async () => {
    if (restaurar.disabled || !seccion.open) return;
    const generacion = estado.generacion;
    const confirmar = await confirmarAqui(restaurar,
      L("«", "«") + nombreArchivo.textContent + L("» reemplaza la configuración actual.", "» replaces the current configuration."),
      L("Confirmar restauración", "Confirm restore"));
    if (!confirmar || !seccion.open || !restaurar.isConnected || generacion !== estado.generacion || restaurar.disabled) return;
    archivo.disabled = elegirArchivo.disabled = restaurar.disabled = true;
    restaurar.textContent = L("Restaurando…", "Restoring…");
    quitarErrorJunto(restaurar);
    try {
      const r = await api("backup", estado.respaldoElegido);
      toast(r.message || L("Respaldo restaurado", "Backup restored")); go();
    } catch (e) {
      restaurar.textContent = etiquetaRestaurar;
      archivo.disabled = elegirArchivo.disabled = restaurar.disabled = false;
      errorJunto(restaurar, e);
    }
  }}, etiquetaRestaurar);
  // Al elegir el archivo: qué trae (equipos, ambientes, fases y reglas) y, antes de pisar nada, bajar la configuración actual.
  archivo.addEventListener("change", async () => {
    if (archivo.disabled) return;
    const generacion = ++estado.generacion;
    const elegido = archivo.files[0] || null;
    nombreArchivo.textContent = elegido ? elegido.name : L("Ningún archivo elegido", "No file chosen");
    quitarErrorJunto(restaurar);
    cerrarConfirmacion();
    estado.respaldoElegido = null; restaurar.disabled = true; resumen.hidden = !elegido;
    if (!elegido) return;
    let obj = null;
    try { obj = JSON.parse(await elegido.text()); } catch { obj = null; }
    // Dos archivos seguidos: el que termina tarde no puede pisar al último elegido.
    if (generacion !== estado.generacion) return;
    const filas = resumenRespaldo(obj);
    if (!filas) {
      resumen.replaceChildren(h("p", {class: "tg-error"}, L("El archivo no es un respaldo de Canopilot: tiene que ser el que baja «Descargar respaldo».", "The file is not a Canopilot backup: it has to be the one «Download backup» gives you.")));
      return;
    }
    estado.respaldoElegido = obj;
    restaurar.disabled = false;
    resumen.replaceChildren(h("p", {}, L("Esto se va a cargar, en lugar de lo que hay ahora:", "This is what will be loaded, instead of what is there now:")),
      h("ul", {class: "lista-respaldo"}, ...filas.map(([que, n, detalle]) => h("li", {}, h("b", {}, que + (n === null ? "" : " (" + n + ")")), detalle ? ": " + detalle : ""))),
      h("p", {}, L("Antes conviene descargar la configuración actual, por si hace falta volver: ", "First, download the current configuration in case you want to go back: "),
        h("a", {class: "btn ghost chico", href: "/cp/api/backup", download: "canopilot-config.json", onclick: (ev) => { ev.preventDefault(); descargarRespaldoAjustes(ev.currentTarget, errorJunto); }}, L("Descargar…", "Download…"))));
  });
  const seccion = h("details", {class: "restaurar-respaldo"}, sumFlecha(etiquetaRestaurar), archivo, h("div", {class: "row"}, elegirArchivo, nombreArchivo), resumen, restaurar);
  seccion.addEventListener("toggle", () => { if (!seccion.open) cerrarConfirmacion(); });
  return h("div", {class: "card"}, h("h2", {}, L("Respaldo", "Backup")),
    h("p", {class: "mute"}, L("Un archivo con fases, equipos, ambientes, sensores virtuales, reglas y ajustes. Incluye claves y contraseñas: guardarlo en un lugar privado. Al restaurar se sueltan los manuales y la cola de riego. Al restaurar, el master envía órdenes de apagado a las salidas de la configuración actual antes de cargar la nueva. La confirmación del estado de las salidas depende de los equipos.", "A file with phases, devices, climates, virtual sensors, rules and settings. It includes keys and passwords: keep it in a private place. Restoring releases the manuals and the irrigation queue. On restoring, the master sends shutdown commands to the outputs of the current configuration before loading the new one. Confirmation of output status depends on the devices.")),
    h("button", {class: "ghost", onclick: (ev) => descargarRespaldoAjustes(ev.currentTarget, errorJunto)}, L("Descargar respaldo", "Download backup")),
    seccion);
}

function fueraDeEscalon(rol) {
  return !rol || rol === "luz" || rol === "luz_sensor" || rol === "co2" || rol === "co2_valvula" || rol === "bomba" || rol === "flujo" || /^zona[1-8]$/.test(rol);
}
function rolesConEscalon(devices) {
  const n = new Map();
  for (const d of devices || []) for (const l of d.links || []) {
    if (fueraDeEscalon(l.role) || !salidaDisponible(l, d)) continue;
    n.set(l.role, (n.get(l.role) || 0) + 1);
  }
  return [...n].filter(([, c]) => c >= 2).map(([r]) => r).sort();
}
async function ajustes(gen = generation) {
  const [s, room, tg, st, devs, alertas] = await Promise.all([api("settings"), api("room"), api("telegram"), api("state"), api("devices").catch(() => null), api("alerts?history=0").catch(() => null)]);  // sin equipos sólo se oculta «Arranque escalonado»
  tomarAcceso(s.web_password_enabled);
  if (gen !== generation) return;
  // El token no vuelve del master ("***") ni se muestra: el campo es de clave, sin «Ver».
  const token = Object.assign(text(s.telegram_token, "123456789:AA…"), {type: "password", autocomplete: "off"}), chat = text(s.telegram_chat, "-100…");
  token.dataset.campo = "telegram_token";
  chat.dataset.campo = "telegram_chat";
  // Tiempos de aviso: el master los toma al guardar, sin reiniciar. Un valor vacío, fuera de rango o con decimales no se manda.
  const repetir = num(s.alert_repeat_min, "1"), silencio = num(s.device_silent_min, "1"), sinLectura = num(s.sensor_no_reading_min, "1"), puerta = num(s.door_open_min, "1"), luzNoche = num(s.light_night_min, "1"), edadSenal = num(s.signal_max_age_s, "1");
  const parT = num(s.pair_diff_temp_c, "0.1"), parHr = num(s.pair_diff_rh, "0.5"), parMin = num(s.pair_diff_min, "1");
  const relativos = [
    ["relative_temp_c", 5, "0.1", 0, 50, L("Desvío de temperatura (°C)", "Temperature deviation (°C)")],
    ["relative_rh_pct", 15, "0.5", 0, 100, L("Desvío de humedad (puntos de HR)", "Humidity deviation (RH points)")],
    // Humedad alta absoluta (no cuenta contra el objetivo): 0 = apagado, si no 50-100. Sale con el mismo «sostenido» de abajo.
    ["rh_high_pct", 85, "1", 50, 100, L("Humedad alta (% de HR, 0 = apagado)", "High humidity (% RH, 0 = off)"), true,
      L("Avisa si la lectura principal de humedad (la de Control › Ambiente) se queda sobre este valor el tiempo de «Desvío sostenido», aunque el objetivo sea otro. Se cierra 2 puntos más abajo. 0 = no avisa.",
        "Alerts if the main humidity reading (the one in Control › Climate) stays above this value for the «Sustained deviation» time, whatever the target is. It closes 2 points lower. 0 = no alert.")],
    ["relative_co2_ppm", 500, "1", 0, 5000, L("CO₂ sobre el objetivo (ppm)", "CO₂ above target (ppm)")],
    ["relative_sustain_min", 15, "1", 1, 240, L("Desvío sostenido, avisar tras (min)", "Sustained deviation, alert after (min)")]
  ].map(([key, defecto, paso, lo, hi, etiqueta, apagable, ayuda]) => ({key, input: num(s[key] ?? defecto, paso), lo, hi, etiqueta, apagable, ayuda, entero: paso === "1"}));
  const reinicios = num(s.node_restarts_hour, "1");
  reinicios.dataset.campo = "node_restarts_hour";
  // Equipo a tope: resumen del día anterior por equipo regulado. 0 = apagado, si no 50-100. Opcional: un master anterior no lo manda.
  const aTope = num(s.duty_high_pct, "1");
  aTope.dataset.campo = "duty_high_pct";
  // Se cayó la sala: ventana en que callan 3 o más equipos para que salga un solo aviso. 0 = cada uno avisa solo. Opcional: un master anterior no lo manda.
  const salaCaida = num(s.room_down_min, "1");
  salaCaida.dataset.campo = "room_down_min";
  // Lámpara caída: 0 = apagado, si no 5-90 % de caída de la luz medida. Opcional: un master anterior no lo manda.
  const lampara = num(s.lamp_drop_pct, "1");
  lampara.dataset.campo = "lamp_drop_pct";
  const avisosv = validator();
  const tiempoAviso = (input, falta, lo, hi, unidad) => avisosv.check(input, RULE.varias(RULE.requerido(falta), RULE.entre(lo, hi, unidad),
    (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  tiempoAviso(repetir, L("Falta el tiempo de repetición", "The repeat time is missing"), 0, 120, " min");
  tiempoAviso(silencio, L("Falta el tiempo de equipo sin señal", "The time for a device without signal is missing"), 1, 60, " min");
  tiempoAviso(sinLectura, L("Falta el tiempo de sensor sin lectura", "The time for a sensor without reading is missing"), 1, 120, " min");
  tiempoAviso(puerta, L("Falta el tiempo de puerta abierta", "The time for an open door is missing"), 0, 240, " min");
  tiempoAviso(luzNoche, L("Falta el tiempo de luz en la noche", "The time for light at night is missing"), 0, 240, " min");
  tiempoAviso(edadSenal, L("Falta la edad máxima de la señal", "The maximum age of the signal is missing"), 60, 600, " s");
  // Guardián del CO2: bloquea el gas mientras dure la falla y lo suelta solo.
  const co2Subida = num(s.co2_rise_ppm_min, "1"), co2Tope = num(s.co2_max_ppm, "1"), co2Puerta = num(s.co2_door_min, "1");
  // Caudal del regulador (L/min): vacío = no se muestran litros, sólo segundos de válvula.
  const co2Caudal = num(s.co2_flow_l_min > 0 ? s.co2_flow_l_min : "", "0.1");
  co2Caudal.dataset.campo = "co2_flow_l_min";
  const caudalLitros = () => co2Caudal.value.trim() === "" ? 0 : Number(co2Caudal.value);
  tiempoAviso(co2Subida, L("Falta la subida que bloquea el CO2", "The rise that blocks the CO2 is missing"), 5, 500, " ppm/min");
  tiempoAviso(co2Tope, L("Falta el tope de CO2", "The CO2 cap is missing"), 500, 2000, " ppm");  // se baja, nunca sube de 2000 (kCo2HardMaxPpm)
  tiempoAviso(co2Puerta, L("Falta el tiempo de puerta abierta del CO2", "The open-door time for CO2 is missing"), 0, 60, " min");
  // data-campo: la clave del ajuste, para que un error del master («… fuera de rango», con campo) abra el plegable y vaya a él.
  for (const [input, clave] of [[repetir, "alert_repeat_min"], [silencio, "device_silent_min"], [sinLectura, "sensor_no_reading_min"], [puerta, "door_open_min"], [luzNoche, "light_night_min"],
    [edadSenal, "signal_max_age_s"], [co2Subida, "co2_rise_ppm_min"], [co2Tope, "co2_max_ppm"], [co2Puerta, "co2_door_min"], [parT, "pair_diff_temp_c"], [parHr, "pair_diff_rh"],
    [parMin, "pair_diff_min"]]) input.dataset.campo = clave;
  // Principal y respaldo: opcionales (un master anterior no los manda); vacío no se manda y el master conserva el suyo.
  avisosv.check(co2Caudal, RULE.entre(0.1, 100, " L/min"));
  avisosv.check(parT, RULE.entre(0.1, 5, " °C"));
  avisosv.check(parHr, RULE.entre(0.5, 30, " %"));
  avisosv.check(parMin, RULE.varias(RULE.entre(1, 240, " min"), (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  // Reinicios por hora: opcional como los de arriba (un master anterior no lo manda).
  avisosv.check(reinicios, RULE.varias(RULE.entre(0, 60, ""), (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  avisosv.check(lampara, RULE.varias((n) => n === null || n === 0 ? null : RULE.entre(5, 90, " %" + L(" (o 0 para apagar)", " (or 0 to turn off)"))(n),
    (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  avisosv.check(salaCaida, RULE.varias(RULE.entre(0, 10, " min"), (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  avisosv.check(aTope, RULE.varias((n) => n === null || n === 0 ? null : RULE.entre(50, 100, " %" + L(" (o 0 para apagar)", " (or 0 to turn off)"))(n),
    (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  for (const r of relativos) {
    r.input.dataset.campo = r.key;
    const rango = RULE.entre(r.lo, r.hi, r.apagable ? L(" (o 0 para apagar)", " (or 0 to turn off)") : "");
    avisosv.check(r.input, RULE.varias(RULE.requerido(L("Falta el umbral o el tiempo", "The threshold or duration is missing")),
      (n) => r.apagable && n === 0 ? null : rango(n), (n) => r.entero && n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null));
  }
  // Temperatura alta y baja (antes «Avisos globales» de Control › Ambiente): miran todos los sensores de temperatura de la sala. Vacío o 0 = no avisa.
  const tAlta = num(s.temp_high_c, "0.5"), tBaja = num(s.temp_low_c, "0.5");
  tAlta.dataset.campo = "temp_high_c"; tBaja.dataset.campo = "temp_low_c";
  avisosv.check(tAlta, RULE.entre(0, 50, " °C"));
  avisosv.check(tBaja, RULE.varias(RULE.entre(0, 50, " °C"),
    (n) => n > 0 && Number(tAlta.value) > 0 && Number(tAlta.value) <= n ? L("Tiene que ser menor que la alta", "It must be lower than the high one") : null));
  // El 0 (o vacío) apaga el aviso: se dice al pie del campo, no sólo en la ayuda.
  const estadoAviso = (input) => {
    const p = h("p", {class: "mute", "data-aviso-estado": input.dataset.campo});
    const pintar = () => { const n = Number(input.value); p.textContent = input.value.trim() === "" || n === 0 ? L("Apagado: no avisa.", "Off: no alert.") : ""; p.hidden = !p.textContent; };
    input.addEventListener("input", pintar); pintar();
    return p;
  };
  const opcional = (input) => input.value.trim() === "" ? undefined : Number(input.value);
  // Los tres últimos dicen «Apagado: no avisa» también vacíos: vacío manda 0; sin el campo el master conservaría el suyo y seguiría avisando.
  const avisosTodo = () => ({telegram_token: val(token), telegram_chat: val(chat), alert_repeat_min: Number(repetir.value), device_silent_min: Number(silencio.value),
    sensor_no_reading_min: Number(sinLectura.value), door_open_min: Number(puerta.value), light_night_min: Number(luzNoche.value), signal_max_age_s: Number(edadSenal.value),
    co2_rise_ppm_min: Number(co2Subida.value), co2_max_ppm: Number(co2Tope.value), co2_door_min: Number(co2Puerta.value), co2_flow_l_min: caudalLitros(),
    ...Object.fromEntries(relativos.map((r) => [r.key, Number(r.input.value)])),
    pair_diff_temp_c: opcional(parT), pair_diff_rh: opcional(parHr), pair_diff_min: opcional(parMin), node_restarts_hour: opcional(reinicios), duty_high_pct: Number(aTope.value), room_down_min: Number(salaCaida.value), lamp_drop_pct: opcional(lampara),
    temp_high_c: Number(tAlta.value), temp_low_c: Number(tBaja.value)});
  // Sólo viaja lo que se cambió acá: la pantalla puede llevar rato abierta y lo demás ya puede ser otro en el master.
  const avisosBase = avisosTodo();
  const avisosBody = () => Object.fromEntries(Object.entries(avisosTodo()).filter(([k, v]) => v !== avisosBase[k]));
  const avisosFoto = () => [val(token), val(chat), repetir.value, silencio.value, sinLectura.value, puerta.value, luzNoche.value, edadSenal.value, co2Subida.value, co2Tope.value, co2Puerta.value, co2Caudal.value,
    parT.value, parHr.value, parMin.value, reinicios.value, aTope.value, salaCaida.value, lampara.value, ...relativos.map((r) => r.input.value), tAlta.value, tBaja.value];
  const passOn = h("input", {type: "checkbox", checked: s.web_password_enabled}); passOn.dataset.campo = "web_password_enabled";
  let conClave = s.web_password_enabled === true;  // lo que el master pide ahora, no lo que dice el interruptor
  // El master devuelve la clave enmascarada ("***"): el campo empieza vacío. Vacío = no cambia; si se escribe, va con su repetición.
  const pass = h("input", {type: "password", autocomplete: "new-password", placeholder: L("Vacía = no cambia", "Empty = no change")}); pass.dataset.campo = "web_password";
  const passRepite = h("input", {type: "password", autocomplete: "new-password"}); passRepite.dataset.campo = "web_password_repite";
  // El modo de las luces se elige en Luces › Modo; acá sólo se dice cuál es.
  const modoLuces = room.light_mode === "sensor" ? "sensor" : "schedule";
  const textoModoLuces = h("p", {class: "mute", "data-modo-luces": modoLuces},
    modoLuces === "sensor" ? L("Luces por sensor: las mide un sensor de luz. ", "Lights by sensor: a light sensor measures them. ") : L("Luces por horario: las maneja el master. ", "Lights by schedule: the master drives them. "),
    L("El modo se cambia en Luces.", "The mode is changed in Lights."), " ", h("a", {class: "btn ghost chico", href: "#luces"}, L("Ir a Luces", "Go to Lights")));
  const roomId = text(room.id);
  roomId.dataset.campo = "id";
  const ssid = text(""), psk = h("input", {type: "password"});
  ssid.dataset.campo = "ssid"; psk.dataset.campo = "password";
  const estadoTg = h("p", {class: "mute", "data-estado-telegram": ""}, tgTexto(tg));
  const resumenAvisos = h("span", {class: "fila-sub"}, textoResumenAvisos(tg));
  // Guarda lo cargado ("***" conserva el token que ya había), manda un aviso de prueba y espera a que Telegram conteste.
  const probar = async () => {
    if (!avisosv.refresh()) return;
    const t0 = Date.now();
    const body = avisosBody();
    const enviado = JSON.stringify(avisosFoto());
    probarBtn.disabled = true;
    try {
      await api("settings", body);
      Object.assign(avisosBase, body);
      vig.guardado("avisos", enviado);
      await api("telegram/test", {});
      quitarErrorJunto(probarBtn);
    } catch (e) { errorJunto(probarBtn, e); avisosv.refresh(); return; }
    estadoTg.textContent = L("Probando…", "Testing…");
    try {
      const dicho = await tgResultado(gen, t0);
      if (dicho === null) return;
      estadoTg.textContent = dicho;
    } catch (e) { estadoTg.textContent = L("No se pudo leer la prueba de Telegram: ", "The Telegram test could not be read: ") + e.message; }
    finally { avisosv.refresh(); }
  };
  const probarBtn = h("button", {onclick: probar}, L("Guardar y probar", "Save and test"));
  avisosv.guard(probarBtn);
  // Telegram sin el JSON: pegás el token, le escribís al bot y el master busca el chat (getUpdates); elegís el tuyo y sale
  // la prueba. Cada error dice qué hacer y enlaza a la guía.
  const busqueda = h("div", {class: "tg-busqueda", role: "status", hidden: true});
  const pintarBusqueda = (b) => {
    busqueda.hidden = !b || b.estado === "nada";
    if (busqueda.hidden) return;
    if (b.estado === "buscando") { busqueda.replaceChildren(h("p", {class: "mute"}, L("Buscando los mensajes al bot…", "Looking for the messages to your bot…"))); return; }
    if (b.estado === "listo") {
      busqueda.replaceChildren(h("p", {}, L("Elegir el chat: se guarda y sale un aviso de prueba.", "Pick your chat: it is saved and a test alert goes out.")),
        h("div", {class: "row tg-chats"}, ...(b.chats || []).map((c) => h("button", {type: "button", "data-chat": c.id, onclick: () => elegirChat(c.id)},
          c.nombre || c.id, h("span", {class: "mute"}, " · " + (TIPO_CHAT[c.tipo] || c.tipo || "chat"))))));
      return;
    }
    const accion = b.error === "webhook"
      ? quitarBoton(L("Quitar el webhook y buscar", "Remove the webhook and search"), () => buscarChat("telegram/webhook", {}))
      : h("button", {type: "button", class: "ghost", onclick: () => buscarChat()}, L("Buscar de nuevo", "Search again"));
    busqueda.replaceChildren(h("p", {class: "tg-error"}, TG_ERROR[b.error] || TG_ERROR.telegram, b.detalle ? " (" + b.detalle + ")" : ""),
      h("div", {class: "row"}, accion, enlaceSitio("telegram")));
    if (b.error === "token" || b.error === "token_vacio") irAlCampo(token);
  };
  const buscarChat = async (ruta = "telegram/buscar", cuerpo = {token: val(token)}) => {
    // Sin token no hay nada que mandar al master: se dice qué falta, sin ir a Telegram por una respuesta de error.
    if (ruta === "telegram/buscar" && !cuerpo.token) { pintarBusqueda({estado: "error", error: "token_vacio"}); return; }
    buscarBtn.disabled = true;
    pintarBusqueda({estado: "buscando"});
    try { await api(ruta, cuerpo); quitarErrorJunto(buscarBtn); }
    catch (e) { buscarBtn.disabled = false; busqueda.hidden = true; errorJunto(buscarBtn, e); return; }
    const t0 = Date.now(), esperaMs = ((LIM && LIM.telegram_espera_s) || 20) * 1000 + 2000;
    let t = null;
    try {
      do { await new Promise((r) => setTimeout(r, TG_MS)); if (gen !== generation) return; t = await api("telegram"); }
      while (t.busqueda && t.busqueda.estado === "buscando" && Date.now() - t0 < esperaMs);
    } catch { t = null; }
    buscarBtn.disabled = false;
    pintarBusqueda(t && t.busqueda && t.busqueda.estado !== "buscando" ? t.busqueda : {estado: "error", error: "sin_conexion"});
  };
  const elegirChat = async (id) => {
    const t0 = Date.now(), botones = [...busqueda.querySelectorAll("[data-chat]")];
    botones.forEach((b) => { b.disabled = true; });
    try { await api("telegram/elegir", {chat: id}); quitarErrorJunto(buscarBtn); }
    catch (e) { botones.forEach((b) => { b.disabled = false; }); errorJunto(buscarBtn, e); return; }
    // El master ya guardó el token y el chat: el campo muestra lo guardado y, si no había otros cambios, nada queda pendiente.
    token.value = avisosBase.telegram_token;
    chat.value = avisosBase.telegram_chat;
    const limpio = !vig.sucio("avisos");
    token.value = "***";
    chat.value = id;
    Object.assign(avisosBase, {telegram_token: "***", telegram_chat: id});
    if (limpio) vig.guardado("avisos");
    busqueda.hidden = true;
    resumenAvisos.textContent = textoResumenAvisos({configured: true});
    estadoTg.textContent = L("Probando…", "Testing…");
    try { const dicho = await tgResultado(gen, t0); if (dicho !== null) estadoTg.textContent = dicho; }
    catch (e) { estadoTg.textContent = L("No se pudo leer la prueba de Telegram: ", "The Telegram test could not be read: ") + e.message; }
  };
  const buscarBtn = h("button", {type: "button", onclick: () => buscarChat()}, L("Buscar el chat", "Find the chat"));
  pintarBusqueda(tg.busqueda);
  // La clave: 8 a 63 bytes como en la API (el largo se mide en bytes), o vacía: red abierta, que se confirma al guardar.
  const wifiv = validator();
  wifiv.check(psk, (n, input) => { const b = new TextEncoder().encode(input.value).length;
    return b > 0 && (b < 8 || b > 63) ? L("La clave tiene que tener entre 8 y 63 caracteres, o quedar vacía (red abierta)", "The password must have between 8 and 63 characters, or stay empty (open network)") : null; }, {text: true});
  // Red sin clave: el panel pregunta en el lugar antes de mandarla (nunca window.confirm). «Guardar sin clave» la manda abierta.
  const sinClaveTexto = h("p", {}, "");
  const sinClave = h("div", {"data-wifi-sin-clave": "", hidden: true}, sinClaveTexto,
    h("div", {class: "row"},
      h("button", {type: "button", onclick: () => { sinClave.hidden = true; guardarCambios(true); }}, L("Guardar sin clave", "Save without password")),
      h("button", {type: "button", class: "ghost", onclick: () => { sinClave.hidden = true; }}, L("Cancelar", "Cancel"))));
  psk.addEventListener("input", () => { sinClave.hidden = true; });
  // El WiFi es del master ESP32: el de la PC no lo maneja y la web no lo ofrece (el estado dice cuál es).
  const wifi = st.wifi !== true ? null : h("div", {class: "card"}, h("h2", {}, L("WiFi del master", "Master WiFi")), field(L("Red", "Network"), ssid), campoClave(L("Clave", "Password"), psk), sinClave,
    h("p", {class: "mute"}, L("Al guardar, el master se reinicia en la red nueva. Si no conecta, levanta la red «cp-master rescate» (clave de la receta) para cargar otra.", "On saving, the master restarts on the new network. If it does not connect, it brings up the «cp-master rescate» network (password from the recipe) so you can enter another one.")));
  // Historial: dónde se guardan los datos y si anda. Sólo se habla de una falla cuando la hay.
  const sg = st.storage, destino = sg.kind === "disk" || sg.kind === "sd";
  const historial = h("div", {class: "card"}, h("h2", {}, L("Historial", "History")),
    h("p", {class: sg.ok ? "mute" : "notice"}, textoHistorial(sg)));
  const marcaHistorial = marcaProblema(destino && !sg.ok ? L("No se pudo guardar el historial", "The history could not be saved") : null);
  // Integraciones: Zigbee2MQTT sólo existe en el master de la PC (el estado dice si este lo soporta).
  const mq = s.mqtt, mqHost = text(s.mqtt_host, "192.168.1.10"), mqPort = num(s.mqtt_port, 1), mqUser = text(s.mqtt_user), mqPass = h("input", {type: "password", value: s.mqtt_password}),
    mqBase = text(s.mqtt_base_topic, "zigbee2mqtt"), mqv = validator();
  mqHost.dataset.campo = "mqtt_host"; mqPort.dataset.campo = "mqtt_port"; mqUser.dataset.campo = "mqtt_user"; mqPass.dataset.campo = "mqtt_password"; mqBase.dataset.campo = "mqtt_base_topic";
  mqv.check(mqPort, RULE.varias(RULE.requerido(L("Falta el puerto", "The port is missing")), RULE.entre(1, 65535, ""),
    (n) => n !== null && !Number.isInteger(n) ? L("El puerto tiene que ser entero", "The port must be a whole number") : null));
  const mqOn = h("input", {type: "checkbox", checked: !!s.mqtt_host});
  mqv.check(mqHost, (s) => mqOn.checked && !s.trim() ? L("Falta el broker", "The broker is missing") : null, {text: true});
  const mqCampos = h("div", {hidden: !mqOn.checked},
    h("div", {class: "grid2"}, field(L("Broker (host o IP)", "Broker (host or IP)"), mqHost), field(L("Puerto", "Port"), mqPort)),
    h("div", {class: "grid2"}, field(L("Usuario", "User"), mqUser), campoClave(L("Clave (*** = sin cambios)", "Password (*** = no change)"), mqPass)), field(L("Tema base", "Base topic"), mqBase));
  const verMqtt = () => { mqCampos.hidden = !mqOn.checked; mqv.refresh(); };
  mqOn.addEventListener("change", verMqtt);
  const passCampos = h("div", {}, campoClave(L("Contraseña", "Password"), pass), campoClave(L("Repetir contraseña", "Repeat password"), passRepite));
  passCampos.hidden = !passOn.checked;
  passOn.addEventListener("change", () => { passCampos.hidden = !passOn.checked; });
  // Cada sección conserva la foto aceptada y sus borradores posteriores al pedido.
  const ESPERA_ARRANQUE = [["0", L("Apagado", "Off")], ["30", L("30 s", "30 s")], ["60", L("1 min", "1 min")], ["120", L("2 min", "2 min")], ["300", L("5 min", "5 min")]];
  const rolesEscalon = rolesConEscalon(devs?.devices);
  const guardadoEscalon = s.stagger_on || {};
  const selEscalon = Object.fromEntries(rolesEscalon.map((rol) => {
    const tiene = Object.prototype.hasOwnProperty.call(guardadoEscalon, rol) ? String(guardadoEscalon[rol]) : "0";
    const valor = ESPERA_ARRANQUE.some(([v]) => v === tiene) ? tiene : "0";
    const sel = select(Object.fromEntries(ESPERA_ARRANQUE), valor);
    sel.dataset.arranque = rol;
    return [rol, sel];
  }));
  const fotoEscalon = () => rolesEscalon.map((rol) => selEscalon[rol].value);
  const cuerpoEscalon = () => ({stagger_on: Object.fromEntries(rolesEscalon.map((rol) => [rol, Number(selEscalon[rol].value)]))});
  const vig = vigilar(null, {cuarto: () => [val(roomId)], avisos: avisosFoto, wifi: () => [val(ssid), val(psk)],
    ...(rolesEscalon.length ? {escalonado: fotoEscalon} : {}),
    integraciones: () => [val(mqHost), mqPort.value, val(mqUser), mqPass.value, val(mqBase), mqOn.checked], acceso: () => [passOn.checked, val(pass), val(passRepite)]});
  wifi?.querySelector("h2").after(vig.aviso("wifi"));
  // Lo que dice el master sobre Zigbee2MQTT: al abrir la pantalla y de nuevo al guardar el broker.
  const textoMqtt = (cfg) => { const m = cfg.mqtt || {}; return !cfg.mqtt_host ? L("Sin broker configurado: Zigbee2MQTT está apagado.", "No broker set up: Zigbee2MQTT is off.")
    : m.connected ? L("Conectado al broker · ", "Connected to the broker · ") + m.devices_seen + (m.devices_seen === 1 ? L(" equipo visto", " device seen") : L(" equipos vistos", " devices seen"))
    : L("Sin conexión con el broker", "No connection with the broker") + (m.last_error ? ": " + m.last_error : "."); };
  const mqEstado = h("p", {class: "mute"}, textoMqtt(s));
  const problemaMq = (cfg) => cfg.mqtt_host && !(cfg.mqtt || {}).connected ? L("Sin conexión con el broker", "No connection with the broker") : null, marcaMq = marcaProblema(problemaMq(s));
  let mqttRefreshSerial = 0;
  // Guardar de Zigbee2MQTT rehace sólo su tarjeta: Sala, Avisos, WiFi y Acceso siguen con lo que tengan escrito.
  const guardarMqtt = (enviado, serial) => {
    const gen = generation;
    vig.guardado("integraciones", JSON.stringify(enviado));
    api("settings").then((nuevo) => {
      if (gen !== generation || serial !== mqttRefreshSerial) return;
      mqEstado.textContent = textoMqtt(nuevo);
      pintarProblema(marcaMq, problemaMq(nuevo));
      if (nuevo.mqtt_password !== undefined && mqPass.value === enviado[3]) {
        const claveNormalizada = enviado[3] ? "***" : "";
        mqPass.value = claveNormalizada;
        const baseNormalizada = [...enviado]; baseNormalizada[3] = claveNormalizada;
        vig.guardado("integraciones", JSON.stringify(baseNormalizada));
      }
    }).catch((e) => {
      if (gen !== generation || serial !== mqttRefreshSerial) return;
      mqEstado.textContent = L("No se pudo actualizar el estado del broker: ", "The broker status could not be refreshed: ") + e.message;
    });
  };
  const integraciones = !mq || !mq.supported ? h("div", {class: "card"}, h("h2", {}, L("Integraciones", "Integrations")),
    h("p", {class: "mute"}, L("Este master no admite Zigbee2MQTT.", "This master does not support Zigbee2MQTT.")),
    h("a", {class: "btn", href: "#dispositivos"}, L("Conectar un equipo", "Connect a device"))) : h("div", {class: "card"}, h("h2", {}, L("Integraciones", "Integrations")),
    h("h3", {class: "subtitulo"}, "Zigbee2MQTT"), mqEstado, h("label", {class: "chk"}, mqOn, L("Usar Zigbee2MQTT", "Use Zigbee2MQTT")), mqCampos);
  integraciones?.querySelector("h2").after(vig.aviso("integraciones"));
  const respaldo = construirSeccionRespaldoAjustes({api, toast, go, quitarErrorJunto, errorJunto});
  // Diagnóstico: para pedir ayuda, separado del respaldo (que lleva credenciales). Se ve lo que se copió.
  const diagTexto = h("pre", {class: "diagnostico-texto"});
  const verDiag = h("details", {class: "ver-diagnostico", hidden: true}, sumFlecha(L("Lo que se copió", "What was copied")), diagTexto);
  const diagBtn = h("button", {type: "button", class: "ghost", onclick: async () => {
    diagBtn.disabled = true;
    try {
      const [st2, dev, al] = await Promise.all([api("state"), api("devices"), api("alerts")]);
      const texto = textoDiagnostico(st2, dev, al);
      diagTexto.textContent = texto;
      verDiag.hidden = false;
      quitarErrorJunto(diagBtn);
      toast(await copiarTexto(texto) ? L("Diagnóstico copiado, listo para pegar", "Diagnostics copied: paste it where you ask for help")
        : L("No se pudo copiar: abrir «Lo que se copió» y copiarlo a mano", "It could not be copied: open «What was copied» and copy it by hand"));
    } catch (e) { errorJunto(diagBtn, e); }
    finally { diagBtn.disabled = false; }
  }}, L("Copiar diagnóstico", "Copy diagnostics"));
  const diagnostico = h("div", {class: "card"}, h("h2", {}, L("Diagnóstico", "Diagnostics")),
    h("p", {class: "mute"}, L("Para pedir ayuda: copia la versión, los equipos y su conexión, los sensores y los avisos activos. No lleva claves, tokens, chats ni datos de la red (IP, nombres en la red, WiFi), y no es el respaldo.",
      "To ask for help: it copies the version, the devices and their connection, the sensors and the active alerts. It carries no passwords, tokens, chats or data about your network (IP, network names, WiFi), and it is not the backup.")),
    h("div", {class: "row"}, diagBtn), verDiag);
  const guardarCambios = async (sinClaveOk = false) => {
    // El lote se captura antes del primer POST: escribir durante el pedido no amplía lo enviado.
    // Red sin clave: se pregunta en el panel de la card WiFi antes de mandarla; «Guardar sin clave» vuelve con sinClaveOk.
    if (wifi && sinClaveOk !== true && vig.sucio("wifi") && val(psk) === "") {
      sinClaveTexto.textContent = L("¿Guardar la red «", "Save the network «") + val(ssid) + L("» sin clave? Cualquiera cerca puede conectarse al master.", "» without a password? Anyone nearby can connect to the master.");
      sinClave.hidden = false;
      return;
    }
    // El modo y los lux no se editan en Ajustes: si la sala cambia, se manda lo que el master tiene ahora, no lo de la carga de la página (que pisaría lo que guardó Luces).
    const cuartoSucio = vig.sucio("cuarto");
    const salaFresca = cuartoSucio ? await api("room") : null;
    if (gen !== generation) return;
    const peticiones = [
      ["cuarto", "room", () => ({id: val(roomId), light_mode: salaFresca.light_mode, on_lux: salaFresca.on_lux, off_lux: salaFresca.off_lux}),
        () => [val(roomId)]],
      ["avisos", "settings", avisosBody, avisosFoto],
      ...(rolesEscalon.length ? [["escalonado", "settings", cuerpoEscalon, fotoEscalon]] : []),
      ["integraciones", "settings", () => mqOn.checked
        ? {mqtt_host: val(mqHost), mqtt_port: Number(mqPort.value), mqtt_user: val(mqUser), mqtt_password: val(mqPass), mqtt_base_topic: val(mqBase)} : {mqtt_host: ""},
        () => [val(mqHost), mqPort.value, val(mqUser), mqPass.value, val(mqBase), mqOn.checked]],
      ["wifi", "wifi", () => val(psk) === "" ? {ssid: val(ssid), password: "", open: true} : {ssid: val(ssid), password: val(psk)}, () => [val(ssid), val(psk)]],
      // Acceso va último: después de una clave nueva, cualquier otro pedido saldría con la vieja.
      ["acceso", "settings", () => ({web_password_enabled: passOn.checked, web_password: passOn.checked && val(pass) !== "" ? val(pass) : "***"}), () => [passOn.checked, "", ""]]
    ].filter(([parte]) => (parte === "cuarto" ? cuartoSucio : vig.sucio(parte)) && (parte !== "wifi" || wifi) && (parte !== "integraciones" || integraciones))
      .map(([parte, path, body, foto]) => ({parte, path, body: body(), foto: foto()}));
    for (const p of peticiones) {
      // Las dos claves tienen que coincidir antes de mandar nada; corta el lote como un error de clave.
      if (p.parte === "acceso" && passOn.checked && val(pass) !== val(passRepite)) {
        errorJunto(passCampos, {campo: "web_password_repite", message: L("Las dos contraseñas tienen que ser iguales", "The two passwords must match")});
        return;
      }
      let r;
      try { r = await api(p.path, p.body); } catch (e) {
        // Un error de contraseña va junto a su campo y corta el lote: lo que no se guardó sigue pendiente.
        if (p.parte !== "acceso") throw e;
        e.campo = "web_password";
        errorJunto(passCampos, e);
        return;
      }
      const claveNueva = p.parte === "acceso" && passOn.checked && p.body.web_password !== "***";
      // Con una clave nueva, o al pedirla cuando no se pedía, el navegador todavía no la tiene: no sale ningún pedido
      // más y la página se recarga una vez, aunque se haya cambiado de pantalla mientras se guardaba. Cuenta lo que se
      // mandó, no lo que dicen los campos ahora.
      const pide = p.parte === "acceso" && p.body.web_password_enabled === true;
      const entrar = pide && (p.body.web_password !== "***" || !conClave);
      if (p.parte === "acceso") conClave = pide;
      if (entrar) cortarSesion();
      if (gen !== generation) { toast(r.message || T.guardado); if (entrar) recargarParaEntrar(); return; }
      // Sólo se limpia lo que se mandó: si se escribió otra clave durante el POST, queda. Antes de guardado(), que
      // repinta «Cambios sin guardar»: vaciar un campo por código no dispara el repintado.
      if (claveNueva && val(pass) === p.body.web_password) { pass.value = ""; passRepite.value = ""; }
      vig.guardado(p.parte, JSON.stringify(p.foto));
      if (p.parte === "avisos") Object.assign(avisosBase, p.body);
      if (p.parte === "cuarto") anotarHito(p.body.id, {nombre: true});
      if (entrar) {
        pintarClaveFabrica(false);
        toast(p.body.web_password !== "***" ? L("Listo. El navegador va a pedir la clave nueva", "Done. The browser will ask you for the new password.")
          : L("Listo. El navegador va a pedir la clave", "Done. The browser will ask you for the password."));
        recargarParaEntrar();
        return;
      }
      if (p.parte === "integraciones") guardarMqtt(p.foto, ++mqttRefreshSerial);
      if (p.parte === "avisos") {
        // El GET sólo refresca el estado. Si falla, Avisos ya se guardó y el resto del lote sigue.
        try {
          const t = await api("telegram");
          if (gen !== generation) return;
          estadoTg.textContent = tgTexto(t);
          resumenAvisos.textContent = textoResumenAvisos(t);
        } catch (e) {
          if (gen !== generation) return;
          estadoTg.textContent = L("No se pudo leer Telegram. Lo demás se guarda igual.", "Could not read Telegram. The rest is still saved.") + (e.message ? " " + e.message : "");
        }
      }
      if (p.parte === "wifi") toast(r.message || T.guardado);
    }
    if (gen === generation) toast(T.guardado);
  };
  const valido = () => (!vig.sucio("avisos") || avisosv.refresh()) && (!vig.sucio("integraciones") || mqv.refresh()) && (!vig.sucio("wifi") || wifiv.refresh());
  // Cada sección va con su resumen (null = sin resumen). La lista es un panel; la versión y la barra quedan afuera.
  const resumenApariencia = h("span", {class: "fila-sub"});
  // Acceso dice en su resumen si la web pide contraseña, como Apariencia y Avisos dicen lo suyo.
  const resumenAcceso = h("span", {class: "fila-sub"});
  const pintarAcceso = () => { resumenAcceso.textContent = passOn.checked ? L("Pide contraseña", "Asks for a password") : L("Sin contraseña", "No password"); };
  passOn.addEventListener("change", pintarAcceso);
  pintarAcceso();
  // Sala dice su nombre y quién manda las luces; sigue lo que se edita antes de guardar.
  const resumenCuarto = h("span", {class: "fila-sub"});
  const pintarCuarto = () => { resumenCuarto.textContent = (val(roomId).trim() || L("Sin nombre", "No name")) + " · " + (modoLuces === "sensor" ? L("Luces por sensor", "Lights by sensor") : L("Luces por horario", "Lights by schedule")); };
  roomId.addEventListener("input", pintarCuarto);
  pintarCuarto();
  const resumenEscalon = h("span", {class: "fila-sub"});
  const textoEspera = (rol) => ESPERA_ARRANQUE.find(([v]) => v === selEscalon[rol].value)?.[1] || "";
  const pintarEscalon = () => {
    const activos = rolesEscalon.filter((rol) => selEscalon[rol].value !== "0").map((rol) => nombreClave(rol) + " " + textoEspera(rol));
    resumenEscalon.textContent = activos.length ? activos.join(" · ") : L("Apagado", "Off");
  };
  for (const rol of rolesEscalon) selEscalon[rol].addEventListener("change", pintarEscalon);
  pintarEscalon();
  renderApp(gen, ...revisionPendiente(gen), s.web_password_enabled !== false ? h("p", {class: "mute", "data-usuario-admin": ""}, L("Usuario: admin", "User: admin"), " · ",
    h("a", {href: "#ajustes/acceso"}, L("Cambiar clave", "Change password"))) : null, h("div", {class: "lista"}, ...[
    [h("div", {class: "card"}, h("h2", {}, L("Sala", "Room")), vig.aviso("cuarto"), field(L("Nombre", "Name"), roomId), textoModoLuces), resumenCuarto, "sala"],
    [rolesEscalon.length ? h("div", {class: "card"}, h("h2", {}, L("Arranque escalonado", "Staggered start")), vig.aviso("escalonado"),
      h("p", {class: "mute"}, L("Si dos salidas de la misma función piden prender, la segunda espera. Apagar no espera.", "If two outputs of the same function ask to turn on, the second one waits. Turning off does not wait.")),
      ...rolesEscalon.map((rol) => field(nombreClave(rol), selEscalon[rol]))) : null, resumenEscalon, "escalonado"],
    [apariencia(st.room, resumenApariencia), resumenApariencia, "apariencia"],
    [h("div", {class: "card"}, h("h2", {}, L("Avisos", "Alerts")), vig.aviso("avisos"), h("div", {"data-ajustes-vigilancia": ""}, lineasVigilancia(alertas, true)),
      h("h3", {class: "subtitulo"}, L("Temperatura de la sala", "Room temperature")),
      field(L("Temperatura alta, avisar desde (°C)", "High temperature, alert from (°C)"), tAlta, L("0 = no avisa. De fábrica, 32 °C en una instalación nueva. Mira todos los sensores de temperatura de la sala.", "0 = no alert. Factory default on a new installation: 32 °C. It watches all the room's temperature sensors.")), estadoAviso(tAlta),
      field(L("Temperatura baja, avisar por debajo de (°C)", "Low temperature, alert below (°C)"), tBaja, L("0 = no avisa. De fábrica, 15 °C en una instalación nueva.", "0 = no alert. Factory default on a new installation: 15 °C.")), estadoAviso(tBaja),
      h("h3", {class: "subtitulo"}, L("Tiempos", "Times")),
      h("div", {class: "grid2"}, field(L("Repetir el mismo aviso cada (min, 0 = una vez)", "Repeat the same alert every (min, 0 = once)"), repetir), field(L("Equipo sin señal, avisar tras (min)", "Device without signal, alert after (min)"), silencio),
        field(L("Sensor sin lectura, avisar tras (min)", "Sensor without reading, alert after (min)"), sinLectura), field(L("Puerta abierta, avisar tras (min)", "Door open, alert after (min)"), puerta, L("0 = no avisa (de fábrica): sin configurar, la puerta no hace nada.", "0 = no alert (factory default): the door does nothing you do not ask for.")),
        field(L("Luz en la noche, avisar tras (min)", "Light at night, alert after (min)"), luzNoche, L("0 = no avisa. Sólo con las luces por horario y una fase con noche: avisa si una luz queda prendida, o el sensor de luz marca más que «Apaga con lux», en la noche de la fase.", "0 = no alert. Only with lights on a schedule and a phase that has a night: alerts if a light stays on, or the light sensor reads above «Off with lux», during the phase's night.")),
        h("h3", {class: "subtitulo"}, L("Desvíos respecto del objetivo", "Deviations from target")),
        h("p", {class: "mute"}, L("Temperatura y humedad avisan por encima o por debajo del objetivo del ambiente; CO₂ sólo por encima. 0 desactiva ese umbral. Se suman a los avisos absolutos y no cambian las salidas.", "Temperature and humidity alert above or below the climate target; CO₂ only above. 0 disables that threshold. These supplement absolute alerts and do not change outputs.")),
        ...relativos.map((r) => field(r.etiqueta, r.input, r.ayuda)),
        field(L("Edad máxima de una señal (s)", "Maximum age of a signal (s)"), edadSenal),
        field(L("Principal y respaldo: diferencia de temperatura (°C)", "Main and backup: temperature difference (°C)"), parT), field(L("Principal y respaldo: diferencia de humedad (%)", "Main and backup: humidity difference (%)"), parHr),
        field(L("Principal y respaldo: avisar tras (min)", "Main and backup: alert after (min)"), parMin),
        field(L("Nodo que se reinicia: avisar con más de (por hora)", "Node that restarts: alert with more than (per hour)"), reinicios,
          L("0 = no avisa. Cada reinicio queda igual en el historial y en la ficha del equipo, con su motivo.", "0 = no alert. Each restart still goes to the history and to the device card, with its reason.")),
        s.room_down_min === undefined ? null : field(L("Se cayó la sala: callan juntos 3 o más equipos en (min)", "Room down: 3 or more devices go quiet together within (min)"), salaCaida,
          L("Sale un solo aviso, con cuántos y desde qué hora, y los avisos sueltos de esos equipos no van a Telegram (siguen en la lista). 0 = cada equipo avisa solo.",
            "One single alert goes out, with how many and since when, and those devices' own alerts do not go to Telegram (they stay in the list). 0 = each device alerts on its own.")),
        s.room_down_min === undefined ? null : estadoAviso(salaCaida),
        s.lamp_drop_pct === undefined ? null : field(L("Lámpara caída: la luz medida bajó (%)", "Lamp down: measured light dropped by (%)"), lampara,
          L("Avisa si, con la orden a las luces sin cambios y ya fuera de la rampa, la luz medida baja este porcentaje o más contra su valor normal en TODOS los sensores de luz por más de 10 min. Hacen falta al menos dos sensores. 0 = no avisa (15 es un buen valor).",
            "Alerts if, with the lights' order unchanged and out of the ramp, the measured light falls by this percentage or more against its normal value in ALL light sensors for over 10 min. At least two sensors are needed. 0 = no alert (15 is a good value).")),
        s.lamp_drop_pct === undefined ? null : estadoAviso(lampara),
        s.duty_high_pct === undefined ? null : field(L("Equipo prendido casi todo el día, avisar desde (% del día)", "Device on almost all day, alert from (% of the day)"), aTope,
          L("Al empezar el día avisa por cada deshumidificador, humidificador, extractor o calefactor que ayer estuvo prendido al menos este porcentaje del tiempo. 0 = no avisa.",
            "At the start of the day, alerts for each dehumidifier, humidifier, exhaust fan or heater that was on at least this share of yesterday. 0 = no alert.")),
        s.duty_high_pct === undefined ? null : estadoAviso(aTope)),
      h("h3", {class: "subtitulo"}, L("Bloqueos del CO2", "CO2 blocks")),
      h("p", {class: "mute"}, L("Cortan el gas mientras dure la falla y lo sueltan solos. Con la válvula cerrada, subir más rápido que esto se ", "They cut the gas while the fault lasts and release it on their own. With the valve closed, rising faster than this is ") +
        L("toma como válvula pegada o pérdida; pasado el tope, el gas se corta hasta bajar 100 ppm.", "taken as a stuck valve or a leak; past the cap, the gas is cut until it drops 100 ppm.")),
      h("div", {class: "grid2"}, field(L("Subida con la válvula cerrada (ppm/min)", "Rise with the valve closed (ppm/min)"), co2Subida), field(L("Tope de CO2 (ppm)", "CO2 cap (ppm)"), co2Tope)),
      field(L("Puerta abierta, cortar el gas tras (min, 0 = nunca)", "Door open, cut the gas after (min, 0 = never)"), co2Puerta, L("Con la puerta abierta este tiempo, no entra gas hasta que la cierres. Una puerta que no informa (su equipo sin señal o el sensor sin lectura) también corta el gas. 0 = apagado (de fábrica).", "With the door open this long, no gas comes in until you close it. A door that does not report (its device without signal or the sensor without a reading) also cuts the gas. 0 = off (factory default).")),
      field(L("Caudal del regulador de CO₂ (L/min)", "CO₂ regulator flow (L/min)"), co2Caudal,
        L("Vacío = en Control › Ambiente sólo se ven segundos de válvula, sin litros. Con el caudal salen los litros, los kg y los días que quedan. No cambia ninguna orden.",
          "Empty = Control › Climate shows only valve seconds, no liters. With the flow it shows liters, kg and days left. No command changes.")),
      h("h3", {class: "subtitulo"}, "Telegram"),
      h("ol", {class: "tg-pasos"}, h("li", {}, L("En Telegram, abrir @BotFather, enviar /newbot y copiar el token que entrega.", "In Telegram, open @BotFather, send /newbot and copy the token it gives you.")),
        h("li", {}, L("Pegarlo aquí y enviarle cualquier mensaje al bot.", "Paste it here and send anything to your bot.")),
        h("li", {}, L("Tocar «Buscar el chat» y elegir el propio: sale un aviso de prueba.", "Tap «Find the chat» and pick yours: a test alert goes out."))),
      field(L("Token del bot", "Bot token"), token), h("div", {class: "row"}, buscarBtn, probarBtn), busqueda,
      h("details", {class: "tg-a-mano"}, sumFlecha(L("Cargar el chat a mano", "Enter the chat by hand")), field("Chat", chat)),
      estadoTg, h("p", {class: "mute"}, enlaceSitio("telegram"))), resumenAvisos, "avisos"],
    [historial, marcaHistorial, "historial"], [integraciones, marcaMq, "integraciones"], [respaldo, null, "respaldo"], [diagnostico, null, "diagnostico"], [wifi, null, "wifi"],
    [h("div", {class: "card"}, h("h2", {}, L("Acceso", "Access")), vig.aviso("acceso"),
      h("p", {class: "mute"}, L("Al cambiarla, el navegador vuelve a pedirla en la próxima solicitud. También al entrar desde otro navegador o si olvidó el acceso guardado.", "After changing it, the browser asks for it again on the next request. It also asks when using another browser or if it forgot the saved login.")),
      h("label", {class: "chk"}, passOn, L("Pedir contraseña para entrar a esta web (usuario admin)", "Ask for a password to enter this web (user admin)")), passCampos), resumenAcceso, "acceso"]
  ].filter(([c]) => c).map(([c, r, clave]) => seccionAjustes(c, r, clave))), h("p", {class: "mute ajustes-version"}, L("Versión ", "Version ") + (st.version || "dev")), barraGuardar(vig, guardarCambios, valido));
  mqv.refresh();
  avisosv.refresh();
  pintarPendiente();
  if (claveNuevaPendiente) setTimeout(() => { if (enfocarClaveNueva()) claveNuevaPendiente = false; }, 0);
}

