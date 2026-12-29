const DRIVERS = {tasmota: "Tasmota", shelly: "Shelly", esphome: "ESPHome"};
// Tipo de una entidad del equipo (switch/Salida 1 es una salida), para el subtítulo de su fila.
const TIPOS_ENTIDAD = {switch: L("Salida", "Output"), light: L("Luz", "Light"), climate: L("Clima", "Climate"), sensor: "Sensor", binary_sensor: L("Sensor on/off", "On/off sensor"), text_sensor: L("Texto", "Text"), fan: L("Ventilador", "Fan"), select: "Selector", number: L("Ajuste", "Setting")};
// Opciones especiales (no son rol) que admite cada tipo de fila.
function especialesFila(fila) {
  if (fila === "comun" || fila === "luz") return [OPCION_NO_USO, OPCION_SIN_FUNCION];
  if (fila === "gas") return [OPCION_NO_USO];
  if (fila === "lamparas") return [OPCION_ALIMENTACION, OPCION_NO_USO];
  return [];
}
// Enlace de una salida con la función elegida. Un previo conserva clave, rótulo y regulable; "apagar sin dueño" sólo se conserva si el rol no cambió.
// proteccion: la tilde «Protección del compresor»; sólo viaja con un rol de compresor (el master la vuelve a poner en otro rol).
function enlaceSalida(id, entity, valor, previo, regulable, familia, proteccion) {
  const base = {entity, key: previo?.key || id + "/" + slugEntidad(entity)};
  let link;
  if (!valor || valor === OPCION_NO_USO) link = {...base, role: "", apagar_sin_dueno: true};
  else if (valor === OPCION_SIN_FUNCION || valor === OPCION_ALIMENTACION || valor === OPCION_LAMPARA) link = {...base, role: "", apagar_sin_dueno: false};
  else link = {...base, role: valor, funcion: valor, apagar_sin_dueno: previo?.role === valor ? previo.apagar_sin_dueno !== false : familia !== "aire"};
  if (valor === OPCION_NO_USO) link.no_use = true;
  else if (previo?.no_use === true) link.no_use = false;
  if (previo?.label !== undefined) link.label = previo.label;
  if (previo?.dimmable !== undefined) link.dimmable = previo.dimmable;
  if (typeof regulable === "boolean") link.dimmable = regulable;
  if (ROLES_COMPRESOR.includes(link.role)) {
    if (previo?.protection !== undefined) link.protection = previo.protection;
    if (typeof proteccion === "boolean") link.protection = proteccion;
  }
  return link;
}
// Valor del selector al reabrir un enlace guardado. Lo que la fila no admite no se reabre: queda vacío y, si hay rol, se informa en "antes".
function valorReabrir(link, familia, fila, admitidos) {
  if (!link || !["comun", "luz", "gas", "lamparas"].includes(fila)) return {valor: ""};
  const role = link.role || "";
  if (!role) {
    if (link.apagar_sin_dueno !== false) return {valor: OPCION_NO_USO};
    if (fila === "gas") return {valor: "", motivo: L("Configuración anterior no admitida en esta salida de gas", "Previous setting not allowed on this gas output")};
    return {valor: fila === "lamparas" ? OPCION_ALIMENTACION : OPCION_SIN_FUNCION};
  }
  const r = fila === "gas" && role === "co2" ? "co2_valvula" : role;
  const lista = Array.isArray(admitidos) ? admitidos : rolesSalida(familia, fila);
  return lista.includes(r) ? {valor: r} : {valor: "", antes: role};
}
// «Potencia»: un equipo ESPHome cuyos ajustes traen el contacto de sus salidas (switch/Salida N NC). No sale del nombre.
function esPotencia(d) {
  return d?.driver === "esphome" && (d.settings || []).some((s) => /^switch\/Salida \d+ NC$/.test(s?.entity || ""));
}
// Borne de switch/Salida N (el CHN de la placa), o null.
function canalDe(entity) {
  const m = /^switch\/Salida (\d+)$/.exec(entity || "");
  return m ? Number(m[1]) : null;
}
// La función de una salida dentro de su equipo, para «CHN · función»: el nombre escrito o el rol. El CHN ya la distingue.
const funcionDeSalida = (l) => rotulo(l) || (l?.role && l.role !== "otro" ? nombreClave(l.role) : "");
const ajusteDeEquipo = (d, entity) => (d.settings || []).find((s) => s.entity === entity);
// La Potencia con bloque Luz: el grupo «Lámparas» y el dimmer «Luces dim» entre sus salidas, y la pertenencia de cada CH al grupo
// (switch/Salida N en Lámparas). Sin esos ajustes ningún CH puede ser Lámpara y la fila «Lámparas» sigue a la vista.
const conBloqueLuz = (d, entidades) => esPotencia(d) && entidades.includes("switch/Lámparas") && entidades.includes("light/Luces dim") &&
  (d.settings || []).some((s) => /^switch\/Salida \d+ en Lámparas$/.test(s?.entity || ""));
