// Un pedido trabado no puede dejar la pantalla esperando para siempre: a los API_MS se corta y se dice qué pasó.
let API_MS = 10000;

// Tras un 401, o al cambiar la clave, no sale ningún pedido hasta entrar de nuevo: cada uno abriría el cuadro de usuario
// y clave del navegador, y el corte de API_MS lo cerraría a los pocos segundos. Entrar es recargar la página: el cuadro
// queda atado a la navegación y espera lo que haga falta.
let sinSesion = false;
function recargarParaEntrar() { location.reload(); }
function cortarSesion() {
  if (sinSesion) return;
  sinSesion = true;
  pintarSinSesion();
}
// Los pedidos que no pasan por api() (las fotos de la cámara) siguen la misma regla.
async function fetchConSesion(url, opciones) {
  if (sinSesion) throw Object.assign(new Error(L("Hay que entrar de nuevo", "You need to sign in again")), {status: 401});
  const r = await fetch(url, opciones);
  if (r.status === 401) cortarSesion();
  return r;
}

async function api(path, body) {
  const stateRequest = path === "state" ? ++stateRequestSerial : 0;
  if (stateRequest) ultimoSondeoMaster = Date.now();
  const opt = body === undefined ? {} : {method: "POST", headers: {"Content-Type": "application/json"}, body: JSON.stringify(body)};
  const ctl = new AbortController(), corte = setTimeout(() => ctl.abort(), API_MS);
  try {
    const r = await fetchConSesion("/cp/api/" + path, {...opt, signal: ctl.signal});
    const raw = await r.text();
    let j = {};
    if (raw.trim()) {
      try { j = JSON.parse(raw); }
      catch {
        // Un 200 que no es JSON no es un éxito: si no, un state roto se toma como dato vacío.
        // El cuerpo vacío sigue siendo {}: hay POST que responden 200 sin cuerpo.
        if (r.ok) throw Object.assign(new Error(L("El master respondió algo que no es JSON", "The master returned something that is not JSON")), {status: r.status});
      }
    }
    // Sólo un /state válido dice que el dato es fresco; otras rutas no lo prueban ni lo desmienten.
    // Cuenta el último aplicado, no el último pedido: una respuesta que llega con otra en vuelo
    // igual renueva la frescura. Una más vieja que la ya aplicada no la revierte.
    const stateNuevo = path === "state" && stateRequest > stateAppliedSerial;
    if (stateNuevo && r.ok) {
      stateAppliedSerial = stateRequest;
      actualizarConexionMaster(false);
      equiposEnLinea = j.devices || null;
      nombresPuntosGuardados = j.point_names && typeof j.point_names === "object" && !Array.isArray(j.point_names)
        ? Object.assign(Object.create(null), j.point_names) : Object.create(null);
      nombresPuntosVisibles = Object.assign(Object.create(null), j.point_labels);
      slotsPuntosGuardados = j.point_slots && typeof j.point_slots === "object" && !Array.isArray(j.point_slots)
        ? Object.assign(Object.create(null), j.point_slots) : Object.create(null);
      ultimoOk = Date.now();
      anclaHora = {time: j.time, recibido: performance.now()};
      if (ultimoCorteMaster && !ultimoCorteMaster.hasta) ultimoCorteMaster.hasta = horaDelMaster(j.time, 0, false);
      pintarReloj();
      luzVigente = j.light && typeof j.light === "object" ? j.light : null;
      pintarClaveFabrica(j.factory_password === true);
      // El master ESP32 no maneja cámaras: sin la entrada en el menú.
      const camaras = j.cameras !== false;
      if (camaras !== camarasDisponibles) { camarasDisponibles = camaras; pintarMenu(rutaDe(location.hash).split("/")[0]); }
    }
    if (!r.ok) {
      const crudo = j.error || (T.error + " " + r.status);
      const frases = {
        origen: L("Abrir Canopilot en la dirección del master. Desde otra página el alta queda bloqueada.", "Open Canopilot at the master's address. Adding a device from another page is blocked."),
        demasiado_grande: L("El pedido es demasiado grande: reducirlo y probar de nuevo.", "The request is too large: make it smaller and try again."),
        ocupado: L("El master está ocupado: esperar un momento y probar de nuevo.", "The master is busy: wait a moment and try again."),
      };
      const error = frases[crudo] || crudo;
      throw Object.assign(new Error(error), {status: r.status, campo: typeof j.campo === "string" ? j.campo : undefined, uncertain: r.status === 503 && /resultado incierto/i.test(error)});
    }
    // Renombrar la sala: la cabecera sigue al nombre nuevo sin esperar al próximo sondeo.
    if (path === "room" && body && typeof body.id === "string") $("#titulo").textContent = body.id;
    if (path === "devices" && Array.isArray(j.devices)) equiposRotulos = j.devices;
    // Las letras A/B de los puntos se calculan con cualquier pantalla, no sólo con Estado: si no, Gráficos
    // o Control abiertos de entrada nombran los SHT por el chip.
    if (path === "state" && stateNuevo && typeof j.room === "string") salaPuntos = j.room;
    if ((path === "state" || path === "devices") && salaPuntos !== null)
      slotsPuntosVisibles = slotsVisiblesTempRh(puntosConParTempRh(equiposRotulos, salaPuntos), slotsPuntosGuardados).visible;
    if (stateNuevo) recuperarTrasEstado();
    return j;
  } catch (e) {
    if (stateRequest > stateAppliedSerial && e.status === undefined) actualizarConexionMaster(true);
    // Un POST sin respuesta (timeout o red) puede haberse aplicado: se dice así y queda incierto, para redibujar.
    if (body !== undefined && (e.name === "AbortError" || e.status === undefined)) throw Object.assign(new Error(L("Sin respuesta: no se sabe si se aplicó", "No response: it is unknown whether it was applied")), {status: 0, timeout: e.name === "AbortError", uncertain: true});
    if (path === "state" && e.status === undefined) throw Object.assign(new Error(textoSinConexionMaster()), {status: 0, timeout: e.name === "AbortError"});
    if (e.name === "AbortError") throw Object.assign(new Error(L("El master no respondió en ", "The master did not respond within ") + Math.round(API_MS / 1000) + "\u00a0s"), {status: 0, timeout: true});
    throw e;
  } finally { clearTimeout(corte); }
}

