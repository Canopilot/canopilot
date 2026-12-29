// El selector «Puerto de la válvula CO2» de una Potencia: con él, la válvula se asigna eligiendo su función en el CH.
const puertoValvula = (d) => (d.settings || []).find((s) => s.kind === "select" && s.name === "Puerto de la válvula CO2") || null;

// Confirmar un equipo: guardar sus señales y, en «Configurar salidas», elegir la función de cada salida, revisar y guardar.
// Son piezas de la tarjeta (ver equipos-tarjeta.js): reciben la «ficha» que comparten y publican en ella lo que otra usa.

// Un equipo confirmado cambia de dirección sólo si la nueva contesta: devices/probe con replace (la misma sonda de «Corregir
// dirección»), antes de guardar lo demás. true: se puede seguir guardando; false: la dirección quedó como estaba.
async function cambiarDireccionEquipo(ficha) {
  const {d, hostInput, puertoInput, conexionEstado} = ficha;
  const ip = val(hostInput).trim(), pto = Number(val(puertoInput)), donde = ip + ":" + pto, gen = generation;
  hostInput.closest("details.conexion-equipo").open = true;
  conexionEstado.hidden = false; conexionEstado.className = "mute";
  conexionEstado.textContent = L("Probando la conexión con ", "Testing the connection to ") + donde + "…";
  const r = await probarDireccionNueva(d, ip, pto, d.driver, conexionEstado, gen);
  if (r.fin === "ok") { conexionEstado.hidden = true; return true; }
  if (r.fin === "cancelado") return false;
  if (r.fin === "error") { conexionEstado.hidden = true; toast(r.mensaje); return false; }
  conexionEstado.className = "notice warning";
  conexionEstado.textContent = r.texto;
  return false;
}

// despues(id, cerrar): lo que falta escribir en el nodo con las salidas ya guardadas; la tarjeta se actualiza al llamar a cerrar.
async function guardarEquipoTarjeta(ficha, kindValor, enlaces, nuevasSalidas, unused, despues) {
  const {d, idElegido, visible, conexionEditable, hostInput, puertoInput, user, pass, elegirRepuesto, tarjeta, alGuardar, estadoTarjeta} = ficha;
  const parte = tarjeta._parte, idFinal = idElegido(), fotoA = JSON.stringify(tarjeta._collect());
  // Un confirmado nunca cambia de dirección por devices/confirm: la sonda de arriba la muda si contesta.
  const cambiaDireccion = conexionEditable && d.status === "confirmed" && (val(hostInput).trim() !== d.host || Number(val(puertoInput)) !== Number(d.port));
  if (cambiaDireccion) {
    if (ficha.probandoDireccion) return;  // un doble clic no abre otra sonda
    ficha.probandoDireccion = true;
    let sigue = false;
    try { sigue = await cambiarDireccionEquipo(ficha); } finally { ficha.probandoDireccion = false; }
    if (!sigue) return;
  }
  save("devices/confirm", {
    id: d.id, ...(idFinal !== d.id ? {new_id: idFinal} : {}), label: val(visible).trim(), kind: kindValor,
    ...(conexionEditable && d.status !== "confirmed" ? {host: val(hostInput), port: Number(val(puertoInput))} : {}),
    user: val(user), password: pass.value || (d.auth ? "***" : ""),
    links: enlaces, ...(unused?.length ? {unused} : {}),
    ...(d.status === "new" && !nuevasSalidas && elegirRepuesto.value ? {replace_references: elegirRepuesto.value} : {})
  }, (respuesta) => {
    if (nuevasSalidas) {
      const recientes = estadoTarjeta.salidasRecien.obtener();
      estadoTarjeta.salidasRecien.actualizar([...new Set([...(recientes ?? []), ...nuevasSalidas.map((l) => l.key)])]);
    }
    const cerrar = () => {
      alGuardar({parte, idNuevo: idFinal, fotoA, tarjeta, enlaces});
      avisoReferenciasRevision(respuesta);
    };
    if (despues) despues(idFinal, cerrar); else cerrar();
  }, true);
}

// Guardar el equipo con sus señales (y las salidas ya confirmadas). El editor de salidas guarda por su lado, con enviarConfirm.
function confirmacionDeEquipo(ficha) {
  const {d, rows, links, claveDe, botonRegistrar, conexionEditable, puertoInput, nombresValidos, esFilaSalida} = ficha;
  const botonConfirmar = h("button", {onclick: confirmarEquipo}, d.status === "new" ? T.confirmar : L("Guardar equipo", "Save device"));
  // Un solo botón de alta: con el resumen de señales, «Registrar las N marcadas»; el de abajo vuelve como «Guardar equipo».
  botonConfirmar.hidden = !!botonRegistrar && d.status === "new";
  // La corrección viaja si se escribió o si hay una guardada que borrar; vacía y sin guardada, el enlace no la lleva.
  const conCorreccion = (r) => r.correccion && (val(r.correccion).trim() !== "" || !!links.get(r.e)?.offset);
  const offsetAEnviar = (r) => {
    if (r.correccion) return conCorreccion(r) ? Number(val(r.correccion).trim() || 0) : undefined;
    const previo = links.get(r.e)?.offset;
    return r.e.startsWith("sensor/") && previo !== undefined && previo !== null && previo !== "" ? previo : undefined;
  };
  function confirmarEquipo() {
    // Un alta que no respondió en la espera no se confirma hasta que conteste; si ya contestó, la marca se borra.
    if (d.status === "new" && typeof d.last_seen_age_s === "number") sinContacto.delete(hostPuerto(d));
    if (d.status === "new" && sinContacto.has(hostPuerto(d))) { toast(L("Ese equipo todavía no responde. Revisar que esté prendido y en la red, o quitarlo.", "That device still does not respond. Check that it is on and on the network, or remove it.")); return; }
    if (conexionEditable && !puertoInput.validity.valid) {
      puertoInput.closest("details.conexion-equipo").open = true;
      nombresValidos.refresh();
      puertoInput.focus();
      return;
    }
    if (!nombresValidos.refresh()) return;
    const enlaces = rows.flatMap((r) => {
      const key = claveDe(r);
      return key ? [{entity: r.e, key, label: val(r.label).trim(), role: r.role.value, ...(r.regulable ? {dimmable: r.regulable.checked} : {}),
        ...(r.sinDueno ? {apagar_sin_dueno: r.sinDueno.checked} : {}), ...(r.proteccion && ROLES_COMPRESOR.includes(r.role.value) ? {protection: r.proteccion.checked} : {}), ...(offsetAEnviar(r) !== undefined ? {offset: offsetAEnviar(r)} : {})}] : [];
    });
    // El editor de salidas tiene su propio guardado. Acá van las salidas ya confirmadas, aunque ese editor esté abierto.
    const enlacesSalida = d.links.filter((l) => esFilaSalida(l.entity)).map(({entity, key, role, label, dimmable, apagar_sin_dueno, no_use}) => ({entity, key, role, label, dimmable, apagar_sin_dueno, no_use}));
    // Las señales del resumen que no se dan de alta viajan como unused: el catálogo de Clima del master no las enlaza solo.
    const unused = rows.filter((r) => r.usar && !claveDe(r)).map((r) => r.e);
    enviarConfirm(d.kind || "", [...enlaces, ...enlacesSalida], undefined, unused);
  }
  // Guarda el equipo con estos enlaces. kindValor: d.kind (confirm) o la familia (editor de salidas).
  function enviarConfirm(kindValor, enlaces, nuevasSalidas, unused, despues) {
    guardarEquipoTarjeta(ficha, kindValor, enlaces, nuevasSalidas, unused, despues);
  }
  Object.assign(ficha, {botonConfirmar, confirmarEquipo, enviarConfirm});
}

// Configurar salidas: elige la función de cada salida y las guarda juntas. Nada se envía antes de «Guardar salidas».
function editorDeSalidas(ficha) {
  baseDelEditor(ficha);
  sensoresDelCuarto(ficha);
  bloqueDeLuz(ficha);
  notasDeSalidas(ficha);
  filasDelEditor(ficha);
  panelDelEditor(ficha);
  guardadoDeSalidas(ficha);
  revisionDeSalidas(ficha);
  zonaDeSalidas(ficha);
}

