// Cultivo › Luces. El horario y el nivel de cada fase se editan en Fases.
// Si el master no manda un campo del contrato, esa parte se comporta como hoy.

// Por qué el master no manda una orden pedida (command.block). El código lo publica el master; la web no lee la causa.
const BLOQUEO_ORDEN = {pending_off: () => L("corte pendiente", "pending cut-off"), co2_guard: () => L("guardia de CO₂", "CO₂ guard"),
  co2_reading: () => L("CO₂ sin lectura o en el tope", "CO₂ unread or at the limit"), co2_interlock: () => L("interlock de CO₂", "CO₂ interlock"),
  pump_first: () => L("la bomba sale primero", "the pump goes first"), pump_no_valve: () => L("bomba sin válvula abierta", "pump with no open valve")};
function esSalidaLuz(entity) { return /^(switch|light|climate|fan)\//.test(entity || ""); }
function hayRegulable(devices) {
  return (devices || []).some((d) => d && d.status !== "new" && (d.links || []).some((l) => l.role === "luz" && typeof l.entity === "string" && l.entity.startsWith("light/") && l.dimmable !== false));
}
function deviceDimmer(devices) {
  return (devices || []).find((d) => d && d.status !== "new" && (d.links || []).some((l) => l.role === "luz" && typeof l.entity === "string" && l.entity.startsWith("light/") && l.dimmable !== false)) || null;
}
function claveDimmer(devices) {
  const d = deviceDimmer(devices);
  const l = d && (d.links || []).find((x) => x.role === "luz" && typeof x.entity === "string" && x.entity.startsWith("light/") && x.dimmable !== false);
  return l ? l.key : "";
}
// La regla duplicada es una de luz que prende esa clave. Nunca se elige por el nombre de la regla ni de la salida.
function reglaDuplicada(r, key) {
  if (!r || r.enabled === false) return false;
  const when = r.when || r.trigger;
  if (!when || when.kind !== "light") return false;
  return (r.do || r.actions || []).some((a) => {
    if (!a || (a.output || a.target) !== key) return false;
    if (a.on === true || a.do === "on") return true;
    return a.kind === "switch" && a.on !== false && a.do !== "off";
  });
}

const mantenimientoDeLuces = (st, sala) => st.light?.power?.maintenance ?? (sala.light_maintenance === true);

function pintarEstadoEditorLuces({st, sala, corteTxt, quien, preparando, devices, data}) {
  const luz = st.light && typeof st.light === "object" ? st.light : null;
  const power = luz && luz.power && typeof luz.power === "object" ? luz.power : null;
  const contrato = luz && ("level_pct" in luz || "level_source" in luz || (power && ("preparing" in power || "maintenance" in power || "advance_s" in power || "advance_unknown" in power)));
  const mant = mantenimientoDeLuces(st, sala);
  corteTxt.hidden = !mant;
  corteTxt.textContent = mant ? L("Alimentación cortada (mantenimiento): tocar «Reanudar alimentación» para volver.", "Power cut (maintenance): tap «Resume power» to go back.") : "";
  if (!contrato) { quien.hidden = true; preparando.hidden = true; return; }
  const prep = !!(power && power.preparing);
  preparando.hidden = !prep;
  preparando.textContent = prep ? L("Preparando luces", "Preparing lights") : "";
  const salida = (st.outputs || []).find((o) => o.key === claveDimmer(devices));
  const off = !prep && (luz.state === "off" || salida?.on === false);
  const encendidas = luz.state === "on" || salida?.on === true;
  const nivel = Number.isFinite(luz.level_pct) ? fmt(luz.level_pct, 0) + "\u00a0%" : null;
  const siguiente = off ? luz.next_on_s : encendidas ? luz.next_off_s : null;
  const horario = (luz.mode || sala.light_mode) === "schedule";
  const haySalidaLuz = (devices || []).some((d) => d && d.status !== "new" && (d.links || []).some((l) => l.role === "luz"));
  const faseLuz = (data.phases || []).find((p) => p.name === (data.active || st.phase));
  const horarioFase = !faseLuz ? null : faseLuz.light_minutes === 0 ? L("Sin luz", "No light")
    : faseLuz.light_minutes === 1440 ? L("Luz continua", "Continuous light")
    : [faseLuz.lights_on, Number.isFinite(faseLuz.light_minutes) ? fmt(faseLuz.light_minutes / 60, 1).replace(/[.,]0$/, "") + "\u00a0h" : null].filter(Boolean).join(" · ");
  const proximo = !haySalidaLuz ? horarioFase
    : horario && Number.isFinite(siguiente) && siguiente >= 0
      ? (off ? L("prenden en ", "turn on in ") : L("apagan en ", "turn off in ")) + dur(siguiente) : null;
  quien.hidden = prep;
  const estado = off ? L("Apagadas", "Off") : nivel ? L("Prendidas al ", "On at ") + nivel
    : encendidas ? L("Prendidas", "On") : L("Sin dato de nivel", "No level data");
  const fuente = {manual: L("Manual", "Manual"), atajo: L("Atajo", "Shortcut"), regla: L("Regla", "Rule")}[luz.level_source];
  const consigna = data.phases?.find((p) => p.name === data.active)?.light_pct;
  const lectura = !off && !nivel && salida ? [
    Number.isFinite(consigna) ? L("consigna ", "setting ") + fmt(consigna, 0) + "\u00a0%" : null,
    L("Lectura del dimmer: sin dato", "Dimmer reading: no data")
  ] : [];
  const detalle = [!off ? fuente : null, ...lectura, proximo].filter(Boolean).join(" · ");
  quien.replaceChildren(h("b", {}, estado), ...(detalle ? [" ", h("span", {}, detalle)] : []));
}

// Pedido e informado por salida de luz: cuando coinciden, una fila con lo que hay y hace cuánto lo confirmó el nodo;
// cuando no, las dos cosas. La causa del próximo evento sale sólo si no es el horario (eso ya lo dice el título).
function pintarCadenaLuces(el, {st, sala, devices}) {
  const luz = st.light && typeof st.light === "object" ? st.light : {};
  const power = luz.power && typeof luz.power === "object" ? luz.power : {};
  const pct = (v) => Number.isFinite(v) ? fmt(v, 0) + " %" : null;
  const fila = (id, rotulo, valor, detalle, clase) => h("div", {"data-cadena": id, class: clase},
    h("dt", {}, rotulo, detalle.length ? h("small", {}, ...detalle) : null), h("dd", {}, valor));
  const filas = [];
  const salidas = [[claveDimmer(devices), L("Dimmer", "Dimmer")], [power.key, L("Alimentación", "Power")]].filter(([k]) => k);
  for (const [key, rotulo] of salidas) {
    const o = (st.outputs || []).find((x) => x.key === key);
    const orden = o?.effective_command || o?.command;
    const valor = (x) => x.on === false ? prendidoApagado("luz", false) : pct(x.level) || (typeof x.on === "boolean" ? prendidoApagado("luz", x.on) : null);
    const r = o?.reported || {}, viejo = o?.last_reported;
    const informado = Number.isFinite(r.level) && r.on !== false ? [pct(r.level), r.level_age_s]
      : typeof r.on === "boolean" ? [prendidoApagado("luz", r.on), r.on_age_s] : null;
    const pedido = orden && valor(orden), id = key === power.key ? "alimentacion" : "dimmer";
    const difiere = !!pedido && !!informado && ((orden.on === false) !== (r.on === false) || (Number.isFinite(orden.level) && Number.isFinite(r.level) && r.on !== false && Math.abs(orden.level - r.level) > 1));
    const pidio = pedido ? L("Pedido: ", "Requested: ") + pedido : L("Pedido: sin orden", "Requested: no command");
    if (informado) filas.push(fila(id, rotulo, informado[0], [difiere || !pedido ? pidio : null, (difiere || !pedido) && Number.isFinite(informado[1]) ? " · " : null,
      ...(Number.isFinite(informado[1]) ? [L("confirmado ", "confirmed "), edadLectura(informado[1])] : [])].filter(Boolean),
    difiere ? "difiere" : r.on === false ? null : "prendida"));
    else {
      const ultimo = viejo && typeof viejo.on === "boolean";
      filas.push(fila(id, rotulo, ultimo ? prendidoApagado("luz", viejo.on) : L("Sin dato", "No data"),
        [pidio, ...(ultimo ? [L(" · último informe ", " · last report "), edadLectura(viejo.on_age_s)] : [])].filter(Boolean), "difiere"));
    }
  }
  // Causa del próximo evento: mantenimiento, manual o bloqueo mandan sobre el horario o el sensor.
  const luces = salidas.map(([k]) => (st.outputs || []).find((x) => x.key === k)).filter(Boolean);
  const manual = luces.find((o) => o.manual);
  const bloqueo = luces.map((o) => o.command?.block).find((b) => typeof b === "string" && b);
  const mant = mantenimientoDeLuces(st, sala);
  const modo = luz.mode || sala.light_mode;
  const proximo = mant ? L("Mantenimiento: ", "Maintenance: ") + (Number.isFinite(power.resume_in_s) ? L("vuelve en ", "resumes in ") + dur(power.resume_in_s) : L("hasta reanudar", "until resumed"))
    : bloqueo ? L("Bloqueo: ", "Interlock: ") + (BLOQUEO_ORDEN[bloqueo]?.() || bloqueo)
      : manual ? L("Manual: ", "Manual: ") + (Number.isFinite(manual.manual_remaining_s) ? L("vence en ", "ends in ") + dur(manual.manual_remaining_s) : L("sin vencimiento", "no expiry"))
        : modo === "sensor" ? L("Sensor: según la luz medida", "Sensor: by measured light")
          : null;
  if (proximo) filas.push(h("div", {"data-cadena": "proximo"}, h("dt", {class: "sr-only"}, L("Próximo", "Next")), h("dd", {}, proximo)));
  el.replaceChildren(...filas);
  el.hidden = !filas.length;
}

function resumenFaseLuces(fase, regulable, activa) {
  const nivel = regulable && Number.isFinite(fase.light_pct) ? L(" al ", " at ") + fmt(fase.light_pct, 0) + "\u00a0%" : "";
  const horas = Number.isFinite(fase.light_minutes) ? fmt(fase.light_minutes / 60, 1).replace(/[.,]0$/, "") + "\u00a0h" : "";
  const prende = /^(\d\d):(\d\d)/.exec(fase.lights_on || "");
  const apaga = prende && horas ? (Number(prende[1]) * 60 + Number(prende[2]) + fase.light_minutes) % 1440 : null;
  const resumen = fase.light_minutes === 0 ? L("Sin luz", "No light")
    : fase.light_minutes === 1440 ? L("Luz continua", "Continuous light") + nivel
      : (apaga === null ? fase.lights_on || "" : fase.lights_on + L(" a ", " to ") + p2(Math.floor(apaga / 60)) + ":" + p2(apaga % 60)) + (horas ? ", " + horas + L(" de luz", " of light") : "") + nivel;
  return h("a", {class: "fila-enlace", "data-fase-luz": fase.name, href: hashAncla("fases", fase.name, "horas-luz")},
    h("span", {class: "fila-texto"}, h("span", {class: "fila-nombre"}, nombreFase(fase.name), activa ? h("span", {class: "pill ok sin-punto"}, L("Activa", "Active")) : null),
      h("span", {class: "fila-sub"}, resumen)), flechaMarca());
}

function nivelTemporalLuces({st, sala, data, gen, regulable, refrescarEstado}) {
  if (!regulable || !Object.hasOwn(st.light || {}, "phase_override_pct")) return null;
  const nivel = num("", "1");
  nivel.setAttribute("data-nivel-temporal-pct", "");
  const control = campoNivelLuz(nivel, L("Nivel temporal", "Temporary level"));
  const etiqueta = h("p", {class: "mute", role: "status"});
  let estado = st, ocupado = false, nivelLeido = "";
  const guardado = () => estado.light?.phase_override_pct ?? null;
  const fase = () => estado.phase ?? data.active;
  const luzContinua = () => data.phases?.find((p) => p.name === fase())?.light_minutes === 1440;
  const nivelFase = () => Object.hasOwn(estado.light || {}, "phase_level_pct") ? estado.light.phase_level_pct
    : data.today?.name === fase() ? data.today.light_pct : data.phases?.find((p) => p.name === fase())?.light_pct;
  const aceptar = requiereMaster(h("button", {type: "button", onclick: () => ordenar(Number(nivel.value))}, L("Aplicar nivel", "Apply level")));
  const volver = requiereMaster(h("button", {type: "button", class: "ghost", onclick: () => ordenar(null)}, L("Volver al nivel de la fase", "Return to phase level")));
  const el = h("div", {class: "card", "data-nivel-temporal": ""}, h("h2", {"aria-hidden": "true"}, L("Nivel temporal", "Temporary level")), control.el, h("div", {class: "row"}, aceptar, volver), etiqueta);
  const habilitar = (boton, disabled) => {
    if (boton._sinMaster) boton._sinMaster.disabled = disabled;
    boton.disabled = disabled;
    pintarDisponibilidadMaster(boton);
  };
  const valido = () => Number.isInteger(Number(nivel.value)) && Number(nivel.value) >= 1 && Number(nivel.value) <= 100;
  const pintar = () => {
    el.hidden = (estado.light?.mode || sala.light_mode) !== "schedule";
    nivel.disabled = ocupado;
    control.refrescar();
    habilitar(aceptar, ocupado || !valido() || Number(nivel.value) === guardado());
    habilitar(volver, ocupado);
    volver.hidden = guardado() === null;
    const base = nivelFase();
    volver.textContent = Number.isFinite(base) && fase()
      ? L("Volver al ", "Return to ") + fmt(base, 0) + "\u00a0%" + L(" de ", " for ") + nombreFase(fase())
      : L("Volver al nivel de la fase", "Return to phase level");
    const hasta = luzContinua() ? L("hasta cambiar de fase", "until the phase changes") : L("hasta que se apaguen", "until they turn off");
    etiqueta.textContent = guardado() !== null ? L("Puesto: ", "Set: ") + guardado() + "\u00a0%, " + (estado.light?.state === "off" ? L("desde que prendan ", "from when they turn on ") : "") + hasta + "."
      : estado.light?.state === "off" ? L("Desde que prendan ", "From when they turn on ") + hasta + "." : L("Dura ", "Lasts ") + hasta + ".";
  };
  el._refrescar = (s, reiniciar = false) => {
    const conservar = !reiniciar && (nivel.value !== nivelLeido || el.contains(document.activeElement) && document.activeElement.matches("input"));
    estado = s;
    if (!conservar) {
      nivel.value = guardado() ?? s.light?.level_pct ?? nivelFase() ?? "";
      nivelLeido = nivel.value;
    }
    pintar();
  };
  el._ocupado = () => ocupado;
  async function ordenar(pct) {
    if (ocupado || el.hidden || (pct !== null && !valido())) return;
    ocupado = true;
    pintar();
    try {
      await api("light/level", {phase: fase(), pct});
      await refrescarEstado(true);
    } catch (e) {
      if (gen === generation) toast(e.message);
    } finally {
      ocupado = false;
      pintar();
    }
  }
  nivel.addEventListener("input", pintar);
  el._refrescar(st, true);
  return el;
}

// Distancia lámpara → copa: se anota con su fecha (la pone el master) y, si se quiere, avisa al pasar de un límite.
// Es sólo un registro: no cambia ningún control.
function tarjetaAlturaLampara(sala) {
  const cm = num(sala.lamp_height_cm ?? ""), max = num(sala.lamp_height_max_cm ?? "");
  cm.dataset.campo = "lamp_height_cm"; max.dataset.campo = "lamp_height_max_cm";
  const v = validator();
  v.check(cm, RULE.entre(1, 500, " cm")); v.check(max, RULE.entre(1, 500, " cm"));
  const dias = Number.isFinite(sala.lamp_height_at) ? Math.max(0, Math.floor((Date.now() / 1000 - sala.lamp_height_at) / 86400)) : null;
  const dato = Number.isFinite(sala.lamp_height_cm) ? fmt(sala.lamp_height_cm, 0) + " cm" + (dias === null ? ""
    : dias === 0 ? L(", hoy", ", today") : L(", hace ", ", ") + dias + (dias === 1 ? L(" día", " day ago") : L(" días", " days ago"))) : null;
  const guardar = orderButton("altura", L("Guardar altura", "Save height"), () => {
    const body = {};
    if (cm.value.trim() !== String(sala.lamp_height_cm ?? "")) body.cm = cm.value.trim() === "" ? null : Number(cm.value);
    if (max.value.trim() !== String(sala.lamp_height_max_cm ?? "")) body.max_cm = max.value.trim() === "" ? null : Number(max.value);
    if (!Object.keys(body).length) return;
    order("altura", "light/height", body, null, () => go(), T.guardado);
  }, "");
  v.guard(guardar);
  return filaPlegable(L("Altura de la lámpara", "Lamp height"), dato ? h("span", {"data-altura-dato": ""}, dato) : L("Sin medir", "Not measured"), {"data-altura-lampara": ""},
    h("div", {class: "grid2"}, field(L("Distancia a la copa (cm)", "Distance to canopy (cm)"), cm), field(L("Avisar si pasa de (cm)", "Warn above (cm)"), max)),
    h("div", {class: "action"}, guardar));
}

async function luces(gen = generation) {
  const [data, sala, st, devs] = await Promise.all([
    api("phases"), api("room"), api("state"), api("devices")]);
  if (gen !== generation) return;
  const devices = devs.devices || [];
  const regulable = hayRegulable(devices);
  const v = validator();
  const modo = select({schedule: L("Por horario", "By schedule"), sensor: L("Detectar día/noche con un sensor", "Detect day/night with a sensor")}, sala.light_mode === "sensor" ? "sensor" : "schedule");
  modo.setAttribute("data-luces-modo", "");
  modo.setAttribute("aria-label", L("Modo de las luces", "Lights mode")); // el h2 «Modo» hace de rótulo a la vista
  const notaSensor = h("p", {class: "nota warn", "data-sensor-nota": "", hidden: true}, L("No va a haber horario ni riego programado. Los programas y los objetivos se conservan. Los umbrales de lux van en esta misma tarjeta. ", "There will be no schedule and no programmed irrigation. Programs and targets are kept. The lux thresholds are in this same card. "));
  // Los umbrales de lux se editan sólo con modo sensor: aplicarModo los muestra y los habilita.
  const onLux = num(sala.on_lux), offLux = num(sala.off_lux);
  onLux.dataset.campo = "on_lux"; offLux.dataset.campo = "off_lux";
  v.check(onLux, RULE.requerido(L("Falta el lux para prender", "The lux to turn on is missing")));
  v.check(offLux, RULE.varias(RULE.requerido(L("Falta el lux para apagar", "The lux to turn off is missing")),
    (n) => n !== null && onLux.value.trim() !== "" && !(n < Number(onLux.value)) ? L("umbrales de luz: el de apagar tiene que ser menor que el de prender", "light thresholds: the turn-off one must be lower than the turn-on one") : null));
  const luxes = h("div", {class: "grid2"}, field(L("Prende con lux ≥", "On with lux ≥"), onLux), field(L("Apaga con lux ≤", "Off with lux ≤"), offLux));
  // Con horario el campo queda vacío: se manda el umbral que ya había, nunca un 0 por vacío.
  const luxDe = (input, guardado) => input.value.trim() === "" ? guardado : Number(input.value);
  const quien = h("p", {"data-quien": "", hidden: true});
  const cadena = h("dl", {class: "luces-cadena", "data-luces-cadena": "", hidden: true}), dia = h("div", {"data-luces-dia": ""});
  const preparando = h("p", {"data-preparando": "", hidden: true});
  const corteTxt = h("p", {"data-corte": "", hidden: true});
  const avisoReg = h("p", {class: "nota warn", "data-aviso-regulable": "", hidden: regulable},
    // el campo está deshabilitado, no pendiente: se dice qué falta y dónde se hace.
    L("Sin luces regulables el nivel no se usa. En Equipos, «Configurar salidas», marcar «Regulable» en la luz. ", "Without dimmable lights the level is not used. In Devices, «Configure outputs», tick «Dimmable» on the light. "),
    h("a", {class: "btn ghost chico", href: "#dispositivos"}, L("Ir a Equipos", "Go to Devices")));

  const claves = [];
  const vista = new Set();
  const sumarClave = (key) => { if (typeof key === "string" && key && !vista.has(key)) { vista.add(key); claves.push(key); } };
  // Sólo salidas que pueden alimentar luz: sin función o con función luz, que siguen existiendo y no están en «No la uso».
  const linkDe = new Map();
  for (const d of devices) if (d && d.status !== "new") for (const l of d.links || []) linkDe.set(l.key, {l, d});
  for (const [key, {l, d}] of linkDe) if (esSalidaLuz(l.entity) && (l.role === "" || l.role === "luz") && salidaDisponible(l, d)) sumarClave(key);
  // Una salida de estado sin link conocido (devices todavía no llegó) entra sólo si su variable es luz.
  for (const o of st.outputs || []) if (!linkDe.has(o.key) && variableDe(o.key) === "luz") sumarClave(o.key);
  if (typeof sala.light_power_key === "string") sumarClave(sala.light_power_key);
  // «Automática» (vacía): el master usa el grupo «Lámparas» que él mismo nombra (light.power.auto_key). «Ninguna»: ninguna.
  const NINGUNA = "-";
  const autoKey = typeof st.light?.power?.auto_key === "string" ? st.light.power.auto_key : "";
  sumarClave(autoKey);
  const nombresSalidasLuz = nombresSalidas(claves.map((key) => ({key})), devices);
  const opciones = {"": autoKey ? L("Automática: ", "Automatic: ") + nombresSalidasLuz.get(autoKey)
    : L("Automática: el grupo «Lámparas», si hay uno", "Automatic: the «Lamps» group, if there is one"),
  [NINGUNA]: L("Ninguna: el master no la maneja", "None: the master does not drive it")};
  for (const key of claves) opciones[key] = nombresSalidasLuz.get(key);
  const eleccionGuardada = () => typeof sala.light_power_key === "string" && sala.light_power_key ? sala.light_power_key
    : sala.light_power_auto === false ? NINGUNA : "";
  const alimentacion = select(opciones, eleccionGuardada());
  alimentacion.setAttribute("data-alimentacion", "");

  const ajustes = [];
  for (const d of devices) {
    if (!d || d.status === "new") continue;
    for (const s of d.settings || []) {
      const nombre = s.name || "";
      // «Salida N en Lámparas» (firmware con cp_relay): destildada, esa lámpara queda apagada y fuera del grupo.
      const miembro = /^salida (\d+) en l[aá]mparas$/i.exec(nombre);
      const cual = /escalonar/i.test(nombre) ? "esc" : /espera entre l[aá]mparas/i.test(nombre) ? "esp" : /rampa luces/i.test(nombre) ? "rampa" : miembro && s.kind === "switch" ? "miembro" : "";
      if (!cual || !s.entity) continue;
      const input = s.kind === "switch" ? h("input", {type: "checkbox", checked: s.value === 1 || s.value === true}) : num(s.value, s.step || "any");
      input.setAttribute("data-ajuste", s.entity);
      if (input.type === "number") {
        if (s.min !== null && s.min !== undefined) input.min = s.min;
        if (s.max !== null && s.max !== undefined) input.max = s.max;
        const lo = s.min !== null && s.min !== undefined ? Number(s.min) : -1e9;
        const hi = s.max !== null && s.max !== undefined ? Number(s.max) : 1e9;
        v.check(input, RULE.varias(RULE.requerido(L("Ingresar un número", "Enter a number")), RULE.entre(lo, hi, s.unit ? " " + s.unit : "")));
      }
      const lamparasDelNodo = miembro ? ajustes.filter((x) => x.cual === "miembro" && x.d.id === d.id).length : 0;
      const unidad = (cual === "rampa" || cual === "esp") && s.unit ? " (" + s.unit + ")" : "";
      const etiqueta = miembro ? L("Lámpara ", "Lamp ") + (lamparasDelNodo + 1) + " · CH" + miembro[1]
        : (s.name || s.entity) + unidad;
      const campo = input.type === "checkbox" ? h("label", {class: "chk"}, input, " " + etiqueta) : field(etiqueta, input, cual === "rampa" ? L("Sólo afecta al dimmer.", "It only affects the dimmer.") : cual === "esp" ? L("La alimentación se prepara 3 veces esta espera si Escalonar está prendido, o 0 si no. Sin este número no se asume 180 s.", "Power is prepared 3 times this wait if Stagger is on, or 0 if it is not. Without this number, 180 s is not assumed.") : null);
      ajustes.push({d, s, input, cual, campo, etiqueta});
    }
  }
  // Una sola nota por sección en vez de «(se guarda en el nodo …)» en cada campo: nombra el nodo (o los nodos) de esos ajustes.
  const notaNodo = (lista) => {
    const nodos = [...new Set(lista.map((a) => a.d.name || a.d.id).filter(Boolean))];
    return nodos.length ? h("p", {class: "mute", "data-nota-nodo": ""}, (nodos.length === 1 ? L("Estos ajustes se guardan en el nodo ", "These settings are saved in node ") : L("Estos ajustes se guardan en los nodos ", "These settings are saved in nodes ")) + nodos.join(", ") + L(", con Guardar.", ", with Save.")) : null;
  };
  for (const a of ajustes) if (a.cual === "esp") {
    const esc = ajustes.find((x) => x.cual === "esc" && x.d.id === a.d.id);
    if (!esc) continue;
    const aplicar = () => { a.input.disabled = !esc.input.checked; v.refresh(); };
    esc.input.addEventListener("change", aplicar);
    aplicar();
  }

  const adelanto = h("p", {class: "mute", "data-adelanto": ""});
  const desconocido = h("p", {class: "nota warn", "data-adelanto-desconocido": "", hidden: true}, L("No se conoce «Espera entre lámparas» del nodo. No asumo 180 s.", "The node's «Wait between lamps» is unknown. 180 s is not assumed."));

  const textoAdelanto = (s) => s > 0 ? L("Prende la alimentación ", "Turns the power on ") + fmt(s, 1) + "\u00a0s " + L("antes que las lámparas.", "before the lamps.")
    : L("La alimentación prende junto con las lámparas.", "The power turns on together with the lamps.");
  const pintarAdelanto = () => {
    const sensor = modo.value === "sensor";
    const key = alimentacion.value === "" ? autoKey : alimentacion.value === NINGUNA ? "" : alimentacion.value;
    const power = st.light && st.light.power;
    if (sensor) { adelanto.textContent = L("En modo sensor no hay preparación automática.", "In sensor mode there is no automatic preparation."); desconocido.hidden = true; return; }
    if (!key) { adelanto.textContent = L("Sin alimentación no hay adelanto.", "Without power there is no advance."); desconocido.hidden = true; return; }
    if (!regulable) { adelanto.textContent = L("Sin dimmer no hay adelanto.", "Without a dimmer there is no advance."); desconocido.hidden = true; return; }
    if (power && power.advance_unknown) { adelanto.textContent = ""; desconocido.hidden = false; return; }
    if (power && typeof power.advance_s === "number") { adelanto.textContent = textoAdelanto(power.advance_s); desconocido.hidden = true; return; }
    const dev = deviceDimmer(devices);
    const esc = dev && ajustes.find((a) => a.cual === "esc" && a.d.id === dev.id);
    const esp = dev && ajustes.find((a) => a.cual === "esp" && a.d.id === dev.id);
    if (!esc || !esp || esp.input.value.trim() === "" || !Number.isFinite(Number(esp.input.value))) { adelanto.textContent = ""; desconocido.hidden = false; return; }
    const s = esc.input.checked ? 3 * Number(esp.input.value) : 0;
    adelanto.textContent = textoAdelanto(s);
    desconocido.hidden = true;
  };
  for (const a of ajustes) a.input.addEventListener("input", pintarAdelanto);
  for (const a of ajustes) a.input.addEventListener("change", pintarAdelanto);
  alimentacion.addEventListener("change", pintarAdelanto);

  const aplicarModo = () => {
    const sensor = modo.value === "sensor";
    notaSensor.hidden = !sensor;
    luxes.style.display = sensor ? "" : "none";
    for (const i of [onLux, offLux]) i.disabled = !sensor;
    pintarAdelanto();
    v.refresh();
  };
  modo.addEventListener("change", aplicarModo);
  aplicarModo();
  const valorAjuste = (a) => a.input.type === "checkbox" ? Number(a.input.checked) : Number(a.input.value);
  const fotoAjuste = (a) => a.input.type === "checkbox" ? a.input.checked : a.input.value;
  for (const a of ajustes) a.guardado = fotoAjuste(a);
  // Con horario los lux no se editan: van en null y se guardan los que haya en el master.
  const fotoCuarto = () => [modo.value, ...(modo.value === "sensor" ? [luxDe(onLux, sala.on_lux), luxDe(offLux, sala.off_lux)] : [null, null]), alimentacion.value];
  let eleccionAnterior = eleccionGuardada(), fotoAnterior = fotoCuarto();
  const vig = vigilar(null, {
    cuarto: fotoCuarto,
    ...Object.fromEntries(ajustes.map((a, i) => [i, () => a.input.disabled ? a.guardado : fotoAjuste(a)])),
  });

  const keyGuardada = () => (typeof sala.light_power_key === "string" && sala.light_power_key) || (st.light && st.light.power && typeof st.light.power.key === "string" && st.light.power.key) || "";
  let cambiandoAlimentacion = false;
  const cambiarAlimentacion = async (on) => {
    if (cambiandoAlimentacion || gen !== generation) return;
    cambiandoAlimentacion = true;
    try {
      await api("light/maintenance", {on});
      if (gen !== generation) return;
      toast(T.guardado);
      await refrescarEstado();
    } catch (e) {
      if (gen === generation) toast(e.message);
    } finally { cambiandoAlimentacion = false; }
  };
  const cortar = h("button", {type: "button", class: "danger peligro", "data-cortar": "", disabled: !keyGuardada(), onclick: async () => {
    if (!(await confirmarAqui(cortar, L("¿Cortar la alimentación hasta tocar «Reanudar alimentación»?", "Cut the power until you tap «Resume power»?"), L("Cortar", "Cut")))) return;
    await cambiarAlimentacion(true);
  }}, L("Cortar alimentación", "Cut power"));
  const reanudar = h("button", {type: "button", class: "ghost", "data-reanudar": "", disabled: !keyGuardada(), onclick: async () => {
    await cambiarAlimentacion(false);
  }}, L("Reanudar alimentación", "Resume power"));

  const guardar = async () => {
    const foto = fotoCuarto(), eleccion = foto[3];
    const clave = eleccion && eleccion !== NINGUNA ? eleccion : null;
    const guardarCuarto = vig.sucio("cuarto");
    const cambiosNodo = ajustes.flatMap((a, i) => !a.input.disabled && vig.sucio(i)
      ? [{parte: i, foto: fotoAjuste(a), etiqueta: (a.d.name || a.d.id) + " · " + a.etiqueta,
        body: {device: a.d.id, entity: a.s.entity, value: valorAjuste(a)}}] : []);
    const cambiaClave = eleccion !== eleccionAnterior;
    let reglas = [], duplicadas = [];
    if (clave && cambiaClave) {
      reglas = (await api("rules")).rules || [];
      if (gen !== generation) return;
      duplicadas = reglas.filter((r) => reglaDuplicada(r, clave));
      if (duplicadas.length) {
        const nombres = duplicadas.map((r) => "«" + nombreFabrica(r.name || r.id) + "»").join(", ");
        if (!await confirmarAqui(alimentacion, L("La regla ", "The rule ") + nombres + L(" también prende esta alimentación. ¿La deshabilito?", " also turns this power on. Disable it?"), L("Deshabilitar regla", "Disable rule"))) {
          toast(L("No se guardó: la regla sigue activa.", "Not saved: the rule stays enabled."));
          return;
        }
      }
    }
    const cuartoActual = guardarCuarto ? await api("room") : null;
    if (gen !== generation) return;
    const pedidosNodo = [], guardados = [];
    let paso = "";
    let cuartoEnMemoria = false, reglaRestaurada = false;
    const nombreReglas = L("reglas de luz", "light rules");
    const nombreCuarto = L("ajustes de la sala", "room settings");
    try {
      for (const cambio of cambiosNodo) {
        paso = cambio.etiqueta;
        await api("devices/setting", cambio.body);
        pedidosNodo.push(paso);
        ajustes[cambio.parte].guardado = cambio.foto;
        if (gen === generation) vig.guardado(cambio.parte, JSON.stringify(cambio.foto));
      }
      if (duplicadas.length) {
        paso = nombreReglas;
        try {
          await api("rules", {rules: reglas.map((r) => duplicadas.includes(r) ? {...r, enabled: false} : r)});
        } catch (e) {
          if (aplicadoSinGuardar(e)) {
            // La regla ya cambió en memoria: se vuelve atrás.
            try { await api("rules", {rules: reglas}); }
            catch (revertir) {
              if (!aplicadoSinGuardar(revertir))
                throw new Error(e.message + " " + L("Restaurar las reglas: ", "Restoring the rules: ") + revertir.message);
            }
            throw new Error(L("La regla quedó activa: el master no pudo guardar el cambio.", "The rule stays enabled: the master could not save the change."));
          }
          throw e;
        }
        guardados.push(paso);
      }
      if (guardarCuarto) {
        paso = nombreCuarto;
        // Sólo lo de esta tarjeta (nunca el corte de las lámparas), y lo que acá no se tocó va como está ahora en el master.
        const body = {id: cuartoActual.id};
        ["light_mode", "on_lux", "off_lux"].forEach((campo, i) => {
          body[campo] = foto[i] === null || foto[i] === fotoAnterior[i] ? cuartoActual[campo] : foto[i];
        });
        if (cambiaClave) Object.assign(body, {light_power_key: clave, light_power_auto: eleccion !== NINGUNA});
        try { await api("room", body); }
        catch (e) {
          // Un fallo de persistencia de la sala deja la nueva clave en uso en el master.
          cuartoEnMemoria = aplicadoSinGuardar(e);
          if (duplicadas.length && e.status >= 400 && !e.uncertain && !cuartoEnMemoria) {
            try {
              await api("rules", {rules: reglas});
              guardados.pop();
              reglaRestaurada = true;
            } catch (revertir) {
              throw new Error(e.message + " " + L("Restaurar las reglas: ", "Restoring the rules: ") + revertir.message);
            }
          }
          throw e;
        }
        eleccionAnterior = eleccion;
        fotoAnterior = foto;
        Object.assign(sala, cuartoActual, body);
        if (gen === generation) vig.guardado("cuarto", JSON.stringify(foto));
      }
    } catch (e) {
      const estado = [pedidosNodo.length ? L("Pedido al nodo: ", "Requested on node: ") + pedidosNodo.join(", ") + ". " : "",
        guardados.length ? L("Guardado: ", "Saved: ") + guardados.join(", ") + ". " : ""].join("");
      const resultado = e.status >= 400 && e.status < 500 ? L("Rechazado: ", "Rejected: ")
        : L("Guardado sin confirmar: ", "Save unconfirmed: ");
      const aviso = reglaRestaurada
        ? L("No se guardó la alimentación. La regla volvió a su estado anterior. ", "The power reference was not saved. The rule was restored. ")
        : cuartoEnMemoria ? "" : resultado + paso + ". ";
      throw Object.assign(new Error(estado + aviso + e.message), {campo: e.campo, status: e.status});
    }
    if (gen !== generation) return;
    toast(T.guardado);
    if (!vig.hay()) go();
  };

  modo.setAttribute("aria-label", L("Modo", "Mode"));
  const valorModo = h("span", {}), valorAlimentacion = h("span", {}), valorLamparas = h("span", {});
  const deLaLampara = ajustes.filter((a) => a.cual === "miembro");
  // Lo que se ve con las filas cerradas sigue a lo que se elige adentro.
  const pintarValores = () => {
    valorModo.textContent = modo.value === "sensor" ? L("Con un sensor", "With a sensor") : L("Por horario", "By schedule");
    const key = alimentacion.value === "" ? autoKey : alimentacion.value === NINGUNA ? "" : alimentacion.value;
    valorAlimentacion.textContent = key ? nombresSalidasLuz.get(key) || "" : L("Sin alimentación", "No power");
    valorLamparas.textContent = deLaLampara.filter((a) => a.input.checked).length + L(" de ", " of ") + deLaLampara.length;
  };
  for (const input of [modo, alimentacion, ...deLaLampara.map((a) => a.input)]) input.addEventListener("change", pintarValores);
  pintarValores();
  const porFase = h("div", {class: "lista"});
  let faseListada;
  const pintarAhora = (estado) => {
    const active = estado.phase ?? data.active;
    pintarEstadoEditorLuces({st: estado, sala, corteTxt, quien, preparando, devices, data: {...data, active}});
    pintarCadenaLuces(cadena, {st: estado, sala, devices, data: {...data, active}});
    const cortada = mantenimientoDeLuces(estado, sala);
    const hayAlimentacion = !!keyGuardada();
    cortar.hidden = !hayAlimentacion || cortada;
    reanudar.hidden = !hayAlimentacion || !cortada;
    const fase = (data.phases || []).find((f) => f.name === active);
    const barra = (estado.light?.mode || sala.light_mode) === "schedule" && fase?.light_minutes > 0 && fase.lights_on && estado.time ? cicloDeLuz(estado, fase) : null;
    dia.replaceChildren(...[barra].filter(Boolean));
    if (active !== faseListada) {
      faseListada = active;
      porFase.replaceChildren(h("h2", {}, L("Horario por fase", "Schedule by phase")), ...(data.phases || []).map((f) => resumenFaseLuces(f, regulable, f.name === active)));
    }
  };
  pintarAhora(st);
  let solicitudEstado = 0, estadoAplicado = 0;
  async function refrescarEstado(reiniciar = false) {
    const solicitud = ++solicitudEstado;
    const estado = await api("state");
    if (gen !== generation || solicitud <= estadoAplicado) return;
    estadoAplicado = solicitud;
    pintarAhora(estado);
    temporal?._refrescar(estado, reiniciar);
  }
  const temporal = nivelTemporalLuces({st, sala, data, gen, regulable, refrescarEstado});
  const sondear = async () => {
    if (gen !== generation) return;
    if (!document.hidden && !cambiandoAlimentacion && !temporal?._ocupado()) await refrescarEstado().catch(() => {});
    if (gen === generation) setTimeout(sondear, 5000);
  };
  setTimeout(sondear, 5000);
  renderApp(gen, h("div", {class: "dos-columnas"},
    h("div", {}, h("div", {class: "card luces-ahora"}, h("h2", {class: "sr-only"}, L("Ahora", "Now")), quien, preparando, dia, corteTxt, cadena, reanudar), temporal),
    h("div", {},
      data.phases?.length ? porFase : null,
      h("div", {class: "lista"},
        filaPlegable(L("Modo", "Mode"), valorModo, {}, modo, notaSensor, luxes),
        tarjetaAlturaLampara(sala),
        filaPlegable(L("Alimentación y dimmer", "Power and dimmer"), valorAlimentacion, {"data-alimentacion-dimmer": ""}, avisoReg,
          field(L("Alimentación", "Power"), alimentacion, L("La salida que le da corriente a las lámparas: la fuente, el driver o el grupo «Lámparas» de la Potencia. «Automática» usa el grupo «Lámparas», salvo con la regla «Lámparas antes del día» activa o con dos grupos. El master la prende con el horario (con dimmer, antes que las lámparas) y permite cortarla para mantenimiento. De noche la corta, salvo que haya dimmer y un sensor de luz en la sala. En modo sensor o con «Ninguna» no la maneja.", "The output that powers the lamps: the power supply, the driver or the Power node's «Lamps» group. «Automatic» uses the «Lamps» group, except with the «Lamps before day» rule enabled or with two groups. The master turns it on with the schedule (with a dimmer, before the lamps) and lets you cut it for maintenance. At night it cuts it, unless there is a dimmer and a light sensor in the room. In sensor mode or with «None» it does not drive it.")),
          adelanto, desconocido,
          ...ajustes.filter((a) => a.cual !== "miembro").map((a) => a.campo), cortar),
        deLaLampara.length ? filaPlegable(L("Lámparas una por una", "Lamps one by one"), valorLamparas, {"data-lamparas-una": ""},
      h("p", {class: "mute"}, L("Desmarcada, esa lámpara queda apagada y fuera de Lámparas (horario, escalonado y cortes) hasta volver a marcarla. El dimmer sigue siendo uno para todas.",
        "Unticked, that lamp stays off and out of Lamps (schedule, staggering and cuts) until you tick it again. The dimmer is still one for all.")),
      notaNodo(deLaLampara),
          ...deLaLampara.map((a) => a.campo)) : null))),
    barraGuardar(vig, guardar, () => v.refresh(), v, undefined, () => go()));
  v.refresh();
}