// Los ajustes de la Luz que se mueven de Avanzado al bloque Luz del editor.
const AJUSTE_ESCALONAR = /^escalonar l[aá]mparas$/i, AJUSTE_ESPERA_LAMPARAS = /^espera entre l[aá]mparas$/i;
function separarDispositivos(respuesta) {
  const devices = Array.isArray(respuesta?.devices) ? respuesta.devices : [];
  const idsConocidos = new Set(devices.filter((d) => typeof d?.id === "string").map((d) => d.id));
  // La API vieja omite retained. Proyectamos el DTO a id/reason y no pasamos el JSON retenido a la UI.
  const retained = (Array.isArray(respuesta?.retained) ? respuesta.retained : [])
    .filter((r) => typeof r?.id === "string" && r.id.length > 0 && typeof r.reason === "string" && !idsConocidos.has(r.id))
    .map((r) => ({id: r.id, reason: r.reason}));
  // Nombres dados de baja: el master no los vuelve a aceptar como nuevos hasta que el usuario los vuelva a agregar.
  const decommissioned = (Array.isArray(respuesta?.dados_de_baja) ? respuesta.dados_de_baja : [])
    .filter((n) => typeof n === "string" && n.length > 0);
  return {devices, retained, decommissioned};
}

// Dados de baja: un nombre por fila. Volver a agregar lo saca de la lista; el equipo entra como nuevo cuando anuncia.
function tarjetaBajas(nombres, refrescar) {
  const filas = nombres.map((nombre) => {
    const volver = h("button", {class: "ghost chico", type: "button", onclick: async () => {
      volver.disabled = true;
      await save("devices/restore", {name: nombre}, () => refrescar());
      volver.disabled = false;
    }}, L("Volver a agregar", "Add again"));
    const idInterno = /^cp-[a-z0-9]+(?:[-_][a-z0-9]+)*$/i.test(nombre);
    return h("div", {class: "equipo-dado-de-baja"}, idInterno
      ? h("div", {}, L("Equipo sin nombre", "Unnamed device"), h("span", {class: "mute id-baja"}, nombre))
      : h("span", {}, nombre), volver);
  });
  return h("div", {class: "lista"}, filaPlegable(L("Dados de baja (", "Removed (") + nombres.length + ")", null, {"data-dados-de-baja": ""},
    h("p", {class: "mute"}, L("Si vuelven a anunciarse, no entran solos.", "If they announce themselves again, they do not come back in on their own.")), ...filas));
}

function avisoReferenciasRevision(respuesta) {
  const revision = respuesta?.review;
  if (revision && (revision.rules || revision.tasks)) toast(L("Revisar: ", "Review: ") + (revision.rules || 0) + L(" reglas y ", " rules and ") + (revision.tasks || 0) + L(" tareas. Quedaron bloqueadas por el cambio de función.", " tasks. They were blocked by the function change."));
}

function impactoQuitarEquipo(d, virtuales = [], dependientes) {
  const impacto = d.remove_impact;
  const nombres = (refs) => (refs || []).map((r) => nombreFabrica(r.name || r.id)).join(", ");
  const virtualesPorId = new Map(virtuales.map((v) => [v.id, v.name || v.id]));
  return h("div", {class: "notice", "data-remove-impact": d.id},
    h("b", {}, L("Al quitar este equipo", "When removing this device")),
    impacto ? h("div", {},
      h("p", {}, L("Señales: ", "Signals: ") + ((impacto.signals || []).join(", ") || L("ninguna", "none"))),
      h("p", {}, L("Salidas: ", "Outputs: ") + ((impacto.outputs || []).join(", ") || L("ninguna", "none"))),
      h("p", {}, L("Virtuales afectados: ", "Affected virtual sensors: ") + ((impacto.virtuals || []).map((id) => virtualesPorId.get(id) || id).join(", ") || L("ninguno", "none"))),
      impacto.tasks?.length ? h("p", {}, L("Tareas afectadas: ", "Affected tasks: ") + nombres(impacto.tasks)) : null,
      impacto.shortcuts?.length ? h("p", {}, L("Atajos afectados: ", "Affected shortcuts: ") + nombres(impacto.shortcuts)) : null)
      : h("p", {}, L("No se pudo consultar el impacto sobre las referencias.", "The impact on references could not be checked.")),
    dependientes === undefined ? null : dependientes === null
      ? h("p", {class: "mute", "data-quitar-dependientes": ""}, L("No se pudieron consultar los ambientes ni las reglas que dependen de este equipo.", "The climates and rules that depend on this device could not be checked."))
      : h("div", {"data-quitar-dependientes": ""},
        h("p", {}, L("Ambientes que dependen de él: ", "Climates that depend on it: ") + (dependientes.ambientes.join(", ") || L("ninguno", "none"))),
        h("p", {}, L("Reglas que dependen de él: ", "Rules that depend on it: ") + (dependientes.reglas.join(", ") || L("ninguna", "none")))),
    h("p", {}, L("Se conservan el historial y las configuraciones que lo referencian. Sus puntos quedarán ausentes hasta corregirlos o volver a agregar el equipo.", "History and configurations referencing it are kept. Their points will be absent until corrected or the device is added again.")));
}