// Lo que comparten las piezas del editor: el estado (ed), los textos fijos, las filas disponibles y los nombres de salida y de rol.
function baseDelEditor(ficha) {
  const {d, idElegido} = ficha;
  const ESPECIALES_TXT = {
    [OPCION_NO_USO]: L("Nada conectado (queda apagada)", "Nothing connected (stays off)"),
    [OPCION_SIN_FUNCION]: L("Sólo manual y reglas", "Manual and rules only"),
    [OPCION_ALIMENTACION]: L("Lámparas conectadas", "Lamps connected"),
    [OPCION_LAMPARA]: L("Lámpara", "Lamp"),
  };
  const filasEditor = () => salidasConfigurablesDeEquipo(d);
  // Una Potencia titula sus salidas por borne (CHN) y suma el contacto; con el bloque Luz, sus CH pueden ser Lámpara.
  const potencia = () => esPotencia(d);
  const fijarLuz = () => { ed.luz = ed.familia === "potencia" && conBloqueLuz(d, filasEditor()); };
  const enlaceActual = (e) => d.links.find((l) => l.entity === e);
  const enlaceBase = (e) => enlaceActual(e) || ed.archivados.get(e);
  const nombreSalida = (e) => {
    const f = ed.filas.find((x) => x.e === e);
    if (f) return ficha.nombresDelEditor().get(ficha.enlaceDeFila(idElegido(), f).key);
    const l = enlaceActual(e);
    return l ? nombreSalidaVisible(l.key, [d]) : puertoVisible(e.slice(e.indexOf("/") + 1));
  };
  const nombreRol = (r) => r === "co2_valvula" ? L("Válvula de CO₂", "CO₂ valve") : nombreClave(r);
  const esRol = (v) => !!v && !v.startsWith("@");
  const ed = {familia: null, luz: false, paso: 1, filas: [], checks: [], confirmados: new Set(), archivados: new Map()};
  Object.assign(ficha, {ESPECIALES_TXT, filasEditor, enlaceActual, enlaceBase, nombreSalida, nombreRol, esRol, ed, potencia, fijarLuz});
}

// Los sensores de la sala de los que dependen la válvula de CO₂ y el grupo de lámparas.
function sensoresDelCuarto(ficha) {
  const {d, contexto} = ficha;
  const equiposVistos = () => Array.isArray(contexto?.devices) ? contexto.devices : [];
  // Por qué el master no deja elegir un rol en una entidad (sin sensor de CO₂ para la válvula, sin sensor de
  // luz para Alimentación, que es el rol vacío de switch/Lámparas). La regla vive en el master: role_reasons.
  const motivoRol = (entity, rol) => d.role_reasons?.[entity]?.[rol] || null;
  // Adónde ir por el sensor de CO₂ que falta: la ficha de un equipo que lo mide sin vínculo o, si no hay, el alta de un Clima.
  const destinoSensorCo2 = () => {
    const mide = equiposVistos().find((dev) => dev && (dev.seen || []).some((e) => /^sensor[/-]co2\b/i.test(e) && !/valvula/i.test(e)));
    return mide ? {href: "#dispositivos/" + encodeURIComponent(mide.id), texto: L("Ir al sensor", "Go to the sensor")}
      : {href: "#dispositivos?alta=clima", texto: L("Conectar el sensor", "Connect the sensor")};
  };
  // La lectura con la que el master decide el gas (null: no hay); undefined si el estado no llegó.
  const lecturaCo2 = () => {
    const guardia = (ficha.estadoSalidasActual || contexto?.state)?.co2_guard;
    return guardia ? (typeof guardia.ppm === "number" ? guardia.ppm : null) : undefined;
  };
  Object.assign(ficha, {motivoRol, destinoSensorCo2, lecturaCo2});
}

// El bloque Luz de una Potencia: qué hace Canopilot con la luz, el dimmer «Luces dim» y la sección «Lámparas» (cerrada), con
// sus CH, agregar, escalonado y espera. La fila «Lámparas» no se ve: su enlace sale de los CH (con alguna lámpara, enciende el
// grupo; sin ninguna, «Nada conectado»). Un CH aparece una vez: en Lámparas o en Salidas.
function bloqueDeLuz(ficha) {
  const {d, ed, nombresValidos} = ficha;
  const explica = h("p", {class: "mute", "data-luz-explica": ""}, L("Canopilot prende con el horario las salidas de la lista «Lámparas», y el dim regula el brillo. De noche las corta, salvo que haya dim y un sensor de luz en la sala: ahí sólo baja el brillo a cero. Las demás salidas se manejan según su función, a mano o por reglas.",
    "Canopilot turns on the outputs in the “Lamps” list on schedule, and the dimmer sets the brightness. At night it cuts them, unless there is a dimmer and a light sensor in the room: then it only dims to zero. Other outputs follow their assigned function, manual controls or rules."));
  const filasLuz = h("div", {});
  const lamparasBox = h("div", {"data-lamparas-filas": ""});
  const resumen = h("span", {"data-lamparas": ""});
  const agregar = h("select", {"data-agregar-lampara": ""});
  const motivoAgregar = h("p", {class: "mute", "data-motivo-agregar": "", hidden: true});
  const sEsc = (d.settings || []).find((s) => AJUSTE_ESCALONAR.test(s.name || "")), sEsp = (d.settings || []).find((s) => AJUSTE_ESPERA_LAMPARAS.test(s.name || ""));
  const TXT_ESC = L("Escalonar lámparas", "Stagger lamps"), TXT_ESP = L("Espera entre lámparas", "Delay between lamps");
  const escalonar = sEsc ? h("input", {type: "checkbox", "data-campo": sEsc.entity}) : null;
  const espera = sEsp ? num(sEsp.value, sEsp.step || "any") : null;
  if (espera) {
    espera.dataset.campo = sEsp.entity;
    if (sEsp.min !== null && sEsp.min !== undefined) espera.min = sEsp.min;
    if (sEsp.max !== null && sEsp.max !== undefined) espera.max = sEsp.max;
    const regla = RULE.varias(RULE.requerido(L("Ingresar un número", "Enter a number")), limitesDelNodo(sEsp));
    nombresValidos.check(espera, (...a) => espera.disabled || !ed.luz ? null : regla(...a));
  }
  // Sin escalonar, las lámparas prenden juntas y la espera no cuenta.
  const verEspera = () => { if (espera && escalonar) espera.disabled = !escalonar.checked; };
  const seccion = h("details", {class: "borne-config", "data-lamparas-seccion": ""}, sumFlecha(resumen), lamparasBox, agregar, motivoAgregar,
    escalonar ? h("label", {class: "chk"}, escalonar, TXT_ESC, AYUDAS_AJUSTES_EQUIPO["Escalonar lámparas"] ? ayuda(AYUDAS_AJUSTES_EQUIPO["Escalonar lámparas"], TXT_ESC) : null) : null,
    espera ? field(TXT_ESP + " (s)", espera) : null);
  const reiniciarLuz = () => {
    filasLuz.replaceChildren();
    lamparasBox.replaceChildren();
    seccion.open = false;
    motivoAgregar.hidden = true;
    cajaLuz.replaceChildren(...(ed.luz ? piezasLuz : []));
    if (escalonar) escalonar.checked = ajusteDeEquipo(d, sEsc.entity)?.value === 1;
    if (espera) espera.value = String(ajusteDeEquipo(d, sEsp.entity)?.value ?? "");
    verEspera();
  };
  for (const x of [escalonar, espera].filter(Boolean)) x.addEventListener(x === escalonar ? "change" : "input", () => { verEspera(); ficha.actualizarRevisar(); });
  // Las piezas se montan sólo con el bloque Luz: una ayuda escondida no queda en la tarjeta.
  const cajaLuz = h("div", {class: "sub", "data-bloque-luz": "", hidden: true});
  const piezasLuz = [h("h3", {}, L("Luz", "Light")), explica, filasLuz, seccion];
  // Agregar: un CH de Salidas pasa a Lámparas si su contacto leído (o el del borrador) es NA.
  agregar.addEventListener("change", () => {
    const f = ed.filas.find((x) => x.e === agregar.value);
    agregar.value = "";
    if (!f) return;
    const v = f.contacto(), ch = "CH" + canalDe(f.e);
    const traba = f.entNC && v === 1 ? L(`Pasar ${ch} a NA antes de agregarlo`, `Set ${ch} to NO before adding it`)
      : f.entNC && v === null ? L("Esperando lectura del contacto", "Waiting for contact reading") : null;
    motivoAgregar.textContent = traba || "";
    motivoAgregar.hidden = !traba;
    if (traba) return;
    f.sel.value = OPCION_LAMPARA;
    f.pideDestino = false;
    ficha.actualizarFila(f);
  });
  // Cada CH con «en Lámparas» va a su caja; en Lámparas no hay función, nombre ni contacto que tocar: sólo quitarlo.
  const ubicarFila = (f) => {
    if (!f.entLampara || f.destino) return false;
    const lampara = f.sel.value === OPCION_LAMPARA, caja = lampara ? lamparasBox : ficha.filasBox;
    if (f.lampara) f.lampara.hidden = !lampara;
    for (const x of [f.campoRol, f.config]) if (x) x.hidden = lampara;
    if (f.lineaContacto) pintarContacto(f);
    if (f.el.parentNode === caja) return false;
    caja.append(f.el);
    return true;
  };
  const refrescarLuz = () => {
    cajaLuz.hidden = !ed.luz;
    if (!ed.luz) return;
    const lamparas = ed.filas.filter((f) => f.sel.value === OPCION_LAMPARA);
    resumen.textContent = L("Lámparas · ", "Lamps · ") + lamparas.length + (lamparas.length === 1 ? L(" salida", " output") : L(" salidas", " outputs"));
    // Un CH que cambió de caja reordena las dos por número de borne.
    let movida = false;
    for (const f of ed.filas) movida = ubicarFila(f) || movida;
    if (movida) for (const f of ed.filas) if (f.entLampara && !f.destino) f.el.parentNode.append(f.el);
    const libres = ed.filas.filter((f) => f.entLampara && !f.destino && f.sel.value !== OPCION_LAMPARA);
    agregar.replaceChildren(h("option", {value: ""}, L("Agregar lámpara", "Add lamp")),
      ...libres.map((f) => h("option", {value: f.e}, "CH" + canalDe(f.e) + (f.label.value.trim() ? " · " + f.label.value.trim() : ""))));
    agregar.disabled = !libres.length;
    const grupo = ed.filas.find((f) => f.e === "switch/Lámparas");
    if (grupo) grupo.sel.value = lamparas.length ? OPCION_ALIMENTACION : OPCION_NO_USO;
  };
  // Escalonado y espera que cambió el borrador, con el texto de la revisión.
  const ajustesDeLuz = () => {
    if (!ed.luz) return [];
    const cambios = [], siNo = (v) => v === 1 ? L("sí", "yes") : "no";
    if (escalonar) {
      const antes = ajusteDeEquipo(d, sEsc.entity)?.value === 1 ? 1 : 0, value = escalonar.checked ? 1 : 0;
      if (value !== antes) cambios.push({entity: sEsc.entity, value, nombre: TXT_ESC, revision: TXT_ESC + ": " + siNo(antes) + " → " + siNo(value)});
    }
    if (espera && !espera.disabled) {
      const antes = ajusteDeEquipo(d, sEsp.entity)?.value, value = fval(espera);
      if (value !== null && value !== antes) cambios.push({entity: sEsp.entity, value, nombre: TXT_ESP, revision: TXT_ESP + ": " + (antes ?? "—") + " → " + value + " s"});
    }
    return cambios;
  };
  Object.assign(ficha, {cajaLuz, filasLuz, lamparasBox, seccionLamparas: seccion, refrescarLuz, reiniciarLuz, ajustesDeLuz});
}

