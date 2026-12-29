const TIPO_AIRE = {"Frío": L("Frío", "Cool only"), "Frío y calor": L("Frío y calor", "Cool and heat")};
const PROTOCOLO_VACIO = "Sin elegir";
const VELOCIDADES_AIRE = {Alta: "HIGH", Media: "MID", Baja: "LOW", Auto: "AUTO"};
const rotuloVentilador = (valor) => VELOCIDADES_AIRE[valor] || valor;

function ajusteNodoAire(device, entity) {
  return (device?.settings || []).find((s) => s.entity === entity);
}

function busquedaNodoAire(device) {
  const dato = (device?.diagnostics || []).find((d) => d.entity === "text_sensor/Candidatos");
  try { return JSON.parse(dato?.value || "{}") || {}; } catch { return {}; }
}

function actualizarVistaAsistenteAire(a, devices, wizard, columnas, lateral, estado) {
  wizard.actualizar(a.equipment, devices, estado.forzado, a.idle);
  const arriba = !!(a.equipment?.assistant && !a.equipment.configured);
  if (columnas.isConnected && arriba !== estado.asistenteArriba) {
    estado.asistenteArriba = arriba;
    if (arriba) columnas.before(wizard.equipo);
    else lateral.prepend(wizard.equipo);
  }
}

async function accionAsistenteAire(ejecutar, estado, sinConexion, mensaje, pintar, L) {
  if (estado.ocupado || sinConexion()) return;
  estado.ocupado = true;
  mensaje("");
  pintar();
  try { await ejecutar(); }
  catch (e) {
    mensaje(L("No se pudo completar la orden. Revisar el nodo y volver a intentar. ", "The command could not be completed. Check the node and try again. ") + e.message, true);
  } finally { estado.ocupado = false; pintar(); }
}

