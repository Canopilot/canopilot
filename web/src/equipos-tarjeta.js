// La tilde «Protección del compresor», prendida de fábrica. Sacarla pregunta en el lugar (nunca window.confirm): la tilde
// sigue puesta y el cambio no cuenta hasta tocar «Sacar la protección»; «Cancelar» deja todo como estaba. Volver a ponerla
// no pregunta. nombreDe() es el nombre de la salida (su rótulo o, si no tiene, su función).
function tildaProteccion(marcada, nombreDe) {
  const tilde = h("input", {type: "checkbox", checked: marcada, "data-proteccion": ""});
  const texto = h("p", {}, "");
  let sacando = false;
  const sacar = () => { pregunta.hidden = true; sacando = true; tilde.checked = false; tilde.dispatchEvent(new Event("change", {bubbles: true})); sacando = false; };
  const pregunta = h("div", {class: "nota warn", "data-proteccion-pregunta": "", role: "alert", hidden: true}, texto,
    h("div", {class: "row"},
      h("button", {type: "button", "data-proteccion-sacar": "", onclick: sacar}, L("Sacar la protección", "Remove the protection")),
      h("button", {type: "button", class: "ghost", "data-proteccion-cancelar": "", onclick: () => { pregunta.hidden = true; }}, L("Cancelar", "Cancel"))));
  tilde.addEventListener("change", (ev) => {
    if (sacando) return;
    if (tilde.checked) { pregunta.hidden = true; return; }
    // Todavía no cambió nada: la tilde vuelve y el evento no llega a quien vigila los cambios de la tarjeta.
    ev.stopImmediatePropagation();
    tilde.checked = true;
    texto.textContent = L("¿Quitarle la protección al ", "Are you sure you want to remove the protection from the ") + nombreDe() + "?";
    if (!pregunta.isConnected) tilde.after(pregunta);
    pregunta.hidden = false;
  });
  return tilde;
}
function textoEstadoDeTarjetaEquipo(d, esFilaSalida) {
  const familia = {"canopilot.aire": "aire", "canopilot.co2": "co2"}[d?.firmware?.project] || familiaDe(d) || d.kind;
  if (d.status !== "new" && familia === "potencia" && d?.firmware?.project !== "canopilot.potencia" && !d.cp_node) {
    const roles = [...new Set(d.links.filter((l) => l.role && esFilaSalida(l.entity)).map((l) => l.role))];
    return roles.length === 1 ? nombreClave(roles[0]) : L("Salidas", "Outputs");
  }
  const rotulos = {aire: L("Aire", "Air"), co2: "CO₂"};
  return d.status === "new" ? T.nuevo : familia ? rotulos[String(familia).toLowerCase()] || inicial(familia) : L("Equipo", "Device");
}

// Una tarjeta de equipo se arma por piezas. «ficha» es el objeto que comparten: arranca con lo que recibe deviceCard
// (d, room, alGuardar, contexto, alOrdenar) y cada pieza publica en él lo que otra necesita. Una pieza toma de la ficha lo que
// ya está armado cuando ella corre y escribe «ficha.x» para lo que arma otra pieza después y sólo usa al interactuar (o lo que
// se reasigna, como idAlta). El orden de armado es el de deviceCard; los cambios por sondeo y por «aceptar» pasan por los
// métodos de la tarjeta (cablearTarjeta). El formulario de confirmar (salidas, revisar y guardar) está en confirmar-equipo.js.

// Identidad y conexión: el validador de nombres, el rótulo, el ID del alta (ficha.idAlta, null una vez dado de alta), usuario, clave, host y puerto.
function camposDeEquipo(ficha) {
  const {d} = ficha;
  const nombresValidos = validator();
  const validarRotulo = (i, obligatorio = () => false) => nombresValidos.check(i, (s) => obligatorio() && !s ? L("Otro necesita un título", "Other needs a title") : new TextEncoder().encode(s).length > 128 ? L("Máximo 128 bytes de texto", "Maximum 128 bytes of text") : null, {text: true});
  const links = new Map(d.links.map((l) => [l.entity, l]));
  // Los number y los switch de configuración son ajustes del nodo (van en Avanzado), no sensores ni salidas para enlazar.
  const ajustes = new Set((d.settings || []).map((s) => s.entity));
  // Las salidas no tienen fila acá: se configuran en «Configurar salidas» y sus enlaces de d.links se mandan tal cual.
  const esFilaSalida = (e) => tipoFilaSalida(e, d.driver, ajustes) !== null;
  const entities = [...new Set([...d.seen.filter((e) => !e.startsWith("number/") && !ajustes.has(e)), ...d.links.map((l) => l.entity)])];
  const visible = text(d.label || "", L("Opcional", "Optional")); visible.maxLength = 128; visible.dataset.deviceLabel = ""; visible.dataset.campo = "label"; validarRotulo(visible);
  // El ID se elige una sola vez, al dar de alta: todavía no hay claves ni historial que dependan de él. Después queda fijo.
  ficha.idAlta = d.status === "new" ? text(d.id, L("Ej.: clima4", "E.g.: clima4")) : null;
  if (ficha.idAlta) ficha.idAlta.dataset.campo = "id";
  const user = text(d.user || (d.driver === "shelly" ? "admin" : ""), L("Opcional", "Optional")); user.dataset.campo = "user";
  const hostInput = text(d.host), puertoInput = h("input", {type: "number", min: "1", max: "65535", step: "1", value: d.port ?? 80});
  hostInput.dataset.campo = "host"; puertoInput.dataset.campo = "port"; puertoInput.required = true;
  nombresValidos.check(puertoInput, RULE.varias(
    RULE.requerido(),
    RULE.entre(1, 65535),
    (n) => n !== null && !Number.isInteger(n) ? L("Tiene que ser un número entero", "It must be a whole number") : null
  ));
  const conexionEditable = d.driver !== "zigbee2mqtt";  // un Zigbee se identifica por su IEEE: su host no se edita
  const pass = h("input", {type: "password", placeholder: d.auth ? L("(Sin cambios)", "(No changes)") : L("Opcional", "Optional")});
  pass.dataset.campo = "password";
  const idElegido = () => (ficha.idAlta && val(ficha.idAlta).trim()) || d.id;
  Object.assign(ficha, {nombresValidos, validarRotulo, links, esFilaSalida, entities, visible, user, hostInput, puertoInput, conexionEditable, pass, idElegido});
}

// Qué propone el clasificador del alta para cada señal, y si el equipo es sólo de sensores (exclusivo).
function propuestasDeAlta(ficha) {
  const {d, entities} = ficha;
  // La clave sugerida sale del clasificador o, si el equipo es sólo sensores, del catálogo de Clima y de la lectura de CO₂.
  // No asigna rol ni se guarda sola. Una salida no hereda función del nombre ni de la posición: se elige en el alta.
  const clasificacion = d.status === "new" ? clasificarAlta(d) : null;
  const propuestas = clasificacion ? new Map(clasificacion.proposals.map((p) => [p.entity, p.key])) : null;
  const porcentajes = new Map((clasificacion?.ambiguities || []).filter((a) => a.code === "porcentaje_sin_punto")
    .map((a) => [a.entities[0], a.point ? a.point + "/rh" : "rh"]));
  const salidasClasificadas = new Set((clasificacion?.unrecognized || []).filter((u) => u.code === "salida_generica").map((u) => u.entity));
  const units = d.units && typeof d.units === "object" && !Array.isArray(d.units) ? d.units : {};
  // Zigbee publica los relés por propiedad (p. ej. state), sin un dominio switch/: el master los publica como salida con familia.
  const esSalidaPublicada = (e) => {
    const tabla = d.admitted_roles && typeof d.admitted_roles === "object" && d.admitted_roles[e];
    return Array.isArray(tabla?.potencia) || Array.isArray(tabla?.riego);
  };
  const exclusivo = d.status === "new" && entities.length > 0 && entities.every((e) =>
    !esSalidaEntidad(e, d.driver) && !salidasClasificadas.has(e) && !esSalidaPublicada(e));
  Object.assign(ficha, {propuestas, porcentajes, units, exclusivo});
}