// Notas bajo cada fila (motivos por los que una opción no se puede elegir, aviso del master, NC) y el aviso de un rol repetido.
function notasDeSalidas(ficha) {
  const {d, ed, nombreRol, esRol, nombreSalida, motivoRol, destinoSensorCo2, lecturaCo2} = ficha;
  // El tope por hora es de la válvula dedicada. En Salida N el master ya filtró el pulso: sin sensor de CO₂
  // no se elige (salvo que ya la tuviera); el tope horario no la deshabilita.
  // Cada motivo por separado: el enlace al sensor va sólo con el del sensor.
  const esperaProteccionCo2 = (f) => f.tipo === "gas" && !(d.settings || []).some((s) => s.entity === "number/CO2 tope por hora");
  const faltaSensorCo2 = (f) => motivoRol(f.e, "co2_valvula") === "co2_sensor";
  const pintarNotas = (f) => {
    const co2 = f.sel.querySelector('option[value="co2_valvula"]');
    const proteccion = co2 && esperaProteccionCo2(f) ? L("Esperando los ajustes de protección del equipo", "Waiting for the device's protection settings") : null;
    // Sin sensor, el motivo lleva a conectarlo; con sensor y sin lectura, elegir la válvula avisa que no abre hasta que llegue.
    const ir = co2 && faltaSensorCo2(f) ? destinoSensorCo2() : null;
    const sensor = ir ? h("p", {class: "mute"}, L("Falta un sensor de CO₂ en la sala", "There is no CO₂ sensor in the room"), " ",
      h("a", {class: "btn ghost chico", href: ir.href, "data-co2-sensor": ""}, ir.texto)) : null;
    const sinLectura = f.sel.value === "co2_valvula" && !proteccion && !sensor && lecturaCo2() === null
      ? L("Sin lectura de CO₂: se guarda, pero no abre hasta que llegue", "No CO₂ reading: it is saved, but won't open until one arrives") : null;
    if (co2) co2.disabled = !!(proteccion || sensor);
    const extra = f.tipo === "lamparas" && f.sel.value === OPCION_NO_USO
      ? L("Si esta salida alimenta las lámparas, apagarla corta su alimentación aunque Luces dim siga configurada", "If this output feeds the lamps, turning it off cuts their power even if Luces dim is still set") : null;
    const valvulaSinDatos = f.e === "switch/Valvula CO2" && !puertoValvula(d) && d.inventory && !(d.inventory.known && !d.inventory.collecting)
      ? L("Esperando datos de la válvula", "Waiting for valve information") : null;
    const lineas = [...f.fijas, proteccion, sensor, sinLectura, extra, valvulaSinDatos].filter(Boolean).map((t) => t instanceof Node ? t : h("p", {class: "mute"}, t));
    // En Salidas no se elige Lámpara: se suma desde la sección Lámparas.
    const opLampara = f.sel.querySelector(`option[value="${OPCION_LAMPARA}"]`);
    if (opLampara) opLampara.hidden = true;
    // Una lámpara va en NA, y la válvula de CO₂ también: si el nodo la tiene en NC, se dice y se ofrece pasarla.
    const enNC = f.contacto?.() === 1 ? {[OPCION_LAMPARA]: "lampara", co2_valvula: "valvula"}[f.sel.value] : null;
    if (enNC) lineas.push(h("p", {class: "nota warn", ["data-" + enNC + "-nc"]: ""},
      "CH" + canalDe(f.e) + (enNC === "lampara"
        ? L(": contacto NC. Quitar la lámpara o confirmar el cambio a NA", ": NC contact. Remove the lamp or confirm the change to NO")
        : L(": contacto NC. La válvula de CO₂ va en NA", ": NC contact. The CO₂ valve goes on NO")), " ",
      h("button", {type: "button", class: "ghost chico", ["data-" + enNC + "-na"]: "", onclick: () => { f.nc.checked = false; f.ncTocado = true; ficha.actualizarFila(f); }},
        L("Confirmar NA", "Confirm NO"))));
    if (esTercero(d)) {
      const conTope = ROL_RIEGO.test(f.sel.value);
      lineas.push(h("p", {class: "mute", "data-master-off": ""}, conTope
        ? L("Si el master se apaga durante un riego con plazo, la salida se corta sola al vencer el tope. Sin plazo, queda como está.", "If the master goes down during a timed watering, the output turns off when the limit expires. With no time limit, it stays as it is.")
        : f.sel.value === "co2_valvula"
          ? L("Si el master se apaga, la salida se corta sola al vencer el tope que recibió con la orden.", "If the master goes down, the output turns off when the limit sent with the command expires.")
          : L("Si el master se apaga, la salida queda como está, sin tope de Canopilot.", "If the master goes down, the output stays as it is, with no Canopilot timeout.")));
    }
    f.nota.replaceChildren(...lineas);
  };
  // Un rol en dos filas: debajo de cada fila extra, la otra y el botón que le quita el rol.
  const quitarRol = (g) => {
    g.sel.value = [...g.sel.options].some((o) => o.value === OPCION_SIN_FUNCION) ? OPCION_SIN_FUNCION : "";
    ficha.actualizarFila(g);
  };
  const pintarDuplicados = () => {
    for (const f of ed.filas) {
      const rol = f.sel.value, tienen = esRol(rol) && rol !== "otro" ? ed.filas.filter((g) => g.sel.value === rol) : [];
      const extra = tienen.length > 1 && tienen[0] !== f;
      f.dup.replaceChildren(...(extra ? tienen.filter((g) => g !== f) : []).map((g) => h("p", {class: "mute", "data-duplicado": ""},
        `${nombreRol(rol)} ${L("también está en", "is also on")} ${nombreSalida(g.e)} · `,
        quitarBoton(`${L("Quitarla de", "Remove it from")} ${nombreSalida(g.e)}`, () => quitarRol(g)))));
    }
  };
  Object.assign(ficha, {pintarNotas, pintarDuplicados});
}