// «switch/Salida 2» -> «Salida 2»: el borne como lo nombra el equipo, sin el tipo crudo de ESPHome.
const borneDe = (entidad) => entidad.slice(entidad.indexOf("/") + 1);
function inventarioEquipo(d, refrescar) {
  const inv = d.inventory;
  if (!inv?.known) return null;
  const nuevas = inv.added || [], ausentes = inv.missing || [];
  if (!nuevas.length && !ausentes.length) return null;
  const limpiar = ausentes.length && !inv.collecting ? quitarBoton(L("Limpiar señales ausentes", "Clean up absent signals"), () => save("devices/prune", {id: d.id}, (respuesta) => { refrescar(); avisoReferenciasRevision(respuesta); }, true)) : null;
  if (limpiar) limpiar.dataset.pruneMissing = "";
  return h("div", {class: "sub", "data-device-inventory": d.id},
    h("h3", {}, L("Cambios de señales del equipo", "Device signal changes")),
    nuevas.length ? h("p", {"data-inventory-added": ""}, L("Aparecieron: ", "Appeared: ") + nuevas.map(borneDe).join(", ")) : null,
    ausentes.length ? h("p", {"data-inventory-missing": ""}, L("Ausentes: ", "Absent: ") + ausentes.map((e) => borneDe(e) + L(" (no existe)", " (does not exist)")).join(", ")) : null,
    inv.collecting ? h("p", {class: "mute"}, L("Consultando las señales actuales; esperar a que termine para limpiar.", "Checking the current signals; wait for completion before cleanup.")) : null,
    ausentes.length ? h("p", {class: "mute"}, L("Puede pasar después de cambiar el firmware o reemplazar el equipo en la misma IP. Limpiar quita sólo los enlaces ausentes y conserva el historial y sus referencias.", "This can happen after changing firmware or replacing the device at the same IP. Cleanup removes only absent links and keeps history and references.")) : null,
    limpiar);
}

function tarjetaRetenida(d, refrescar) {
  let confirmado = false, enviando = false, bajaConfirmada = false;
  const estado = h("p", {class: "mute", role: "status", "data-retained-state": ""});
  const mostrarBajaConfirmada = () => {
    estado.textContent = L("Baja confirmada; falta actualizar la lista.", "Removal confirmed; the list still has to be refreshed.");
    boton.textContent = L("Actualizar lista", "Refresh list");
  };
  const actualizar = async () => {
    if (enviando) return;
    enviando = true; boton.disabled = true;
    try {
      await refrescar();
    } catch (e) {
      estado.textContent = L("Baja confirmada; no se pudo actualizar la lista.", "Removal confirmed; the list could not be refreshed.");
      boton.disabled = false;
      toast(L("La baja ya fue confirmada. ", "The removal was already confirmed. ") + e.message);
    } finally { enviando = false; if (boton.isConnected && bajaConfirmada) boton.disabled = false; }
  };
  const boton = h("button", {class: "danger", type: "button", onclick: async () => {
    if (enviando) return;
    if (bajaConfirmada) { await actualizar(); return; }
    if (!confirmado) { confirmado = true; boton.textContent = L("Confirmar: quitar ", "Confirm: remove ") + nombreEquipo(d); return; }
    enviando = true; boton.disabled = true;
    let ack = false;
    try {
      await api("devices/remove", {id: d.id});
      ack = true;
      bajaConfirmada = true;
      mostrarBajaConfirmada();
      toast(L("Baja confirmada; actualizando lista.", "Removal confirmed; refreshing the list."));
    } catch (e) {
      confirmado = false; boton.disabled = false; boton.textContent = L("Quitar equipo no reconocido", "Remove unrecognized device");
      estado.textContent = "";
      toast(e.message);
    } finally { enviando = false; }
    if (ack) await actualizar();
  }}, L("Quitar equipo no reconocido", "Remove unrecognized device"));
  const motivo = d.reason === "driver desconocido" ? L("No se reconoce cómo comunicarse con este equipo", "It is not known how to talk to this device") : d.reason;
  return h("div", {class: "card", "data-retained-id": d.id},
    h("h2", {}, L("Equipo no reconocido", "Unrecognized device")),
    h("p", {}, h("strong", {}, d.id)),
    h("p", {class: "mute"}, motivo), estado, boton);
}