// Función de una señal y lo que depende de ella: regulable, apagar sin dueño y protección del compresor. Recibe lo de la señal que ya se armó.
function camposDeRol(ficha, {e, tipo, l, label, mag, key}) {
  const {d, links} = ficha;
    // Con admitted_roles manda el master. Sin el campo se conserva la lista local, para un fixture o un master viejo.
    // Uno guardado que no entra se deja elegido y se marca; no se borra al guardar. La corrección sigue saliendo de la magnitud.
    const delMaster = !!d.admitted_roles && typeof d.admitted_roles === "object" && !Array.isArray(d.admitted_roles);
    const baseRoles = delMaster ? ["", ...rolesAdmitidos(d, e)] : (mag ? mag.roles : ROLES);
    // "/lux": roles que el master admite sólo si la clave termina en /lux. En una señal ya guardada la clave no se edita.
    const conLux = delMaster && d.admitted_roles[e]?.["/lux"];
    const condicionados = Array.isArray(conLux) ? conLux : [];
    const rolesParaClave = () => {
      if (!condicionados.length || links.has(e)) return baseRoles;
      const sinCondicion = baseRoles.filter((r) => !condicionados.includes(r));
      const sufijo = key.value.trim();
      return sufijo === "lux" || sufijo.endsWith("/lux") ? [...sinCondicion, ...condicionados] : sinCondicion;
    };
    let compatibles = new Set(rolesParaClave());
    const rolGuardado = l.role || "";
    const opcionesRol = () => {
      const opciones = Object.fromEntries([...compatibles].map((r) => [r, r ? nombreClave(r) : L("Sin función", "No function")]));
      if (rolGuardado && !compatibles.has(rolGuardado)) opciones[rolGuardado] = nombreClave(rolGuardado) + L(" (no corresponde)", " (does not match)");
      return opciones;
    };
    const role = select(opcionesRol(), rolGuardado);
    const campoRol = field(L("Función", "Function"), role);
    const verCampoRol = () => { campoRol.hidden = compatibles.size === 1 && !rolGuardado; };
    verCampoRol();
    const notaRol = h("p", {class: "nota warn", "data-rol-incompatible": "", hidden: !rolGuardado || compatibles.has(rolGuardado)},
      L("Esta función no corresponde a esta señal.", "This function does not match this signal."));
    // Sólo una light de ESPHome recibe brillo; la tilde aparece con rol Luz y viene puesta (config sin el campo = regulable).
    const regulable = tipo === "light" ? h("input", {type: "checkbox", checked: l.dimmable !== false, "data-regulable": ""}) : null;
    const campoRegulable = regulable ? field(L("Regulable", "Dimmable"), regulable, AYUDA_REGULABLE) : null;
    const verRegulable = () => { if (campoRegulable) campoRegulable.hidden = role.value !== "luz"; };
    // apagar_sin_dueno, sólo en una salida: tildada de fábrica (config sin el campo = true). Destildada, una salida que
    // el master encuentra prendida y nadie pide queda como está (las lámparas de la Potencia). La válvula de CO₂ y el
    // riego (bomba y zonas) no la muestran: se apagan igual.
    const salida = esSalidaEntidad(e, d.driver);
    const sinDueno = salida ? h("input", {type: "checkbox", checked: l.apagar_sin_dueno !== false, "data-sin-dueno": ""}) : null;
    const campoSinDueno = sinDueno ? field(L("Apagar si queda prendida sin dueño", "Turn off if left on with no owner"), sinDueno,
      L("Desmarcada, si el master la encuentra prendida y nadie la pide (por ejemplo después de un reinicio), la deja como está. Sirve para la salida que prende las lámparas.", "Unticked, if the master finds it on and nobody is asking for it (for example after a restart), it leaves it as it is. Useful for the output that powers the lamps.")) : null;
    const verSinDueno = () => { if (campoSinDueno) campoSinDueno.hidden = ["co2_valvula", "co2", "bomba"].includes(role.value) || /^zona\d+$/.test(role.value); };
    // Protección del compresor: sólo una salida con rol de compresor la muestra, prendida de fábrica (config sin el campo = true).
    const proteccion = salida ? tildaProteccion(l.protection !== false, () => (val(label).trim() || nombreClave(role.value)).toLowerCase()) : null;
    const campoProteccion = proteccion ? field(L("Protección del compresor", "Compressor protection"), proteccion, AYUDA_PROTECCION) : null;
    const verProteccion = () => { if (campoProteccion) campoProteccion.hidden = !ROLES_COMPRESOR.includes(role.value); };
    const verRol = () => { notaRol.hidden = !role.value || compatibles.has(role.value); };
    role.addEventListener("change", () => { verRol(); verRegulable(); verSinDueno(); verProteccion(); ficha.pintarCapacidades(); });
    // Una clave /lux suma luz_sensor y otra lo saca. Va antes que el repintado de capacidades de filaDeSenal, que lee el rol.
    key.addEventListener("input", () => {
      if (!condicionados.length || links.has(e)) return;
      const nuevos = rolesParaClave();
      if (nuevos.length === compatibles.size && nuevos.every((r) => compatibles.has(r))) return;
      const elegido = role.value;
      compatibles = new Set(nuevos);
      role.replaceChildren(...Object.entries(opcionesRol()).map(([value, nombre]) => h("option", {value}, nombre)));
      role.value = compatibles.has(elegido) || elegido === rolGuardado ? elegido : "";
      verCampoRol();
      verRol();
    });
    verRegulable();
    verSinDueno();
    verProteccion();
  return {role, campoRol, notaRol, regulable, campoRegulable, sinDueno, campoSinDueno, proteccion, campoProteccion};
}

// Bajo la salida que tiene la válvula de CO₂, cada cosa por separado: la lectura de CO₂ (con el estado del master), el borne
// pedido al nodo o confirmado (pendiente: el aviso y «Reintentar», que relee antes de pedirlo otra vez), el bloqueo con su
// causa y cuánto estuvo abierta en la última hora, con el dato del nodo (null: sin lectura o vencida).
function lineasValvula(d, enlace, st) {
  if (!enlace || (enlace.role !== "co2_valvula" && enlace.role !== "co2")) return [];
  // El borne lo dice el master por salida (valve_port: el CH pedido y si el nodo lo confirmó); la web no copia la regla.
  const lineas = [], pedido = (st?.outputs || []).find((o) => o.key === enlace.key)?.valve_port, guardia = st?.co2_guard;
  const conLectura = typeof guardia?.ppm === "number";
  if (guardia) lineas.push(h("p", {class: conLectura ? "mute" : "nota warn", "data-valvula-sensor": ""}, conLectura ? "CO₂: " + Math.round(guardia.ppm) + " ppm"
    : guardia.reading_block === "sin sensor de CO2" ? L("Falta un sensor de CO₂ en la sala: no abre", "There is no CO₂ sensor in the room: it won't open")
    : L("Sin lectura de CO₂: no abre", "No CO₂ reading: it won't open")));
  if (pedido && !pedido.confirmed) {
    const canal = pedido.channel, puerto = puertoValvula(d);
    const reintentar = h("button", {type: "button", class: "ghost chico", "data-valvula-reintentar": ""}, L("Reintentar", "Retry"));
    reintentar.addEventListener("click", async () => {
      reintentar.disabled = true;
      try {
        const {devices} = await api("devices");
        const ahora = puertoValvula((devices || []).find((x) => x.id === d.id) || {});
        if (ahora?.value !== canal) await api("devices/setting", {device: d.id, entity: (ahora || puerto)?.entity, value: canal});
        toast(L("Pedido enviado", "Request sent"));
      } catch (e) { toast(e.message); }
      finally { reintentar.disabled = false; }
    });
    lineas.push(h("p", {class: "nota warn", "data-valvula-borne": ""},
      L("No se confirmó el borne de la válvula · pedido: ", "Valve channel not confirmed · requested: ") + canal, " ", reintentar));
  } else if (pedido) lineas.push(h("p", {class: "mute", "data-valvula-canal": ""}, L("Borne confirmado: ", "Channel confirmed: ") + pedido.channel));
  // La falta de lectura ya la dice la línea del sensor; acá, el tope y los bloqueos del guardián.
  const causas = guardia ? [conLectura ? guardia.reading_block : "", ...(guardia.blocks || []).map((b) => b?.text)].filter(Boolean) : [];
  if (causas.length) lineas.push(h("p", {class: "nota warn", "data-valvula-bloqueo": ""}, L("No abre: ", "Won't open: ") + causas.map((c) => avisoEnIdioma(c)).join(" · ")));
  if (Object.hasOwn(d, "co2_valve_hour_s")) lineas.push(h("p", {class: "mute", "data-valvula-hora": ""},
    L("Abierta en la última hora: ", "Open in the last hour: ") + (typeof d.co2_valve_hour_s === "number" ? dur(d.co2_valve_hour_s) : L("Sin lectura", "No reading")) +
    (typeof d.co2_valve_left_s === "number" ? L(" · Queda ", " · Left ") + dur(d.co2_valve_left_s) : "")));
  return lineas;
}