// Las filas del editor: qué se eligió, el enlace que sale de cada una, los nombres y placeholders que se ven, y sumar filas.
function filasDelEditor(ficha) {
  const {d, ed, nombresValidos, idElegido, enlaceActual, enlaceBase, pintarNotas, pintarDuplicados} = ficha;
  const cambioNombre = (f) => f.label.value !== (enlaceActual(f.e)?.label || "");
  const filaElegida = (f) => !!f.sel.value || cambioNombre(f);
  const enlaceDeFila = (id, f) => {
    const previo = enlaceActual(f.e);
    const nuevo = !f.sel.value && previo ? {...previo}
      : enlaceSalida(id, f.e, f.sel.value || OPCION_SIN_FUNCION, enlaceBase(f.e), f.regulable ? f.regulable.checked : undefined, ed.familia, f.proteccion ? f.proteccion.checked : undefined);
    if (cambioNombre(f)) nuevo.label = f.label.value.trim();
    return nuevo;
  };
  // Ajustes del nodo que cambió el borrador, en el orden en que se mandan: sacar del grupo Lámparas, contacto, tiempos,
  // sumar al grupo y la Luz. Los tiempos que esperan a las salidas guardadas salen de ajustesDespues.
  const ajustesPendientes = () => {
    const sacar = [], contacto = [], tiempos = [], sumar = [];
    for (const f of ed.filas) {
      const nc = f.contacto?.();
      const antesNC = f.entNC ? valorContacto(ajusteDeEquipo(d, f.entNC)) : undefined;
      if (f.entNC && nc !== null && nc !== antesNC) contacto.push({entity: f.entNC, value: nc, f, antes: antesNC});
      tiempos.push(...(f.ajustesTiempos?.().antes || []));
      if (!f.entLampara) continue;
      const antes = ajusteDeEquipo(d, f.entLampara)?.value === 1 ? 1 : 0, value = f.sel.value === OPCION_LAMPARA ? 1 : 0;
      if (value !== antes) (value ? sumar : sacar).push({entity: f.entLampara, value, f});
    }
    return [...sacar, ...contacto, ...tiempos, ...sumar, ...ficha.ajustesDeLuz()];
  };
  const ajustesDespues = () => ed.filas.flatMap((f) => f.ajustesTiempos?.().despues || []);
  const hayCambios = () => ed.filas.some(filaElegida) || ajustesPendientes().length > 0;
  const sinDestino = () => ed.filas.some((f) => f.pideDestino && !f.sel.value);
  // Una válvula de CO₂ nueva no se guarda en NC (el master la rechaza). La que ya estaba así deja guardar lo demás.
  const valvulaEnNC = () => ed.filas.some((f) => f.sel.value === "co2_valvula" && f.contacto?.() === 1 && !["co2_valvula", "co2"].includes(enlaceBase(f.e)?.role));
  const puedeRevisar = () => !!ed.familia && hayCambios() && !sinDestino() && !valvulaEnNC() && nombresValidos.refresh();
  const actualizarRevisar = () => { ficha.botonRevisar.disabled = !puedeRevisar(); };
  const nombresDelEditor = (sinNombreDe = null) => {
    const enlaces = ed.filas.map((f) => enlaceDeFila(idElegido(), f));
    return nombresSalidas(enlaces, [{...d, links: enlaces.map((l) => l.entity === sinNombreDe ? {...l, label: ""} : l)}]);
  };
  const actualizarPlaceholders = () => {
    // Una vista del borrador: no escribe labels automáticos en los enlaces que se envían al master.
    const nombres = nombresDelEditor();
    for (const f of ed.filas) {
      const key = enlaceDeFila(idElegido(), f).key;
      f.label.placeholder = f.label.required ? L("Título", "Title") : nombresDelEditor(f.e).get(key);
      f.campoRol.querySelector("label").firstChild.textContent = f.titulo ? f.titulo() : nombres.get(key);
    }
  };
  const actualizarFila = (f) => {
    f.label.required = f.sel.value === "otro";
    actualizarPlaceholders();
    f.campoNombre.querySelector("label").firstChild.textContent = f.label.required ? L("Nombre (obligatorio)", "Name (required)") : L("Nombre (opcional)", "Name (optional)");
    if (f.campoRegulable) f.campoRegulable.hidden = f.sel.value !== "luz";
    f.campoProteccion.hidden = !ROLES_COMPRESOR.includes(f.sel.value);
    // «Otro» pide nombre: el desplegable del borne se abre solo.
    if (f.config && f.sel.value === "otro") f.config.open = true;
    if (f.sel.value) f.pideDestino = false;
    f.refrescarTiempos?.();
    if (f.lineaContacto) pintarContacto(f);
    pintarNotas(f);
    pintarDuplicados();
    ficha.refrescarLuz();
    actualizarRevisar();
  };
  const agregarFilas = (entidades, nueva = false) => {
    const nuevas = entidades.map((e) => crearFilaSalida(ficha, e, nueva));
    ed.filas.push(...nuevas);
    // La fila «Lámparas» del bloque Luz no se ve (su enlace se deriva) y «Luces dim» va dentro del bloque.
    for (const f of nuevas) if (f.destino !== "oculta") (f.destino === "luz" ? ficha.filasLuz : ficha.filasBox).append(f.el);
    actualizarPlaceholders();
    pintarDuplicados();
    ficha.refrescarLuz();
    actualizarRevisar();
  };
  Object.assign(ficha, {cambioNombre, filaElegida, enlaceDeFila, ajustesPendientes, ajustesDespues, puedeRevisar, actualizarRevisar, nombresDelEditor, actualizarPlaceholders, actualizarFila, agregarFilas});
}

// Las opciones del selector de una fila: la lista del master (admitted_roles) o la local si el equipo no trae el campo.
// Un nodo Aire usa la local: el master no tiene esa familia. Los especiales de fila no son roles.
function opcionesDeFila(ficha, e, tipo) {
  const {d, ed, nombreRol, ESPECIALES_TXT, enlaceBase} = ficha;
  const delMaster = !!d.admitted_roles && typeof d.admitted_roles === "object" && !Array.isArray(d.admitted_roles) && ed.familia !== "aire";
  const roles = delMaster ? rolesAdmitidos(d, e, ed.familia) : rolesSalida(ed.familia, tipo);
  const opciones = {"": L("Elegir…", "Choose…")};
  // Con el grupo Lámparas, un CH nuevo no ofrece Luz: la lámpara se suma a la lista.
  const sinLuz = e.startsWith("climate/") || (ed.luz && canalDe(e) && enlaceBase(e)?.role !== "luz");
  for (const r of roles) if (r !== "luz" || !sinLuz) opciones[r] = nombreRol(r);
  if (ed.luz && canalDe(e) && ajusteDeEquipo(d, `switch/Salida ${canalDe(e)} en Lámparas`)) opciones[OPCION_LAMPARA] = ESPECIALES_TXT[OPCION_LAMPARA];
  for (const x of especialesFila(tipo)) opciones[x] = ESPECIALES_TXT[x];
  return {delMaster, roles, opciones};
}

  // nueva: fila que aparece con el editor abierto. Arranca en «Elegí…» si es nueva o si el equipo es nuevo; en el riego,
  // en lo que dice el firmware (Bomba, Zona 1).