// En PC, la lista a la izquierda y al lado el cuerpo del equipo (o sensor virtual) abierto. El cuerpo sigue dentro de su
// <details>: el estilo lo ubica en la columna derecha y acá se cuida que haya uno solo abierto, siempre uno, y que la
// página tenga su alto. En pantallas angostas cada fila se abre en el lugar.
function panelDeEquipos(caja, sigue) {
  const ancho = matchMedia("(min-width:1180px)");
  const filas = () => [...caja.querySelectorAll("details:is(.equipo,.virtual)")];
  const activo = () => ancho.matches && caja.isConnected;
  const soloUna = (fila) => { for (const x of filas()) if (x !== fila && x.open) x.open = false; };
  const medir = () => {
    const cuerpo = activo() ? filas().find((x) => x.open)?.querySelector(":scope > .panel-cuerpo") : null;
    caja.style.minHeight = cuerpo ? cuerpo.offsetHeight + "px" : "";
  };
  const alto = new ResizeObserver(medir);
  const acomodar = () => {
    if (!activo()) return medir();
    const todas = filas(), abiertas = todas.filter((x) => x.open);
    if (abiertas.length > 1) soloUna(abiertas[0]);
    else if (!abiertas.length && todas.length) todas[0].open = true;
    alto.disconnect();
    todas.forEach((x) => { const cuerpo = x.querySelector(":scope > .panel-cuerpo"); if (cuerpo) alto.observe(cuerpo); });
    medir();
  };
  caja.addEventListener("click", (ev) => {
    const resumen = ev.target.closest("summary"), fila = resumen?.parentElement;
    if (!activo() || !fila?.matches("details:is(.equipo,.virtual)")) return;
    // La fila elegida no se cierra: al lado siempre hay un equipo.
    if (fila.open) ev.preventDefault(); else soloUna(fila);
    if (caja.getBoundingClientRect().top < 0) caja.scrollIntoView({block: "start"});
  });
  // Abierta por un enlace o por el alta: también cierra a las otras.
  caja.addEventListener("toggle", (ev) => {
    if (!activo() || !ev.target.open || !ev.target.matches("details:is(.equipo,.virtual)")) return;
    soloUna(ev.target);
    const cuerpo = ev.target.querySelector(":scope > .panel-cuerpo");
    if (cuerpo) alto.observe(cuerpo);
    medir();
  }, true);
  const alCambiar = () => { if (sigue()) acomodar(); else { ancho.removeEventListener("change", alCambiar); alto.disconnect(); } };
  ancho.addEventListener("change", alCambiar);
  return acomodar;
}