// La fila de una señal (sensor, binary_sensor, light…): nombre visible, función, corrección y lo que la función habilita. Las salidas no tienen fila acá.
function filaDeSenal(ficha, e) {
  const {d, links, units, propuestas, porcentajes, exclusivo, validarRotulo, nombresValidos} = ficha;
  const l = links.get(e) || {};
  const nombreTercero = nombreMedicionDeTercero(e, d.driver);
  // El título es el nombre de la medición. El tipo va de subtítulo, salvo «Sensor», que sería casi todas.
  const i = e.indexOf("/"), tipo = nombreTercero ? "sensor" : i < 0 ? "" : e.slice(0, i), nombre = nombreEntidadVisible(i < 0 ? e : e.slice(i + 1));
  const unidad = Object.prototype.hasOwnProperty.call(units, e) ? units[e] : undefined;
  const clima = canalClima(e, unidad);
  const co2 = links.has(e) ? null : canalCo2(e, unidad);
  let sugerida = null;
  if (!clima?.contradictorio && !co2?.contradictorio) {
    if (!links.has(e) && clima?.key) sugerida = clima;
    else if (exclusivo && co2?.key) sugerida = co2;
    else if (propuestas?.get(e)) sugerida = {key: propuestas.get(e), nombre: nombreDeSufijo(propuestas.get(e))};
  }
  const propuesta = sugerida?.key || "";
  const label = text(l.label || "", L("Opcional", "Optional")); label.maxLength = 128; label.dataset.entityLabel = e; label.dataset.campo = e; validarRotulo(label);
  const key = text(l.key || propuesta, L("Igual que la función", "Same as the function"));
  // «Usar»: tildada se da de alta. Destildada no, y el master tampoco la enlaza solo después (unused del confirm).
  const usar = exclusivo ? h("input", {type: "checkbox", "data-usar": ""}) : null;
  if (usar) usar.checked = !!propuesta || links.has(e);
  const nombreCap = nombreTercero || sugerida?.nombre || inicial(nombre);
  usar?.addEventListener("change", () => ficha.pintarCapacidades());
  const mag = tipo === "sensor" || tipo === "binary_sensor" ? magnitudSensor(tipo, e, unidad) : null;
  const {role, campoRol, notaRol, regulable, campoRegulable, sinDueno, campoSinDueno, proteccion, campoProteccion} = camposDeRol(ficha, {e, tipo, l, label, mag, key});
  const puerta = e === "binary_sensor/Puerta" && esPotencia(d) ? filaDePuerta(ficha, e, role, campoRol) : null;
  key.addEventListener("input", () => { if (usar && key.value.trim()) usar.checked = true; ficha.pintarCapacidades(); });
  // Corrección sólo en mediciones. En un diagnóstico con corrección guardada no hay campo: no se manda 0 y el master la conserva.
  const uni = unidad ? " " + unidad : "";
  const offsetGuardado = links.get(e)?.offset;
  const correccion = mag && mag.medicion && UNIDADES_CORREGIBLES.includes(unidad) ? num(offsetGuardado || "", "0.1") : null;
  if (correccion) { correccion.dataset.offset = e; correccion.placeholder = "0"; nombresValidos.check(correccion, RULE.entre(-1000, 1000, uni)); }
  const campoCorreccion = correccion ? field(L("Corrección", "Correction") + " (" + unidad + ")", correccion, ayudaCorreccion(unidad)) : null;
  const marcaCorreccion = !correccion && tipo === "sensor" && offsetGuardado !== undefined && offsetGuardado !== null && offsetGuardado !== "" && Number(offsetGuardado) !== 0
    ? h("p", {class: "nota warn", "data-correccion-incompatible": ""}, L("Corrección guardada ", "Saved correction ") + offsetGuardado + (unidad ? " " + unidad : "") + L(": no corresponde a esta señal.", ": does not match this signal.")) : null;
  const humedad = !propuesta && !links.has(e) ? porcentajes.get(e) : null;
  const titulo = rotulo(l) || clima?.nombre || nombreTercero || (/(^|\/)(temp|rh|lux|co2|pressure)$/.test(l.key || "") ? nombreDeSufijo(l.key) : "") || inicial(nombre);
  const tituloEl = h("strong", {}, titulo);
  // Si dos señales se llaman igual («Temperatura» de dos SHT), cada una suma su sensor: la letra A/B o el chip.
  const slot = String(slotsPuntosVisibles[lugarDe(l.key || "")] || "").trim(), chip = clima?.key ? clima.key.split("/")[0] : "";
  const distintivo = slot === "A" || slot === "B" ? "Sensor " + slot : chip ? chipVisible(chip) : nombre;
  return {e, key, label, role, regulable, sinDueno, proteccion, correccion, usar, nombreCap, humedad, unidad, titulo, tituloEl, distintivo,
    pintarLectura: puerta?.pintarLectura, pendientesPuerta: puerta?.pendientes, el: h("div", {class: "sub", "data-entidad": e},
    h("div", {class: "entidad"}, tituloEl, tipo && tipo !== "sensor" ? h("span", {class: "mute"}, TIPOS_ENTIDAD[tipo] || inicial(tipo.replace(/_/g, " "))) : null,
      l.present === false ? h("span", {class: "chip warning", "data-entity-absent": e}, L("Ausente", "Absent")) : null),
    h("div", {class: "grid2"}, field(L("Nombre visible", "Display name"), label), campoRol, campoCorreccion), puerta?.el, notaRol, marcaCorreccion, campoRegulable, campoSinDueno, campoProteccion)};
}

// La Puerta de una Potencia: un interruptor en lugar de Función, la lectura en vivo y sus dos ajustes del nodo, con su propio Guardar.
function filaDePuerta(ficha, e, role, campoRol) {
  const {d, contexto, links} = ficha;
  campoRol.hidden = true;
  const conectada = h("input", {type: "checkbox", role: "switch", "data-puerta-conectada": "", checked: role.value === "puerta"});
  conectada.disabled = role.value !== "puerta" && ![...role.options].some((o) => o.value === "puerta");
  const lectura = h("p", {class: "mute", "data-puerta-lectura": ""});
  const pintarLectura = (st) => {
    const clave = links.get(e)?.key;
    const sensor = clave ? (st?.sensors || []).find((x) => x.key === clave) : null;
    const v = sensor ? sensor.value : d.values?.[e];
    const n = typeof v === "boolean" ? Number(v) : v;
    lectura.textContent = L("Lectura: ", "Reading: ") + (typeof n === "number" && Number.isFinite(n) ? (n > 0.5 ? L("Abierta", "Open") : L("Cerrada", "Closed")) : L("Sin lectura", "No reading"));
  };
  pintarLectura(contexto?.state);
  const entradas = [["switch/Invertir puerta", L("Invertir lectura", "Invert reading"), "Invertir puerta"],
    ["switch/Puerta corta CO2", L("Cortar el CO₂ con la puerta abierta", "Cut the CO₂ while the door is open"), "Puerta corta CO2"]]
    .map(([entity, texto, clave]) => ({s: ajusteDeEquipo(d, entity), texto, clave})).filter((x) => x.s)
    .map((x) => ({...x, input: h("input", {type: "checkbox", "data-campo": x.s.entity, checked: x.s.value === 1}), base: x.s.value === 1 ? 1 : 0}));
  const valor = (x) => x.input.checked ? 1 : 0;
  const guardar = h("button", {type: "button", "data-guardar-puerta": ""}, T.guardar);
  guardar.addEventListener("click", async () => {
    const cambios = entradas.filter((x) => valor(x) !== x.base).map((x) => ({entity: x.s.entity, value: valor(x), x}));
    if (!cambios.length) { toast(L("No hay cambios para guardar", "There are no changes to save")); return; }
    guardar.disabled = true;
    const {aplicados, fallo} = await escribirAjustesEquipo(d.id, cambios);
    guardar.disabled = false;
    aplicados.forEach((c) => { c.x.base = c.value; });
    pintarPendiente?.();
    toast(fallo ? L("No se aplicó: ", "Not applied: ") + fallo.cambio.x.texto + ". " + fallo.error.message
      : L("Se aplicaron: ", "Applied: ") + aplicados.map((c) => c.x.texto).join(", "));
  });
  const ajustes = entradas.length ? h("div", {class: "sub", "data-puerta-ajustes": ""},
    ...entradas.map((x) => h("label", {class: "chk"}, x.input, x.texto, AYUDAS_AJUSTES_EQUIPO[x.clave] ? ayuda(AYUDAS_AJUSTES_EQUIPO[x.clave], x.texto) : null)), guardar) : null;
  const ver = () => { if (ajustes) ajustes.hidden = !conectada.checked; };
  conectada.addEventListener("change", () => {
    role.value = conectada.checked ? "puerta" : "";
    role.dispatchEvent(new Event("change"));
    ver();
  });
  ver();
  return {pintarLectura, pendientes: () => entradas.filter((x) => valor(x) !== x.base).map((x) => [x.s.entity, valor(x)]),
    el: h("div", {"data-puerta": ""}, h("label", {class: "chk"}, conectada, L("Hay un contacto de puerta conectado", "A door contact is connected")), lectura, ajustes)};
}

// Dos filas con el mismo título suman su distintivo: «Temperatura (Sensor A)», «Temperatura (SHT3x 44)».
function titulosSinRepetir(rows) {
  const repetidos = rows.map((r) => r.titulo).filter((t, n, ts) => ts.indexOf(t) !== n);
  for (const r of rows) if (repetidos.includes(r.titulo) && r.distintivo !== r.titulo) r.tituloEl.textContent = r.titulo + " (" + r.distintivo + ")";
}