function crearFilaSalida(ficha, e, nueva) {
  const {d, ed, enlaceBase, validarRotulo, nombreRol, nombreSalida, pintarNotas, pintarDuplicados, actualizarFila, actualizarPlaceholders, actualizarRevisar} = ficha;
  const tipo = tipoFilaSalida(e, d.driver, new Set((d.settings || []).map((s) => s.entity)));
  const base = enlaceBase(e);
  const sugerida = ed.familia === "riego" ? sugerenciaRiego(e) : "";
  const {delMaster, roles, opciones} = opcionesDeFila(ficha, e, tipo);
  let previa = nueva || !base ? {valor: (nueva || d.status === "new") && roles.includes(sugerida) ? sugerida : ""} : valorReabrir(base, ed.familia, tipo, delMaster ? roles : undefined);
  if (previa.valor && !Object.hasOwn(opciones, previa.valor)) { previa.antes = previa.valor; previa.valor = ""; }
  // Con el bloque Luz, un CH puede ser Lámpara: lo dice el ajuste del nodo switch/Salida N en Lámparas.
  const ch = canalDe(e);
  const entLampara = ch && Object.hasOwn(opciones, OPCION_LAMPARA) ? `switch/Salida ${ch} en Lámparas` : null;
  if (entLampara && ajusteDeEquipo(d, entLampara)?.value === 1) previa = {valor: OPCION_LAMPARA};
  const sel = select(opciones, previa.valor);
  sel.dataset.salida = e;
  const label = text(base?.label || "", L("Opcional", "Optional"));
  label.maxLength = 128; label.dataset.salidaLabel = e; validarRotulo(label, () => sel.value === "otro");
  label.required = sel.value === "otro";
  if (label.required) label.placeholder = L("Título", "Title");
  // Sólo una light de ESPHome tiene brillo; la tilde viene puesta, como en Editar.
  const regulable = e.startsWith("light/") ? h("input", {type: "checkbox", checked: base?.dimmable !== false, "data-regulable": ""}) : null;
  const campoRegulable = regulable ? field(L("Regulable", "Dimmable"), regulable, AYUDA_REGULABLE) : null;
  const campoNombre = field(label.required ? L("Nombre (obligatorio)", "Name (required)") : L("Nombre (opcional)", "Name (optional)"), label);
  // Protección del compresor: aparece con una función de compresor y viene puesta (config sin el campo = puesta).
  const proteccion = tildaProteccion(base?.protection !== false, () => (label.value.trim() || nombreRol(sel.value)).toLowerCase());
  const campoProteccion = field(L("Protección del compresor", "Compressor protection"), proteccion, AYUDA_PROTECCION);
  campoProteccion.hidden = !ROLES_COMPRESOR.includes(sel.value);
  const f = {e, tipo, sel, label, campoNombre, regulable, campoRegulable, proteccion, campoProteccion, fijas: [], nota: h("div", {}), dup: h("div", {}), entNC: null, entLampara, contacto: () => null};
  if (previa.antes) f.fijas.push(L("Antes tenía: ", "Before it had: ") + nombreRol(previa.antes));
  if (previa.motivo) f.fijas.push(previa.motivo);
  // Con el selector de puerto, la válvula se asigna en el CH: la fila «Valvula CO2» sin función no se ve (su enlace se conserva).
  const valvulaAparte = e === "switch/Valvula CO2" && puertoValvula(d) && !ficha.esRol(base?.role);
  f.destino = (ed.luz && e === "switch/Lámparas") || valvulaAparte ? "oculta" : ed.luz && e === "light/Luces dim" ? "luz" : null;
  if (f.destino === "luz") f.titulo = () => L("Brillo (dimmer)", "Brightness (dimmer)");
  f.campoRol = field(f.titulo ? f.titulo() : nombreSalida(e), sel);
  if (entLampara) f.lampara = h("div", {class: "between", "data-lampara": e, hidden: true}, h("strong", {}, "CH" + ch),
    h("button", {type: "button", class: "ghost chico", "data-quitar-lampara": "", onclick: () => {
      // Sale de Lámparas sin función: elegirla es obligatorio antes de revisar.
      sel.value = ""; f.pideDestino = true; actualizarFila(f); sel.focus();
    }}, L("Quitar de Lámparas", "Remove from Lamps")));
  f.el = h("div", {class: "sub", "data-editor-fila": e}, f.lampara, f.campoRol, campoNombre, campoRegulable, campoProteccion, f.nota, f.dup);
  if (ficha.potencia() && ch && !f.destino) armarBorne(ficha, f);
  sel.addEventListener("change", () => actualizarFila(f));
  label.addEventListener("input", () => { actualizarPlaceholders(); pintarDuplicados(); actualizarRevisar(); });
  if (campoRegulable) campoRegulable.hidden = sel.value !== "luz";
  pintarNotas(f);
  return f;
}

// El borne de una Potencia: «CHN» de título, la línea del contacto bajo la función y «Configurar CHN» con nombre, contacto,
// protección y tiempos. Sirve al crear la fila y cuando los ajustes llegan tarde: mueve las piezas sin rehacer el selector.
function armarBorne(ficha, f) {
  const n = canalDe(f.e);
  f.titulo = () => "CH" + n + (f.label.value.trim() ? " · " + f.label.value.trim() : "");
  f.lineaContacto = h("p", {class: "mute", "data-contacto": "", hidden: true});
  f.contactoBox = h("div", {class: "contacto", "data-contacto-radios": "", hidden: true});
  f.config = h("details", {class: "borne-config", "data-borne-config": ""}, sumFlecha(L("Configurar ", "Configure ") + "CH" + n), f.campoNombre, f.contactoBox, f.campoProteccion);
  tiemposDeFila(ficha, f);
  f.config.append(f.tiemposBox);
  f.proteccion.addEventListener("change", () => { f.refrescarTiempos(); ficha.actualizarRevisar(); });
  f.config.open = f.sel.value === "otro";
  f.campoRol.after(f.lineaContacto, f.config);
  f.campoRol.querySelector("label").firstChild.textContent = f.titulo();
  refrescarContacto(ficha, f);
}
const valorContacto = (s) => s?.value === true ? 1 : s?.value === false ? 0 : s?.value ?? null;
// El contacto sale del ajuste switch/Salida N NC (0 = NA, 1 = NC): sin ajuste no hay línea ni toggle. Sin tocar, sigue al ajuste.
function refrescarContacto(ficha, f) {
  const ent = `switch/Salida ${canalDe(f.e)} NC`, s = ajusteDeEquipo(ficha.d, ent);
  if (!s) { f.entNC = null; f.contactoBox.replaceChildren(); f.contactoBox.hidden = true; }
  else if (f.entNC !== ent) {
    f.entNC = ent;
    f.nc = h("input", {type: "checkbox", "data-contacto-nc": ""});
    f.ncTocado = false;
    f.nc.addEventListener("change", () => { f.ncTocado = true; ficha.actualizarFila(f); });
    f.ncRotulo = h("span", {});
    f.contactoBox.replaceChildren(h("label", {class: "chk"}, f.nc, f.ncRotulo));
    f.contactoBox.hidden = false;
  }
  f.ncLeido = s ? valorContacto(s) : null;
  if (s && !f.ncTocado) f.nc.checked = f.ncLeido === 1;
  f.contacto = () => !f.entNC ? null : f.ncTocado ? (f.nc.checked ? 1 : 0) : f.ncLeido;
  pintarContacto(f);
}
function pintarContacto(f) {
  const v = f.contacto();
  if (f.nc) f.nc.disabled = f.sel.value === "co2_valvula" && v !== 1;  // La válvula de CO₂ no pasa a NC; de NC a NA, sí.
  if (f.ncRotulo) f.ncRotulo.textContent = v === null ? L("Contacto NA / NC", "NO / NC contact")
    : v === 1 ? L("Normalmente cerrado (NC)", "Normally closed (NC)") : L("Normalmente abierto (NA)", "Normally open (NO)");
  f.lineaContacto.hidden = !f.entNC || f.sel.value === OPCION_LAMPARA;
  f.lineaContacto.textContent = v === null ? L("Esperando lectura del contacto", "Waiting for contact reading")
    : v === 1 ? L("Sin corriente en el relé: carga conectada (NC)", "With no power to the relay: load connected (NC)")
    : L("Sin corriente en el relé: carga desconectada (NA)", "With no power to the relay: load disconnected (NO)");
}

