// «Hoy en objetivo: día 74 %, noche 60 %»: sólo las franjas con datos.
const enObjetivoHoy = (today) => {
  const partes = (today ? [["day", L("día", "day"), today.day_in, today.day_total], ["night", L("noche", "night"), today.night_in, today.night_total]] : [])
    .filter(([, , , total]) => total >= MIN_MINUTOS_BANDA)
    .map(([n, rotulo, dentro, total]) => h("span", {"data-franja": n}, rotulo + " ", h("b", {}, fmt(Math.max(0, Math.min(100, 100 * dentro / total)), 0) + "\u00a0%")));
  return partes.length ? h("span", {"data-en-banda": ""}, L("Hoy en objetivo: ", "On target today: "), ...partes.flatMap((p, i) => i ? [", ", p] : [p])) : null;
};
// Lo que dice la tarjeta de un ambiente: el mismo veredicto y color que Estado para la misma lectura. Si está en pausa o esperando,
// lo nombra; sin regular (apagado, sin objetivo, otra variable manda) no juzga. «Mezclando» es una espera normal: va sin color.
const SIN_VEREDICTO = ["disabled", "no_target", "bad_band", "phase_by_vpd", "phase_by_rh"];
function estadoControl(c, variable, objetivo, band, dia) {
  const pausa = {co2_wait: L("Mezclando", "Mixing"), co2_lights_off: L("Pausado sin luz", "Paused, no light"), co2_exhaust: inicial(WHY.co2_exhaust)}[c.why];
  if (SIN_VEREDICTO.includes(c.why)) return {clase: "neutral", texto: inicial(WHY[c.why])};
  const falta = c.no_data || c.why === "no_data", visto = falta ? undefined : lecturaDe(c), contra = Number.isFinite(c.target) ? c.target : objetivo;
  const {clase, texto} = veredictoLectura(variable, falta ? undefined : c.value, contra, {band}, dia, c.why, visto);
  if (c.why === "co2_wait" && clase !== "bad") return {clase: "neutral", texto: pausa};
  return {clase, texto: (clase !== "bad" && pausa) || texto || colorLectura(variable, visto, contra, {band}).texto || inicial(WHY[c.why] || c.why)};
}
const VARIABLES = {temp: L("Temperatura", "Temperature"), rh: L("Humedad", "Humidity"), vpd: "VPD", co2: "CO₂"};
// Un punto es el prefijo de la clave de un sensor: clima/temp y clima/rh son el punto "clima".
const PUNTO_VARS = ["temp", "rh", "co2", "lux"];
// Cómo se nombra cada magnitud en el subtítulo de un control de Ambiente («la HR», no «la humedad»).
const SUJETO = {temp: L("la temperatura", "the temperature"), rh: L("la HR", "RH"), vpd: L("el VPD", "VPD"), co2: L("el CO₂", "CO₂")};
// Salen de lo que publica el master (los sensores del estado, con sus virtuales), nunca de los links de los equipos:
// una válvula llamada co2 no es un sensor. Un punto que la config ya usa sigue a la vista aunque hoy no publique.
function knownPoints(sensors, virtuals, used) {
  const found = new Map();
  for (const x of sensors) {
    const i = x.key.lastIndexOf("/");
    if (i <= 0 || !PUNTO_VARS.includes(x.key.slice(i + 1))) continue;
    const p = found.get(x.key.slice(0, i)) || {point: x.key.slice(0, i), vars: [], live: false, virtual: false};
    p.vars.push(x.key.slice(i + 1));
    p.live = p.live || x.value !== null;
    found.set(p.point, p);
  }
  for (const v of virtuals) found.set(v.id, Object.assign(found.get(v.id) || {point: v.id, vars: [], live: false}, {virtual: true}));
  for (const u of used) if (!found.has(u)) found.set(u, {point: u, vars: [], live: false, virtual: false, absent: true});
  return [...found.values()];
}