// Resumen de señales de un equipo nuevo sólo de sensores: la clave de cada una, su última lectura y un único botón de alta.
function resumenDeCapacidades(ficha) {
  const {d, links, rows, exclusivo, idElegido} = ficha;
  // El resumen muestra la clave completa (id/sufijo). El rótulo no entra. «No usar» (Usar destildada) omite esa fila aunque el campo tenga texto.
  const claveDe = (r) => {
    if (r.usar && !r.usar.checked) return "";
    const previa = links.get(r.e)?.key;
    if (previa) return previa;
    const sufijo = r.key.value.trim() || r.role.value || (r.usar && r.humedad);
    return sufijo ? idElegido() + "/" + sufijo : "";
  };
  // La última lectura de cada señal (d.values, sólo mientras el equipo es nuevo) ayuda a reconocerla antes de darla de alta.
  const valorVivo = (r) => {
    const v = d.values && typeof d.values === "object" ? d.values[r.e] : undefined;
    return Number.isFinite(v) ? fmt(v, Math.abs(v) >= 100 || Number.isInteger(v) ? 0 : 1) + (r.unidad ? "\u00a0" + r.unidad : "") : "";
  };
  const botonRegistrar = exclusivo ? h("button", {type: "button", "data-registrar": "", onclick: () => ficha.confirmarEquipo()}) : null;
  if (exclusivo) {
    for (const r of rows) {
      const codigo = h("code", {});
      const marca = h("span", {class: "cap-no-usar", "data-cap-estado": ""}, L("Falta elegir su función", "Its function is missing"));
      r.codigo = codigo;
      r.marca = marca;
      r.textoUsar = h("span", {"data-usar-texto": ""});
      r.cap = h("li", {"data-capacidad": r.e},
        h("span", {class: "cap-nombre"}, r.nombreCap), " ", h("b", {class: "cap-valor", "data-valor": ""}, valorVivo(r)), " ", codigo, " ", marca, " ",
        h("label", {class: "chk"}, r.usar, r.textoUsar),
        r.humedad ? h("p", {class: "mute"}, L("No se dio de alta: un % sin más datos puede no ser humedad de este sensor. Marcar «Usar» si lo es.",
          "Not added: a percentage on its own doesn't tell me if it is this sensor's humidity. Tick «Use» if it is.")) : null);
    }
  }
  const pintarCapacidades = () => {
    if (!exclusivo) return;
    let marcadas = 0;
    for (const r of rows) {
      const clave = claveDe(r);
      if (clave) marcadas++;
      r.cap.dataset.clave = clave;
      r.codigo.hidden = !clave;
      r.codigo.textContent = clave;
      r.marca.hidden = !!clave || !r.usar.checked;
      r.textoUsar.textContent = r.usar.checked ? L("Usar", "Use") : L("No usar", "Don't use");
    }
    botonRegistrar.textContent = !marcadas ? L("Registrar sin señales", "Register without signals")
      : marcadas === 1 ? L("Registrar la marcada", "Register the ticked one") : L("Registrar las ", "Register the ") + marcadas + L(" marcadas", " ticked ones");
  };
  if (ficha.idAlta) ficha.idAlta.addEventListener("input", () => pintarCapacidades());
  pintarCapacidades();
  const resumenCapacidades = exclusivo ? h("div", {class: "resumen-capacidades", "data-resumen-capacidades": ""},
    h("p", {class: "mute"}, L("Señales que se dan de alta. El nombre visible no cambia el id ni la clave.", "Signals to add. The display name does not change the id or the key.")),
    h("ul", {class: "lista-capacidades"}, ...rows.map((r) => r.cap)),
    botonRegistrar) : null;
  Object.assign(ficha, {botonRegistrar, claveDe, pintarCapacidades, resumenCapacidades, valorVivo});
}

function capacidadesTardias(ficha) {
  const {d, pintarZonaSalidas} = ficha;
  // Capacidades tardías: con el editor abierto no se reconstruyen los selects ni se pisa lo elegido.
  // Las filas que ya están reciben la lista de roles nueva; una fila que aparece se suma al final.
  // El repintado llama a cada sondeo: si no cambiaron salidas, ajustes ni roles, no se toca el editor.
  const firmaDe = (equipo) => JSON.stringify([equipo?.seen, equipo?.settings, equipo?.inventory, equipo?.firmware,
    equipo?.restore_outputs, equipo?.replace_references, equipo?.links?.map((l) => l.present), equipo?.admitted_roles]);
  let firmaCapacidades = firmaDe(d);
  const capacidades = (nuevo) => {
    const firma = firmaDe(nuevo);
    if (firma === firmaCapacidades) return;
    firmaCapacidades = firma;
    if (Array.isArray(nuevo.links)) {
      const vigentes = new Map(nuevo.links.map((l) => [l.entity, l.present]));
      d.links.forEach((l) => { l.present = vigentes.get(l.entity); });
    }
    for (const campo of ["seen", "settings", "inventory", "firmware", "restore_outputs", "replace_references", "admitted_roles"])
      if (Object.hasOwn(nuevo, campo)) d[campo] = nuevo[campo];
    ficha.pintarInventario();
    ficha.pintarRepuesto();
    ficha.resumen.replaceChildren(...resumenEquipo(d));
    ficha.pintarSalidas(ficha.estadoSalidasActual, true);
    pintarZonaSalidas();
    capacidadesEnEditor(ficha);
  };
  Object.assign(ficha, {capacidades});
}

// Cabecera: título, chip de familia, conexión, resumen y el estado compartido de la tarjeta (referencias, avisos visibles, salidas recién guardadas).
function cabeceraDeEquipo(ficha) {
  const {d, contexto, esFilaSalida} = ficha;
  const titulo = h("h2", {}, nombreEquipo(d));
  // Familia del chip: el proyecto del firmware manda (familiaDe no conoce Aire ni CO₂); si no, el kind de un equipo confirmado.
  const estado = h("span", {class: "pill"});
  const palabras = (valor) => valor.normalize("NFKD").replace(/\p{M}/gu, "").toLowerCase().match(/[a-z0-9]+/g) || [];
  const pintarTipo = () => {
    const tipo = textoEstadoDeTarjetaEquipo(d, esFilaSalida);
    const nombre = palabras(titulo.textContent).join(" ");
    estado.textContent = tipo;
    estado.hidden = d.status !== "new" && (" " + nombre + " ").includes(" " + palabras(tipo).join(" ") + " ");
  };
  pintarTipo();
  const rutaConexion = h("span", {"data-equipo-ruta": ""}, hostPuerto(d));
  const conexionTexto = h("div", {class: "mute"}, (DRIVERS[d.driver] || inicial(d.driver)) + " · ", rutaConexion,
    d.cp_node ? L(" · con respaldo", " · with backup") : "");
  const resumen = h("div", {class: "mute resumen-equipo"}, ...resumenEquipo(d));
  const estadoTarjeta = {
    referencias: referenciasDelEquipo(d, contexto),
    visiblesEquipo: [],
    salidasRecien: {obtener: () => salidasRecien, actualizar: (valor) => { salidasRecien = valor; }}
  };
  Object.assign(ficha, {titulo, pintarTipo, estado, conexionTexto, rutaConexion, resumen, estadoTarjeta});
}