async function dispositivos(gen = generation) {
  // Dentro de esta visita, virtuals repone con lo último que llegó; sin dato previo (o tras guardar, sinRespaldo) se re-lanza.
  // Nunca [] : el editor de virtuales guardaría una lista vacía.
  let ultimosVirtuales = null;
  const cargarContextoReferencias = async (sinRespaldo = false) => {
    const [state, config, rules, data, virtuales, programas, alertas] = await Promise.all([
      api("state").catch(() => null), api("controllers").catch(() => null), api("rules").catch(() => null), api("data").catch(() => ({keys: []})),
      api("virtuals").then((v) => (ultimosVirtuales = v), (e) => { if (!sinRespaldo && ultimosVirtuales) return ultimosVirtuales; throw e; }),
      api("irrigation/programs").catch(() => null), api("alerts").catch(() => null)
    ]);
    return {state, controllers: config && Array.isArray(config.controllers) ? config.controllers : null,
      rules: rules && Array.isArray(rules.rules) ? rules.rules : null, keys: Array.isArray(data.keys) ? data.keys : [], virtuals: virtuales.virtuals || [],
      programs: programas && Array.isArray(programas.zones) ? programas.zones : null, alerts: alertas && Array.isArray(alertas.active) ? alertas.active : []};
  };
  const respuestaEquipos = await api("devices");
  const {devices, retained, decommissioned} = separarDispositivos(respuestaEquipos);
  const [room, contexto] = await Promise.all([api("room"), cargarContextoReferencias()]);
  let roomActual = room, contextoActual = contexto, listaActual = devices, retenidosActuales = retained, bajasActuales = decommissioned;
  if (gen !== generation) return;
  // #dispositivos/<id>: la vista propia de un equipo, sólo su tarjeta y abierta. Un id ilegible sigue como ancla ausente del listado.
  const partesRuta = rutaActual.split("/");
  let idVista = partesRuta.length > 1 ? segmentoDe(partesRuta[1]) ?? null : null;
  // Cada equipo y el alta tienen su parte: un cambio sin guardar enciende su aviso y pregunta al salir de Dispositivos.
  // Guardar un equipo, quitarlo o darlo de alta rehace sólo lo que cambió: una tarjeta con edición sin guardar sigue como está.
  // «Conectá tu primer Clima» abre el alta con ?alta=clima: arranca en ESPHome y nombra «clima1». El alta arranca siempre en ESPHome.
  const pedidoAlta = new URLSearchParams(location.hash.split("?")[1] || "").get("alta");
  const alta = manualAdd(() => { alta._limpiar(); vig.guardado("alta"); return refrescar(); }, {pedido: pedidoAlta,
    ids: () => listaActual.map((d) => d.id), alContacto: () => refrescar(undefined, true).catch(() => {}),
    mdns: respuestaEquipos?.mdns, nuevos: devices.filter((d) => d.status === "new").length});
  // Un punto de un equipo confirmado entra aunque todavía no haya mandado su primera muestra: el editor lo ofrece
  // «esperando datos» y, cuando llega, el sondeo lo repinta (refrescarSalidas).
  const puntosVirtuales = (refs) => {
    const sensores = refs.state?.sensors || [], vistos = new Set(sensores.map((x) => x.key));
    const esperando = listaActual.filter((d) => d.status !== "new").flatMap((d) => (d.links || []).map((l) => l.key))
      .filter((k) => typeof k === "string" && !vistos.has(k)).map((key) => ({key, value: null}));
    return knownPoints([...sensores, ...esperando], refs.virtuals,
      [...(refs.controllers || []).flatMap((c) => c.source?.points || []), ...refs.virtuals.flatMap((v) => v.points)]);
  };
  const firmaPuntos = (refs) => JSON.stringify(puntosVirtuales(refs).map((p) => [p.point, p.live]));
  let puntosAceptados = null;
  let virtualesAceptados = JSON.stringify(contexto.virtuals);
  let virt = virtualsCard(contexto.virtuals, puntosVirtuales(contexto), recargarVirtuales);
  puntosAceptados = firmaPuntos(contexto);
  const vig = vigilar(null, {alta: alta._collect, virtuales: () => virt._collect()});
  const avisoVirtuales = vig.aviso("virtuales");
  virt._aviso(avisoVirtuales);
  const barra = barraGuardar({hay: () => vig.sucio("virtuales"), aviso: () => vig.aviso("virtuales"), observar: vig.observar},
    () => virt._guardar(), () => virt._refresh());
  const actualizarVirtuales = (refs) => {
    if (vig.sucio("virtuales") || JSON.stringify(refs.virtuals) === virtualesAceptados) return;
    virtualesAceptados = JSON.stringify(refs.virtuals);
    virt = virtualsCard(refs.virtuals, puntosVirtuales(refs), recargarVirtuales);
    virt._aviso(avisoVirtuales); vig.guardado("virtuales");
  };
  async function recargarVirtuales(enviado) {
    vig.guardado("virtuales", enviado);
    const refs = await cargarContextoReferencias(true);
    if (gen !== generation) return;
    contextoActual = refs;
    // Sólo el guardado de virtuales reconstruye su editor; los equipos con borrador siguen montados.
    virtualesAceptados = JSON.stringify(refs.virtuals);
    if (!vig.sucio("virtuales")) {
      virt = virtualsCard(refs.virtuals, puntosVirtuales(refs), recargarVirtuales);
      virt._aviso(avisoVirtuales); vig.guardado("virtuales");
    }
    pintar(listaActual, roomActual, refs, retenidosActuales);
  }
  let solicitudSalidas = 0;
  async function refrescarSalidas(mostrarError = true) {
    const solicitud = ++solicitudSalidas;
    let st;
    try { st = await api("state"); }
    catch {
      if (mostrarError && gen === generation && solicitud === solicitudSalidas) toast(L("No se pudo consultar la confirmación del equipo", "Could not check the device confirmation"));
      return;
    }
    if (gen !== generation || solicitud !== solicitudSalidas) return;
    contextoActual.state = st;
    tarjetas.forEach((t) => t._actualizarSalidas(st, !mostrarError));
    // Llegó la primera muestra de un punto: el editor de virtuales la ofrece sin esperar a salir y volver.
    const firma = firmaPuntos(contextoActual);
    if (firma !== puntosAceptados && virt.isConnected && !vig.sucio("virtuales") && sondeoPuedeRepintar(gen)) {
      puntosAceptados = firma;
      const restaurar = conservarVistaApp($("#app")), viejo = virt;
      virt = virtualsCard(contextoActual.virtuals, puntosVirtuales(contextoActual), recargarVirtuales);
      viejo.replaceWith(virt);
      virt._aviso(avisoVirtuales); vig.guardado("virtuales");
      restaurar();
    }
  }
  alta._aviso(vig.aviso("alta"));
  const tarjetas = new Map();  // "equipo:<id>" -> su tarjeta en pantalla
  const listaEquipos = h("div", {class: "lista"}), columnaEquipos = h("div", {}), columnaExtras = h("div", {});
  const columnas = h("div", {class: "dos-columnas con-panel"}, columnaEquipos, columnaExtras);
  const acomodarPanel = panelDeEquipos(columnas, () => gen === generation);
  // Los que manejan algo y los que sólo miden, separados. Con un solo grupo no hay título.
  const tituloGrupo = Object.fromEntries([["nuevos", L("Nuevos", "New")], ["salidas", L("Con salidas", "With outputs")], ["sensores", L("Sólo sensores", "Sensors only")]]
    .map(([grupo, texto]) => [grupo, h("h2", {class: "grupo-equipos", "data-grupo-equipos": grupo}, texto)]));
  const soltar = (parte) => { tarjetas.get(parte)?.remove(); tarjetas.delete(parte); vig.soltar(parte); };
  // Una tarjeta con el editor de salidas abierto no se reconstruye: recibe las capacidades nuevas y, al cerrarlo, se repinta con la última lista.
  let ultimaPintura = null;
  const aplicarListaPendiente = () => { if (ultimaPintura) pintar(...ultimaPintura); };
  const pintar = (lista, cuarto, refs, retenidos) => {
    const unica = [], ids = new Set();
    for (const d of lista) {
      if (typeof d?.id !== "string" || ids.has(d.id)) continue;
      ids.add(d.id);
      unica.push(d);
    }
    lista = unica;
    listaActual = lista; retenidosActuales = retenidos;
    ultimaPintura = [lista, cuarto, refs, retenidos];
    const rehechas = [];
    renderApp(gen, () => {
      firmwareMasNuevo = new Map();
      for (const d of lista) {
        const fw = d.firmware;
        if (fw?.project && Number.isFinite(fw.built)) firmwareMasNuevo.set(fw.project, Math.max(firmwareMasNuevo.get(fw.project) || 0, fw.built));
      }
      actualizarVirtuales(refs);
      const grupoDe = (d) => d.status === "new" ? "nuevos" : salidasQueOfrece(d) ? "salidas" : "sensores";
      const nuevos = lista.filter((d) => d.status === "new");
      const enOrden = Object.keys(tituloGrupo).flatMap((g) => lista.filter((d) => grupoDe(d) === g)).filter((d) => idVista === null || d.id === idVista);
      const quedan = new Set();
      const cuerpo = enOrden.map((d) => {
        const parte = "equipo:" + d.id;
        quedan.add(parte);
        const previa = tarjetas.get(parte);
        if (previa?._editor()) { previa._capacidades(d); return previa; }
        if (previa?._enEdicion()) { previa._capacidades(d); return previa; }
        // Una tarjeta de equipo nuevo arranca abierta; después se respeta lo que hizo el usuario.
        const abierto = previa ? previa.open : d.status === "new";
        soltar(parte);
        const t = deviceCard(d, cuarto, refrescar, {...refs, devices: lista, aplicarPendiente: aplicarListaPendiente, vistaPropia: idVista !== null}, refrescarSalidas);
        t.open = abierto || idVista !== null;
        tarjetas.set(parte, t);
        vig.poner(parte, t._collect);
        t._enEdicion = () => editandoEn(t) || vig.sucio(t._parte);
        t._aviso(vig.aviso(parte));
        rehechas.push(t);
        return t;
      });
      for (const parte of [...tarjetas.keys()]) if (!quedan.has(parte)) soltar(parte);
      for (const t of tarjetas.values()) {
        t._protecciones(lista.find((d) => d.id === t.dataset.deviceId)?.protection_updates);
        if (!t._enEdicion()) t._avisos?.(refs?.alerts || []);
      }
      const encabezado = lista.length
        ? nuevos.length ? intro(L("Da de alta los equipos nuevos para poder usarlos.", "Add the new devices to be able to use them.")) : null
        : retenidos.length
          ? intro(L("Hay configuraciones de equipos no reconocidos que se pueden quitar.", "There are configurations of unrecognized devices that you can remove."))
          : h("div", {class: "card", "data-equipos-vacio": ""}, empty(T.sinEquipos));
      const grupos = [...new Set(enOrden.map(grupoDe))];
      conservarHijos(listaEquipos, grupos.length < 2 ? cuerpo
        : cuerpo.flatMap((t, i) => !i || grupoDe(enOrden[i]) !== grupoDe(enOrden[i - 1]) ? [tituloGrupo[grupoDe(enOrden[i])], t] : [t]));
      if (idVista !== null) return [h("div", {class: "row"}, h("a", {class: "btn ghost chico", href: "#dispositivos", "data-volver-equipos": ""}, "← " + T.dispositivos)),
        cuerpo.length ? listaEquipos : h("p", {class: "mute destino-ausente", role: "status", "data-equipo-ausente": ""}, L("Ese equipo ya no está", "That device is no longer here"))];
      // Sin equipos el alta es lo primero que se ve; con equipos se abre desde «Agregar», al lado del título.
      alta.classList.toggle("desde-titulo", lista.length > 0);
      const acciones = $("#acciones");
      if (botonAgregar.parentNode !== acciones) acciones.replaceChildren(botonActualizar, botonAgregar);  // volver a ponerlos les saca el foco
      conservarHijos(columnaEquipos, [...(cuerpo.length ? [listaEquipos] : []), ...retenidos.map((d) => tarjetaRetenida(d, () => refrescar(undefined, true)))]);
      conservarHijos(columnaExtras, [virt, ...(bajasActuales.length ? [tarjetaBajas(bajasActuales, () => refrescar())] : [])]);
      return [alta, actualizarLista, encabezado, columnas, barra];
    });
    rehechas.forEach((t) => { t.querySelectorAll("details.avanzado").forEach((a) => a._refresh()); t._actualizarSalidas(refs.state); });
    virt._refresh(); pintarPendiente();
    if (idVista === null) acomodarPanel();
  };
  // Se vuelve a leer la lista del master. Un ACK sólo redibuja tras el GET y conserva el resto de los borradores.
  // El número de solicitud descarta una respuesta que volvió después de un sondeo más nuevo o de haber salido.
  let solicitudLista = 0;
  const reintentar = () => { refrescar().catch((e) => toast(e.message)); };
  const botonActualizar = h("button", {type: "button", class: "icon-btn", "data-actualizar-lista": "", "aria-label": L("Actualizar lista", "Refresh list"), title: L("Actualizar lista", "Refresh list"), onclick: reintentar}, icono("recargar"));
  const botonAgregar = h("button", {type: "button", "data-agregar-equipo": "", onclick: () => {
    alta.open = true; alta.scrollIntoView({block: "start"}); alta.querySelector("input, select")?.focus({preventScroll: true});
  }}, "+ " + L("Agregar", "Add"));
  const falloLista = h("span", {role: "status"});
  const actualizarLista = h("div", {class: "notice equipos-fallo", hidden: true}, falloLista, h("button", {type: "button", class: "ghost chico", onclick: reintentar}, L("Reintentar", "Retry")));
  const indicarFalloLista = (fallo) => {
    falloLista.textContent = fallo ? L("No se pudo actualizar la lista.", "Could not refresh the list.") : "";
    actualizarLista.hidden = !fallo;
  };
  const refrescar = async (guardada, soloCatalogo = false, sondeo = false) => {
    const solicitud = ++solicitudLista;
    // Las bajas retenidas sólo necesitan el catálogo; los flujos normales vuelven a leer el contexto actual.
    let respuesta, cuarto, refs;
    try {
      if (soloCatalogo) { respuesta = await api("devices"); cuarto = roomActual; refs = contextoActual; }
      else [respuesta, cuarto, refs] = await Promise.all([api("devices"), api("room"), cargarContextoReferencias()]);
    } catch (e) {
      if (gen !== generation || solicitud !== solicitudLista) return;
      indicarFalloLista(true);
      throw e;
    }
    if (gen !== generation || solicitud !== solicitudLista) return;
    indicarFalloLista(false);
    if (!soloCatalogo) { roomActual = cuarto; contextoActual = refs; }
    const {devices: lista, retained: retenidos, decommissioned: bajas} = separarDispositivos(respuesta);
    alta._mdns(respuesta?.mdns, lista.filter((d) => d.status === "new").length);
    if (sondeo && !sondeoPuedeRepintar(gen)) {
      for (const d of lista) tarjetas.get("equipo:" + d.id)?._protecciones(d.protection_updates);
      return;
    }
    bajasActuales = bajas;
    if (!(guardada && typeof guardada === "object")) {
      if (guardada) soltar(guardada);
      pintar(lista, cuarto, refs, retenidos);
      return;
    }
    const aceptada = lista.find((d) => d.id === guardada.idNuevo);
    if (!aceptada) return;  // no reemplazar una tarjeta editable si el GET todavía no refleja el ACK
    // Respuesta perdida: el GET sigue en new y no trae los enlaces enviados. No se acepta ni se limpia el borrador.
    if (aceptada.status === "new" && Array.isArray(guardada.enlaces) && !mismosEnlaces(aceptada.links, guardada.enlaces)) return;
    const actual = "equipo:" + aceptada.id, anterior = guardada.parte;
    const tarjeta = guardada.tarjeta;
    if (tarjetas.get(anterior) !== tarjeta || (tarjetas.has(actual) && tarjetas.get(actual) !== tarjeta)) return;
    if (anterior !== actual) { tarjetas.delete(anterior); tarjetas.set(actual, tarjeta); }
    // En la vista propia, un alta que cambia el id sigue en su tarjeta: la ruta pasa al id nuevo sin recargar.
    if (idVista !== null && "equipo:" + idVista === anterior && anterior !== actual) {
      idVista = aceptada.id; rutaActual = "dispositivos/" + encodeURIComponent(idVista); hashActual = "#" + rutaActual;
      normalizarHash(hashActual);
    }
    tarjeta._aceptar(aceptada, {...refs, devices: lista});
    vig.reubicar(anterior, actual, guardada.fotoA);
    // El equipo quedó dado de alta: el formulario de alta por IP, si no tiene nada escrito, se cierra.
    if (aceptada.status !== "new" && !vig.sucio("alta")) { alta.open = false; alta._limpiarEstado(); }
    pintar(lista, cuarto, refs, retenidos);
  };
  pintar(devices, room, contexto, retained);
  // Mientras Equipos está abierto se vuelve a mirar el catálogo cada 5 s, haya nodos confirmados o no.
  // go() limpia `timer` al salir; una respuesta que llega después ve otra generation y no pinta.
  clearInterval(timer);
  timer = setInterval(() => {
    if (gen !== generation) return;
    refrescar(undefined, true, true).catch(() => {});
    refrescarSalidas(false);
  }, 5000);
  // El enlace desde Estado abre y enfoca la entidad existente; no agrega controles ni cambia su estructura.
  atenderConsulta = (parametros) => {
    const equipoParaReasignar = tarjetas.get("equipo:" + parametros.get("reasignar"));
    equipoParaReasignar?._reasignar();
    const editarSalidas = tarjetas.get("equipo:" + parametros.get("configurar-salidas"));
    const configurar = editarSalidas?.querySelector("[data-configurar-salidas]");
    if (configurar) {
      editarSalidas.open = true;
      if (!editarSalidas._editor()) configurar.click();
      // En la vista propia el ancla del equipo se ubica después: que vaya a este botón y no al centro de la tarjeta entera.
      configurar.setAttribute("data-abrir", "");
      configurar.scrollIntoView({block: "center"});
      configurar.focus({preventScroll: true});
    }
    const salidaPedida = parametros.get("salida");
    const entidad = salidaPedida && [...$("#app").querySelectorAll("[data-output-key]")].find((el) => el.dataset.outputKey === salidaPedida);
    if (entidad) {
      for (let p = entidad.parentElement; p; p = p.parentElement) if (p.tagName === "DETAILS") p.open = true;
      entidad.setAttribute("tabindex", "-1");
      entidad.scrollIntoView({block: "center"});
      entidad.focus({preventScroll: true});
    }
    // Desde un atajo sin salidas: enfoca la primera salida sin función, para elegirla ahí. No preselecciona ni guarda nada.
    const filaSinRol = parametros.get("rol") && [...$("#app").querySelectorAll("[data-editor-fila]")].find((el) => el.querySelector("select")?.value === "");
    if (filaSinRol) {
      for (let p = filaSinRol.parentElement; p; p = p.parentElement) if (p.tagName === "DETAILS") p.open = true;
      const selectorRol = filaSinRol.querySelector("select");
      selectorRol.scrollIntoView({block: "center"});
      selectorRol.focus({preventScroll: true});
    }
  };
  atenderConsulta(new URLSearchParams(consultaHash(location.hash)));
}