// Casillas con los puntos que existen (reales y virtuales) en vez de texto libre. El orden en que se marcan
// cuenta: "Un sensor" toma el primero y la diferencia es el primero menos el segundo. Un punto guardado que ya no
// existe sigue a la vista (marcado y avisado), para que guardar no lo borre en silencio.
// Sin aplicar(), se ven todos: los virtuales eligen puntos de cualquier magnitud.
// Un virtual sin vars publicadas se toma como temp, rh, co2 y lux. VPD pide temp o rh, no las dos en el mismo punto.
function fuenteCompatible(p, variable) {
  if (!variable) return true;
  const vars = p.vars && p.vars.length ? p.vars : (p.virtual ? ["temp", "rh", "co2", "lux"] : []);
  if (variable === "vpd") return vars.includes("temp") || vars.includes("rh");
  return variable === "temp" || variable === "rh" || variable === "co2" ? vars.includes(variable) : false;
}
function pointPicker(known, selected, skip) {
  const chosen = [...selected];
  const names = new Set(known.map((p) => p.point));
  const items = [...known.filter((p) => p.point !== skip),
    ...selected.filter((s) => !names.has(s)).map((s) => ({point: s, vars: [], live: false, absent: true}))];
  const lugares = items.map((p) => p.point);
  const box = h("div", {class: "checks puntos"}, items.length ? null : h("span", {class: "mute"},
    L("Todavía no hay sensores con nombre temp, rh, co2 o lux (por ejemplo clima/temp).", "There are no sensors named temp, rh, co2 or lux yet (for example clima/temp).")));
  // Un chip ya dice su magnitud en el nombre («Clima · CO₂»): la marca no la repite.
  const textoDe = (p, incompatible) => {
    const magnitudes = p.virtual ? "virtual" : partesDePunto(p.point).chip ? "" : [...new Set(p.vars)].map((v) => VARS[v] ? VARS[v].nombre : v).join(", ");
    const base = [magnitudes, p.absent ? L("ausente", "absent") : p.live ? "" : L("esperando datos", "waiting for data")].filter(Boolean).join(" · ");
    return incompatible ? [base, L("no corresponde", "does not match")].filter(Boolean).join(" · ") : base;
  };
  // Un chip con equipo se nombra «<equipo> · <magnitud>». Un nombre que el usuario le puso, o el número que lo separa de otro equipo, ganan.
  const nombreDe = (p) => {
    const q = partesDePunto(p.point), nombre = nombrePunto(p.point, lugares);
    return q.chip && q.equipo && !q.propio && nombre === q.base ? equipoPunto(q.equipo) + " · " + q.base : nombre;
  };
  const filas = [];
  let filtro = "", aplicar = () => {};
  for (const p of items) {
    const cb = h("input", {type: "checkbox", class: "casilla", checked: chosen.includes(p.point)});
    const marca = h("span", {class: "mute"}, textoDe(p, false));
    const label = h("label", {class: "chk", "data-punto": p.point}, cb, nombreDe(p), marca);
    cb.addEventListener("change", () => {
      const at = chosen.indexOf(p.point);
      if (cb.checked && at < 0) chosen.push(p.point);
      if (!cb.checked && at >= 0) chosen.splice(at, 1);
      aplicar(filtro, true);
    });
    filas.push({p, label, marca, cb});
    box.append(label);
  }
  let aviso = null;
  aplicar = (variable, porCasilla) => {
    filtro = variable || "";
    // Con una sola fuente compatible y ninguna elegida, la elige sola. No corre al tildar o destildar a mano: destildar la única no se podría.
    if (filtro && !porCasilla) {
      const compatibles = filas.filter((f) => fuenteCompatible(f.p, filtro));
      if (compatibles.length === 1 && !chosen.includes(compatibles[0].p.point)) { chosen.push(compatibles[0].p.point); compatibles[0].cb.checked = true; }
    }
    let alguna = !filtro;
    for (const f of filas) {
      const malo = !!filtro && !fuenteCompatible(f.p, filtro);
      const elegido = chosen.includes(f.p.point);
      f.label.hidden = malo && !elegido;
      if (malo && elegido) f.label.setAttribute("data-incompatible", "1");
      else f.label.removeAttribute("data-incompatible");
      if (!f.label.hidden) alguna = true;
      f.marca.textContent = textoDe(f.p, malo && elegido);
    }
    if (!filas.length) return;
    if (!alguna) {
      if (!aviso) { aviso = h("span", {class: "mute sin-magnitud"}, L("No hay fuentes de esta magnitud.", "There are no sources for this magnitude.")); box.append(aviso); }
    } else if (aviso) { aviso.remove(); aviso = null; }
  };
  return {el: box, value: () => chosen.slice(), aplicar, incompatibles: () => filas.filter((f) => f.label.getAttribute("data-incompatible") === "1").map((f) => f.p.point)};
}

// Las salidas que maneja un control: las que tienen uno de sus roles en un equipo (links). Cada una con su nombre y su rol.
// Un Aire guardado donde el master ya no lo admite (un relé de antes de la regla) no cuenta: el control no lo usa.
function salidasDeRoles(st, devices) {
  const roles = new Map(devices.flatMap((d) => { const fuera = salidasAireNoAdmitidas(d); return (d.links || []).filter((l) => !fuera.includes(l)).map((l) => [l.key, l.role]); }));
  const nombres = nombresSalidas(st.outputs, devices);
  return (rs) => st.outputs.filter((o) => rs.includes(roles.get(o.key))).map((o) => ({key: o.key, nombre: nombres.get(o.key), rol: roles.get(o.key), starts_in_s: o.starts_in_s, manual: o.manual === true}));
}

// Control y Reglas usan los mismos nombres y desambiguación que Estado.
function nombresDeSalidasPorRol(outputs, devices) {
  return nombresSalidas(outputs, devices);
}

// Salidas que alguien tomó a mano: cuánto les queda, volver a la automatización o darles 15 min más. Sólo se muestra si hay alguna.
function cardManuales(refrescar) {
  const lista = h("div", {class: "list"});
  const card = h("div", {class: "card manuales"}, h("h2", {}, L("Manuales activos", "Active manual overrides")), lista);
  card._pintar = (s) => {
    const nombres = nombresSalidas(s.outputs);
    const previas = new Map([...lista.children].map((fila) => [fila.dataset.key, fila]));
    const filas = s.outputs.filter((o) => o.manual && !aireDedicado(s.aire, o.key)).map((o) => {
      const fila = previas.get(o.key) || filaManualActiva(o, refrescar);
      const sinContacto = equiposRotulos.some((d) => s.devices?.silent?.includes(d.id) && d.links?.some((l) => l.key === o.key));
      fila._actualizar(o, nombres.get(o.key), sinContacto);
      return fila;
    });
    conservarHijos(lista, filas);
    return filas.length > 0;
  };
  card._validar = () => [...lista.children].forEach((fila) => fila._validar());
  return card;
}