// Salidas confirmadas del equipo con sus controles, y el aviso de ajustes de protección que el nodo todavía no confirmó.
function salidasDelEquipo(ficha) {
  const {d, contexto, esFilaSalida, alOrdenar} = ficha;
  const salidas = h("div", {class: "salidas-equipo"});
  // Ajustes de protección que el nodo todavía no confirmó (o rechazó): el compresor no prende hasta verlos publicados.
  const protecciones = h("div", {"data-protection-updates": "", role: "status", hidden: true});
  // El detalle va dentro de la tarjeta; con la tarjeta cerrada el aviso es el triángulo de la cabecera.
  const marcaProteccion = marcaProblema(null);
  marcaProteccion.dataset.protectionMark = "";
  // La salida de cada pedido, por su borne y su nombre: «CH5 · Deshumidificador». output es la clave del enlace de la salida.
  const salidaDelPedido = (u) => {
    const enlace = d.links.find((l) => l.key === u.output);
    const n = canalDe(enlace?.entity) ?? /Salida (\d+)/.exec(u.entity || "")?.[1];
    const ch = n ? "CH" + n : (enlace ? puertoVisible(borneDe(enlace.entity)) : u.entity);
    const funcion = !enlace ? "" : n ? funcionDeSalida(enlace) : nombreSalidaVisible(enlace.key, [d]);
    return {ch, nombre: ch + (funcion ? " · " + funcion : "")};
  };
  const segundos = (x) => fmt(x, 0) + " s";
  // «differs»: la salida está bloqueada porque el piso del compresor de la Potencia no es el requerido. «Aplicar protección»
  // muestra cómo cambian los cuatro tiempos y, recién con «Confirmar», manda el piso y espera su eco.
  const claveDistinta = (u) => [u.output, u.entity, u.value, u.read].join("|");
  const filasDistintas = new Map();
  const filaDistinta = (u) => {
    if (filasDistintas.has(claveDistinta(u))) return filasDistintas.get(claveDistinta(u));
    const {nombre} = salidaDelPedido(u);
    const tiene = typeof u.read === "number"
      ? L(": la Potencia tiene ", ": the Potencia has ") + segundos(u.read) + L(" de piso de compresor; hace falta ", " of compressor floor; it needs ")
      : L(": la Potencia no informó el piso del compresor; hace falta ", ": the Potencia did not report the compressor floor; it needs ");
    const aplicar = h("button", {type: "button", class: "btn chico", "data-aplicar-proteccion": ""}, L("Aplicar protección", "Apply protection"));
    const tiempos = h("p", {"data-tiempos-proteccion": ""});
    const confirmar = h("button", {type: "button", class: "btn chico", "data-confirmar-proteccion": ""}, L("Confirmar", "Confirm"));
    const cancelar = h("button", {type: "button", class: "btn ghost chico"}, L("Cancelar", "Cancel"));
    const revision = h("div", {"data-revision-proteccion": "", hidden: true}, tiempos, h("div", {class: "row"}, confirmar, cancelar));
    const fallo = h("p", {class: "nota warn", "data-fallo-proteccion": "", role: "status", hidden: true});
    const enRevision = (si) => { aplicar.hidden = si; revision.hidden = !si; };
    aplicar.onclick = async () => {
      fallo.hidden = true;
      aplicar.disabled = true;
      let settings = d.settings || [];
      try { settings = (await api("devices")).devices?.find((x) => x.id === d.id)?.settings || settings; } catch { /* sin lista fresca, la de la tarjeta */ }
      aplicar.disabled = false;
      const n = /Salida (\d+)/.exec(u.entity || "")?.[1], perfil = PERFIL_PISO[u.value];
      const actual = (sufijo) => settings.find((s) => s.entity === "number/Salida " + n + " " + sufijo)?.value;
      tiempos.textContent = !perfil ? "" : [["min prendido", L("Mín. prendido ", "Min. on ")], ["min apagado", L("mín. apagado ", "min. off ")],
        ["max prendido", L("máx. prendido ", "max. on ")], ["descanso", L("descanso ", "rest ")]]
        .map(([sufijo, rotuloTiempo], i) => rotuloTiempo + (typeof actual(sufijo) === "number" ? fmt(actual(sufijo), 0) : "—") + " → " + segundos(perfil[i])).join(" · ");
      tiempos.hidden = !perfil;
      enRevision(true);
    };
    cancelar.onclick = () => enRevision(false);
    confirmar.onclick = async () => {
      confirmar.disabled = cancelar.disabled = true;
      const {fallo: f} = await escribirAjustesEquipo(d.id, [{entity: u.entity, value: u.value}]);
      confirmar.disabled = cancelar.disabled = false;
      enRevision(false);
      if (f) {
        fallo.textContent = L("No se aplicó: ", "Not applied: ") + (f.error?.message || String(f.error));
        fallo.hidden = false;
        return;
      }
      aplicar.disabled = true;
      aplicar.textContent = L("Aplicada", "Applied");
    };
    const fila = h("div", {"data-protection-differs": ""},
      h("p", {class: "nota warn", "data-protection-state": "differs"}, nombre + tiene + segundos(u.value) + L(". Hasta que se aplique no se prende.", ". It will not turn on until it is applied.")),
      aplicar, revision, fallo);
    filasDistintas.set(claveDistinta(u), fila);
    return fila;
  };
  const pintarProtecciones = (updates) => {
    const pendientes = (Array.isArray(updates) ? updates : []).filter((u) => u && (u.state === "pending" || u.state === "failed" || u.state === "differs"));
    protecciones.hidden = !pendientes.length;
    const fallidas = pendientes.filter((u) => u.state === "failed"), distintas = pendientes.filter((u) => u.state === "differs");
    const cuales = (lista) => [...new Set(lista.map((u) => salidaDelPedido(u).ch))].join(", ");
    pintarProblema(marcaProteccion, !pendientes.length ? null : fallidas.length
      ? cuales(fallidas) + L(": la Potencia no confirmó la protección", ": the Potencia did not confirm the protection")
      : distintas.length ? cuales(distintas) + L(": falta aplicar la protección", ": the protection is not applied")
      : cuales(pendientes) + L(": esperando la protección", ": waiting for the protection"));
    // Un repintado del sondeo no borra una revisión abierta: la fila «differs» con los mismos datos se reusa.
    const vigentes = new Set(distintas.map(claveDistinta));
    for (const clave of [...filasDistintas.keys()]) if (!vigentes.has(clave)) filasDistintas.delete(clave);
    protecciones.replaceChildren(...pendientes.map((u) => {
      if (u.state === "differs") return filaDistinta(u);
      const {nombre} = salidaDelPedido(u);
      if (u.state !== "failed") return h("p", {class: "nota warn", "data-protection-state": u.state},
        nombre + L(": esperando que la Potencia confirme la protección del compresor.", ": waiting for the Potencia to confirm the compressor protection."));
      const lectura = typeof u.read === "number" && Number.isFinite(u.value)
        ? L(" Pedida: ", " Requested: ") + segundos(u.value) + L(" · leída: ", " · read: ") + segundos(u.read) + "."
        : u.read === null ? L(" Sin lectura.", " No reading.") : "";
      return h("p", {class: "nota warn", "data-protection-state": u.state},
        nombre + L(": la Potencia no confirmó la protección del compresor. Hasta que la confirme no se prende.", ": the Potencia did not confirm the compressor protection. It will not turn on until it does.") + lectura);
    }));
  };
  pintarProtecciones(d.protection_updates);
  ficha.estadoSalidasActual = contexto?.state;
  const pintarSalidas = (st, sondeo = false) => {
    ficha.estadoSalidasActual = st;
    // Con el editor abierto, las notas que leen el estado (la lectura de CO₂) se reevalúan.
    if (ficha.editorPanel && !ficha.editorPanel.hidden) ficha.ed?.filas?.forEach((f) => ficha.pintarNotas?.(f));
    ficha.rows.forEach((r) => r.pintarLectura?.(st));
    ficha.pintarLecturas(st);
    const validadores = [], nombres = nombresSalidas(st?.outputs || []);
    const propias = new Map(d.links.filter((l) => esFilaSalida(l.entity) && salidaDisponible(l, d)).map((l) => [l.key, l]));
    const bloques = sinAlimentacionDeLuz(st, st?.outputs || []).filter((o) => propias.has(o.key)).map((o) => {
      const salida = salidasConRoles({outputs: [o], co2_guard: st?.co2_guard}, [d]).outputs[0], enlace = d.links.find((l) => l.key === o.key);
      if (aireDedicado(st?.aire, o.key)) return h("div", {class: "salida-equipo", "data-output-key": o.key, "data-entidad": enlace.entity},
        h("b", {}, nombres.get(o.key)), h("div", {class: "acciones"}, h("a", {class: "btn ghost", href: "#aire"}, L("Abrir Aire", "Open Air"))));
      return h("div", {class: "salida-equipo", "data-output-key": o.key, "data-entidad": enlace.entity},
        h("div", {class: "between"}, h("b", {}, nombres.get(o.key)),
          o.manual ? estadoManualSalida(o, st?.devices?.silent?.includes(d.id) ?? d.silent, undefined, false, false, true)
            : (st?.devices?.silent?.includes(d.id) ?? d.silent) ? chipSalidaSinContacto(o)
            // Shelly y Tasmota tardan en reportar tras guardar; recién configurada, todavía se está leyendo.
            : typeof o.observed !== "boolean" && salidasRecien?.includes(o.key) ? h("span", {class: "pill warn"}, L("Leyendo estado…", "Reading state…")) : chipEvidenciaSalida(o)),
        manualControls(salida, alOrdenar, validadores, false, "", nombres.get(o.key)),
        ...lineasValvula(d, enlace, st).map((l) => Object.assign(l, {_lineaValvula: true})));
    });
    // Actualizar la confirmación sin desmontar los botones y campos que alguien está usando.
    if (sondeo && (!sondeoPuedeRepintar() || salidas.contains(document.activeElement) || arrastrandoNivel)) {
      const claves = new Set(bloques.map((b) => b.dataset.outputKey));
      for (const actual of [...salidas.children]) if (!claves.has(actual.dataset.outputKey)) actual.remove();
      for (const bloque of bloques) {
        const actual = [...salidas.children].find((x) => x.dataset.outputKey === bloque.dataset.outputKey);
        // El encabezado y las líneas de la válvula, que dependen del estado; los controles quedan.
        if (actual) {
          actual.firstElementChild.replaceWith(bloque.firstElementChild);
          [...actual.children].filter((x) => x._lineaValvula).forEach((x) => x.remove());
          actual.append(...[...bloque.children].filter((x) => x._lineaValvula));
        } else salidas.append(bloque);
      }
      validadores.forEach((v) => v.refresh());
      return;
    }
    salidas.replaceChildren(...bloques);
    validadores.forEach((v) => v.refresh());
  };
  Object.assign(ficha, {salidas, protecciones, marcaProteccion, pintarProtecciones, pintarSalidas});
}

// Oferta de trasladar las señales de un equipo quitado en la misma dirección.
function repuestoDelEquipo(ficha) {
  const {d, rows} = ficha;
  const elegirRepuesto = h("select", {"data-repuesto-referencias": ""});
  const ofertaRepuesto = h("div", {class: "notice", "data-oferta-repuesto": "", hidden: true});
  function pintarRepuesto() {
    const candidatas = (d.replace_references || []).filter((a) => a.links?.some((l) => rows.some((r) => r.e === l.entity)));
    const primera = elegirRepuesto.options.length === 0;
    const elegido = elegirRepuesto.value;
    elegirRepuesto.replaceChildren(h("option", {value: ""}, L("No trasladar", "Do not transfer")),
      ...candidatas.map((a) => h("option", {value: a.id}, L("Trasladar ", "Transfer ") + nombreEquipo(a))));
    // Al primer pintado el traslado viene elegido; después se respeta lo que eligió (también «No trasladar»).
    elegirRepuesto.value = primera ? (candidatas[0] ? candidatas[0].id : "") : (candidatas.some((a) => a.id === elegido) ? elegido : "");
    ofertaRepuesto.hidden = d.status !== "new" || !candidatas.length;
    ofertaRepuesto.replaceChildren(h("p", {}, L("Hay un equipo quitado en esta dirección. Se pueden trasladar las señales coincidentes en reglas, ambientes y sensores virtuales. Los gráficos y el historial conservan las claves anteriores.", "A removed device used this address. You can transfer matching signals in rules, climates and virtual sensors. Charts and history retain their old keys.")), elegirRepuesto);
  }
  pintarRepuesto();
  Object.assign(ficha, {elegirRepuesto, ofertaRepuesto, pintarRepuesto});
}