function asistenteAire(gen, refrescar, equipoConfirmado) {
  let device, clave, abierto = false, probado = false, paso = "lista";
  const estadoAccionAire = {ocupado: false};
  let forzado = false, equipoActual = null;
  let opciones = [], candidatos = [];
  const estado = h("p", {class: "fila-sub", role: "status"});
  const aviso = h("p", {role: "status", class: "mute", hidden: true});
  const tipo = h("select", {"data-aire-tipo": "", "aria-label": L("Tipo de equipo", "Equipment type")});
  const filtro = h("input", {type: "search", placeholder: L("Buscar una marca o protocolo", "Search brands or protocols"), "aria-label": L("Buscar protocolo", "Find a protocol")});
  const lista = h("div", {class: "aire-protocolos"});
  const encontrados = h("div", {class: "row", "data-aire-candidatos": ""});
  const resultado = h("p", {class: "mute", "data-aire-busqueda": "", role: "status"});
  const verificado = h("input", {type: "checkbox", "data-aire-verificado": ""});
  const responde = h("label", {class: "chk"}, verificado, L("El aire respondió a la prueba", "The air conditioner responded to the test"));
  const motivoResponde = h("p", {class: "mute", "data-aire-responde-motivo": ""}, L("Primero enviar la prueba al aire y comprobar si respondió.", "First send the test to the air conditioner and check whether it responded."));
  const protocoloActual = h("p", {class: "mute", "data-aire-protocolo": ""});
  const notaForzado = h("p", {class: "mute", hidden: true}, L("Quitar el apagado forzado para probar", "Release forced off to run tests"));

  const boton = (clave, texto, onclick, clase = "ghost") => h("button", {type: "button", class: clase, "data-aire-accion": clave, onclick}, texto);
  const buscar = boton("buscar", L("Empezar la búsqueda", "Start the search"), () => ordenarBusqueda("button/Buscar", L("El nodo empezó a buscar.", "The node started searching."), "running"));
  const ese = boton("ese", L("Respondió", "That one!"), () => ordenarBusqueda("button/¡Ese!", L("Elegir un candidato y probarlo.", "Choose a candidate and test it."), "found"));
  const cancelar = boton("cancelar", T.cancelar, () => ordenarBusqueda("button/Cancelar", L("Búsqueda cancelada.", "Search cancelled."), "cancelled"));
  const pruebas = Object.entries({Prender: T.prender, Apagar: T.apagar, "Mínima": L("Mínima", "Minimum"),
    "Máxima": L("Máxima", "Maximum"), Calor: T.calor}).map(([nombre, texto]) =>
    boton(nombre, texto, () => probar(nombre)));
  const guardar = boton("guardar-equipo", T.guardar, () => accion(async () => {
    await api("aire/equipment", {device: device.id, protocol: protocolo(), type: tipo.value, tested: true});
    abierto = false;
    await refrescar();
    toast(L("Equipo guardado", "Equipment saved"));
  }));
  const paneles = {
    lista: h("div", {}, filtro, lista),
    buscar: h("div", {}, h("p", {class: "mute"}, L("Cuando el aire responda, tocar «Respondió» y probar los candidatos.", "Watch the air conditioner. When it responds, tap «That one!» and test the candidates.")),
      h("p", {class: "mute", "data-aire-ayuda": "buscar"}, L("Buscar: el nodo prueba protocolos uno tras otro, y se observa si el aire reacciona. Respondió: detiene la búsqueda cuando el aire reaccionó, para elegir entre los últimos protocolos probados. Cancelar: corta la búsqueda sin elegir nada.",
        "Search: the node tries protocols one after another while you watch whether the air conditioner reacts. That one!: stops the search when it reacted, so you can pick among the last protocols tried. Cancel: stops the search without choosing anything.")),
      h("div", {class: "row"}, buscar, ese, cancelar), resultado, encontrados),
    probar: h("div", {}, protocoloActual,
      h("p", {class: "mute", "data-aire-ayuda": "probar"}, L("Prender y Apagar envían esa orden al aire. Mínima y Máxima lo llevan a la consigna más baja y más alta que admite, para ver que obedece; Calor prueba el modo calor (sólo en equipos de frío y calor). Si responde bien a todo, marcar la casilla y guardar.",
        "On and Off send that command to the air conditioner. Minimum and Maximum move it to the lowest and highest setpoint it accepts, to check that it obeys; Heat tries heat mode (heat-and-cool units only). If it answers everything correctly, tick the box and save.")),
      h("div", {class: "row"}, ...pruebas), responde, motivoResponde, guardar)
  };
  const caminos = Object.fromEntries([["lista", L("Lo sé", "I know it")], ["buscar", L("Buscar", "Search")], ["probar", L("Probar", "Test")]].map(([k, rotulo]) =>
    [k, boton("camino-" + k, rotulo, () => ir(k))]));
  const formulario = h("div", {class: "aire-asistente", "data-aire-asistente": "", hidden: true},
    field(L("Tipo de equipo", "Equipment type"), tipo),
    h("div", {class: "row", "aria-label": L("Asistente de protocolo", "Protocol setup assistant")}, ...Object.values(caminos)),
    notaForzado, ...Object.values(paneles), aviso);
  const abrir = () => {
    abierto = true;
    formulario.hidden = false;
    cambiar.hidden = true;
    mensaje("");
    resetPrueba();
    ir(buscando() ? "buscar" : "lista");
    // Un solo tipo posible: se precarga escribiéndolo en el nodo, dentro de «Abrir el asistente» (acción del usuario).
    const unico = tipo.options.length === 1 ? tipo.options[0].value : "";
    if (unico && !ajusteNodoAire(device, "select/Tipo")?.value) accion(async () => {
      await orden("select/Tipo", unico);
      await esperar(() => ajusteNodoAire(device, "select/Tipo")?.value === unico);
    });
    if (paso === "lista") filtro.focus();
  };
  const cambiar = boton("cambiar", "", abrir, "ghost chico");
  // Vuelve a mandar al nodo el protocolo y el tipo ya confirmados. No marca la prueba como hecha: el aire no respondió.
  const volver = boton("volver", "", () => accion(async () => {
    await orden("select/Protocolo", equipoActual.protocol);
    if (equipoActual.type) await orden("select/Tipo", equipoActual.type);
    await esperar(() => protocolo() === equipoActual.protocol);
    abrir();
    ir("probar");
    mensaje(L("Volvió a enviarse el protocolo al nodo. Probar el aire otra vez.", "The protocol was sent to the node again. Test the air conditioner once more."));
  }));
  // Un Tasmota IR (IRHVAC) no tiene asistente: la marca se elige de la lista de IRremoteESP8266 que da el master.
  const marca = h("select", {"data-aire-marca": "", "aria-label": L("Marca del aire", "Air conditioner brand")});
  const guardarMarca = boton("marca", T.guardar, () => accion(async () => {
    await api("aire/equipment", {device: equipoActual.device, protocol: marca.value});
    await refrescar();
  }), "");
  marca.addEventListener("change", () => pintar());
  const filaMarca = h("div", {class: "row", hidden: true, "data-aire-fila-marca": ""}, marca, guardarMarca);
  async function cargarMarcas(actual) {
    if (!marca.options.length) {
      const r = await api("aire/vendors");
      if (!marca.options.length) marca.replaceChildren(h("option", {value: ""}, L("Elegir una opción", "Choose an option")),
        ...(r.vendors || []).map((v) => h("option", {value: v}, v)));
    }
    if (actual && document.activeElement !== marca) marca.value = actual;
  }
  const equipo = h("section", {class: "card aire-card"},
    h("div", {class: "aire-equipo"}, h("div", {class: "fila-texto"}, h("h2", {class: "fila-nombre"}, L("Equipo", "Equipment")), estado), cambiar, volver), filaMarca, formulario);
  const protocolo = () => ajusteNodoAire(device, "select/Protocolo")?.value || "";
  const disponible = (entity) => !!ajusteNodoAire(device, entity);
  const seleccionado = () => !!protocolo() && protocolo() !== PROTOCOLO_VACIO;
  const buscando = () => busquedaNodoAire(device).estado === "running";
  const sinConexion = () => !device || device.silent || device.alive === false;

  function mensaje(texto, falla = false) {
    aviso.hidden = !texto;
    aviso.textContent = texto;
    aviso.className = falla ? "notice error" : "mute";
  }
  function resetPrueba() {
    probado = false;
    verificado.checked = false;
  }
  function ir(k) {
    paso = k;
    if (k === "lista") pintarLista();
    pintar();
  }
  const accion = (ejecutar) => accionAsistenteAire(ejecutar, estadoAccionAire, sinConexion, mensaje, pintar, L);
  const orden = (entity, value) => api("devices/setting", {device: device.id, entity, value});
  async function esperar(confirma) {
    const hasta = Date.now() + 5000;
    do {
      if (gen !== generation) return false;
      await refrescar();
      if (confirma()) return true;
      await new Promise((r) => setTimeout(r, 300));
    } while (Date.now() < hasta);
    throw new Error(L("El nodo todavía no confirmó el cambio.", "The node has not confirmed the change yet."));
  }
  const elegirProtocolo = (nombre) => accion(async () => {
    if (protocolo() !== nombre) {
      await orden("select/Protocolo", nombre);
      if (!await esperar(() => protocolo() === nombre)) return;
    }
    resetPrueba();
    ir("probar");
  });
  tipo.addEventListener("change", () => {
    const elegido = tipo.value;
    resetPrueba();
    accion(async () => {
      await orden("select/Tipo", elegido);
      await esperar(() => ajusteNodoAire(device, "select/Tipo")?.value === elegido);
    });
  });
  verificado.addEventListener("change", pintar);
  filtro.addEventListener("input", pintarLista);

  function ordenarBusqueda(entity, dicho, esperado) {
    return accion(async () => {
      resetPrueba();
      await orden(entity, 1);
      if (await esperar(() => {
        const e = busquedaNodoAire(device).estado;
        return e === esperado || (esperado === "cancelled" && e === "done");
      })) mensaje(busquedaNodoAire(device).estado === "done" ? L("Terminó el barrido. Probar un protocolo de la lista o revisar la posición del LED.", "The search ended. Test a protocol from the list or check the LED position.") : dicho);
    });
  }
  function probar(nombre) {
    return accion(async () => {
      await orden("button/" + nombre, 1);
      probado = true;
      mensaje(L("El master recibió la orden. Comprobar si el aire respondió.", "The master accepted the command. Check whether the air conditioner responded."));
    });
  }
  function pintarLista() {
    const normal = (s) => s.normalize("NFD").replace(/\p{M}/gu, "").toLowerCase();
    const consulta = normal(filtro.value.trim());
    const items = opciones.filter((p) => normal(p).includes(consulta));
    lista.replaceChildren(...items.map((p) => boton("protocolo", p, () => elegirProtocolo(p))));
    if (!items.length) lista.append(h("p", {class: "mute"}, L("No se encontró ese protocolo. Probar otra marca o usar Buscar.", "No matching protocol. Try another brand or use Search.")));
    pintar();
  }
  function pintar() {
    const bloquear = estadoAccionAire.ocupado || sinConexion();
    const buscandoAhora = buscando();
    const activo = ajusteNodoAire(device, "select/Tipo")?.value || "";
    if (tipo.value !== activo) tipo.value = activo;
    for (const [k, panel] of Object.entries(paneles)) {
      panel.hidden = k !== paso;
      caminos[k].setAttribute("aria-pressed", String(k === paso));
      caminos[k].disabled = estadoAccionAire.ocupado || (buscandoAhora && k !== "buscar") || (forzado && k === "buscar");
    }
    tipo.disabled = bloquear || buscandoAhora;
    for (const b of [...lista.querySelectorAll("button"), ...encontrados.querySelectorAll("button")]) b.disabled = bloquear || buscandoAhora;
    buscar.disabled = bloquear || buscandoAhora || forzado || !disponible("button/Buscar");
    ese.disabled = bloquear || forzado || (!buscandoAhora && busquedaNodoAire(device).estado !== "done") || !disponible("button/¡Ese!");
    cancelar.disabled = bloquear || !buscandoAhora || !disponible("button/Cancelar");
    for (const b of pruebas) {
      const nombre = b.dataset.aireAccion;
      b.hidden = nombre === "Calor" && activo !== "Frío y calor";
      b.disabled = bloquear || buscandoAhora || (forzado && nombre !== "Apagar") || !seleccionado() || !disponible("button/" + nombre);
    }
    notaForzado.hidden = !forzado;
    verificado.disabled = bloquear || !probado;
    motivoResponde.hidden = probado;
    volver.disabled = bloquear || buscandoAhora;
    guardar.disabled = bloquear || buscandoAhora || !seleccionado() || !activo || !probado || !verificado.checked;
    guardarMarca.disabled = bloquear || !marca.value || marca.value === equipoActual?.vendor;
    protocoloActual.textContent = seleccionado()
      ? protocolo() + " · " + (TIPO_AIRE[activo] || "")
      : L("Elegir un protocolo con «Lo sé» o «Buscar».", "Choose a protocol with «I know it» or «Search».");
  }
  function actualizar(e, devices, apagadoForzado, idle) {
    forzado = apagadoForzado;
    equipoActual = e;
    const anterior = protocolo(), tipoAnterior = ajusteNodoAire(device, "select/Tipo")?.value;
    device = devices.find((d) => d.id === e?.device);
    if (clave !== e?.device) {
      clave = e?.device;
      abierto = false;
      paso = "lista";
      filtro.value = "";
      mensaje("");
    }
    const opcionesProtocolo = (ajusteNodoAire(device, "select/Protocolo")?.options || []).filter((p) => p !== PROTOCOLO_VACIO);
    if (opciones.join("\n") !== opcionesProtocolo.join("\n")) {
      opciones = opcionesProtocolo;
      pintarLista();
    }
    const tipos = ajusteNodoAire(device, "select/Tipo")?.options || [];
    if ([...tipo.options].map((o) => o.value).join("\n") !== tipos.join("\n"))
      tipo.replaceChildren(...tipos.map((t) => h("option", {value: t}, TIPO_AIRE[t] || t)));
    if (anterior !== protocolo() || tipoAnterior !== ajusteNodoAire(device, "select/Tipo")?.value) resetPrueba();

    const busqueda = busquedaNodoAire(device);
    const siguientes = Array.isArray(busqueda.candidatos) ? busqueda.candidatos.filter((p) => opciones.includes(p)) : [];
    if (siguientes.join("\n") !== candidatos.join("\n")) {
      candidatos = siguientes;
      encontrados.replaceChildren(...candidatos.map((p) => boton("candidato", p, () => elegirProtocolo(p))));
    }
    if (busqueda.estado === "running") paso = "buscar";
    const textos = {
      running: L("Probando ", "Testing ") + busqueda.protocolo + " · " + busqueda.paso + "/" + busqueda.total,
      found: L("Búsqueda detenida. Elegir el último protocolo o el anterior y probarlo.", "Search stopped. Choose the latest or previous protocol and test it."),
      cancelled: L("Búsqueda cancelada. Se puede volver a buscar.", "Search cancelled. You can start again."),
      done: L("Terminó el barrido. Revisar la posición del LED y probar de nuevo.", "The search ended. Check the LED position and try again.")
    };
    resultado.textContent = textos[busqueda.estado] || "";
    if (e?.configured) equipoConfirmado = e.device;
    const confirmado = e?.device === equipoConfirmado;
    formulario.hidden = !e?.assistant || (!abierto && busqueda.estado !== "running");
    cambiar.hidden = !e?.assistant || !formulario.hidden;
    cambiar.textContent = confirmado ? L("Cambiar protocolo", "Change protocol") : L("Configurar equipo", "Set up equipment");
    const porIr = e?.via === "climate" || e?.via === "irhvac";
    const sinRespuesta = !!e?.configured && !porIr && idle === "sin_respuesta";
    volver.hidden = !sinRespuesta;
    if (sinRespuesta) volver.textContent = L("Volver a enviar ", "Send ") + e.protocol + L("", " again");
    filaMarca.hidden = e?.via !== "irhvac";
    if (e?.via === "irhvac") cargarMarcas(e.vendor).catch(() => {});
    if (porIr) {
      estado.textContent = e.via === "climate" ? L("climate/ por IR, estado asumido", "IR climate/, assumed state")
        : e.configured ? e.vendor + L(" por IRHVAC, estado asumido", " via IRHVAC, assumed state")
        : L("Elegir la marca del aire: sin ella no se le envía nada.", "Choose the air conditioner brand: nothing is sent without it.");
    } else if (e?.configured) {
      const fecha = e.tested_at ? new Intl.DateTimeFormat(L("es-AR", "en"), {day: "2-digit", month: "2-digit"}).format(e.tested_at * 1000) : "";
      estado.textContent = [e.protocol, (TIPO_AIRE[e.type] || e.type || "").toLowerCase(), fecha ? L("probado el ", "tested on ") + fecha : L("probado", "tested"),
        sinConexion() ? L("sin contacto con el nodo", "node out of contact") : ""].filter(Boolean).join(", ");
    } else if (!e) {
      estado.replaceChildren(L("No hay equipo de aire: en Equipos, «Configurar salidas», elegir «Aire». ", "There is no air equipment: in Devices, «Configure outputs», choose «Air». "), h("a", {class: "btn ghost chico", href: "#dispositivos"}, L("Ir a Equipos", "Go to Devices")));
    } else if (sinConexion()) estado.textContent = L("El nodo no responde. Revisar la conexión.", "The node is out of contact. Check its connection.");
    else if (e.assistant) estado.textContent = L("Falta confirmar el protocolo.", "The protocol needs confirmation.");
    else estado.textContent = L("El nodo tiene consigna. Para usar el asistente, actualizar el firmware de Aire.", "The node has a setpoint. Update the Air firmware to use the setup assistant.");
    pintar();
  }
  return {equipo, actualizar};
}