function filaManualActiva(inicial, refrescar) {
  let salida = inicial, controles, firma, validar;
  const nombre = h("span", {class: "nombre"});
  const sinVencimiento = h("span", {}, L("Sin vencimiento", "No expiry"));
  const restante = cuenta(0, L("Quedan ", ""), L("", " left"));
  const avisoVence = h("span", {}, L(" · por vencer", " · about to expire"));
  const cabecera = h("div", {class: "manual-cab"}, nombre, h("span", {class: "pill"}, "Manual"),
    h("span", {class: "mute"}, sinVencimiento, restante, avisoVence));
  const extender = orderButton(inicial.key, L("Extender 15\u00a0min", "Extend 15 min"), () => extenderManual(salida, refrescar));
  const fila = h("div", {class: "manual-activa", "data-key": inicial.key, "data-vence": ""}, cabecera);
  fila._actualizar = (o, rotulo, sinContacto) => {
    salida = o;
    const conPlazo = Number.isFinite(o.manual_remaining_s), porVencer = conPlazo && o.manual_remaining_s <= POR_VENCER_S;
    nombre.textContent = rotulo;
    restante.hidden = !conPlazo;
    sinVencimiento.hidden = conPlazo;
    avisoVence.hidden = !porVencer;
    fila.classList.toggle("por-vencer", porVencer);
    if (!conPlazo) delete restante.dataset.hasta;
    if (conPlazo) {
      restante.dataset.hasta = String(Date.now() + o.manual_remaining_s * 1000);
      restante.textContent = restante.dataset.antes + dur(o.manual_remaining_s) + restante.dataset.despues;
    }
    const power = luzVigente?.power;
    const nuevaFirma = JSON.stringify([!!o.riego, !!o.co2, !!o.climate, !!o.dimmable,
      power?.key === o.key, !!(power?.maintenance && o.dimmable)]);
    if (nuevaFirma !== firma) {
      validar = [];
      controles = manualControls(o, refrescar, validar);
      firma = nuevaFirma;
    }
    controles._actualizarManual?.(o);
    // CO₂ no se extiende, encendida ni apagada.
    const mostrarExtender = conPlazo && !o.riego && !o.co2;
    const estado = estadoManualSalida(o, sinContacto, performance.now(), false, true);
    const uso = barrasUso24h(o.duty_24h);
    conservarHijos(fila, [cabecera, estado, uso, controles, mostrarExtender ? extender : null].filter(Boolean));
  };
  fila._validar = () => validar.forEach((v) => v.refresh());
  return fila;
}
// Hoja–aire: un offset de la sala. De día el VPD lo usa; de noche es 0.
function tarjetaMedicion(sala, v) {
  const offset = num(sala.leaf_offset ?? 0, "0.5");
  v.check(offset, RULE.varias(
    RULE.requerido(L("Falta el offset de hoja", "The leaf offset is missing")),
    RULE.entre(-15, 15, "\u00a0°C"),
    RULE.avisar((n) => Math.abs(n) > 5, L("Más de 5\u00a0°C de diferencia es mucho para una hoja", "More than 5 °C of difference is a lot for a leaf"))));

  const valor = h("span", {}), pintar = () => { valor.textContent = offset.value.trim() === "" ? "" : L("Hoja ", "Leaf ") + fmt(Number(offset.value), 1) + "\u00a0°C"; };
  offset.addEventListener("input", pintar);
  pintar();
  const card = filaPlegable(L("Medición", "Measurement"), valor, {"data-medicion": "", "data-offset-hoja": ""},
    field(L("Offset de hoja °C", "Leaf offset °C"), offset,
      L("Temperatura de la hoja menos la del aire. Sin medir, dejar 0.", "Leaf temperature minus air temperature. Leave it at 0 if you did not measure it.")),
    h("p", {class: "mute", "data-efecto-hoja": ""}, L("De noche no se aplica.", "Does not apply at night.")));
  return {card, offset};
}
// «Poner objetivo» de CO₂ en Estado pide que el próximo ambiente que se arme venga en CO₂ (lo consume controladores()).
let pedirAmbienteCo2 = false;
async function controladores(gen = generation) {
  const [{controllers}, {phases: configuradas, today}, s, {virtuals}, {devices}, sala] =
    await Promise.all([api("controllers"), api("phases"), api("state"), api("virtuals"), api("devices"), api("room")]);
  if (gen !== generation) return;
  const phases = configuradas.map((p) => p.name === today?.name && p.name === s.phase ? {...p, day: today.day, night: today.night} : p);
  const pts = knownPoints(s.sensors, virtuals, controllers.flatMap((c) => c.source?.points || []));
  let v = validator();
  const titular = () => {
    const vivos = forms.filter((f) => !f.removed), nombres = nombresControladores(vivos.map((f) => ({variable: f.variable(), name: f.nombre()})));
    vivos.forEach((f, i) => { f.titulo.textContent = f.nombre() ? nombres[i] : L("Ambiente de ", "") + (IDIOMA === "en" ? nombres[i] : bajo(nombres[i])) + L("", " climate"); });
    forms.forEach((f) => { if (!f.removed) f.actualizar(); });
    avisarCompartidas();
  };
  const otros = (f) => forms.filter((x) => x !== f && !x.removed);
  const ctx = {fase: s.phase, configs: controllers, vivos: s.controllers, salidas: s.outputs || [], devices, dia: s.light.state === "on", salidasDe: salidasDeRoles(s, devices)};
  let forms = controllers.map((c) => controllerForm({...c, source: c.source || {op: "average", points: []}}, phases, pts, v, titular, otros, ctx));
  // Dos controles sobre la misma salida: los dos lo dicen, y gana «prendido» si alguno lo pide. Una regla o un atajo sobre la salida no avisa: es la prioridad.
  const avisarCompartidas = () => {
    const vivos = forms.filter((f) => !f.removed);
    for (const f of vivos) {
      const choques = vivos.filter((x) => x !== f && x.salidas().some((y) => f.salidas().some((z) => z.key === y.key)));
      const ajenas = (z) => choques.filter((x) => x.salidas().some((y) => y.key === z.key)).map((x) => x.titulo.textContent);
      const compartidas = f.salidas().filter((z, i, todas) => ajenas(z).length && todas.findIndex((y) => y.key === z.key) === i);
      f.avisoCompartida(compartidas.map((z) => z.nombre + L(" prende si lo pide éste o ", " turns on if this one asks or ") + ajenas(z).join(L(" o ", " or "))).join(". "));
    }
  };
  const add = (hum = humedadDeFase(phases, ctx.fase)) => {
    let n = forms.length + 1; const usados = new Set(forms.filter((x) => !x.removed).map((x) => x.clave()));
    while (usados.has("control" + n)) n++;
    const f = controllerForm({id: "control" + n, nuevo: true, name: "", variable: hum, source: {op: "average", points: []},
      targets: [], band: BANDA_DE_FABRICA[hum], outputs: [hum === "co2" ? {role: "co2_valvula", direction: "raises"} : {role: "deshumidificador", direction: hum === "vpd" ? "raises" : "lowers"}], enabled: true, pulse_s: 5, wait_s: 120}, phases, pts, v, titular, otros, ctx);
    f.el._cancelarBorrador = () => { f.removed = true; f.el.remove(); v.refresh(); titular(); };
    forms.push(f); return f.el;
  };
  const manuales = h("div", {class: "manuales-slot"});
  const estadoAnterior = h("p", {class: "notice warning", role: "status", "data-control-stale": "", hidden: true});
  let ultimaLectura = s;
  const card = cardManuales(refrescarEstado);
  const pintarManuales = (st) => {
    if (card._pintar(salidasConRoles(st, devices))) {
      if (card.parentElement !== manuales) manuales.append(card);
      card._validar();
    } else card.remove();
  };
  let solicitudEstado = 0, aplicadaEstado = 0, conteoHoy = Date.now();
  // Los conteos de «En banda hoy» suben de a un minuto: se piden una vez por minuto y no en cada sondeo.
  const refrescarBandaHoy = async () => {
    if (Date.now() - conteoHoy < 60000) return;
    conteoHoy = Date.now();
    const {controllers} = await api("controllers");
    if (gen !== generation) return;
    for (const f of forms) if (!f.removed) f.pintarBandaHoy?.((controllers || []).find((c) => c.id === f.clave())?.today);
  };
  // /state trae el estado operativo, la fase y la franja. Se aplican sobre las tarjetas ya armadas:
  // volver a dibujarlas pisaría un campo editado, el foco y un editor abierto. Se aplica si es más
  // nueva que la última aplicada: una lectura lenta no se tira porque ya salió la siguiente.
  async function refrescarEstado() {
    if (gen !== generation) return;
    const solicitud = ++solicitudEstado;
    let st;
    try { st = await api("state"); }
    catch (e) {
      if (gen === generation && solicitud > aplicadaEstado) {
        aplicadaEstado = solicitud;
        const hora = horaDelMaster(ultimaLectura.time);
        estadoAnterior.textContent = L("No se pudo actualizar. Última lectura", "Could not update. Last reading") + (hora ? " · " + hora : "") + ".";
        estadoAnterior.hidden = false;
      }
      throw e;
    }
    if (gen !== generation || solicitud <= aplicadaEstado) return;
    aplicadaEstado = solicitud;
    ultimaLectura = st;
    estadoAnterior.hidden = true;
    pintarManuales(st);
    ctx.fase = st.phase;
    ctx.vivos = st.controllers;
    ctx.dia = st.light.state === "on";
    ctx.salidasDe = salidasDeRoles(st, devices);
    ctx.salidas = st.outputs || [];
    for (const f of forms) if (!f.removed) f.actualizar();
    refrescarBandaHoy().catch(() => {});
  }
  pintarManuales(s);
  clearInterval(timer);
  timer = setInterval(() => { if (gen === generation) refrescarEstado().catch(() => {}); }, 5000);
  const recolectar = () => forms.filter((f) => !f.removed).map((f) => f.collect());
  // Los avisos de temperatura alta y baja viven en Ajustes › Avisos (ajustes.js).
  let medicion = tarjetaMedicion(sala, v);
  const vig = vigilar(null, {controladores: recolectar, offsetHoja: () => medicion.offset.value});
  vig.observar(() => forms.forEach((f) => f.pintarBorrador?.()));
  const pintarBase = pintarPendiente;
  const sincronizarInterruptores = () => sincronizarInterruptoresDeLista(forms);
  pintarPendiente = () => { forms.forEach((f) => { if (!f.removed) f.actualizar(); }); sincronizarInterruptores(); avisarCompartidas(); pintarBase(); };
  const guardar = async () => {
    const guardarControladores = vig.sucio("controladores"), guardarOffset = vig.sucio("offsetHoja");
    const lista = recolectar(), offset = medicion.offset.value;
    if (guardarControladores) {
      await api("controllers", {controllers: fusionarPorId(vig.base("controladores"), lista, (await api("controllers")).controllers)});
      if (gen !== generation) return;
      vig.guardado("controladores", JSON.stringify(lista));
    }
    if (guardarOffset) {
      // `sala` es de cuando se abrió la pantalla: reenviarla volvería atrás lo cambiado después (el corte de las lámparas, un programa). Lo que no viaja el master lo conserva.
      const {id, light_mode, on_lux, off_lux} = await api("room");
      await api("room", {id, light_mode, on_lux, off_lux, leaf_offset: Number(offset)});
      if (gen !== generation) return;
      sala.leaf_offset = Number(offset);
      vig.guardado("offsetHoja", JSON.stringify(offset));
    }
    // El GET no reemplaza un borrador escrito durante el POST o durante ese mismo GET.
    if (!vig.hay()) {
      if (guardarOffset) { toast(T.guardado); go(); return; }
      const nuevos = (await api("controllers")).controllers;
      if (gen !== generation || vig.hay()) return;
      v = validator();
      v.guard(barra.querySelector("button"));
      medicion = tarjetaMedicion(sala, v);
      forms = nuevos.map((c) => controllerForm(c, phases, pts, v, titular, otros, ctx));
      alta._limpiar();
      draw(); vig.guardado("controladores"); vig.guardado("offsetHoja");
    }
    toast(T.guardado);
  };
  const barra = barraGuardar(vig, guardar, () => v.refresh(), v);
  const alta = altaEditor(L("Agregar ambiente", "Add climate"), add, () => draw());
  const quien = filaQuien(), gas = tarjetaGas();
  const draw = () => {
    const tarjetas = forms.filter((f) => !f.removed && !alta.contains(f.el)).map((f) => f.el);
    // Medición va debajo de los ambientes: el primer «?» de un campo sigue siendo el del editor.
    renderApp(gen, estadoAnterior, manuales, tarjetas.length ? h("div", {class: "ambientes"}, ...tarjetas) : null,
      forms.some((f) => !f.removed) ? null : empty(L("No hay ambientes. Agregar uno para mantener temperatura, humedad, VPD o CO₂.", "No climates. Add one to hold temperature, humidity, VPD or CO₂.")),
      alta, h("div", {class: "lista"}, medicion.card, gas, quien), barra);
    for (const f of forms) f.el.addEventListener("toggle", sincronizarInterruptores, true);
    alta.addEventListener("toggle", sincronizarInterruptores);
    titular(); card._validar(); v.refresh(); pintarPendiente();
  };
  if (pedirAmbienteCo2) { pedirAmbienteCo2 = false; add("co2"); }
  draw();
}