// «Más»: pausa de avisos, reinicio y limpiar avisos de un equipo configurado.
function accionesDeEquipo(ficha) {
  const {d, resumen, estadoTarjeta, alGuardar} = ficha;
  // Reiniciar: un segundo toque confirma. Zigbee no se reinicia desde el master y un equipo nuevo no recibe órdenes.
  const reiniciarBoton = d.driver === "zigbee2mqtt" || d.status === "new" ? null : h("button", {type: "button", class: "ghost", onclick: async (e) => {
    const b = e.currentTarget;
    if (b.disabled) return;
    if (b.dataset.listo !== "1") { b.dataset.listo = "1"; b.textContent = L("Confirmar: reiniciar ", "Confirm: restart ") + d.id; return; }
    b.disabled = true;
    try { await api("devices/restart", {id: d.id}); toast(L("Orden enviada", "Command sent")); }
    catch (err) { toast(err.message); }
    finally { b.disabled = false; b.dataset.listo = ""; b.textContent = L("Reiniciar", "Restart"); }
  }}, L("Reiniciar", "Restart"));
  // Pausa de avisos: 1 h, 8 h, 24 h o hasta reactivar. En pausa, la tarjeta dice hasta cuándo y ofrece Reactivar (hours 0).
  const pausa = h("div", {class: "row pausa-equipo", "data-pausa": ""});
  const pintarPausa = () => {
    const opciones = d.watch_paused === true ? [[L("Reactivar", "Re-enable"), 0]] : [["1 h", 1], ["8 h", 8], ["24 h", 24], [L("Hasta reactivar", "Until re-enabled"), -1]];
    pausa.replaceChildren(h("span", {class: "mute"}, pausaTexto(d) || L("Pausar avisos", "Pause alerts")), ...opciones.map(([texto, horas]) => h("button", {type: "button", class: "ghost chico", onclick: async (e) => {
      const b = e.currentTarget;
      if (b.disabled) return;
      b.disabled = true;
      try {
        await api("devices/watch", {id: d.id, hours: horas});
        // El POST no devuelve estado: se estima acá y el próximo GET devices lo corrige.
        d.watch_paused = horas !== 0;
        d.watch_pause_until = horas === 0 ? 0 : horas === -1 ? -1 : Math.floor(Date.now() / 1000) + horas * 3600;
        resumen.replaceChildren(...resumenEquipo(d));
        pintarPausa();
      } catch (err) { b.disabled = false; toast(err.message); }
    }}, texto)));
  };
  pintarPausa();
  // «Más» agrupa la pausa y el reinicio de un equipo configurado. Un equipo nuevo no tiene «Más» y pintarZonaSalidas oculta su pausa hasta el alta.
  // Limpiar los avisos visibles de este equipo: el botón vive en «Más» sólo mientras haya alguno (ver tarjeta._avisos).
  const limpiarEquipo = h("button", {class: "ghost", type: "button", "data-limpiar-equipo": "", onclick: async () => {
    try { await api("alerts/dismiss", {items: estadoTarjeta.visiblesEquipo}); } catch (e) { toast(e.message); }
    alGuardar().catch((e) => toast(e.message));
  }}, L("Limpiar avisos de este equipo", "Clear this device's alerts"));
  const mas = d.status === "new" ? null : h("details", {class: "mas-equipo", "data-mas": ""}, sumFlecha(L("Más", "More")), reiniciarBoton ? h("div", {class: "row"}, reiniciarBoton) : null, pausa);
  const bloquePausa = mas || pausa;
  Object.assign(ficha, {pausa, pintarPausa, limpiarEquipo, mas, bloquePausa});
}

// «Actualizar a X»: la versión del sitio que ofrece la entidad update del nodo. El nodo la baja y se reinicia; hasta que
// vuelve con ella (5 min a lo sumo), la tarjeta dice «Actualizando…» y el master calla su «sin señal». Si la instalación
// falla, lo dice y el botón queda.
function actualizacionDelEquipo(ficha) {
  const {d} = ficha;
  const fila = h("div", {class: "row", "data-actualizacion": ""});
  const pintar = () => {
    const up = d.update;
    if (up?.installing) fila.replaceChildren(h("span", {class: "mute", role: "status"}, L("Actualizando…", "Updating…")));
    else if (up?.available && d.status === "confirmed" && d.silent !== true) {
      const boton = h("button", {type: "button", class: "ghost", "data-actualizar-firmware": "", onclick: async () => {
        if (boton.disabled) return;
        const aviso = L("El nodo se reinicia.", "The node restarts.") + ({
          potencia: L(" Apaga sus salidas mientras tanto.", " It switches its outputs off meanwhile."),
          riego: L(" Corta la bomba y las zonas mientras tanto.", " It stops the pump and zones meanwhile."),
        }[familiaDe(d)] || "");
        if (!await confirmarAqui(boton, aviso, L("Actualizar", "Update"), fila)) return;
        boton.disabled = true;
        try {
          await api("devices/update", {id: d.id});
          // El POST no devuelve estado: se estima acá y el próximo GET devices lo corrige.
          d.update = {...up, installing: up.available, available: null, failed: false};
          ficha.resumen.replaceChildren(...resumenEquipo(d));
          pintar();
        } catch (err) { boton.disabled = false; toast(err.message); }
      }}, L("Actualizar a ", "Update to ") + up.available);
      fila.replaceChildren(...(up.failed ? [h("span", {class: "nota warn", role: "status", "data-actualizacion-fallo": ""},
        L("No se pudo actualizar. Probar de nuevo.", "The update failed. Try again."))] : []), boton);
    } else fila.replaceChildren();
    fila.hidden = !fila.childElementCount;
  };
  pintar();
  Object.assign(ficha, {actualizacion: fila});
}

// Firmware e inventario de bornes, con los avisos de reflasheo y el botón Reasignar.
function inventarioDelEquipo(ficha) {
  const {d, contexto, alGuardar, editorPanel, abrirEditor, filasEditor} = ficha;
  const firmware = h("div", {});
  const avisoFirmware = h("div", {});
  const inventario = h("div", {});
  const impactoInventario = h("div", {});
  const pintarImpactoInventario = () => {
    const impacto = referenciasDelEquipo(d, contexto, true);
    impactoInventario.replaceChildren(...(impacto ? [impacto] : []));
  };
  const reasignar = () => {
    ficha.tarjeta.open = true;
    pintarImpactoInventario();
    if (filasEditor().length) {
      if (editorPanel.hidden) abrirEditor();
      (impactoInventario.firstElementChild || editorPanel).scrollIntoView({block: "start"});
      editorPanel.querySelector("select, [data-familia]")?.focus({preventScroll: true});
    } else {
      ficha.editar.open = true;
      (impactoInventario.firstElementChild || inventario).scrollIntoView({block: "start"});
      (impactoInventario.querySelector("a") || inventario.querySelector("button"))?.focus({preventScroll: true});
    }
  };
  const pintarInventario = () => {
    firmware.replaceChildren(...[firmwareTexto(d)].filter(Boolean));
    const botonReasignar = () => h("button", {class: "ghost", type: "button", onclick: reasignar}, L("Reasignar", "Reassign"));
    avisoFirmware.replaceChildren(...[avisoReflasheo(d, botonReasignar(), reflasheoDe(d) ? dependientesDelEquipo(d, contexto) : undefined),
      avisoFirmwareSalidas(d, botonReasignar())].filter(Boolean));
    inventario.replaceChildren(...[inventarioEquipo(d, alGuardar)].filter(Boolean));
  };
  pintarInventario();
  Object.assign(ficha, {firmware, avisoFirmware, inventario, impactoInventario, reasignar, pintarInventario});
}

// Conexión: host, puerto, usuario y clave. Cambiar la dirección pasa por la sonda replace: el equipo conserva id y enlaces.
function conexionDelEquipo(ficha) {
  const {d, hostInput, puertoInput, conexionEditable, user, pass, conexionTexto, firmware} = ficha;
  // El resultado de probar la dirección nueva al guardar (probarDireccionNueva).
  const conexionEstado = h("div", {role: "status", class: "mute", "data-conexion-estado": "", hidden: true});
  const conexion = h("details", {class: "conexion-equipo"}, sumFlecha(L("Conexión", "Connection")), conexionTexto, d.rssi_dbm >= -75 ? senalTexto(d) : null, firmware, firmwareChip(d), reiniciosTexto(d),
    conexionEditable ? h("div", {class: "grid2"}, field(L("IP", "IP"), hostInput), field(L("Puerto", "Port"), puertoInput)) : null,
    conexionEditable ? conexionEstado : null,
    h("div", {class: "grid2"}, field(L("Usuario", "User"), user), field(L("Contraseña", "Password"), pass)));
  Object.assign(ficha, {conexion, conexionEstado});
}

// Editar equipo: lo técnico (ID, mDNS, nombre de cada señal) y el desplegable que junta nombre, señales, conexión y avanzado.
function detalleDelEquipo(ficha) {
  const {d, room, links, rows, visible, botonRegistrar, botonConfirmar, inventario, conexion} = ficha;
  const tecnico = h("details", {class: "tecnico-equipo"}, sumFlecha(L("Técnico", "Technical")),
    ficha.idAlta ? field(L("ID", "ID"), ficha.idAlta, L("Se elige al dar de alta; después queda fijo.", "Chosen when adding; fixed afterwards.")) : h("p", {}, L("ID: ", "ID: "), h("code", {}, d.id)),
    h("p", {}, "mDNS: ", h("code", {}, d.name || "—")),
    ...rows.map((r) => h("div", {class: "sub", "data-key-entity": r.e}, h("code", {}, r.e), links.has(r.e)
      ? h("p", {}, L("Nombre de la señal: ", "Signal name: "), h("code", {}, links.get(r.e).key))
      : field(L("Nombre de la señal", "Signal name"), r.key))));
  // Las señales de diagnóstico (WiFi, reinicios, riel) también se pueden nombrar, pero no son lo que se viene a editar: plegadas al final.
  const diagnostico = rows.filter((r) => {
    const m = magnitudSensor(r.e.split("/")[0], r.e, d.units?.[r.e]);
    return SENALES_OCULTAS.includes(r.e) || r.e.startsWith("text_sensor/") || m && !m.medicion && m.roles.length === 1;
  });
  const editar = h("details", {class: "editar-equipo"}, sumFlecha(d.status !== "new" ? L("Editar equipo", "Edit device") : botonRegistrar ? L("Detalle y conexión", "Details and connection") : T.confirmar),
    h("div", {class: "grid2"}, field(L("Nombre visible", "Display name"), visible)),
    h("p", {class: "mute"}, L("Los nombres visibles son opcionales y no cambian enlaces ni historial.", "Display names are optional and do not change links or history.")),
    h("h3", {}, L("Señales", "Signals")),
    inventario,
    rows.length ? rows.filter((r) => !diagnostico.includes(r)).map((r) => r.el) : h("p", {class: "mute"}, L("Este equipo no tiene señales para enlazar.", "This device has no signals to link.")),
    diagnostico.length ? h("details", {class: "senales-diagnostico"}, sumFlecha(L("Señales de diagnóstico", "Diagnostic signals")), diagnostico.map((r) => r.el)) : null,
    conexion,
    avanzado(d, room, null, null),
    tecnico,
    h("div", {class: "row"}, botonConfirmar));
  Object.assign(ficha, {editar});
}