// El panel del editor: la pregunta de familia, el paso uno (filas) y el paso dos (revisión), y abrirlo y cerrarlo.
function panelDelEditor(ficha) {
  const {d, contexto, ed, cajaLuz, reiniciarLuz, fijarLuz, filasEditor, agregarFilas, actualizarRevisar} = ficha;
  const editorPanel = h("div", {"data-editor-salidas": "", hidden: true});
  const elegirFamilia = (familia) => { ed.familia = familia; fijarLuz(); reiniciarLuz(); tituloSalidas.hidden = !ed.luz; preguntaFamilia.hidden = true; agregarFilas(filasEditor()); };
  const preguntaFamilia = h("div", {"data-pregunta-familia": ""}, h("p", {}, L("¿Para qué se usa este equipo?", "What do you use this device for?")),
    h("div", {class: "row"},
      h("button", {type: "button", class: "ghost", "data-familia": "potencia", onclick: () => elegirFamilia("potencia")}, L("Enchufe o relé: luz, extractor, deshumidificador…", "Plug or relay: light, extractor, dehumidifier…")),
      h("button", {type: "button", class: "ghost", "data-familia": "riego", onclick: () => elegirFamilia("riego")}, L("Riego: bomba y zonas", "Irrigation: pump and zones"))));
  const notaAire = h("p", {class: "mute", "data-nota-aire": "", hidden: true}, L("Es un equipo Aire. En su salida elegir «Aire»: con eso la página Aire pasa a manejar el aire acondicionado por IR.", "This is an Air device. On its output choose “Air”: the Air page then drives the air conditioner by IR."));
  const filasBox = h("div", {});
  const tituloSalidas = h("h3", {"data-titulo-salidas": "", hidden: true}, L("Salidas", "Outputs"));
  const botonRevisar = h("button", {type: "button", "data-revisar": "", onclick: () => ficha.revisar()}, L("Revisar y guardar", "Review and save"));
  const pasoUno = h("div", {}, preguntaFamilia, notaAire, cajaLuz, tituloSalidas, filasBox,
    h("p", {class: "mute"}, L("Las señales (Puerta, Alarma CO₂…) se configuran después, en Editar.", "Signals (Door, CO₂ alarm…) are set later, in Edit.")),
    h("div", {class: "row"}, botonRevisar, h("button", {type: "button", class: "ghost", onclick: () => cerrarEditor()}, L("Cancelar", "Cancel"))));
  const pasoDos = h("div", {hidden: true});
  editorPanel.append(pasoUno, pasoDos);
  const abrirEditor = (archivo = null) => {
    ed.archivados = new Map((archivo?.links || []).filter((l) => d.seen.includes(l.entity)).map((l) => [l.entity, l]));
    ed.familia = familiaDe(d) || familiaDe({kind: archivo?.kind}); ed.paso = 1; ed.filas = []; ed.checks = []; ed.confirmados = new Set();
    fijarLuz();
    reiniciarLuz();
    filasBox.replaceChildren();
    tituloSalidas.hidden = !ed.luz;
    preguntaFamilia.hidden = !!ed.familia;
    notaAire.hidden = ed.familia !== "aire";
    pasoUno.hidden = false; pasoDos.hidden = true;
    if (ed.familia) agregarFilas(filasEditor());
    actualizarRevisar();
    editorPanel.hidden = false;
    const tarjeta = editorPanel.closest("details.equipo");
    if (tarjeta && !tarjeta.open) tarjeta.open = true;
    [...editorPanel.querySelectorAll("select, input, button")].find((x) => !x.closest("[hidden]") && !x.disabled)?.focus();
  };
  // Al cerrar el editor o «Editar» se aplica la lista que llegó mientras estaba abierto. El foco vuelve al botón que lo abrió.
  const cerrarEditor = () => {
    const adentro = editorPanel.contains(document.activeElement);
    editorPanel.hidden = true;
    // El foco vuelve al disparador visible: el enlace de la cabecera, o el botón de adentro cuando el enlace no se muestra.
    if (adentro) ficha.botonSalidas?.focus();
    queueMicrotask(() => contexto?.aplicarPendiente?.());
  };
  Object.assign(ficha, {editorPanel, filasBox, botonRevisar, pasoUno, pasoDos, abrirEditor, cerrarEditor});
}

// Guardar las salidas: con un rol repetido pide confirmar; «Guardar igual» sigue con el mismo guardado.
function guardadoDeSalidas(ficha) {
  const {d, contexto, ed, nombresValidos, esFilaSalida, idElegido, filaElegida, enlaceDeFila, nombreRol, ajustesPendientes, ajustesDespues} = ficha;
  const botonGuardarSalidas = h("button", {type: "button", "data-guardar-salidas": "", disabled: true, onclick: () => guardarSalidas()}, L("Guardar salidas", "Save outputs"));
  // «Equipo / borne»: el dato físico que se confirma, no el nombre del rol que se le da.
  const dondeSalida = (e) => `${nombreEquipo(d)} / ${ficha.potencia() && canalDe(e) ? "CH" + canalDe(e) : puertoVisible(e.slice(e.indexOf("/") + 1))}`;
  const falloAjuste = h("p", {class: "nota warn", "data-fallo-ajuste": "", role: "status", hidden: true});
  const nombreAjuste = (c) => c.nombre || (c.f ? "CH" + canalDe(c.f.e) + (c.entity === c.f.entNC ? L(" · contacto", " · contact") : L(" · lámpara", " · lamp")) : c.entity);
  // Guardar salidas: se reemplazan las filas elegidas o renombradas; las demás conservan su enlace (o su ausencia).
  // Roles de salida repetidos: dentro del equipo o contra otro confirmado del mismo ambiente. Lo usan el aviso de la revisión y el guardado.
  function duplicadasSalidas() {
    const id = idElegido();
    const roles = new Map();
    for (const f of ed.filas) {
      const rol = enlaceDeFila(id, f).role;
      if (!rol || rol === "otro") continue;
      if (!roles.has(rol)) roles.set(rol, []);
      roles.get(rol).push(dondeSalida(f.e));
    }
    for (const otro of contexto?.devices || []) {
      if (otro.id === d.id || otro.status !== "confirmed" || otro.room !== d.room) continue;
      for (const link of otro.links || []) {
        if (!roles.has(link.role) || !esSalidaEntidad(link.entity, otro.driver) || !salidaDisponible(link, otro)) continue;
        const borne = link.entity.slice(link.entity.indexOf("/") + 1);
        roles.get(link.role).push(`${nombreEquipo(otro)} · ${rotulo(link) || borne}`);
      }
    }
    return [...roles].filter(([, salidas]) => salidas.length > 1);
  }
  // Con un rol repetido, el guardado pide confirmar; «Guardar igual» sigue con el mismo guardado de siempre.
  function guardarSalidas() {
    if (!nombresValidos.refresh()) return;
    const duplicados = duplicadasSalidas();
    if (!duplicados.length) { enviarSalidas(); return; }
    const lista = duplicados.map(([rol, salidas]) => nombreRol(rol) + ": " + salidas.join(", ")).join(" · ");
    confirmarAqui(botonGuardarSalidas, L("Hay una función en más de una salida: ", "A function is on more than one output: ") + lista + L(". ¿Guardar igual?", ". Save anyway?"), L("Guardar igual", "Save anyway"))
      .then((ok) => { if (ok && nombresValidos.refresh()) enviarSalidas(); });
  }
  // Primero los ajustes del nodo, cada uno confirmado; si uno falla se corta ahí y no se manda el confirm. En un alta van
  // todos después: el master no escribe ajustes en un equipo sin confirmar.
  async function enviarSalidas() {
    const alta = d.status !== "confirmed", ajustes = alta ? [] : ajustesPendientes();
    falloAjuste.hidden = true;
    if (ajustes.length) {
      botonGuardarSalidas.disabled = true;
      const {aplicados, fallo} = await escribirAjustesEquipo(d.id, ajustes);
      botonGuardarSalidas.disabled = false;
      if (fallo) {
        const faltan = ajustes.slice(aplicados.length).map(nombreAjuste).join(", ");
        falloAjuste.replaceChildren(
          aplicados.length ? aplicados.map(nombreAjuste).join(", ") + L(" ya quedó aplicado en el nodo. ", " is already applied on the node. ") : "",
          faltan + L(" falta: ", " is missing: ") + fallo.error.message + ". " + L("No se guardaron las salidas.", "The outputs were not saved.") + " ",
          h("button", {type: "button", class: "ghost chico", onclick: () => enviarSalidas()}, L("Reintentar", "Retry")));
        falloAjuste.hidden = false;
        toast(falloAjuste.textContent);
        return;
      }
    }
    const elegidas = ed.filas.filter(filaElegida);
    const id = idElegido(), dentro = new Set(elegidas.map((f) => f.e));
    // Un CH Lámpara queda sin enlace propio: lo maneja el grupo «Lámparas».
    const salidas = elegidas.filter((f) => f.sel.value !== OPCION_LAMPARA).map((f) => enlaceDeFila(id, f));
    const demas = d.links.filter((l) => !dentro.has(l.entity) && (!esFilaSalida(l.entity) || !d.inventory?.missing?.includes(l.entity)));
    const luego = [...(alta ? ajustesPendientes() : []), ...ajustesDespues()];
    ficha.enviarConfirm(ed.familia, [...salidas, ...demas], salidas, undefined, luego.length ? (idFinal, cerrar) => escribirDespues(idFinal, luego, cerrar) : undefined);
  }
  // Los ajustes que esperan a las salidas guardadas. Si uno falla, lo dice y «Reintentar» sigue desde ése.
  async function escribirDespues(id, lista, cerrar) {
    falloAjuste.hidden = true;
    botonGuardarSalidas.disabled = true;
    const {aplicados, fallo} = await escribirAjustesEquipo(id, lista);
    botonGuardarSalidas.disabled = false;
    if (!fallo) { cerrar(); return; }
    const faltan = lista.slice(aplicados.length);
    const texto = L("Las salidas se guardaron. ", "The outputs were saved. ") + faltan.map(nombreAjuste).join(", ") + L(" falta: ", " is missing: ") + fallo.error.message + " ";
    falloAjuste.replaceChildren(texto,
      h("button", {type: "button", class: "ghost chico", "data-reintentar-ajustes": "", onclick: () => escribirDespues(id, faltan, cerrar)}, L("Reintentar", "Retry")), " ",
      h("button", {type: "button", class: "ghost chico", onclick: () => cerrar()}, L("Cerrar", "Close")));
    falloAjuste.hidden = false;
    toast(texto);
  }
  Object.assign(ficha, {botonGuardarSalidas, dondeSalida, duplicadasSalidas, falloAjuste});
}

