// Puerto de fábrica de cada tipo de equipo del alta por IP.
const PUERTO_POR_TIPO = {tasmota: 80, shelly: 80, esphome: 80};
// «ip:puerto» o URL pegada («http://ip:puerto/ruta»): la IP queda sola y el puerto va a su campo (el master también lo parte).
function partirIpPuerto(valor) {
  const m = /^\s*(?:https?:\/\/)?([^:/\s]+):(\d{1,5})(?:\/\S*)?\s*$/.exec(valor);
  return m && Number(m[2]) >= 1 && Number(m[2]) <= 65535 ? {host: m[1], puerto: Number(m[2])} : null;
}
// IPv4 de cuatro octetos (0 a 255). El alta va por IP: un nombre no pasa por acá.
function ipValida(valor) {
  const partes = String(valor).trim().split(".");
  return partes.length === 4 && partes.every((x) => /^\d{1,3}$/.test(x) && Number(x) <= 255);
}
// Host vacío: el mismo texto que devuelve el master (equipment_configuration.cpp).
function avisoIpMala(ip) {
  toast(String(ip).trim() ? L("Ingresar una dirección IPv4.", "Enter an IPv4 address.") : L("Falta la IP del equipo", "The device IP is missing"));
}
function puertoValido(valor) {
  const numero = Number(valor);
  return String(valor).trim() !== "" && Number.isInteger(numero) && numero >= 1 && numero <= 65535;
}
// Cuánto espera la web a que el equipo recién agregado conteste (el master lo toca cada 10 s: 15 s alcanzan para un toque).
let ALTA_ESPERA_MS = 15000;
let altaIds = 0;
const idUnico = (base) => base + "-" + (++altaIds);
// «host:puerto» de los altas que agotaron la espera sin contacto: no se dan de alta hasta que contesten.
const sinContacto = new Set();
// «host:puerto» que se están probando: el «Dar de alta» de su tarjeta espera a que termine la prueba (ver tarjeta._sondeo).
const sondeando = new Set();
function sondear(donde, activo) {
  if (activo) sondeando.add(donde); else sondeando.delete(donde);
  document.querySelectorAll("#app [data-device-id]").forEach((t) => t._sondeo?.(donde));
}
// El alta normal es una sonda (devices/probe): el master prueba la dirección con el protocolo elegido y sólo si contesta
// queda la ficha nueva. Lee el resultado en GET devices («probes»). {state: "ok", id} | {state: "no_response" | "other"};
// null: la pantalla cambió. ALTA_ESPERA_MS es el plazo duro de la web (el del master es menor).
async function esperarSonda(host, puerto, driver, estado, gen) {
  const limite = Date.now() + ALTA_ESPERA_MS;
  while (Date.now() < limite) {
    await new Promise((r) => setTimeout(r, 1000));
    if (gen !== generation || !estado.isConnected) return null;
    let lista = null;
    try { lista = await Promise.race([api("devices"), new Promise((r) => setTimeout(r, Math.max(0, limite - Date.now())))]); }
    catch { /* el próximo intento */ }
    if (gen !== generation || !estado.isConnected) return null;
    const propias = (lista?.probes || []).filter((x) => x.host === host && x.port === puerto && x.driver === driver);
    if (!propias.length || propias.some((x) => x.state === "probing")) continue;
    return propias.reduce((a, b) => ((a.age_s ?? 0) <= (b.age_s ?? 0) ? a : b));
  }
  return {state: "no_response"};
}
// Tras el «ok» de la sonda, la ficha espera el catálogo del equipo (unos segundos) para abrirse con sus señales.
async function esperarCatalogo(id, gen) {
  for (let i = 0; i < 8; i++) {
    let d = null;
    try { d = ((await api("devices")).devices || []).find((x) => x.id === id); } catch { /* el próximo intento */ }
    if (gen !== generation) return;
    if (!d || d.inventory?.known !== false || (d.driver !== "esphome" && (d.seen || []).length)) return;
    await new Promise((r) => setTimeout(r, 1000));
  }
}
// Muestra viva de la ficha recién abierta: mientras siga nueva y en pantalla, sus valores se actualizan sin rehacerla.
async function seguirMuestra(id, gen) {
  for (let i = 0; i < 60; i++) {
    await new Promise((r) => setTimeout(r, 2000));
    const tarjeta = [...document.querySelectorAll("#app [data-device-id]")].find((t) => t.dataset.deviceId === id);
    if (gen !== generation || !tarjeta) return;
    let d = null;
    try { d = ((await api("devices")).devices || []).find((x) => x.id === id); } catch { continue; }
    if (!d || d.status !== "new") return;
    tarjeta._muestra?.(d);
  }
}
const TIPOS_ALTA = {esphome: "ESPHome", shelly: "Shelly", tasmota: "Tasmota"};
// Qué hizo la búsqueda automática (mDNS) según el master; sin dato, no se promete nada. Zigbee no pasa por acá.
function textoDescubrimiento(mdns, nuevos) {
  const estado = mdns?.state, edad = Number.isFinite(mdns?.age_s) ? mdns.age_s : null;
  const texto = estado === "off" ? L("desactivada en este master", "turned off on this master")
    : estado === "searching" ? L("buscando…", "searching…")
    : estado === "done" ? L("última pasada hace ", "last pass ") + segs(edad ?? 0) + L(", ", " ago, ")
      + (nuevos ? L("encontró equipos nuevos (abajo)", "found new devices (below)") : L("sin candidatos nuevos", "no new candidates"))
    : L("sin información", "no information");
  return L("Búsqueda automática (mDNS): ", "Automatic search (mDNS): ") + texto + L(". Agregar un equipo por IP. Los Zigbee llegan por MQTT.", ". Add a device by IP. Zigbee devices arrive over MQTT.");
}
// Lo que no contestó: dónde, con qué protocolo y qué probar. El texto va en el aviso del alta; Diagnóstico, al lado.
// La sugerencia nunca nombra el tipo que ya se probó.
function textoSinRespuesta(resultado, donde, driver) {
  const tipo = TIPOS_ALTA[driver] || driver;
  // Un nodo Canopilot es ESPHome: si no responde, sugerir Shelly o Tasmota lo manda a un tipo que no es.
  const otros = driver === "esphome" && resultado !== "other" ? [] : ["shelly", "tasmota"].filter((t) => t !== driver).map((t) => TIPOS_ALTA[t]);
  return (resultado === "other"
    ? L("En ", "At ") + donde + L(" contesta algo que no es un ", " something answers that is not a ") + tipo + "."
    : L("No responde en ", "No response at ") + donde + L(": revisar IP y puerto (¿está prendido?).", ": check the IP and port (is it on?)."))
    + (otros.length ? L(" ¿Es otro tipo de equipo? Probar con ", " Is it another type of device? Try ") + otros.join(L(" o ", " or ")) + "." : "")
    + (driver === "tasmota" ? L(" En Tasmota, además, ejecutar SetOption128 1.", " On Tasmota, also run SetOption128 1.") : "");
}
// Cambiar la dirección de un equipo ya dado de alta: una sonda con replace (devices/probe) en la dirección nueva. Si contesta,
// el master muda el mismo equipo de una vez, con su ID, nombre y enlaces; si no, todo queda como estaba.
// {fin: "ok"} | {fin: "cancelado"} (la pantalla cambió) | {fin: "error", mensaje} (el pedido falló) | {fin: "no", texto} (con la dirección vieja al final).
async function probarDireccionNueva(c, ip, pto, tipo, estado, gen) {
  const donde = ip + ":" + pto;
  try { await api("devices/probe", {driver: tipo, host: ip, port: pto, replace: c.id}); }
  catch (e) { return {fin: "error", mensaje: e.message}; }
  sondear(donde, true);
  let resultado;
  try { resultado = await esperarSonda(ip, pto, tipo, estado, gen); }
  finally { sondear(donde, false); }
  if (resultado === null) return {fin: "cancelado"};
  if (resultado.state === "ok") return {fin: "ok"};
  const sigue = L(" El equipo sigue como estaba, en ", " The device stays as it was, at ") + c.host + ":" + c.port + ".";
  return {fin: "no", texto: (resultado.state === "other" ? textoSinRespuesta("other", donde, tipo)
    : resultado.state === "different" ? L("En ", "At ") + donde + L(" contesta un nodo de otro tipo: no es este equipo.", " a node of another type answers: it is not this device.")
    : resultado.state === "error" ? L("Contestó, pero el master no pudo guardar el cambio.", "It answered, but the master could not save the change.")
    : L("No responde en ", "No response at ") + donde + L(": revisar IP y puerto.", ": check the IP and port.")) + sigue};
}
// pedido: lo que pidió Estado («clima», «potencia», «riego»). ids: los que ya existen, para nombrar sin chocar.
// mdns: lo que el master informa del descubrimiento (GET devices); nuevos: cuántos equipos nuevos hay en la lista.
function manualAdd(alAgregar = () => go(), {pedido = null, ids = () => [], alContacto = () => {}, mdns = null, nuevos = 0} = {}) {
  const tipoInicial = "esphome";
  const driver = select(DRIVERS, tipoInicial);
  const host = text("");
  const puerto = h("input", {type: "number", min: "1", max: "65535", step: "1", value: PUERTO_POR_TIPO[tipoInicial]});
  // Nombre vacío: uno por tipo y número libre («clima1» se ve «Clima 1»), nunca la IP.
  const nombreLibre = () => {
    const base = pedido === "clima" || pedido === "potencia" ? pedido : driver.value === "esphome" ? "equipo" : "enchufe", usados = new Set(ids());
    let n = 1;
    while (usados.has(base + n)) n++;
    return base + n;
  };
  const id = text("", nombreLibre());
  const estado = h("div", {role: "status", class: "mute", "data-alta-estado": "", id: idUnico("alta-estado"), hidden: true});
  // La nota de Tasmota sólo importa cuando se elige Tasmota.
  const notaTasmota = h("p", {class: "mute nota-tasmota"}, L("Tasmota no se anuncia solo. En Tasmota 15.5 o más nuevo, ejecutar SetOption128 1 en su consola para que acepte órdenes.", "Tasmota does not announce itself. On Tasmota 15.5 or newer, run SetOption128 1 in its console so it accepts commands."));
  // Cambiar el tipo cambia el puerto de fábrica, salvo que el usuario ya haya escrito otro.
  let tipoAntes = tipoInicial;
  notaTasmota.hidden = tipoInicial !== "tasmota";
  driver.addEventListener("change", () => {
    notaTasmota.hidden = driver.value !== "tasmota";
    id.placeholder = nombreLibre();
    if (Number(puerto.value) === PUERTO_POR_TIPO[tipoAntes]) puerto.value = PUERTO_POR_TIPO[driver.value] ?? 80;
    tipoAntes = driver.value;
  });
  const partir = () => { const p = partirIpPuerto(host.value); if (p) { host.value = p.host; puerto.value = p.puerto; } };
  host.addEventListener("change", partir);
  // Un dato inválido o una dirección que no contestó: el campo queda marcado, con su mensaje asociado y el foco.
  // Volver a escribir lo desmarca. El aviso de IP también lo usa «Corregir dirección».
  const avisoIp = h("p", {class: "warning", "data-alta-ip-aviso": "", id: idUnico("alta-ip"), hidden: true}, L("Ingresar una dirección IPv4.", "Enter an IPv4 address."));
  const avisoPuerto = h("p", {class: "warning", "data-alta-puerto-aviso": "", id: idUnico("alta-puerto"), hidden: true});
  const campoIp = field("IP", host);
  campoIp.append(avisoIp);
  const campoPuerto = field(L("Puerto", "Port"), puerto);
  campoPuerto.append(avisoPuerto);
  const desmarcar = (campo) => { campo.removeAttribute("aria-invalid"); campo.removeAttribute("aria-describedby"); };
  const marcar = (campo, aviso, texto) => {
    if (aviso === avisoIp || aviso === avisoPuerto) { if (texto) aviso.textContent = texto; aviso.hidden = false; }
    campo.setAttribute("aria-invalid", "true");
    campo.setAttribute("aria-describedby", aviso.id);
    campo.focus();
  };
  host.addEventListener("input", () => { avisoIp.hidden = true; desmarcar(host); });
  puerto.addEventListener("input", () => { avisoPuerto.hidden = true; desmarcar(puerto); });
  driver.addEventListener("change", () => desmarcar(driver));
  // IP y puerto del formulario; null si alguno no sirve (queda marcado).
  const direccionValida = () => {
    partir();
    const ip = val(host).trim(), puertoEscrito = val(puerto);
    if (!ipValida(ip)) { avisoIpMala(ip); marcar(host, avisoIp, ip ? L("Ingresar una dirección IPv4.", "Enter an IPv4 address.") : L("Falta la IP del equipo", "The device IP is missing")); return null; }
    if (!puertoValido(puertoEscrito)) {
      const texto = L("El puerto tiene que ser un entero entre 1 y 65535.", "The port must be a whole number between 1 and 65535.");
      toast(texto); marcar(puerto, avisoPuerto, texto); return null;
    }
    return {ip, pto: Number(puertoEscrito)};
  };
  // «Corregir dirección»: el alta pasa a ser del equipo que ya está (mismo ID y nombre). Nada se toca hasta que la dirección nueva responda.
  let corrigiendo = null, probando = false;
  const cancelarCorreccion = h("button", {type: "button", class: "ghost", hidden: true, "data-alta-cancelar-correccion": "", onclick: () => alAgregar()}, L("Cancelar", "Cancel"));
  const botonAgregar = h("button", {class: "ghost", onclick: async () => {
    if (corrigiendo) { corregirDireccion(); return; }
    if (probando) return;  // un doble clic no abre otra sonda
    const dir = direccionValida();
    if (!dir) return;
    // Sin nombre escrito, el id es «clima1» y el rótulo «Clima 1»: nunca la IP.
    const escrito = val(id).trim(), nombre = escrito || nombreLibre(), rotuloAlta = escrito || nombreClave(nombre), {ip, pto} = dir, tipo = val(driver), gen = generation, donde = ip + ":" + pto;
    probando = true; botonAgregar.disabled = true;
    estado.hidden = false; estado.className = "mute";
    estado.textContent = L("Probando la conexión con ", "Testing the connection to ") + donde + L(" como ", " as ") + (TIPOS_ALTA[tipo] || tipo) + "…";
    let resultado = null;
    try {
      // Sin nombre escrito, el master lo nombra por su tipo cuando contesta («Potencia 1»); si no lo sabe, queda este.
      await api("devices/probe", {driver: tipo, host: ip, port: pto, id: nombre, label: rotuloAlta, ...(escrito ? {} : {auto_name: true})});
      resultado = await esperarSonda(ip, pto, tipo, estado, gen);
    } catch (e) { estado.className = "notice warning"; estado.textContent = e.message; }
    finally { probando = false; botonAgregar.disabled = false; }
    if (!resultado) return;
    if (resultado.state === "ok") {
      // El equipo ya entró: el formulario queda listo para el próximo (otro clic no vuelve a probar la misma dirección).
      det._limpiar();
      if (pintarPendiente) pintarPendiente();  // vaciar el formulario por código no repinta «Cambios sin guardar»
      // Hasta que el master lea sus señales (hasta 8 s) el equipo no entra en la lista: que no parezca que no pasó nada.
      estado.textContent = L("Conectado: ", "Connected: ") + donde + L(". Leyendo sus señales…", ". Reading its signals…");
      await esperarCatalogo(resultado.id, gen);
      if (gen !== generation) return;
      estado.textContent = L("Conectado: ", "Connected: ") + donde;
      await Promise.resolve(alAgregar()).catch(() => {});
      const tarjeta = [...document.querySelectorAll("#app [data-device-id]")].find((t) => t.dataset.deviceId === resultado.id);
      if (tarjeta) { added(tarjeta); seguirMuestra(resultado.id, gen); }
      return;
    }
    estado.className = "notice warning";
    estado.replaceChildren(h("p", {}, textoSinRespuesta(resultado.state, donde, tipo)),
      h("a", {class: "btn ghost chico", href: hashAncla("ajustes", "diagnostico")}, L("Ver Diagnóstico", "See Diagnostics")));
    if (resultado.state === "other") marcar(driver, estado); else marcar(puerto, estado);
  }}, L("Agregar", "Add"));
  // Opción avanzada: preparar un equipo todavía apagado. Queda «pendiente de contacto», sin funciones hasta que conteste.
  const botonSinContacto = h("button", {type: "button", class: "ghost", "data-alta-sin-contacto": "", onclick: () => {
    const dir = direccionValida();
    if (!dir) return;
    const escrito = val(id).trim(), nombre = escrito || nombreLibre();
    save("devices/add", {driver: val(driver), host: dir.ip, port: dir.pto, id: nombre, label: escrito || nombreClave(nombre)}, () => { recien = nombre; alAgregar(); });
  }}, L("Agregar sin contacto", "Add without contact"));
  const avanzado = h("details", {class: "alta-sin-contacto"}, h("summary", {}, L("Avanzado", "Advanced")),
    h("p", {class: "mute"}, L("Para un equipo todavía apagado: queda pendiente de contacto y sin funciones hasta que conteste.", "For a device that is still off: it stays pending contact and without functions until it answers.")),
    botonSinContacto);
  const notaCorreccion = h("p", {class: "mute", "data-alta-corrigiendo": "", hidden: true});
  // Prueba la dirección nueva sin tocar el equipo: una sonda con replace. Si contesta, el master muda el mismo equipo de una vez,
  // con su ID, nombre y enlaces; si no contesta o contesta un nodo de otro tipo, todo queda como estaba.
  const corregirDireccion = async () => {
    partir();
    const c = corrigiendo, ip = val(host).trim(), puertoEscrito = val(puerto), pto = Number(puertoEscrito), tipo = val(driver), gen = generation, donde = ip + ":" + pto;
    const ipMal = !ipValida(ip);
    avisoIp.hidden = !ipMal;
    if (ipMal) { avisoIpMala(ip); return; }
    if (!puertoValido(puertoEscrito)) { toast(L("El puerto tiene que ser un entero entre 1 y 65535.", "The port must be a whole number between 1 and 65535.")); return; }
    if (ip === c.host && pto === c.port && tipo === c.driver) { toast(L("Es la dirección que ya tiene: cambiar la IP o el puerto.", "That is the address it already has: change the IP or the port.")); return; }
    const ocupado = (si) => { botonAgregar.disabled = si; cancelarCorreccion.disabled = si; };
    ocupado(true);
    estado.hidden = false; estado.className = "mute";
    estado.textContent = L("Probando la conexión con ", "Testing the connection to ") + donde + "…";
    // La misma sonda del alta (devices/probe): no recibe órdenes ni deja ficha si no contesta con su protocolo.
    const r = await probarDireccionNueva(c, ip, pto, tipo, estado, gen);
    if (r.fin === "cancelado") return;
    if (r.fin === "error") { ocupado(false); estado.hidden = true; toast(r.mensaje); return; }
    if (r.fin === "no") {
      ocupado(false);
      estado.className = "notice warning";
      estado.textContent = r.texto;
      alContacto();
      return;
    }
    toast(L("Dirección corregida: ", "Address updated: ") + donde);
    alAgregar();
  };
  const descubrimiento = h("p", {class: "mute", "data-mdns": ""}, textoDescubrimiento(mdns, nuevos));
  const det = h("details", {class: "card alta-editor", open: pedido === "clima" || pedido === "potencia" || pedido === "riego"}, sumFlecha(L("Agregar equipo", "Add device")),
    descubrimiento,
    notaCorreccion,
    h("div", {class: "grid3"}, field(L("Tipo", "Type"), driver), campoIp, campoPuerto, field(L("Nombre", "Name"), id)),
    notaTasmota,
    h("div", {class: "row"}, botonAgregar, cancelarCorreccion),
    estado,
    avanzado);
  det._mdns = (m, n) => { descubrimiento.textContent = textoDescubrimiento(m, n); };
  det._parte = "alta";
  det._collect = () => [val(host), val(puerto), val(id)];  // el tipo no cuenta: tocarlo solo no es un cambio sin guardar
  det._aviso = (a) => det.querySelector("summary").after(a);
  det._limpiarEstado = () => { estado.hidden = true; estado.replaceChildren(); };
  // Tras un alta que anduvo, IP y nombre quedan limpios; el tipo y su puerto se mantienen (se suelen agregar varios del mismo tipo).
  det._limpiar = () => {
    if (corrigiendo) {
      corrigiendo = null; id.readOnly = false; notaCorreccion.hidden = true; cancelarCorreccion.hidden = true; cancelarCorreccion.disabled = false;
      botonAgregar.disabled = false; botonAgregar.textContent = L("Agregar", "Add"); det._limpiarEstado();
    }
    host.value = ""; id.value = ""; puerto.value = PUERTO_POR_TIPO[driver.value] ?? 80; id.placeholder = nombreLibre();
  };
  // «Corregir dirección» de un equipo nuevo o mudo: el alta se abre con su IP, puerto, tipo e ID (el ID no se cambia).
  det._corregir = (d) => {
    corrigiendo = {id: d.id, label: d.label || "", host: d.host, port: d.port, driver: d.driver};
    host.value = d.host; puerto.value = d.port; driver.value = d.driver; tipoAntes = d.driver; id.value = d.id; id.readOnly = true;
    notaTasmota.hidden = d.driver !== "tasmota"; avisoIp.hidden = true; det._limpiarEstado();
    notaCorreccion.textContent = L("Corrigiendo la dirección de ", "Fixing the address of ") + (d.label || nombreClave(d.id)) + L(": el equipo no se toca hasta que la dirección nueva responda.", ": the device is not touched until the new address responds.");
    notaCorreccion.hidden = false; cancelarCorreccion.hidden = false; cancelarCorreccion.disabled = false;
    botonAgregar.disabled = false; botonAgregar.textContent = L("Probar y cambiar dirección", "Test and change address");
    det.open = true; det.scrollIntoView?.({block: "start"}); host.focus({preventScroll: true});
  };
  return det;
}