// El objetivo que trae la fase para esa variable (lo que rige si el control no pone uno propio), o undefined.
// Como el master (Controller::target_for_): la franja fija una sola humedad y la derivada no se hereda.
function objetivoDeFase(phases, fase, variable, cuando) {
  const p = phases.find((x) => x.name === fase), sp = p && p[cuando];
  return !sp ? undefined : variable === "temp" ? sp.temp : variable === "rh" ? sp.rh : variable === "vpd" ? sp.vpd : undefined;
}
// Banda total de un ambiente nuevo (la mitad para cada lado del objetivo): ±5 % HR, ±0,1 kPa, ±1 °C, ±50 ppm.
const BANDA_DE_FABRICA = {rh: 10, vpd: 0.2, temp: 2, co2: 100};
// Piso de la banda por variable (igual que band_floor en cp_core): más angosta, el equipo prende y apaga con el ruido del sensor.
const PISO_BANDA = {
  temp: {piso: 2, nombre: L("temperatura", "temperature"), texto: L("2 °C", "2 °C")},
  rh: {piso: 5, nombre: L("humedad", "humidity"), texto: L("5 %", "5 %")},
  vpd: {piso: 0.2, nombre: "VPD", texto: L("0,2 kPa", "0.2 kPa")},
  co2: {piso: 100, nombre: "CO₂", texto: L("100 ppm", "100 ppm")},
};
// La humedad que fija la fase activa: con esa arranca un ambiente nuevo, así hereda sus objetivos de día y de noche.
function humedadDeFase(phases, fase) {
  const p = phases.find((x) => x.name === fase), sp = p && (p.day || p.night);
  return sp && Number.isFinite(sp.vpd) ? "vpd" : "rh";
}
function pintarSalidaControl(r, rol, deps) {
  const {efectos, efectoDe, sujeto} = deps;
  // El aire no es función de un ambiente: lo maneja la página Aire.
  const ef = efectos(), roles = (ef ? Object.keys(ef) : ROLES).filter((r) => r && r !== "otro" && r !== "aire");
  const dir = r.dir.value || "lowers";
  r.role.replaceChildren(...(rol ? [] : [h("option", {value: "", selected: true}, L("Elegir…", "Choose…"))]), ...[...roles, ...(roles.includes(rol) || !rol ? [] : [rol])].map((x) => h("option", {value: x, selected: x === rol}, nombreClave(x))));
  r.dir.replaceChildren(...Object.entries({lowers: L("Baja ", "Lowers ") + sujeto(), raises: L("Sube ", "Raises ") + sujeto()}).map(([k, l]) => h("option", {value: k, selected: k === dir}, l)));
  const efecto = efectoDe(rol);
  r.campoDir.hidden = efecto !== "elegir" || !rol;
  r.fijo.textContent = efecto === "lowers" || efecto === "raises" ? inicial((efecto === "lowers" ? L("baja ", "lowers ") : L("sube ", "raises ")) + sujeto()) : "";
  r.fijo.hidden = !r.fijo.textContent;
}
// La banda en una regla centrada en el objetivo: el tramo verde es la banda, la marca es la lectura.
// La escala se estira para que una lectura lejana entre; pasadas diez medias bandas, la marca queda en el borde.
function pintarReglaBanda(regla, d) {
  regla.hidden = !d;
  if (!d) { regla.replaceChildren(); return; }
  const {obj, b, leido, u, variable} = d, lejos = leido === null ? 0 : Math.abs(leido - obj);
  const alcance = Math.max(4 * b, Math.min(10 * b, lejos * 1.15)), ancho = 100 * b / alcance;
  const marca = leido === null ? null : Math.max(1, Math.min(99, 50 + 50 * (leido - obj) / alcance));
  const n = (x) => fmt(x, VARS[variable] ? VARS[variable].dec : 1);
  regla.replaceChildren(...[h("span", {class: "sr-only"}, L("Banda de ", "Band from ") + u(obj - b) + L(" a ", " to ") + u(obj + b)),
    h("div", {class: "regla-pista", "aria-hidden": "true"}, h("i", {style: `left:${(50 - ancho / 2).toFixed(1)}%;width:${ancho.toFixed(1)}%`}), marca === null ? null : h("u", {style: `left:${marca.toFixed(1)}%`})),
    h("div", {class: "regla-limites", "aria-hidden": "true", style: `--ancho:${ancho.toFixed(1)}%`}, h("span", {}, n(obj - b)), h("span", {}, n(obj + b)))]);
}
function actualizarVistaControl(s) {
  const {points, variable, objetivoVigente, outputs, ctx, f, c, enabled, marca, resumen, origenObjetivo, band, esFemenino, fraseBanda, objetivoMalo, pendienteObjetivo, ahora, objetivoTxt, regla, objetivoPropio, bandaTxt, explicacion, toca, esperaArranque, targets, objetivoDeFase, phases, anclaObjetivo, franjaAhora, celdaAhora, campoObjetivo, objetivoAhora, origen, nombreFase, fraseEditor, etiquetaDif, lblDif, ejemploDiferencia, ejemploDif} = s;
    const puntos = points.value(), vn = VARS[variable.value] ? inicial(VARS[variable.value].nombre) : nombreClave(variable.value);
    const fuente = !puntos.length ? L("Sin fuente elegida", "No source chosen") : puntos.map((p) => nombrePunto(p, puntos)).join(" + ");
    const obj = objetivoVigente();
    const vivo = (ctx.vivos || []).find((x) => x.id === f.clave());
    const estado = !enabled.checked ? {texto: L("Apagado", "Off")} : c.nuevo ? {texto: L("Nuevo, sin guardar", "New, unsaved")}
      : vivo ? estadoControl(vivo, variable.value, obj, Number(band.value), ctx.dia) : {};
    f.chip.textContent = estado.texto || "";
    f.chip.hidden = !estado.texto;
    // El color de una medición lo da el primer ambiente que la maneja, como en Estado. Otro sobre los mismos sensores (una etapa 2,
    // con su objetivo corrido) dice a cuánto está, sin color.
    const primero = (ctx.configs || []).find((x) => x.enabled !== false && x.variable === c.variable && String(x.source?.points) === String(c.source?.points));
    const color = !primero || primero.id === c.id ? estado.clase : "neutral";
    for (const x of ["ok", "warn", "bad"]) f.chip.classList.toggle(x, color === x);
    // una salida en manual corta la cadena igual que la falta de lectura (el manual dura hasta que se suelta).
    // Cuáles regula de verdad lo dice el master (`takes`, en motivosAmbiente): con otra del rol andando, el manual no corta.
    const manuales = enabled.checked && !c.nuevo ? motivosAmbiente(c, vivo, ctx.salidas || [], ctx.devices || []).filter((m) => m.clave === "manual") : [];
    pintarProblema(marca, vivo && enabled.checked && !c.nuevo && (vivo.no_data || vivo.why === "no_data") ? L("Sin lectura del sensor: no regula", "No sensor reading: not regulating")
      : manuales.length ? manuales.map((x) => x.nombre).join(", ") + L(" en manual: no regula", " in manual: not regulating") : null);
    // Tres renglones que no se repiten: qué y contra qué objetivo, de dónde mide, y quién actúa cuándo.
    resumen.textContent = vn + ": " + (obj === undefined ? L("objetivo de la fase", "phase target") : L("objetivo ", "target ") + conUnidad(obj, variable.value) + " (" + origenObjetivo() + ")")
      + " · " + L("mide ", "reads ") + (puntos.length ? inicial(fuente) : L("sin fuente elegida", "no source chosen"));
    const b = Number(band.value) / 2, u = (x) => conUnidad(x, variable.value);
    // «El deshumidificador prende arriba de 62,5 % y para al bajar a 57,5 %»: el sujeto es el equipo y el umbral dice de qué lado.
    // Sólo nombra roles con salida asignada (f.salidas): un rol sin salida se avisa para asignarlo en Equipos, no se dice que prende.
    const sals = f.salidas(), conSalida = new Set(sals.map((x) => x.rol));
    const minus = (t) => /^.[a-záéíóúñ]/.test(t) ? t[0].toLowerCase() + t.slice(1) : t; // «CO₂» queda como está
    const nombrarRol = (r) => (esFemenino(r) ? L("la ", "the ") : L("el ", "the ")) + minus(nombreClave(r));
    const quienes = (dir) => {
      const roles = [...new Set(outputs.filter((o) => o.direccion() === dir).map((o) => o.role.value))].filter((r) => conSalida.has(r));
      return roles.length ? {plural: roles.length > 1, texto: inicial(roles.map(nombrarRol).join(L(" y ", " and ")))} : null;
    };
    const frase = (dir) => {
      const q = quienes(dir);
      if (!q) return null;
      const prende = q.plural ? L(" prenden", " turn on") : L(" prende", " turns on"), para = q.plural ? L(" y paran", " and stop") : L(" y para", " and stops");
      if (variable.value === "co2") return q.texto + (q.plural ? L(" inyectan", " inject") : L(" inyecta", " injects")) + L(" un pulso si baja de ", " a pulse when it drops below ") + u(obj - b)
        + L(" y repite tras cada espera mientras siga abajo.", " and repeats after each wait while it stays below.");
      if (s.cicloFijo()) return q.texto + (q.plural ? L(" funcionan", " run") : L(" funciona", " runs")) + L(" una parte de cada ", " for a share of every ") + s.cicloFijo() + "\u00a0min"
        + (vivo && Number.isFinite(vivo.duty) ? L(" (ahora, ", " (now, ") + vivo.duty + "\u00a0%)" : "") + L("; a más de ", "; more than ") + fmt(2 * b, 2) + "\u00a0" + s.unidadDif()
        + (q.plural ? L(" del objetivo, funcionan sin cortes o no funcionan.", " away from the target, they run nonstop or not at all.") : L(" del objetivo, funciona sin cortes o no funciona.", " away from the target, it runs nonstop or not at all."));
      return dir === "lowers" ? q.texto + prende + L(" arriba de ", " above ") + u(obj + b) + para + L(" al bajar a ", " when it drops to ") + u(obj - b) + "."
        : q.texto + prende + L(" debajo de ", " below ") + u(obj - b) + para + L(" al llegar a ", " when it reaches ") + u(obj + b) + ".";
    };
    const sentidos = [...new Set(outputs.map((o) => o.direccion()))];
    // Oraciones de la banda: texto, o lista de nodos cuando lleva el link a Equipos.
    // El aviso de asignación no espera a poder calcular la banda: sin objetivo también sale.
    const faltan = [...new Set(outputs.map((o) => o.role.value))].filter((r) => r && !conSalida.has(r));
    const oraciones = [];
    let yaAviso = false;
    const ponerAviso = () => {
      if (!faltan.length || yaAviso) return;
      yaAviso = true;
      oraciones.push([(faltan.length > 1 ? L("Faltan asignar ", "Still to assign ") : L("Falta asignar ", "Still to assign ")) + faltan.map(nombrarRol).join(L(" y ", " and ")) + "."]);
    };
    if (objetivoMalo()) oraciones.push(pendienteObjetivo());
    else if (obj !== undefined && Number.isFinite(b) && b > 0) {
      const entre =u(obj - b) + L(" y ", " and ") + u(obj + b) + ".";
      if (!outputs.length) oraciones.push(L("Sólo vigila, sin prender nada: en objetivo entre ", "Only watches, turns nothing on: on target between ") + entre);
      else if (!sentidos.some((d) => !["lowers", "raises"].includes(d))) {
        const dichas = ["lowers", "raises"].map(frase).filter(Boolean);
        oraciones.push(...dichas);
        if (faltan.length) {
          ponerAviso();
          if (!dichas.length) oraciones.push(L("Mientras tanto sólo vigila: en objetivo entre ", "Meanwhile it only watches: on target between ") + entre);
        }
      }
    }
    ponerAviso();
    const nodos = [];
    oraciones.forEach((o, i) => { if (i) nodos.push(" "); nodos.push(...(Array.isArray(o) ? o : [o])); });
    if (faltan.length) nodos.push(" ", h("a", {class: "btn ghost chico", href: "#dispositivos"}, L("Asignar en Equipos", "Assign in Devices")));
    if (manuales.length) nodos.push(" ", h("span", {"data-salida-manual": ""}, manuales.map((x) => x.nombre).join(", ") +
      (manuales.length > 1 ? L(" en manual: este ambiente no las maneja.", " in manual: this climate does not drive them.") : L(" en manual: este ambiente no la maneja.", " in manual: this climate does not drive it."))),
      " ", h("a", {class: "btn ghost chico", href: hashSalida(manuales[0].key)}, L("Ver la salida", "See the output")));
    fraseBanda.replaceChildren(...nodos);
    const leido = lecturaDe(vivo) ?? null;
    const magnitud = VARS[variable.value];
    ahora.hidden = leido === null;
    if (leido === null) ahora.replaceChildren();
    else {
      // Qué mide, si el nombre del ambiente no lo dice ya.
      const plano = (t) => t.toLowerCase().replace("₂", "2"), medicion = magnitud ? inicial(magnitud.nombre) : "";
      ahora.replaceChildren(...[medicion && !plano(f.titulo.textContent).includes(plano(medicion)) ? h("small", {class: "control-mide"}, medicion + "\u00a0") : null,
        h("b", {}, fmt(leido, magnitud ? magnitud.dec : 1)), h("small", {}, magnitud ? "\u00a0" + magnitud.unidad : ""),
        variable.value === "co2" && co2SinCalibrar(ctx.devices, puntos) ? h("small", {class: "control-nota"}, L("sin calibrar", "not calibrated")) : null].filter(Boolean));
    }
    // Sin «de la fase»: es lo de siempre. Sólo un objetivo propio dice «fijo».
    // El CO₂ de noche sigue mostrando su objetivo de día (la pausa la dice el estado).
    objetivoTxt.replaceChildren(...(obj === undefined ? [L("Objetivo de la fase", "Phase target")]
      : [L("Objetivo ", "Target "), h("b", {}, u(obj)), (franjaAhora() === "night" ? L(" de noche", " at night") : L(" de día", " by day")) + (objetivoPropio() !== undefined ? L(", fijo", ", fixed") : "")]));
    const conBanda = obj !== undefined && !objetivoMalo() && Number.isFinite(b) && b > 0;
    bandaTxt.replaceChildren(L("Mide ", "Reads "), h("b", {}, puntos.length ? inicial(fuente) : L("sin fuente elegida", "no source chosen")));
    pintarReglaBanda(regla, conBanda ? {obj, b, leido, u, variable: variable.value} : null);
    // Cómo actúa se lee en el editor; en la tarjeta sale sólo si algo falta o está mal.
    explicacion.hidden = !(faltan.length || manuales.length || objetivoMalo());
    const nombresSal = [...new Set(sals.map((x) => x.nombre))];
    toca.replaceChildren(...(nombresSal.length ? [L("Maneja ", "Drives "), ...nombresSal.flatMap((n, i) => [i ? (i === nombresSal.length - 1 ? L(" y ", " and ") : ", ") : null, h("b", {}, n)].filter(Boolean))]
      : outputs.length ? [] : [L("Sólo vigila", "Only watches")]));
    toca.hidden = !toca.childNodes.length;
    for (const t of targets) for (const cuando of ["day", "night"]) {
      const h0 = objetivoDeFase(phases, t.phase, variable.value, cuando);
      t[cuando].placeholder = h0 === undefined ? "" : fmt(h0, VARS[variable.value] ? VARS[variable.value].dec : 1);
    }
    const ancla = anclaObjetivo();
    const celda0 = ancla ? ancla.input : celdaAhora();
    const faseRotulo = ancla ? ancla.phase : ctx.fase, franjaRotulo = ancla ? ancla.franja : franjaAhora();
    const deFase = objetivoDeFase(phases, faseRotulo, variable.value, franjaRotulo);
    campoObjetivo.hidden = !celda0;
    if (celda0 && !ancla) objetivoAhora.value = celda0.value;
    objetivoAhora.placeholder = celda0 ? celda0.placeholder : "";
    origen.textContent = !celda0 ? "" : (objetivoAhora.value !== "" ? L("Propio de este ambiente", "Own to this climate") : deFase === undefined
      ? L("La fase no trae objetivo: escribir uno", "The phase has no target: enter one") : L("De la fase", "From the phase")) + " · " + nombreFase(faseRotulo) + ", " + (franjaRotulo === "day" ? L("día", "day") : L("noche", "night"));
    const copia = nodos.map((n) => typeof n === "string" ? n : n.cloneNode(true));
    fraseEditor.replaceChildren(...(copia.length ? copia : [outputs.length ? L("Con el objetivo y la banda total, aquí dice cuándo prende y cuándo para.", "With the target and the total band, this says when it turns on and when it stops.") : ""]));
    lblDif.firstChild.nodeValue = etiquetaDif();
    const ej = ejemploDiferencia();
    ejemploDif.textContent = ej;
    ejemploDif.hidden = !ej;
    const esperas = sals.map((x) => textoArranque(x.starts_in_s) ? x.nombre + " · " + textoArranque(x.starts_in_s) : "").filter(Boolean);
    esperaArranque.hidden = !esperas.length;
    esperaArranque.textContent = esperas.join(" · ");
}