// Paso dos: la revisión de lo que se va a guardar, con las confirmaciones de conexión que piden la válvula de CO₂ y el calefactor.
function revisionDeSalidas(ficha) {
  const {d, contexto, ed, idElegido, enlaceActual, nombreRol, cambioNombre, filaElegida, enlaceDeFila, pasoUno, pasoDos, botonGuardarSalidas, dondeSalida, duplicadasSalidas, ajustesPendientes, falloAjuste} = ficha;
  const motivoGuardarSalidas = h("p", {class: "mute", "data-motivo-guardar": "", hidden: true});
  const actualizarGuardar = () => {
    const faltan = ed.checks.filter((cb) => !cb.checked).length;
    botonGuardarSalidas.disabled = faltan > 0;
    motivoGuardarSalidas.hidden = !faltan;
    motivoGuardarSalidas.textContent = faltan === 1 ? L("Falta tildar una confirmación de arriba.", "One confirmation above is not ticked yet.")
      : L("Faltan tildar ", "Still to tick: ") + faltan + L(" confirmaciones de arriba.", " confirmations above.");
  };
  const volver = () => { ed.paso = 1; pasoUno.hidden = false; pasoDos.hidden = true; };
  const revisar = () => {
    if (!ficha.puedeRevisar()) return;
    ed.paso = 2; pasoUno.hidden = true; pasoDos.hidden = false;
    pintarRevision();
  };
  const pintarRevision = () => {
    const id = idElegido();
    ed.checks = [];
    falloAjuste.hidden = true;
    const ajustes = ajustesPendientes();
    const textoNC = (v) => v === 1 ? "NC" : v === 0 ? L("NA", "NO") : "—";
    const lineaContacto = (f) => {
      const c = ajustes.find((a) => a.f === f && a.entity === f.entNC);
      return c ? h("p", {"data-revisar-contacto": ""}, `CH${canalDe(f.e)}: ${textoNC(c.antes)} → ${textoNC(c.value)}`) : null;
    };
    const lineaTiempos = (f) => {
      const cambios = f.cambiosTiempos?.() || [];
      return cambios.length ? h("p", {"data-revisar-tiempos": ""}, cambios.join(" · ")) : null;
    };
    const contactoDe = (f) => f.entNC ? textoNC(f.contacto?.() ?? valorContacto(ajusteDeEquipo(d, f.entNC))) : null;
    const controles = contexto?.controllers || [], nombresControl = nombresControladores(controles);
    // Ambientes que usaban esa función y, tras guardar, no tendrían ninguna salida con ella en la sala.
    const ambientesSinSalida = (rol) => {
      const queda = ed.filas.some((g) => enlaceDeFila(id, g).role === rol) || (contexto?.devices || []).some((o) => o.id !== d.id &&
        o.status === "confirmed" && o.room === d.room && (o.links || []).some((l) => l.role === rol && esSalidaEntidad(l.entity || "", o.driver)));
      return queda ? [] : controles.map((c, i) => (c.outputs || []).some((o) => o.role === rol) ? nombresControl[i] : null).filter(Boolean);
    };
    const bloques = ed.filas.filter((f) => f.destino !== "oculta").map((f) => {
      if (!filaElegida(f)) {
        const actual = enlaceActual(f.e);
        const partes = [dondeSalida(f.e), rotulo(actual), actual?.role ? nombreRol(actual.role) : "", contactoDe(f)].filter(Boolean).join(" · ");
        return h("div", {class: "sub", "data-revisar-salida": f.e},
          lineaContacto(f) ? h("strong", {}, partes) : h("strong", {}, `${partes} → ${L("sin cambios", "no changes")}`), lineaContacto(f));
      }
      const previo = enlaceActual(f.e);
      const nuevo = enlaceDeFila(id, f);
      const bloque = [h("strong", {}, `${dondeSalida(f.e)} → ${f.sel.value ? f.sel.options[f.sel.selectedIndex].textContent : L("Sólo nombre", "Name only")}` +
        (contactoDe(f) ? " · " + contactoDe(f) : ""))];
      // Elegida pero igual a lo guardado (función, nombre, opciones y ajustes del nodo): lo dice, con su nombre.
      const igual = !!previo && (previo.role || "") === (nuevo.role || "") && (previo.label || "") === (nuevo.label || "") &&
        (previo.apagar_sin_dueno !== false) === (nuevo.apagar_sin_dueno !== false) && (previo.protection !== false) === (nuevo.protection !== false) &&
        (previo.dimmable === true) === (nuevo.dimmable === true) && (previo.no_use === true) === (nuevo.no_use === true) && !ajustes.some((a) => a.f === f) && !lineaTiempos(f);
      if (igual) bloque.push(h("p", {class: "mute"}, (rotulo(nuevo) ? rotulo(nuevo) + " · " : "") + L("sin cambios", "no changes")));
      else if (rotulo(nuevo) && !cambioNombre(f)) bloque.push(h("p", {class: "mute"}, L("Nombre: ", "Name: ") + rotulo(nuevo)));
      const sinSalida = previo?.role && previo.role !== nuevo.role ? ambientesSinSalida(previo.role) : [];
      if (sinSalida.length) bloque.push(h("p", {class: "notice", "data-revisar-ambiente": ""}, sinSalida.join(", ") +
        L(" se queda sin salida de ", " is left without an output for ") + nombreRol(previo.role) + "."));
      if (cambioNombre(f)) bloque.push(h("p", {}, L("Nombre: ", "Name: ") + nuevo.label));
      bloque.push(lineaContacto(f), lineaTiempos(f));
      if (esTercero(d)) bloque.push(f.nota.querySelector("[data-master-off]")?.cloneNode(true));
      if (previo?.role && previo.role !== nuevo.role) bloque.push(h("p", {class: "notice"}, L("Las reglas y tareas que apuntan a esta salida quedarán en revisión. Revisarlas con el equipo conectado antes de volver a usarlas.", "Rules and tasks targeting this output will need review. Check them against the device you connected before using them again.")));
      if (nuevo.role === "ventilador" && previo?.role !== "ventilador") bloque.push(h("p", {class: "notice", "data-aviso-ventilador": ""}, L("Al guardar, se habilita la ventilación automática; un manual o una regla con duración puede mantenerla apagada.", "On save, automatic ventilation is enabled; a manual or a rule with a duration can keep it off.")));
      if (f.sel.value && (nuevo.role === "co2_valvula" || nuevo.role === "calefactor")) {
        const clave = f.e + "|" + nuevo.role;
        const cb = h("input", {type: "checkbox", class: "casilla", "data-confirma-conexion": "", checked: ed.confirmados.has(clave)});
        cb.addEventListener("change", () => { if (cb.checked) ed.confirmados.add(clave); else ed.confirmados.delete(clave); actualizarGuardar(); });
        ed.checks.push(cb);
        const texto = nuevo.role === "co2_valvula"
          ? L(`Confirmo que en ${dondeSalida(f.e)} está conectada la válvula de CO₂`, `I confirm the CO₂ valve is connected to ${dondeSalida(f.e)}`)
          : L(`Confirmo que en ${dondeSalida(f.e)} está conectado el calefactor`, `I confirm the heater is connected to ${dondeSalida(f.e)}`);
        bloque.push(h("label", {}, cb, " " + texto));
      }
      // Un " " entre líneas: en el texto plano (lector, copiar) queda «· NC Al guardar…», no «NCAl guardar».
      return h("div", {class: "sub", "data-revisar-salida": f.e}, ...bloque.filter(Boolean).flatMap((x, i) => i ? [" ", x] : [x]));
    });
    const duplicados = duplicadasSalidas();
    // cp_relay, al cambiar el contacto, apaga la salida antes de invertir la polaridad.
    const avisoContacto = ajustes.some((a) => a.f && a.entity === a.f.entNC)
      ? h("p", {class: "notice", "data-aviso-contacto": ""}, L("Cambiar el contacto apaga esa salida.", "Changing the contact turns that output off.")) : null;
    // replaceChildren pinta un null como el texto "null": sólo entran nodos.
    pasoDos.replaceChildren(...[
      h("p", {class: "notice"}, L("Editar no envía órdenes a las salidas. Al guardar se aplican los ambientes y programas vigentes; alguna salida puede prenderse enseguida.", "Editing does not send commands to the outputs. Saving applies the current climates and programs; some output may turn on right away.")),
      ...duplicados.map(([rol, salidas]) => h("p", {class: "notice", "data-revision-duplicada": rol},
        nombreRol(rol) + L(" está asignada a más de una salida · ", " is assigned to multiple outputs · ") + salidas.join(", "))),
      ...bloques,
      ...ajustes.filter((a) => a.revision).map((a) => h("p", {"data-revisar-luz": ""}, a.revision)),
      avisoContacto,
      h("div", {class: "row"}, botonGuardarSalidas, h("button", {type: "button", class: "ghost", onclick: () => volver()}, L("Volver", "Back"))), motivoGuardarSalidas, falloAjuste,
    ].filter((n) => n != null));
    actualizarGuardar();
    const pendiente = ed.checks.find((cb) => !cb.checked);
    if (pendiente) { pendiente.scrollIntoView({block: "center"}); pendiente.focus(); }
  };
  Object.assign(ficha, {volver, revisar});
}