// Quitar el equipo y corregir su dirección.
function quitarDelEquipo(ficha) {
  const {d, contexto, alGuardar} = ficha;
  // El pie del editor muestra el impacto antes de confirmar la baja.
  const panelQuitar = h("div", {class: "notice warning quitar-panel", "data-quitar-panel": "", hidden: true}, impactoQuitarEquipo(d, contexto?.virtuals, dependientesDelEquipo(d, contexto)));
  const quitarEquipo = quitarBoton(L("Quitar equipo", "Remove device"), () => {
    const nombre = nombreEquipo(d);
    save("devices/remove", {id: d.id}, () => { toast(nombre + L(" quitado", " removed")); alGuardar(); });
  }, {chico: true, confirmacion: () => L("Confirmar: quitar ", "Confirm: remove ") + nombreEquipo(d), alPedir: () => { ficha.tarjeta.open = true; panelQuitar.hidden = false; }});
  quitarEquipo.dataset.quitarEquipo = "";
  panelQuitar.append(h("div", {class: "row"}, h("button", {type: "button", class: "ghost", onclick: () => {
    panelQuitar.hidden = true; quitarEquipo.dataset.listo = ""; quitarEquipo.textContent = L("Quitar equipo", "Remove device");
  }}, L("Cancelar", "Cancel"))));
  // Corregir dirección (nuevo o mudo): abre el alta con la IP, el puerto y el tipo de este equipo. El master lo muda sólo si la nueva
  // responde (devices/probe con replace); un confirmado conserva ID y enlaces. Un Zigbee no cambia de dirección.
  const corregir = () => document.querySelector("#app details.alta-editor")?._corregir?.(d);
  Object.assign(ficha, {panelQuitar, quitarEquipo, corregir});
}

// con otro equipo de temperatura y humedad, la tarjeta lleva a ver las fuentes juntas.
function compararDesdeEquipo(ficha) {
  const {d, contexto} = ficha;
  if (d.status !== "confirmed" || contexto?.vistaPropia) return null;
  const puntos = puntosComparables((contexto?.state?.sensors || []).map((x) => x.key), contexto?.devices || []);
  if (puntos.length < 2 || !puntos.some((p) => (d.links || []).some((l) => l.key.startsWith(p + "/")))) return null;
  return h("p", {"data-comparar-puntos": ""}, h("a", {class: "btn ghost chico", href: "#graficos?comparar"}, L("Comparar en Gráficos", "Compare in Charts")));
}
// El <details> de la tarjeta, con las piezas ya armadas.
// en qué etapa de la puesta en marcha está el equipo (aria-current="step"), qué función no puede andar y
// por qué. Va en el cuerpo; con todo listo, las etapas no se muestran.
// Impide sólo lo que el master no ejecutaría, y eso lo dice el master por función (links[].impediment): la web no copia la regla.
// Lo demás es aviso, también del master (links[].warning): un DIM sin relé de alimentación avisa y no impide.
const MOTIVO_IMPEDIMENTO = {
  absent: () => L("El nodo no publica esta salida", "The node does not publish this output"),
  valve_port: () => L("El nodo no confirmó el borne de la válvula", "The node has not confirmed the valve channel"),
  protection: () => L("Falta que el nodo confirme la protección", "The node has not confirmed the protection yet"),
  co2_sensor: () => L("Falta un sensor de CO₂ en la sala", "There is no CO₂ sensor in the room")
};
const AVISO_ENLACE = {no_power_relay: () => L("Sin relé de alimentación", "No power relay")};
function progresoDelEquipo(ficha) {
  const {d} = ficha;
  if (d.status === "new" && d.contact === "pending") return null;
  const funciones = (d.links || []).filter((l) => l.role);
  const impedidas = funciones.filter((l) => typeof l.impediment === "string" && l.impediment);
  // Un Aire fuera de su lugar frena el progreso, pero lo dice una sola vez el aviso de la tarjeta ([data-aire-fuera]).
  const listadas = impedidas.filter((l) => l.impediment !== "aire_place");
  const motivo = (l) => MOTIVO_IMPEDIMENTO[l.impediment]?.() || L("El master no la prende", "The master will not turn it on");
  const avisadas = funciones.filter((l) => AVISO_ENLACE[l.warning]);
  const etapa = d.status === "new" ? 0 : !(d.links || []).length ? 1 : impedidas.length ? 2 : 3;
  const etapas = [L("Responde", "Responds"), L("Registrado", "Registered"), L("Funciones asignadas", "Functions assigned"), L("Listo", "Ready")];
  return h("div", {class: "progreso-equipo", "data-progreso-equipo": ""},
    etapa === 3 ? null : h("ol", {class: "progreso", "aria-label": L("Puesta en marcha del equipo", "Device setup")},
      etapas.map((t, i) => h("li", i === etapa ? {"aria-current": "step"} : {}, t))),
    listadas.length ? h("ul", {class: "notice", "data-impedimentos": ""}, listadas.map((l) => h("li", {"data-impedimento": l.impediment},
      (rotulo(l) || nombreClave(l.role)) + " · " + motivo(l)))) : null,
    avisadas.length ? h("ul", {class: "mute", "data-avisos-equipo": ""}, avisadas.map((l) => h("li", {"data-aviso-enlace": l.warning},
      (rotulo(l) || puertoVisible(l.entity.slice(l.entity.indexOf("/") + 1))) + " · " + AVISO_ENLACE[l.warning]()))) : null);
}

// Lo que mide, con su último valor: un equipo sólo de sensores abre con sus lecturas. Con más de un punto, cada uno lleva su nombre.
function lecturasDelEquipo(ficha) {
  const {d} = ficha;
  const lecturas = h("div", {class: "lecturas-equipo", "data-lecturas": "", hidden: true});
  const pintarLecturas = (st) => {
    const porClave = new Map((st?.sensors || []).map((x) => [x.key, x]));
    const enlaces = d.status === "new" ? [] : medicionesDe(d).filter((l) => l.key);
    const orden = ["temp", "rh", "vpd", "co2", "lux"], lugar = (v) => orden.indexOf(v) < 0 ? orden.length : orden.indexOf(v);
    const lugares = [...new Set(enlaces.map((l) => lugarDe(l.key)))];
    // Primero los puntos de clima, después lo que se mide suelto (luz, puerta).
    const primera = (p) => Math.min(...enlaces.filter((l) => lugarDe(l.key) === p).map((l) => lugar(variableDe(l.key))));
    const puntos = [...lugares].sort((a, b) => primera(a) - primera(b) || nombrePunto(a, lugares).localeCompare(nombrePunto(b, lugares), IDIOMA));
    lecturas.hidden = !enlaces.length;
    lecturas.replaceChildren(...puntos.map((p) => h("section", {class: "lecturas-punto"},
      puntos.length > 1 && enlaces.filter((l) => lugarDe(l.key) === p).length > 1 ? h("h3", {}, nombrePunto(p, puntos)) : null,
      h("dl", {class: "lecturas"}, enlaces.filter((l) => lugarDe(l.key) === p).sort((a, b) => lugar(variableDe(a.key)) - lugar(variableDe(b.key))).map((l) => {
        const x = porClave.get(l.key), hay = Number.isFinite(x?.value);
        return h("div", {"data-medida": variableDe(l.key)}, h("dt", {}, nombreMedicion(l.key)),
          h("dd", hay ? {} : {class: "mute"}, hay ? lecturaEnPalabras(x, l) : L("Sin lectura", "No reading")));
      })))));
  };
  Object.assign(ficha, {lecturas, pintarLecturas});
}