const MODOS_IR = {cool: L("Frío", "Cool"), heat: L("Calor", "Heat")};
const salidaIr = (a, outputs) => (outputs || []).find((o) => o.key === a?.output);
// Lo último pedido a un aire por IR: el manual vigente o, sin él, lo que quedó (la última orden).
const pedidoIr = (o) => o?.manual_cmd?.on ? {temp: o.manual_cmd.temp, mode: o.manual_cmd.mode}
  : {temp: o?.reported?.temp ?? undefined, mode: o?.reported?.mode ?? undefined};
function mandosIr(a, outputs) {
  const pedido = pedidoIr(salidaIr(a, outputs)), e = a.equipment || {};
  const temp = num(pedido.temp ?? "", e.step_c > 0 ? e.step_c : 1);
  if (Number.isFinite(e.min_c)) temp.min = e.min_c;
  if (Number.isFinite(e.max_c)) temp.max = e.max_c;
  const modo = select({"": L("Elegir una opción", "Choose an option"), ...MODOS_IR}, MODOS_IR[pedido.mode] ? pedido.mode : "");
  temp.dataset.aireManual = "temp";
  modo.dataset.aireManual = "mode";
  return [{entity: "temp", input: temp, campo: field(L("Temperatura pedida (°C)", "Requested temperature (°C)"), temp), aplicado: pedido.temp ?? ""},
    {entity: "mode", input: modo, campo: field(L("Modo del equipo", "Equipment mode"), modo), aplicado: MODOS_IR[pedido.mode] ? pedido.mode : ""}];
}