// El botón «Configurar salidas», el panel y la oferta de restaurar las de un equipo que estuvo antes.
function zonaDeSalidas(ficha) {
  const {d, editorPanel, abrirEditor, cerrarEditor, filasEditor} = ficha;
  const botonSalidas = h("button", {type: "button", "data-configurar-salidas": "", onclick: () => (editorPanel.hidden ? abrirEditor() : cerrarEditor())}, L("Configurar salidas", "Configure outputs"));
  const restaurarSalidas = h("div", {"data-restore-output-offer": "", hidden: true});
  const pintarRestauracion = () => {
    const vistas = new Set(d.seen);
    const disponibles = new Set(filasEditor());
    const archivos = (d.restore_outputs || []).filter((a) => a.links?.some((l) => vistas.has(l.entity) && disponibles.has(l.entity)));
    restaurarSalidas.hidden = d.status !== "new" || !archivos.length;
    restaurarSalidas.replaceChildren(...archivos.map((a) => h("p", {class: "notice"},
      L("Este equipo estuvo antes: ¿restaurar sus salidas?", "This device was here before. Restore its outputs?"), " ",
      h("button", {type: "button", class: "ghost", onclick: () => abrirEditor(a)},
        L("Restaurar salidas", "Restore outputs") + (archivos.length > 1 ? " · " + nombreEquipo(a) : "")))));
  };
  // Sin filas de salida no hay botón ni panel. Se vuelve a armar cuando cambian las entidades del equipo.
  const zonaSalidas = h("div", {class: "configurar-salidas"}), accionesCab = h("div", {class: "equipo-acciones"});
  // Reinsertar el botón y el panel quita el foco: sólo se tocan cuando cambia si hay salidas.
  const pintarZonaSalidas = () => {
    const hay = filasEditor().length > 0;
    if (hay !== accionesCab.contains(botonSalidas)) {
      accionesCab.replaceChildren(...(hay ? [botonSalidas] : []));
      zonaSalidas.replaceChildren(...(hay ? [editorPanel] : []));
    }
    botonSalidas.classList.toggle("ghost", d.status !== "new");
    ficha.pausa.hidden = d.status === "new";
    pintarRestauracion();
  };
  Object.assign(ficha, {restaurarSalidas, zonaSalidas, accionesCab, pintarZonaSalidas, botonSalidas});
}

// Mismo select: se agregan o se quitan options. El valor elegido se conserva aunque la lista ya no lo tenga.
function sincronizarOpciones(ficha, f) {
  const {opciones} = opcionesDeFila(ficha, f.e, f.tipo);
  const elegido = f.sel.value;
  const orden = Object.keys(opciones);
  if (elegido && !Object.hasOwn(opciones, elegido)) {
    const actual = [...f.sel.options].find((o) => o.value === elegido);
    opciones[elegido] = actual ? actual.textContent : ficha.nombreRol(elegido);
    orden.push(elegido);
  }
  const firma = orden.map((v) => v + "|" + opciones[v]).join("\n");
  const previa = [...f.sel.options].map((o) => o.value + "|" + o.textContent).join("\n");
  if (firma === previa) return;
  f.sel.replaceChildren(...orden.map((v) => h("option", {value: v}, opciones[v])));
  f.sel.value = elegido;
}

// Con el editor abierto, una lista nueva suma filas y quita las que ya no están, sin pisar lo elegido.
// Las filas que ya están reciben la lista de roles nueva del master.
function capacidadesEnEditor(ficha) {
  const {d, ed, editorPanel, filasEditor, agregarFilas, pintarNotas, pintarDuplicados, refrescarLuz, volver, actualizarRevisar} = ficha;
  if (editorPanel.hidden || !ed.familia) return;
  const actuales = filasEditor();
  if (d.inventory?.known && !d.inventory.collecting) {
    for (const f of ed.filas) if (!actuales.includes(f.e)) f.el.remove();
    ed.filas = ed.filas.filter((f) => actuales.includes(f.e));
  }
  const vistas = new Set(ed.filas.map((f) => f.e));
  const nuevas = actuales.filter((e) => !vistas.has(e));
  if (nuevas.length) agregarFilas(nuevas, true);
  ed.filas.forEach((f) => sincronizarOpciones(ficha, f));
  // Ajustes que llegaron tarde: el contacto sigue al ajuste y un CH que recién se sabe de una Potencia toma su forma de borne.
  for (const f of ed.filas) {
    if (f.config) { refrescarContacto(ficha, f); f.refrescarTiempos(); }
    else if (ficha.potencia() && canalDe(f.e) && !f.destino) armarBorne(ficha, f);
  }
  ficha.actualizarPlaceholders();
  ed.filas.forEach((f) => pintarNotas(f));
  pintarDuplicados();
  refrescarLuz();
  if (ed.paso === 2) volver();
  actualizarRevisar();
}