function armarTarjeta(ficha) {
  const {d, titulo, estado, resumen, quitarEquipo, panelQuitar, corregir, avisoFirmware, actualizacion, impactoInventario, salidas, restaurarSalidas, zonaSalidas, protecciones, marcaProteccion, bloquePausa, ofertaRepuesto, resumenCapacidades, editar, estadoTarjeta} = ficha;
  // Actualizándose, el nodo se reinicia: no responder es lo esperado.
  const mudo = d.silent === true && !d.update?.installing;
  const cabecera = sumFlecha(icono(iconoEquipo(d)), h("div", {class: "equipo-nombre"}, titulo, marcaProblema(mudo ? L("El equipo no responde", "The device is not responding") : null), marcaProteccion, estado), resumen);
  // Agregado sin contacto (opción avanzada del alta) y todavía mudo: ni registrar ni configurar hasta que conteste.
  const pendiente = d.status === "new" && d.contact === "pending" ? h("p", {class: "notice", "data-pendiente-contacto": ""},
    L("Pendiente de contacto: todavía no contestó en ", "Pending contact: it has not answered yet at ") + hostPuerto(d) + ".") : null;
  if (pendiente) [ficha.botonConfirmar, ficha.botonRegistrar].forEach((b) => { if (b) b.hidden = true; });
  const aireFuera = salidasAireNoAdmitidas(d).map((l) => canalDe(l.entity) ? "CH" + canalDe(l.entity) : puertoVisible(borneDe(l.entity)));
  const avisoAire = aireFuera.length ? h("p", {class: "nota warn", "data-aire-fuera": ""}, aireFuera.join(", ") +
    L(": Aire va sólo en un equipo Aire por IR y el control no la usa. Corresponde elegir otra función.", ": Air only goes on an IR Air device and the control does not use it. Pick another function.")) : null;
  // En PC el cuerpo va al lado de la lista (panelDeEquipos): ahí la cabecera repite de qué equipo es, sin repetirlo para el lector.
  ficha.tituloPanel = h("b", {}, nombreEquipo(d));
  const cuerpo = h("div", {class: "panel-cuerpo equipo-cuerpo"},
    h("div", {class: "equipo-cab"}, h("div", {class: "equipo-cab-nombre", "aria-hidden": "true"}, icono(iconoEquipo(d)), ficha.tituloPanel), ficha.accionesCab),
    pendiente, progresoDelEquipo(ficha), d.status === "new" || (mudo && d.driver !== "zigbee2mqtt") ? h("div", {class: "row", "data-corregir": ""}, h("button", {type: "button", class: "ghost", onclick: corregir}, L("Corregir dirección", "Fix address"))) : null, avisoFirmware, actualizacion, avisoAire, impactoInventario,
    protecciones,
    restaurarSalidas,
    zonaSalidas,
    salidas,
    ficha.lecturas, compararDesdeEquipo(ficha),
    ofertaRepuesto,
    resumenCapacidades,
    editar,
    bloquePausa,
    estadoTarjeta.referencias, panelQuitar, h("div", {class: "pie-quitar"}, quitarEquipo));
  return h("details", {class: "card equipo", "data-device-id": d.id}, cabecera, cuerpo);
}

// Los métodos con que equipos.js y el estado manejan la tarjeta (_collect, _avisos, _actualizarSalidas, _aceptar…).
function cablearTarjeta(ficha) {
  const {d, tarjeta, visible, user, pass, hostInput, puertoInput, rows, botonConfirmar, botonRegistrar, estadoTarjeta, mas, limpiarEquipo, pausa, pintarSalidas, pintarProtecciones, capacidades, reasignar, editorPanel} = ficha;
  tarjeta._parte = "equipo:" + d.id;
  // Mientras el master prueba la dirección de un equipo nuevo, su alta espera (ver sondear).
  const botonesAlta = [botonConfirmar, botonRegistrar].filter(Boolean);
  tarjeta._sondeo = (donde) => { if (d.status === "new" && hostPuerto(d) === donde) botonesAlta.forEach((b) => { b.disabled = sondeando.has(donde); }); };
  if (d.status === "new") tarjeta._sondeo(hostPuerto(d));
  tarjeta._collect = () => [val(visible), ficha.idAlta ? val(ficha.idAlta) : d.id, val(user), pass.value, val(hostInput), val(puertoInput), rows.map((r) => [r.label.value, r.key.value, r.role.value, r.regulable ? r.regulable.checked : null, r.sinDueno ? r.sinDueno.checked : null, r.proteccion ? r.proteccion.checked : null, r.usar ? r.usar.checked : null, r.correccion ? r.correccion.value : null]), tarjeta.querySelector("details.avanzado")._pendientes(), rows.flatMap((r) => r.pendientesPuerta?.() || [])];
  tarjeta._aviso = (a) => tarjeta.querySelector(".equipo-cab").after(a);
  tarjeta._avisos = (activos) => {
    const propios = activos.filter((a) => a.device === d.id && a.dismissed !== true);
    estadoTarjeta.visiblesEquipo = propios.map((a) => ({key: a.key, occurrence: a.occurrence}));
    if (!mas || !propios.length) limpiarEquipo.remove();
    else if (!limpiarEquipo.isConnected) mas.insertBefore(limpiarEquipo, pausa);
  };
  tarjeta._actualizarSalidas = pintarSalidas;
  tarjeta._protecciones = pintarProtecciones;
  tarjeta._capacidades = capacidades;
  tarjeta._reasignar = reasignar;
  tarjeta._editor = () => !editorPanel.hidden;
  tarjeta._aceptar = (aceptada, contextoNuevo) => aceptarEnTarjeta(ficha, aceptada, contextoNuevo);
  // Muestra viva de un equipo nuevo (seguirMuestra del alta): sólo los valores del resumen de señales, sin rehacer la tarjeta.
  tarjeta._muestra = (nuevo) => {
    if (d.status !== "new" || !nuevo.values) return;
    d.values = nuevo.values;
    for (const r of rows) { const b = r.cap?.querySelector("[data-valor]"); if (b) b.textContent = ficha.valorVivo(r); }
  };
}

// Un alta aceptada (o un cambio que llegó del master): se actualiza la tarjeta sin rehacerla.
function aceptarEnTarjeta(ficha, aceptada, contextoNuevo) {
  const {d, links, rows, tarjeta, titulo, pintarTipo, conexionTexto, rutaConexion, hostInput, puertoInput, resumen, pass, botonConfirmar, botonRegistrar, estadoTarjeta, pintarRepuesto, pintarInventario, pintarPausa, cerrarEditor, pintarZonaSalidas, pintarSalidas} = ficha;
  // Se conserva el objeto: las funciones de confirmar, quitar y avanzado() usan su ID aceptado.
  Object.assign(d, aceptada);
  pintarRepuesto();
  if (ficha.idAlta && d.status !== "new") {
    ficha.idAlta.parentElement.replaceWith(h("p", {}, L("ID: ", "ID: "), h("code", {}, d.id)));
    ficha.idAlta = null;
  }
  // Un alta aceptada ya tiene claves estables, incluso si quedó otro borrador en pantalla.
  links.clear();
  for (const l of d.links) links.set(l.entity, l);
  for (const r of rows) {
    const l = links.get(r.e);
    if (!l) continue;
    const tecnica = [...tarjeta.querySelectorAll("[data-key-entity]")].find((el) => el.dataset.keyEntity === r.e);
    tecnica?.replaceChildren(h("code", {}, r.e), h("p", {}, L("Nombre de la señal: ", "Signal name: "), h("code", {}, l.key)));
  }
  titulo.textContent = ficha.tituloPanel.textContent = nombreEquipo(d);
  tarjeta.dataset.deviceId = d.id;
  pintarTipo();
  rutaConexion.textContent = hostPuerto(d);
  conexionTexto.replaceChildren((DRIVERS[d.driver] || inicial(d.driver)) + " · ", rutaConexion,
    d.cp_node ? L(" · con respaldo", " · with backup") : "");
  hostInput.value = d.host;
  puertoInput.value = String(d.port);
  resumen.replaceChildren(...resumenEquipo(d));
  pintarInventario();
  pintarPausa();
  if (!pass.value) pass.placeholder = d.auth ? L("(Sin cambios)", "(No changes)") : L("Opcional", "Optional");
  botonConfirmar.textContent = d.status === "new" ? T.confirmar : L("Guardar equipo", "Save device");
  botonConfirmar.hidden = !!botonRegistrar && d.status === "new";
  if (d.status !== "new") tarjeta.querySelector("[data-resumen-capacidades]")?.remove();
  cerrarEditor();
  pintarZonaSalidas();
  const siguiente = referenciasDelEquipo(d, contextoNuevo);
  estadoTarjeta.referencias.replaceWith(siguiente);
  estadoTarjeta.referencias = siguiente;
  tarjeta._parte = "equipo:" + d.id;
  pintarSalidas(contextoNuevo.state);
}

// Armado y cableado. Cada pieza lee lo que las anteriores publicaron en la ficha; el orden importa sólo donde una pieza llama a otra al armarse.
function deviceCard(d, room, alGuardar, contexto, alOrdenar = () => {}) {
  const ficha = {d, room, alGuardar, contexto, alOrdenar};
  camposDeEquipo(ficha);
  propuestasDeAlta(ficha);
  ficha.rows = ficha.entities.filter((e) => !ficha.esFilaSalida(e) && (!SENALES_OCULTAS.includes(e) || ficha.links.has(e))).map((e) => filaDeSenal(ficha, e));
  titulosSinRepetir(ficha.rows);
  resumenDeCapacidades(ficha);
  editorDeSalidas(ficha);
  capacidadesTardias(ficha);
  cabeceraDeEquipo(ficha);
  salidasDelEquipo(ficha);
  lecturasDelEquipo(ficha);
  repuestoDelEquipo(ficha);
  confirmacionDeEquipo(ficha);
  accionesDeEquipo(ficha);
  ficha.pintarZonaSalidas();
  inventarioDelEquipo(ficha);
  actualizacionDelEquipo(ficha);
  conexionDelEquipo(ficha);
  detalleDelEquipo(ficha);
  quitarDelEquipo(ficha);
  ficha.tarjeta = armarTarjeta(ficha);
  cablearTarjeta(ficha);
  return ficha.tarjeta;
}