// El 500 de un cambio que ya rige en el master pero no quedó guardado: es advertencia, no error.
const aplicadoSinGuardar = (e) => e.status === 500 && /pero no se pudo guardar/.test(e.message);

async function save(path, body, then, conRespuesta = false) {
  const gen = generation, boton = botonPulsado, listo = marcarGuardando();
  // Si el usuario cambió de pantalla durante el guardado, no se vuelve a cargar la que él eligió después.
  // Lo aplicado sin guardar se redibuja como un incierto.
  // Un error queda junto al botón que guardó hasta que salga bien o se descarte; lo escrito no se toca.
  try { const respuesta = await api(path, body); listo(); quitarErrorJunto(boton); toast(T.guardado); if (then && gen === generation) then(conRespuesta ? respuesta : undefined); }
  catch (e) {
    listo();
    const parcial = aplicadoSinGuardar(e);
    errorJunto(boton, e, parcial);
    if ((e.uncertain || parcial) && then && gen === generation) then();
  }
}

let ultimoOk = 0, sinConexion = false, errorActualizacion = null, anclaHora = null, stateRequestSerial = 0, stateAppliedSerial = 0;

const textoSinConexionMaster = () => L("Sin conexión con el master", "No connection to the master") +
  (corteMasterDesde ? L(" desde ", " since ") + corteMasterDesde : "");

// La hora pertenece al dato recibido: no avanza con el reloj durante el corte.
const textoUltimoDatoMaster = () => L("Último dato", "Last data") +
  (horaDelMaster(anclaHora?.time, 0, false) ? " " + horaDelMaster(anclaHora.time, 0, false) : L(" · sin hora", " · no time"));

function pintarDatosSinMaster() {
  document.querySelectorAll("#app .estado-metrica, #app [data-salida-estado]:not([data-confirmacion-manual] *), #app .salidas-resumen .pill").forEach((el) => {
    if (sinConexion) {
      if (!el._datoConMaster) el._datoConMaster = {hijos: [...el.childNodes], clase: el.className, titulo: el.title, oculto: el.hidden};
      el.replaceChildren(textoUltimoDatoMaster());
      const metrica = el.classList.contains("estado-metrica");
      el.className = "";
      if (metrica) el.classList.add("chip", "estado-metrica", "neutral");
      else el.classList.add("pill", "dato-sin-master");
      el.title = textoUltimoDatoMaster();
      el.hidden = false;
    } else if (el._datoConMaster) {
      const antes = el._datoConMaster;
      el.replaceChildren(...antes.hijos); el.className = antes.clase; el.title = antes.titulo; el.hidden = antes.oculto;
      delete el._datoConMaster;
    }
  });
}

let ultimoSondeoMaster = 0, equiposEnLinea = null, camarasDisponibles = true;

function requiereMaster(boton) {
  boton.dataset.requiereMaster = "";
  pintarDisponibilidadMaster(boton);
  return boton;
}

function pintarDisponibilidadMaster(boton) {
  if (sinConexion) {
    if (!boton._sinMaster) boton._sinMaster = {disabled: boton.disabled, title: boton.title};
    boton.disabled = true;
    boton.title = MOTIVO_MASTER;
  } else if (boton._sinMaster) {
    const antes = boton._sinMaster;
    delete boton._sinMaster;
    boton.disabled = antes.disabled;
    boton.title = antes.title;
    if (boton.dataset.order) sincronizarBotonOrden(boton);
    else boton._validator?.refresh();
  }
}

// Estas afirmaciones dependen del último sondeo: durante un corte se suspenden.
function pintarContenidoSinMaster() {
  document.querySelectorAll("[data-vigente-master]").forEach((el) => {
    if (sinConexion) {
      if (el._ocultoAntesMaster === undefined) el._ocultoAntesMaster = el.hidden;
      el.hidden = true;
    } else if (el._ocultoAntesMaster !== undefined) {
      el.hidden = el._ocultoAntesMaster;
      delete el._ocultoAntesMaster;
    }
  });
}