async function pantallaAire(gen) {
  const [st, s, dev] = await Promise.all([api("state"), api("settings"), api("devices")]);
  if (gen !== generation) return;
  if (!s.aire || !st.aire) {
    renderApp(gen, h("p", {class: "mute"}, L("Actualizar el master para configurar el aire.", "Update the master to configure the air conditioner.")));
    return;
  }
  const ai = s.aire;
  const idNodo = st.aire.equipment?.device || st.aire.device;
  // Un aire por IR sin nodo Aire (climate/ o IRHVAC): su Manual es modo y consigna por /manual, y su estado es asumido.
  const porIr = aireIr(st.aire);
  // En la página Aire el aire por IR es del módulo también en Manual (en Estado vuelve a Salidas).
  const esDedicado = aireDedicado(st.aire) || (porIr && !!st.aire.output);
  const defManual = [["number/Consigna", L("Temperatura pedida (°C)", "Requested temperature (°C)")],
    ["select/Ventilador", L("Velocidad del ventilador", "Fan speed")],
    ["select/Modo", L("Modo del equipo", "Equipment mode")]];
  const dispositivoInicial = dev.devices.find((d) => d.id === idNodo);
  const mandos = porIr ? mandosIr(st.aire, st.outputs) : esDedicado ? defManual.flatMap(([entity, titulo]) => {
    const ajuste = ajusteNodoAire(dispositivoInicial, entity);
    if (!ajuste || (ajuste.kind === "select" && !ajuste.options?.length)) return [];
    const ventilador = entity === "select/Ventilador";
    // El nodo publica Calor siempre; un equipo que no es «Frío y calor» lo rechaza sin transmitir.
    const sinCalor = entity === "select/Modo" && st.aire.equipment?.type !== "Frío y calor";
    const opciones = ventilador ? [...new Set([...Object.keys(VELOCIDADES_AIRE), ...ajuste.options])].filter((o) => ajuste.options.includes(o))
      : sinCalor ? ajuste.options.filter((o) => o !== "Calor") : ajuste.options;
    const input = ajuste.kind === "number" ? num(ajuste.value, ajuste.step || "any")
      : select(Object.fromEntries([["", L("Elegir una opción", "Choose an option")], ...opciones.map((o) => [o, ventilador ? rotuloVentilador(o) : o])]), ajuste.value ?? "");
    input.dataset.aireManual = entity;
    if (Number.isFinite(ajuste.min)) input.min = ajuste.min;
    if (Number.isFinite(ajuste.max)) input.max = ajuste.max;
    return [{entity, input, campo: field(titulo, input), aplicado: ajuste.value ?? ""}];
  }) : [];
  const manual = h("div", {class: "grid2 aire-manual", "data-aire-manual-campos": ""}, mandos.map((m) => m.campo));
  const leerMando = (m) => m.input.type === "number" ? fval(m.input) : m.input.value;
  const mandosBloqueados = h("p", {class: "mute", hidden: true, "data-aire-manual-bloqueo": ""});
  const pedidoManual = h("p", {class: "aire-pedido-manual", hidden: true, "data-aire-pedido-manual": ""});
  const modo = select({phase: L("Dinámico", "Dynamic"), fixed: L("Fijo", "Fixed"), manual: L("Manual", "Manual")},
    st.aire.mode || (ai.enabled ? "phase" : "manual"));
  let modoGuardado = modo.value;
  modo.dataset.aireModo = "";
  const consigna = h("span", {"data-aire-consigna": ""}), rotuloConsigna = h("span", {"data-aire-consigna-rotulo": ""});
  const notaConsigna = h("span", {"data-aire-consigna-nota": ""});
  const canopy = h("p", {class: "mute", "data-aire-canopy": ""});
  const salida = h("span", {"data-aire-salida": "", hidden: true});
  // Lo que informó el nodo IR sobre la orden: confirma lo que el nodo mandó, no lo que hizo el aire.
  const informada = h("span", {"data-aire-informada": "", hidden: true});
  const motivo = h("p", {class: "mute", role: "status", "data-aire-motivo": ""});
  const porque = h("p", {class: "mute", "data-aire-porque": "", hidden: true});
  // Arriba lo que se le pide y debajo lo que se mide. No dice prendido ni apagado: por infrarrojo el aire no responde.
  const pide = h("p", {class: "aire-pide"}, h("b", {}, consigna), rotuloConsigna, notaConsigna);
  const metricas = h("div", {class: "aire-metricas"}, pide, pedidoManual, canopy, h("p", {class: "mute aire-detalle"}, informada, salida));
  const dia = num(ai.fixed_day_c ?? 24, "1"), noche = num(ai.fixed_night_c ?? 24, "1");
  const fijas = h("div", {class: "grid2"}, field(L("Luces prendidas (°C)", "Lights on (°C)"), dia), field(L("Luces apagadas (°C)", "Lights off (°C)"), noche));
  const armarCampos = (campos) => campos.map(([clave, titulo, ayuda, paso, min, max]) => {
    const input = num(ai[clave] ?? {min_c: 20, healthy_c: 1}[clave], paso);
    input.dataset.campo = clave;
    const campo = field(titulo, input);
    campo.append(h("p", {class: "mute aire-ayuda", id: input.id + "-ayuda"}, ayuda));
    input.setAttribute("aria-describedby", input.id + "-ayuda");
    return {clave, campo, input, min, max};
  });
  const correccion = armarCampos([
    ["band_c", L("Margen ± (°C)", "Margin ± (°C)"), L("Si el promedio está a menos de esto del objetivo, no cambia la consigna.", "If the average is within this margin of the target, the setpoint stays as it is."), "0.1", 0.1, 2],
    ["step_min", L("Revisa cada (min)", "Check every (min)"), L("Intervalo entre correcciones.", "Interval between adjustments."), "1", 5, 240],
    ["window_min", L("Promedia los últimos (min)", "Average over the last (min)"), L("Sin contar la puerta abierta.", "Excludes periods when the door is open."), "1", 2, 60],
    ["min_c", L("Consigna mínima (°C)", "Minimum setpoint (°C)"), L("Piso que usa Dinámico. La emergencia usa el mínimo del equipo.", "Lower limit in Dynamic mode. Emergency cooling uses the equipment's minimum."), "1", 17, 29],
    ["max_c", L("Consigna máxima (°C)", "Maximum setpoint (°C)"), L("Tope que usa Dinámico.", "Upper limit in Dynamic mode."), "1", 18, 30]
  ]);
  const seguridad = armarCampos([
    ["emergency_c", L("Emergencia si la canopia llega a (°C)", "Emergency when the canopy reaches (°C)"), L("Pide frío con la consigna mínima del equipo.", "Requests Cool at the equipment’s minimum setpoint."), "0.5", 25, 40],
    ["emergency_min", L("Mirando los últimos (min)", "Over the last (min)"), L("Promedio que usan la emergencia y la alarma.", "Average used by emergency cooling and the alarm."), "1", 1, 60],
    ["alarm_c", L("Alarma si llega a (°C)", "Alarm when it reaches (°C)"), L("Temperatura a partir de la cual se genera la alarma.","Temperature that triggers the alarm."), "0.5", 25.5, 45]
  ]);
  const [sana] = armarCampos([
    ["healthy_c", L("Banda sana ± (°C)", "Healthy band ± (°C)"), L("Hasta esta distancia del objetivo decide el VPD; más lejos, la temperatura.", "Within this much of the target, VPD rules; beyond it, temperature."), "0.1", 0.5, 3]
  ]);
  const cuidarVpd = h("input", {type: "checkbox", class: "casilla", checked: !!ai.vpd_care, "data-campo": "vpd_care"});
  // Sin un ambiente que regule el VPD ahora, el master ignora la opción (aire_humidity_ en master_aire_sensors.cpp).
  const vpdSinControl = h("p", {class: "notice warning", hidden: true, "data-aire-vpd-sin-control": ""},
    L("Ahora no actúa: ningún ambiente está regulando el VPD.", "Not acting now: no environment is controlling the VPD."));
  const controles = [...correccion, sana, ...seguridad];
  const grupo = (titulo, campos) => h("div", {}, h("h3", {}, titulo), h("div", {class: "grid2 aire-campos"}, ...campos.map(({campo}) => campo)));
  const comoCorrige = grupo(L("Cómo corrige", "How it adjusts"), correccion);
  comoCorrige.append(h("label", {class: "chk"}, cuidarVpd, L("Cuidar el VPD", "Protect the VPD")),
    h("p", {class: "mute aire-ayuda"}, L("No sube la consigna con el VPD bajo y el deshumidificador al máximo, ni la baja con el VPD alto y el deshumidificador apagado.", "It does not raise the setpoint when the VPD is low and the dehumidifier is at its limit, nor lower it when the VPD is high and the dehumidifier is off.")),
    vpdSinControl, h("div", {class: "grid2 aire-campos"}, sana.campo));
  const porClave = Object.fromEntries(controles.map(({clave, input}) => [clave, input]));
  const puntos = [...new Set([...(st.sensors || []).filter((x) => /\/temp$/.test(x.key)).map((x) => x.key.slice(0, -5)), ...(ai.points || [])])].sort();
  const medir = puntos.map((p) => h("input", {type: "checkbox", class: "casilla", checked: (ai.points || []).includes(p), "data-punto": p}));
  const ajustes = h("details", {class: "aire-avanzado"}, sumFlecha(L("Ajustes del control", "Control settings")),
    comoCorrige, grupo(L("Seguridad", "Safety"), seguridad),
    h("div", {}, h("h3", {}, L("Sensores de la canopia", "Canopy sensors")),
      h("p", {class: "mute"}, L("Sin selección, usa los nodos Clima.", "With none selected, the Climate nodes are used.")),
      h("div", {class: "aire-puntos"}, ...medir.map((c) => h("label", {class: "chk"}, c, nombrePunto(c.dataset.punto, puntos))))));
  const leer = () => ({modo: modo.value,
    manual: modo.value === "manual" ? mandos.map(leerMando) : [], aire: {
    ...Object.fromEntries((modo.value === "phase" ? [...correccion, ...(cuidarVpd.checked ? [sana] : []), ...seguridad] : seguridad).map(({clave, input}) => [clave, fval(input)])),
    ...(modo.value === "phase" ? {vpd_care: cuidarVpd.checked} : {}),
    ...(modo.value === "fixed" ? {fixed_day_c: fval(dia), fixed_night_c: fval(noche)} : {}),
    points: medir.filter((c) => c.checked).map((c) => c.dataset.punto)
  }});
  const validar = validator();
  for (const {input} of mandos) validar.check(input, () => input.validity.rangeUnderflow || input.validity.rangeOverflow || input.validity.stepMismatch
    ? L("Fuera del rango o paso del equipo", "Outside the equipment range or step") : null, {text: input.type !== "number"});
  for (const {clave, input, min, max} of controles) {
    validar.check(input, RULE.varias(RULE.requerido(), RULE.entre(min, max, ""),
      (n) => clave.endsWith("_min") && n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null,
      (n) => clave === "window_min" && n > Number(porClave.step_min.value) ? L("El promedio no puede abarcar más tiempo que el intervalo entre revisiones", "The averaging window cannot exceed the check interval") : null,
      (n) => clave === "min_c" && n !== null && n > Number(porClave.max_c.value) - 1 ? L("Tiene que ser al menos 1 °C menor que la máxima", "It must be at least 1 °C below the maximum") : null,
      (n) => clave === "healthy_c" && n !== null && n <= Number(porClave.band_c.value) ? L("Tiene que ser más ancha que el margen", "It must be wider than the margin") : null,
      (n) => clave === "alarm_c" && n !== null && n <= Number(porClave.emergency_c.value) ? L("Tiene que ser más alta que la emergencia", "It must be higher than the emergency") : null));
  }
  for (const input of [dia, noche]) validar.check(input, RULE.varias(RULE.requerido(), (n) => {
    if (n < Number(input.min) || n > Number(input.max) || input.validity.stepMismatch)
      return L("Este equipo admite de ", "This equipment accepts ") + fmt(Number(input.min), 3) +
        L(" a ", " to ") + fmt(Number(input.max), 3) + " °C" +
        (input.validity.stepMismatch ? L(", de a ", ", in steps of ") + fmt(Number(input.step), 3) + " °C" : "");
    return null;
  }));
  const vig = vigilar(leer);
  const guardar = async () => {
    const foto = leer();
    const aire = {...foto.aire};
    if (foto.modo !== modoGuardado) aire.mode = foto.modo;
    const cambios = foto.manual.flatMap((valor, i) => {
      const mando = mandos[i];
      return valor !== null && valor !== "" && valor !== mando.aplicado ? [{mando, valor}] : [];
    });
    if (cambios.length && (estadoVistaAire.forzado || ultimoAire?.idle === "sin_respuesta"))
      throw new Error(L("El aire no está disponible para recibir ajustes", "Air conditioner is unavailable for adjustments"));
    const [temp, modoIr] = porIr ? foto.manual : [];
    if (porIr && cambios.length && (!Number.isFinite(temp) || !MODOS_IR[modoIr]))
      throw new Error(L("Elegir el modo y la temperatura", "Choose the mode and the temperature"));
    await api("settings", {aire});
    // Al dejar Manual, el aire por IR vuelve al control: se suelta su manual.
    if (porIr && modoGuardado === "manual" && foto.modo !== "manual" && salidaIr(st.aire, ultimasSalidas)?.manual)
      await api("auto", {output: salidaAire});
    modoGuardado = foto.modo;
    if (porIr) {
      if (cambios.length) {
        await api("manual", {output: salidaAire, on: true, mode: modoIr, temp});
        mandos.forEach((m, i) => { m.aplicado = foto.manual[i]; });
        toast(L("Pedido al aire", "Sent to the air conditioner"));
      }
      vig.guardado("", JSON.stringify(foto));
      await refrescar();
      return;
    }
    const enviados = [];
    let fallo = null;
    for (const {mando, valor} of cambios) {
      try {
        await api("devices/setting", {device: idNodo, entity: mando.entity, value: valor});
        mando.aplicado = valor;
        enviados.push(mando.entity);
      } catch (e) { fallo = e; break; }
    }
    const pendientes = cambios.filter(({mando}) => !enviados.includes(mando.entity)).map(({mando}) => mando.entity);
    if (pendientes.length) throw new Error(L("El master guardó el aire. Mandos enviados: ", "The master saved the air settings. Commands sent: ")
      + (enviados.length ? enviados.join(", ") : L("ninguno", "none"))
      + L(". Quedó pendiente: ", ". Still pending: ") + pendientes.join(", ")
      + (fallo?.message ? " (" + fallo.message + ")" : "")
      + L(". Volver a aplicar para reintentar.", ". Apply again to retry."));
    vig.guardado("", JSON.stringify(foto));
    if (cambios.length) toast(L("Ajustes pedidos al nodo", "Settings requested from the node"));
    await refrescar();
  };
  const modoVisible = () => {
    fijas.hidden = modo.value !== "fixed";
    manual.hidden = modo.value !== "manual" || !mandos.length;
    const bloqueado = estadoVistaAire.forzado || ultimoAire?.idle === "sin_respuesta";
    mandos.forEach(({input}) => { input.disabled = bloqueado; });
    mandosBloqueados.hidden = modo.value !== "manual" || (!bloqueado && mandos.length > 0);
    mandosBloqueados.textContent = estadoVistaAire.forzado
      ? L("Quitar el apagado forzado para aplicar ajustes.", "Release the forced shutdown to apply settings.")
      : L("Ajustes del nodo no disponibles.", "Node settings unavailable.");
    comoCorrige.hidden = modo.value !== "phase";
    sana.campo.hidden = !cuidarVpd.checked;
    vpdSinControl.hidden = !cuidarVpd.checked || ambientes.some((c) => c.variable === "vpd" && c.active);
    pintarRotulo();
    validar.refresh();
  };
  modo.addEventListener("change", modoVisible);
  cuidarVpd.addEventListener("change", modoVisible);
  const g = (v) => Number.isFinite(v) ? fmt(v, 1) + "\u00a0°C" : "—";
  const wizard = asistenteAire(gen, refrescar, ai.equipment?.device);
  let serial = 0;
  // Forzar apagado: orden manual OFF sin plazo en la salida del aire. Es la única forma de que quede apagado:
  // el master no le manda nada más, ni en una emergencia. Soltar devuelve la salida al control.
  let salidaAire = ""; const estadoVistaAire = {forzado: false, asistenteArriba: false};
  const forzar = requiereMaster(h("button", {type: "button", class: "danger", "data-aire-forzar": "", onclick: async () => {
    if (!salidaAire) return;
    try {
      if (estadoVistaAire.forzado) await api("auto", {output: salidaAire});
      else {
        if (!(await confirmarAqui(forzar, L("¿Apagar el aire? El master no le envía nada más, ni en una emergencia.", "Turn the air conditioner off and have the master send it nothing else, not even in an emergency?"), L("Apagar el aire", "Turn off the air conditioner")))) return;
        await api("manual", {output: salidaAire, on: false});
      }
      toast(T.guardado);
      await refrescar();
    } catch (e) { toast(e.message); }
  }}));
  // Sin guardar un cambio de modo, la consigna todavía no se le pidió al aire; sin lectura del canopy, en Dinámico el aire no sabe la temperatura.
  let ultimoAire = null, ultimasSalidas = st.outputs || [], ambientes = st.controllers || [];
  const pintarRotulo = () => {
    const a = ultimoAire;
    if (!a) return;
    const sinEnviar = modo.value !== modoGuardado || modo.value === "manual" || !AIRE_MANDA.has(a.idle || "") || (a.equipment?.assistant && !a.equipment.configured) || !a.output;
    rotuloConsigna.textContent = sinEnviar ? L("temperatura calculada", "calculated temperature") : L("temperatura pedida", "requested temperature");
    notaConsigna.textContent = sinEnviar ? L("sin enviar", "not sent") : "";
    canopy.textContent = Number.isFinite(a.temp) ? L("La planta está a ", "The canopy is at ") + g(a.temp) + (Number.isFinite(a.target) ? L("; objetivo ", "; target ") + g(a.target) : "")
      : !sinEnviar && modo.value === "phase" ? L("Sin lectura de la planta: el aire no sabe la temperatura", "No canopy reading: the air conditioner does not know the temperature")
        : L("Sin lectura de la planta", "No canopy reading") + (Number.isFinite(a.target) ? L("; objetivo ", "; target ") + g(a.target) : "");
  };
  function pintar(a, devices, outputs = []) {
    ultimoAire = a;
    pintarRotulo();
    consigna.textContent = g(a.setpoint);
    ultimasSalidas = outputs || [];
    const r = a.output && !porIr ? (outputs || []).find((o) => o.key === a.output)?.reported : null;
    // Por IR sin nodo el equipo no contesta: la consigna es la última orden.
    // Muchos nodos no saben la consigna y no hace falta repetirlo; que no haya informado nada, sí.
    const nodoMudo = !!r && [r.on, r.mode, r.temp].every((x) => x == null);
    informada.hidden = !porIr && !nodoMudo && !Number.isFinite(r?.temp);
    informada.replaceChildren(...(porIr ? [L("Sin confirmar: el aire no responde", "Assumed setpoint: the air conditioner does not reply")] : informada.hidden ? [] : nodoMudo ? [L("El nodo todavía no informó nada", "The node has not reported anything yet")] : [L("El nodo informa ", "The node reports ") + g(r.temp),
      Number.isFinite(r.temp_age_s) ? ", " : "", edadLectura(r.temp_age_s) || ""]));
    salida.hidden = !Number.isFinite(a.outlet_c);
    salida.textContent = salida.hidden ? "" : L("Del aire sale a ", "Air leaves at ") + g(a.outlet_c);
    motivo.textContent = motivoAire(a);
    motivo.hidden = !motivo.textContent;
    // Por qué el aire pide esa consigna (a.why del firmware); la lógica no cambia, sólo se explica.
    const porqueAire = {
      fija: L("Temperatura fija, sin tener en cuenta la sala.", "Fixed setpoint: it does not look at the room."),
      franja: L("Temperatura inicial con cada cambio de luz; después se ajusta automáticamente.", "It starts at this temperature at each light change and then corrects itself."),
      limite: L("Quedó en el límite del equipo: la sala pedía ir más allá.", "Held at the equipment limit: the room asked to go further."),
      vpd_bajo: L("VPD bajo con el deshumidificador al máximo: no sube la temperatura pedida.", "Low VPD with the dehumidifier at its limit: the setpoint is not raised."),
      vpd_alto: L("VPD alto con el deshumidificador apagado: no baja la temperatura pedida.", "High VPD with the dehumidifier off: the setpoint is not lowered."),
    };
    porque.textContent = a.idle || a.emergency || !a.output ? "" : porqueAire[a.why] ?? "";
    porque.hidden = !porque.textContent;
    motivo.className = a.emergency ? "notice error" : a.idle ? "notice warning" : "mute";
    salidaAire = a.output;
    estadoVistaAire.forzado = a.idle === "apagado_forzado";
    forzar.className = estadoVistaAire.forzado ? "ghost" : "danger";
    forzar.textContent = estadoVistaAire.forzado ? L("Retomar control", "Resume control") : L("Forzar apagado", "Force off");
    pieForzar.hidden = !salidaAire;
    const nodo = devices.find((d) => d.id === (a.equipment?.device || a.device));
    const rango = porIr ? {min: a.equipment?.min_c, max: a.equipment?.max_c, step: a.equipment?.step_c} : ajusteNodoAire(nodo, "number/Consigna");
    if (porIr && modo.value !== "manual") {
      const pedido = pedidoIr(salidaIr(a, outputs));
      mandos.forEach((m, i) => {
        const valor = i === 0 ? pedido.temp : pedido.mode;
        const limpio = leerMando(m) === m.aplicado && m.input !== document.activeElement;
        m.aplicado = valor ?? "";
        if (limpio) m.input.value = valor ?? "";
      });
    }
    if (!porIr && modo.value !== "manual") for (const mando of mandos) {
      const ajuste = ajusteNodoAire(nodo, mando.entity);
      if (!ajuste || ajuste.value == null) continue;
      const limpio = leerMando(mando) === mando.aplicado && mando.input !== document.activeElement;
      mando.aplicado = ajuste.value;
      if (limpio) mando.input.value = ajuste.value;
    }
    const ir = porIr ? pedidoIr(salidaIr(a, outputs)) : null;
    const datos = porIr ? [ir.temp, MODOS_IR[ir.mode], null]
      : [rango?.value, ajusteNodoAire(nodo, "select/Modo")?.value, ajusteNodoAire(nodo, "select/Ventilador")?.value];
    pedidoManual.hidden = !esDedicado || a.mode !== "manual" || estadoVistaAire.forzado || datos.every((x) => x == null);
    const valores = [Number.isFinite(datos[0]) ? g(datos[0]) : null, datos[1],
      datos[2] ? L("Ventilador: ", "Fan: ") + rotuloVentilador(datos[2]) : null].filter(Boolean);
    pedidoManual.replaceChildren(h("span", {class: "mute"}, porIr ? L("Pedido al aire", "Sent to the air conditioner") : L("Ajustes en el nodo", "Node settings")), h("strong", {}, valores.join(" · ")));
    pide.hidden = esDedicado && a.mode === "manual";
    modoVisible();
    for (const input of [dia, noche]) {
      input.min = rango?.min ?? 18;
      input.max = rango?.max ?? 28;
      input.step = rango?.step > 0 ? rango.step : 1;
    }
    validar.refresh();
    // Sin equipo, un primer paso lleva a Equipos. Sólo se muestra u oculta: el control que se edita no se vuelve a armar.
    const sinEquipo = !a.equipment && !a.output && !a.device;
    primerPaso.hidden = !sinEquipo;
    // Lo que se está editando no se pliega bajo el cursor si el sondeo desvincula el equipo.
    if (sinEquipo && !verSinEquipo && cuerpoControl.contains(document.activeElement)) { verSinEquipo = true; desplegar.setAttribute("aria-expanded", "true"); }
    cuerpoControl.hidden = sinEquipo && !verSinEquipo;
    // Un climate/ no tiene nada que elegir en Equipo; un IRHVAC sí: la marca.
    wizard.equipo.hidden = sinEquipo || (porIr && a.equipment?.via !== "irhvac");
    // Sin protocolo confirmado, el asistente va arriba de todo; con protocolo, después del control. Sólo se mueve si cambia el lugar.
    actualizarVistaAsistenteAire(a, devices, wizard, columnas, lateral, estadoVistaAire);
  }
  async function refrescar() {
    const n = ++serial;
    const [nuevo, equipos] = await Promise.all([api("state"), api("devices")]);
    if (gen !== generation || n !== serial || !nuevo.aire) return;
    ambientes = nuevo.controllers || [];
    pintar(nuevo.aire, equipos.devices || [], nuevo.outputs);
  }
  // «Forzar apagado» es una salida de emergencia, no un ajuste: va en su tarjeta, explicado, lejos del modo.
  const pieForzar = h("section", {class: "card aire-card aire-forzar", "aria-label": L("Forzar apagado", "Force off")}, forzar,
    h("p", {class: "mute"}, L("Queda apagado aunque haya una emergencia.", "It stays off even in an emergency.")));
  // Sin nodo IR nadie recibe modo ni consignas: quedan plegados detrás del primer paso.
  const cuerpoControl = h("div", {"data-aire-modo-consignas": ""}, field(L("Modo", "Mode"), modo), fijas, manual, mandosBloqueados, ajustes,
    barraGuardar(vig, guardar, validar.refresh, validar, L("Aplicar cambios", "Apply changes")));
  let verSinEquipo = false;
  const desplegar = h("button", {type: "button", class: "ghost", "aria-expanded": "false", "data-aire-desplegar": "", onclick: () => {
    verSinEquipo = !verSinEquipo;
    desplegar.setAttribute("aria-expanded", String(verSinEquipo));
    cuerpoControl.hidden = !verSinEquipo;
  }}, L("Modo y consignas", "Mode and setpoints"));
  const seccionControl = h("section", {class: "card aire-card", "data-aire-seccion": "control", "aria-label": L("Control del aire", "Air conditioner control")}, metricas, porque, motivo,
    cuerpoControl);
  const lateral = h("div", {}, wizard.equipo, pieForzar), columnas = h("div", {class: "dos-columnas"}, seccionControl, lateral);
  const primerPaso = h("section", {class: "card", hidden: true}, h("h2", {}, L("Conectar un equipo de aire", "Connect an air conditioner")),
    h("p", {class: "mute"}, L("Registrar el nodo IR en Equipos.", "Register the IR node in Devices.")),
    h("div", {class: "acciones"}, h("a", {class: "btn", href: "#dispositivos", "data-aire-primer-paso": ""}, L("Ir a Equipos", "Go to Devices")), desplegar));
  renderApp(gen, primerPaso, columnas);
  pintar(st.aire, dev.devices || [], st.outputs);
  modoVisible();
  timer = setInterval(() => { if (gen === generation) refrescar().catch(() => {}); }, STATE_MS);
}
