function controllerForm(c, phases, pts, v, cambio = () => {}, otros = () => [], ctx = {}) {
  const f = {removed: false, titulo: h("h2", {}, L("Ambiente", "Climate"))};
  // El identificador lo usan las reglas, las causas y el historial: sólo se elige al crear el control; después queda fijo.
  const id = text(c.id), nombre = text(c.name, L("Ej.: Humedad del clima", "E.g.: Climate sensor humidity")), variable = select(VARIABLES, c.variable), op = select(FUENTES, c.source.op);
  const points = pointPicker(pts, c.source.points);
  const sourceCheck = h("input", {type: "hidden", value: "source"});
  const band = num(c.band), enabled = h("input", {type: "checkbox", checked: c.enabled, "aria-label": L("Habilitar ambiente", "Enable climate")});
  f.bloquearInterruptor = (bloqueado) => { enabled.disabled = bloqueado; };
  // Una fuente guardada de otra magnitud se marca y sigue en el guardado: no traba el resto del ambiente.
  v.check(sourceCheck, () => enabled.checked && !points.value().length ? L("Elegí una fuente de medición", "Pick a measurement source") : null, {text: true});
  points.el.addEventListener("change", () => v.refresh());
  enabled.addEventListener("change", () => v.refresh());
  const targets = phases.map((p) => {
    const t = c.targets.find((x) => x.phase === p.name) || {};
    return {phase: p.name, day: num(t.day), night: num(t.night)};
  });
  // Cada salida es un rol con su Quitar. Sin ninguna, el ambiente sólo vigila: banda, % en banda y «fuera de banda».
  // Hacia dónde empuja la variable lo sabe el master
  // (LIM.efectos): el sentido sólo se elige donde depende de algo que no sabe, el modo del aire o el aire de afuera del
  // extractor. Sin límites cargados se ofrecen todos los roles con el sentido a mano.
  const outputs = [], salidasBox = h("div", {});
  const sinSalidas = h("p", {class: "mute sin-salidas", hidden: true}, L("Sin salidas: sólo vigila. Marca cuando sale de la banda y cuenta el % en banda, sin prender nada.", "No outputs: it only watches. It marks when it leaves the band and counts the % in band, without turning anything on."));
  const efectos = () => LIM && LIM.efectos ? LIM.efectos[variable.value] || {} : null;
  // "lowers", "raises", "elegir" o undefined (no regula esta variable). Un rol que la web no conoce se elige a mano.
  const efectoDe = (rol) => { const ef = efectos(); return rol === "otro" ? undefined : !ef || !ROLES.includes(rol) ? "elegir" : ef[rol]; };
  const sujeto = () => SUJETO[variable.value] || L("la variable", "the variable");
  const refrescarSalidas = () => { sinSalidas.hidden = outputs.length > 0; };
  const pintarSalida = (r, rol = r.role.value) => pintarSalidaControl(r, rol, {efectos, efectoDe, sujeto});
  const nuevaSalida = (o) => {
    const r = {role: select({[o.role]: nombreClave(o.role)}, o.role), dir: select({[o.direction]: ""}, o.direction), fijo: h("p", {class: "mute salida-sentido"})};
    // `keys` limita el rol a algunas de sus salidas: acá no se edita, pero sin reenviarlo el ambiente pasaría a manejarlas todas.
    r.collect = () => ({role: r.role.value, direction: r.direccion(), ...(o.keys && r.role.value === o.role ? {keys: o.keys} : {})});
    r.campoDir = field(L("Sentido", "Direction"), r.dir);
    r.direccion = () => { const e = efectoDe(r.role.value); return e === "lowers" || e === "raises" ? e : r.dir.value; };
    r.quitar = quitarBoton(L("Quitar salida", "Remove output"), () => { outputs.splice(outputs.indexOf(r), 1); r.el.remove(); refrescarSalidas(); f.actualizar(); v.refresh(); cambio(); }, {compacto: true});
    r.el = h("div", {class: "sub"},
      h("div", {class: "bloque-cabecera"}, field(L("Función", "Function"), r.role), r.quitar),
      h("div", {}, r.campoDir, r.fijo));
    v.check(r.role, (s) => !s ? L("Elegí una función", "Pick a function") : efectoDe(s) === undefined ? inicial(nombreClave(s)) + L(" no regula ", " does not regulate ") + sujeto() : null, {text: true});
    r.role.addEventListener("change", () => { pintarSalida(r); f.actualizar(); cambio(); });
    r.dir.addEventListener("change", () => { f.actualizar(); cambio(); });
    pintarSalida(r);
    outputs.push(r);
    salidasBox.append(r.el);
    refrescarSalidas();
    return r;
  };
  // Al cambiar lo que mira, una salida que no regula la variable nueva pasa al primer rol que sí.
  const repintarSalidas = () => outputs.forEach((r) => pintarSalida(r, efectoDe(r.role.value) === undefined ? Object.keys(efectos() || {})[0] || r.role.value : r.role.value));
  // El aire lo maneja la página Aire: una salida Aire guardada en un ambiente viejo se descarta al editarlo.
  (c.outputs || []).filter((o) => o.role !== "aire").forEach(nuevaSalida);
  // Una celda de la tabla de objetivos: el Día o la Noche de una fase. El encabezado está una sola vez arriba; el input lleva su nombre completo para lectores de pantalla.
  const celda = (input, cuando, fase) => { input.setAttribute("aria-label", cuando + " · " + nombreFase(fase)); return h("div", {}, input, nota(input)); };
  const pulse = num(c.pulse_s), pulseMax = num(c.pulse_max_s > 0 ? c.pulse_max_s : ""), wait = num(c.wait_s);
  // CO₂ de noche: destildado (de fábrica) no inyecta con las luces apagadas.
  let co2Avanzado = null;
  const faltasCo2 = []; // {falta, t}: marcador «Falta» por fase, visible sólo con CO₂ y sin objetivo de día.
  const co2Noche = h("input", {type: "checkbox", checked: !!c.co2_night});
  co2Noche.addEventListener("change", () => { f.actualizar(); cambio(); });
  // Promedio de la medición: de fábrica apagado (sala chica). Tildado, el control mira el promedio de los últimos N minutos.
  const promedioOn = h("input", {type: "checkbox", checked: c.avg_s > 0});
  const promedioMin = num(c.avg_s > 0 ? c.avg_s / 60 : "", "1");
  const campoPromedio = field(L("Minutos del promedio (de 2 a 30)", "Averaging minutes (2 to 30)"), promedioMin);
  campoPromedio.hidden = !promedioOn.checked;
  // Ciclo fijo: de fábrica apagado (prende y para por la banda). El CO₂ no lo lleva: va por pulsos.
  const cicloOn = h("input", {type: "checkbox", checked: c.cycle_s > 0}), cicloMin = num(c.cycle_s > 0 ? c.cycle_s / 60 : 15, "1");
  const campoCiclo = field(L("Minutos del ciclo (de 10 a 60)", "Cycle minutes (10 to 60)"), cicloMin);
  campoCiclo.hidden = !cicloOn.checked;
  const cicloFijo = () => variable.value !== "co2" && cicloOn.checked ? Number(cicloMin.value) : 0;
  let cicloAvanzado = null;
  // Los límites de un objetivo dependen de lo que mira el controlador.
  const objetivoOk = (n, i) => variable.value === "temp" ? RULE.entre(0, 50, "\u00a0°C")(n, i) : variable.value === "rh" ? RULE.entre(1, 100, "\u00a0%")(n, i)
    : variable.value === "vpd" ? (n !== null && !(n > 0 && n <= 5) ? L("El VPD tiene que ser mayor que 0 y hasta 5\u00a0kPa", "The VPD must be greater than 0 and up to 5 kPa") : null) : RULE.entre(0, 5000, "\u00a0ppm")(n, i);
  if (!c.nuevo) id.readOnly = true;
  v.check(id, (s) => !s ? L("Falta el identificador", "The identifier is missing") : otros(f).some((x) => x.clave() === s) ? L("Ya hay un ambiente con ese identificador", "There is already a climate with that identifier") : null, {text: true});
  v.check(nombre, (s) => [...s].length > 40 ? L("El nombre puede tener hasta 40 caracteres", "The name can have up to 40 characters")
    : s && otros(f).some((x) => x.nombre().toLowerCase() === s.toLowerCase()) ? {warn: L("Ya hay otro ambiente con ese nombre", "There is already another climate with that name")} : null, {text: true});
  v.check(band, RULE.varias(RULE.requerido(L("Falta la banda", "The band is missing")), (n) => {
    const p = PISO_BANDA[variable.value];
    return n !== null && p && !(n >= p.piso) ? L(`La banda mínima para ${p.nombre} es ${p.texto}: por debajo el equipo prende y apaga con el ruido del sensor`, `The minimum band for ${p.nombre} is ${p.texto}: below it the equipment switches on and off with the sensor noise`) : null;
  }));
  for (const t of targets) { v.check(t.day, objetivoOk); v.check(t.night, objetivoOk); }
  // Topes de la válvula que viven en el equipo (Potencia): «CO2 tope por hora» y «CO2 pulso máximo». Se ajustan acá
  // mismo y se aplican al nodo con su botón; el pulso del ambiente no puede pasar del pulso máximo del equipo.
  const ajusteDe = (d, nombre) => (d.settings || []).find((s) => s.entity === "number/" + nombre);
  const valvulas = (ctx.devices || []).filter((d) => ajusteDe(d, "CO2 tope por hora")).map((d) => {
    const campos = [["CO2 tope por hora", L("Tope por hora del equipo s", "Device hourly cap s")], ["CO2 pulso máximo", L("Pulso máximo del equipo s", "Device maximum pulse s")]]
      .map(([nombre, rotulo]) => ({s: ajusteDe(d, nombre), rotulo})).filter((c) => c.s)
      .map((c) => ({...c, input: num(c.s.value, 1), base: c.s.value}));
    for (const c of campos) {
      v.check(c.input, RULE.varias(RULE.requerido(), entreLim(c.s.min, c.s.max, "\u00a0s")));
      c.input.addEventListener("input", () => v.refresh());
    }
    return {d, campos, pulso: campos.find((c) => c.s.name === "CO2 pulso máximo")};
  });
  // El pulso más corto que corta algún equipo de válvula (null si ninguno lo publica: firmware viejo, 30 s fijos).
  const pulsoEquipo = () => {
    const xs = valvulas.filter((x) => x.pulso).map((x) => fval(x.pulso.input)).filter((n) => n !== null);
    return xs.length ? Math.min(...xs) : null;
  };
  const cortaEquipo = (n) => { const p = pulsoEquipo(); return variable.value === "co2" && n !== null && p !== null && n > p
    ? L("El equipo corta cada apertura a los ", "The device cuts each opening at ") + p + L("\u00a0s: subí «Pulso máximo del equipo»", "\u00a0s: raise «Device maximum pulse»") : null; };
  v.check(pulse, RULE.varias(RULE.requerido(L("Falta el pulso", "The pulse is missing")), RULE.mayorQue(0, L("El pulso tiene que ser mayor que 0", "The pulse must be greater than 0")),
    (n) => variable.value !== "co2" || n === null ? null : !LIM ? SIN_LIMITES : n > LIM.pulso_co2_max_s ? L("El pulso del CO2 no puede pasar de ", "The CO2 pulse cannot go over ") + LIM.pulso_co2_max_s + "\u00a0s" : null, cortaEquipo));
  v.check(pulseMax, (n) => variable.value !== "co2" || n === null || n === 0 ? null : !LIM ? SIN_LIMITES : n > LIM.pulso_co2_max_s ? L("El pulso máximo no puede pasar de ", "The maximum pulse cannot go over ") + LIM.pulso_co2_max_s + "\u00a0s"
    : fval(pulse) !== null && n < fval(pulse) ? L("El pulso máximo no puede ser menor que el mínimo", "The maximum pulse cannot be less than the minimum") : n < 0 ? L("No puede ser negativo", "It cannot be negative") : cortaEquipo(n));
  v.check(wait, RULE.varias(RULE.requerido(L("Falta la espera", "The wait is missing")), RULE.noNegativo(L("La espera no puede ser negativa", "The wait cannot be negative"))));
  // Entero de 2 a 30 minutos (120 a 1800 s en el master); destildado no se valida.
  v.check(promedioMin, (n) => !promedioOn.checked ? null : RULE.varias(RULE.requerido(L("Falta cuántos minutos promediar", "The averaging minutes are missing")),
    (x) => x !== null && !Number.isInteger(x) ? L("Tiene que ser un número entero de minutos", "It must be a whole number of minutes") : null,
    RULE.entre(2, 30, " min"))(n));
  promedioOn.addEventListener("change", () => { campoPromedio.hidden = !promedioOn.checked; v.refresh(); cambio(); });
  // Los mismos límites del master: de 600 a 3600 s, y todas las salidas para el mismo lado.
  v.check(cicloMin, (n) => variable.value === "co2" || !cicloOn.checked ? null : RULE.varias(RULE.requerido(L("Falta cuánto dura el ciclo", "The cycle length is missing")),
    (x) => x !== null && !Number.isInteger(x) ? L("Tiene que ser un número entero de minutos", "It must be a whole number of minutes") : null,
    RULE.entre(10, 60, " min"),
    () => new Set(outputs.map((o) => o.direccion())).size > 1 ? L("El ciclo fijo no admite salidas que suben y salidas que bajan a la vez", "The fixed cycle does not allow outputs that raise and outputs that lower at the same time") : null)(n));
  cicloOn.addEventListener("change", () => { campoCiclo.hidden = !cicloOn.checked; f.actualizar(); v.refresh(); cambio(); });
  cicloMin.addEventListener("input", () => f.actualizar());
  f.clave = () => id.value.trim();
  f.nombre = () => nombre.value.trim();
  f.collect = () => ({id: f.clave(), name: f.nombre(), variable: val(variable), source: {op: val(op), points: points.value()},
    targets: targets.filter((t) => t.day.value !== "" || t.night.value !== "").map((t) => ({phase: t.phase, day: fval(t.day), night: fval(t.night)})),
    band: Number(band.value), outputs: outputs.map((o) => o.collect()), enabled: enabled.checked,
    pulse_s: Number(pulse.value), pulse_max_s: pulseMax.value.trim() === "" ? 0 : Number(pulseMax.value), wait_s: Number(wait.value), avg_s: promedioOn.checked ? Number(promedioMin.value) * 60 : 0,
    ...(variable.value === "co2" ? {co2_night: co2Noche.checked} : {}), ...(cicloFijo() ? {cycle_s: cicloFijo() * 60} : {})});
  f.variable = () => variable.value;
  f.nuevo = !!c.nuevo;
  // Texto tal cual está escrito (un número en blanco sigue en blanco): para reconstruir el control sin convertirlo en 0.
  f.crudo = () => ({band: band.value, pulse_s: pulse.value, pulse_max_s: pulseMax.value, wait_s: wait.value});
  // Una línea que resume el control (punto · variable · objetivo · salidas) y cómo viene, más la frase de la banda y el objetivo heredado.
  const resumen = h("p", {class: "resumen"}), fraseBanda = h("p", {class: "mute frase-banda"});
  f.chip = h("span", {class: "chip estado-control"});
  // Sin lectura de su fuente el ambiente no regula: triángulo junto al título.
  const marca = marcaProblema(null);
  // Línea «toca:» (sólo si nombra salidas que la frase no dice) y el ⚠ de salida compartida (lo pone avisarCompartidas).
  const toca = h("p", {class: "mute ambiente-toca", hidden: true});
  const esperaArranque = h("p", {class: "mute arranque-espera", "data-arranque-control": c.id, hidden: true});
  // Tarjeta: la lectura grande con el objetivo al lado; abajo la banda y de dónde mide. Cómo actúa (la frase, a qué
  // salidas toca) va detrás del «?»: es para quien quiere entenderlo, no lo que se mira todos los días.
  const ahora = h("span", {class: "control-ahora"}), objetivoTxt = h("span", {class: "control-objetivo"});
  const bandaTxt = h("span", {class: "control-banda"});
  f.borrador = h("span", {class: "pill warn", "data-borrador": "", hidden: !c.nuevo}, L("Sin guardar", "Unsaved"));
  resumen.hidden = true;
  const explicacion = h("div", {class: "control-explica", hidden: true}, resumen, fraseBanda, toca);
  const verExplicacion = h("button", {type: "button", class: "help", "aria-expanded": "false", "aria-label": L("Cómo actúa", "How it acts"), title: L("Cómo actúa", "How it acts"),
    onclick: () => { explicacion.hidden = !explicacion.hidden; verExplicacion.setAttribute("aria-expanded", String(!explicacion.hidden)); }}, "?");
  const estadoVista = {explicacionVista: false};
  const aviso = h("p", {class: "nota warn ambiente-aviso", hidden: true});
  f.salidas = () => ctx.salidasDe ? ctx.salidasDe([...new Set(outputs.map((o) => o.role.value))]) : [];
  f.avisoCompartida = (texto) => { aviso.replaceChildren(...(texto ? [icono("alerta", "small"), texto] : [])); aviso.hidden = !texto; };
  // Rige la franja que está vigente ahora (día con las luces prendidas, noche con las apagadas); sin dato de luz se muestra el día.
  const franja = () => ctx.dia === false ? "night" : "day";
  // CO₂ usa sólo el objetivo de día: de noche también se valida y se muestra ese (franjaAhora).
  const objetivoPropio = () => { const t = targets.find((x) => x.phase === ctx.fase), c = t && t[franjaAhora()]; return c && c.value !== "" ? Number(c.value) : undefined; };
  const objetivoVigente = () => objetivoPropio() ?? objetivoDeFase(phases, ctx.fase, variable.value, franjaAhora());
  // Con objetivo fuera de rango no se calcula nada: la vista previa y la frase de la banda quedan pendientes.
  const objetivoMalo = () => { const o = objetivoVigente(); return o !== undefined && typeof objetivoOk(o) === "string"; };
  const pendienteObjetivo = () => L("Pendiente: el objetivo no es válido.", "Pending: the target is not valid.");
  const origenObjetivo = () => (objetivoPropio() !== undefined ? L("fijo", "fixed") : L("de la fase", "from the phase")) + ", " + (franjaAhora() === "day" ? L("día", "day") : L("noche", "night"));
  // «A cuánto»: el objetivo que rige ahora (fase activa y franja vigente; el CO₂ usa sólo el de día), al lado de la banda.
  // Vacío = el de la fase; escrito, queda propio en la tabla de objetivos, donde siguen la otra franja y las otras fases.
  const franjaAhora = () => variable.value === "co2" ? "day" : franja();
  const celdaAhora = () => { const t = targets.find((x) => x.phase === ctx.fase); return t ? t[franjaAhora()] : null; };
  const objetivoAhora = num(celdaAhora()?.value ?? ""), origen = h("p", {class: "mute objetivo-origen"});
  const campoObjetivo = h("div", {class: "objetivo-ahora"}, field(L("Objetivo", "Target"), objetivoAhora),
    h("p", {class: "mute objetivo-nota"}, L("Vacío: sigue a la fase. Con un valor: queda fijo.", "Empty: follows the phase. With a value: stays fixed.")), origen);
  // Con el foco, el campo sigue en la celda (fase y franja) de cuando entró: el refresco no le cambia
  // el rótulo ni manda el próximo carácter a otra. Al salir, se sincroniza con la vigente.
  let objetivoFijado = null;
  const fijarObjetivo = () => {
    const fr = franjaAhora(), t = targets.find((x) => x.phase === ctx.fase);
    objetivoFijado = t && t[fr] ? {input: t[fr], phase: ctx.fase, franja: fr} : null;
  };
  const anclaObjetivo = () => document.activeElement === objetivoAhora && objetivoFijado ? objetivoFijado : null;
  objetivoAhora.addEventListener("focus", fijarObjetivo);
  objetivoAhora.addEventListener("blur", () => { objetivoFijado = null; f.actualizar(); });
  v.check(objetivoAhora, objetivoOk);
  objetivoAhora.addEventListener("input", () => {
    const celda0 = anclaObjetivo()?.input || celdaAhora();
    if (celda0) { celda0.value = objetivoAhora.value; v.refresh(); }
    f.actualizar();
  });
  // Cómo se combinan los puntos: se despliega solo con dos o más; con uno, a pedido.
  const combinar = h("details", {class: "combinar-puntos"}, sumFlecha(L("Cómo se combinan los puntos", "How the points are combined")), field(L("Fuente", "Source"), op));
  const abrirCombinar = () => { if (points.value().length > 1) combinar.open = true; };
  points.el.addEventListener("change", () => { abrirCombinar(); f.actualizar(); });
  abrirCombinar();
  band.addEventListener("input", () => f.actualizar());
  // El ancho total centrado en el objetivo lleva la unidad de la variable (% → «puntos»).
  const unidadDif = () => VARS[variable.value] ? (VARS[variable.value].unidad === "%" ? L("puntos", "points") : VARS[variable.value].unidad) : null;
  const etiquetaDif = () => L("Banda total", "Total band") + (unidadDif() ? " (" + unidadDif() + ")" : "");
  const campoDif = field(etiquetaDif(), band), lblDif = campoDif.querySelector("label"), ejemploDif = h("p", {class: "mute ejemplo-diferencia", hidden: true});
  campoDif.append(ejemploDif);
  // Con objetivo 60 y banda total 5: baja desde 62,5 hasta 57,5; sube desde 57,5 hasta 62,5.
  // Sólo entra un rol con salida asignada: sin equipo no se dice que arranca.
  const ejemploDiferencia = () => {
    if (cicloFijo()) return "";  // no arranca ni para en los bordes: lo dice la frase
    const obj = objetivoVigente(), b = Number(band.value), u = (x) => conUnidad(x, variable.value);
    const asignados = new Set(f.salidas().map((s) => s.rol));
    const baja = outputs.find((o) => o.direccion() === "lowers" && asignados.has(o.role.value));
    const sube = outputs.find((o) => o.direccion() === "raises" && asignados.has(o.role.value));
    if (objetivoMalo() && Number.isFinite(b) && b > 0 && (baja || sube)) return pendienteObjetivo();
    if (obj === undefined || !Number.isFinite(b) || b <= 0 || (!baja && !sube)) return "";
    const quien = (o) => (esFemenino(o.role.value) ? L("la ", "the ") : L("el ", "the ")) + nombreClave(o.role.value).toLowerCase();
    const partes = [];
    if (baja) partes.push(quien(baja) + L(" arranca en ", " starts at ") + u(obj + b / 2) + L(" y para en ", " and stops at ") + u(obj - b / 2));
    if (sube) partes.push(quien(sube) + (variable.value === "co2"
      ? L(" inicia pulsos desde ", " starts pulses from ") + u(obj - b / 2)
      : L(" arranca en ", " starts at ") + u(obj - b / 2) + L(" y para en ", " and stops at ") + u(obj + b / 2)));
    return L("Objetivo ", "Target ") + u(obj) + L(", banda total ", ", total band ") + fmt(b, 2) + ": " + partes.join("; ") + ".";
  };
  // «Cuándo prende y para», al pie del editor: la misma frase de la tarjeta, que sigue lo que se va escribiendo.
  const fraseEditor = h("p", {class: "frase-banda-editor", role: "status"});
  const vistaControl = {points, variable, objetivoVigente, outputs, ctx, f, c, enabled, marca, resumen, origenObjetivo, band, estadoVista, esFemenino, fraseBanda, objetivoMalo, pendienteObjetivo, ahora, objetivoTxt, objetivoConFranja, objetivoPropio, franja, bandaTxt, explicacion, verExplicacion, toca, esperaArranque, targets, objetivoDeFase, phases, anclaObjetivo, franjaAhora, celdaAhora, campoObjetivo, objetivoAhora, origen, nombreFase, fraseEditor, etiquetaDif, lblDif, ejemploDiferencia, ejemploDif, cicloFijo, unidadDif};
  f.actualizar = () => actualizarVistaControl(vistaControl);
  // «En banda hoy» se repinta en su lugar con cada conteo nuevo, sin tocar el editor.
  const bandaHoy = h("div", {style: "display:contents", "data-banda-hoy-slot": ""}, barrasEnBandaHoy(c));
  f.pintarBandaHoy = (today) => bandaHoy.replaceChildren(...[barrasEnBandaHoy({today})].filter(Boolean));
  // Quitar y, en un alta, Cancelar (que agrega comun-base) van en una misma fila al pie: mitad y mitad.
  const acciones = h("div", {class: "acciones-ambiente"}, quitarBoton(L("Quitar ambiente", "Remove climate"), () => { f.removed = true; f.el.remove(); f.el._trasQuitar?.(); v.refresh(); cambio(); }, {chico: true}));
  f.el = h("div", {class: "card", "data-control": c.id},
    h("div", {class: "control-cabecera"}, h("div", {class: "control-titulo"}, f.titulo, marca),
      h("label", {class: "chk control-interruptor"}, enabled), f.chip),
    h("div", {class: "control-principal"}, ahora, objetivoTxt),
    h("div", {class: "control-meta"}, bandaTxt, f.borrador, verExplicacion), esperaArranque, explicacion, aviso,
    bandaHoy,
    // El orden del editor: qué mantiene, a cuánto, de dónde mide, qué equipo actúa y cuándo prende y para.
    h("details", {class: "editor", open: !!c.nuevo}, sumFlecha(L("Editar", "Edit")),
    field(L("Nombre (opcional)", "Name (optional)"), nombre, L("Cómo se llama este ambiente en la web, en los gráficos y en los avisos. Si lo dejás vacío se llama por lo que controla (por ejemplo «Ambiente de humedad»). Hasta 40 caracteres.", "What this climate is called in the web, in the charts and in the alerts. If you leave it empty, it is named after what it controls (for example «Humidity climate»). Up to 40 characters.")),
    field(L("Mira", "Watches"), variable),
    h("div", {class: "grid2 objetivo-banda"}, campoObjetivo, campoDif),
    field(L("Fuente de medición: elegí los puntos físicos o virtuales", "Measurement source: pick the physical or virtual points"), h("div", {}, points.el, sourceCheck)),
    combinar,
    h("h3", {class: "subtitulo"}, L("Salidas", "Outputs")), salidasBox, sinSalidas,
    h("button", {class: "ghost", type: "button", onclick: () => { added(nuevaSalida({role: "", direction: "lowers"}).el); f.actualizar(); v.refresh(); cambio(); }}, L("Agregar salida", "Add output")),
    fraseEditor,
    h("details", {class: "avanzado"}, sumFlecha(L("Avanzado", "Advanced")),
    h("details", {class: "identificador"}, sumFlecha(c.nuevo ? L("ID", "ID") : L("ID: ", "ID: ") + c.id),
      field(L("ID", "ID"), id, c.nuevo ? L("La clave corta con que las reglas y los registros se refieren a este ambiente (por ejemplo hr). Se elige ahora: después ya no se cambia.", "The short key that the rules and the logs use for this climate (for example hr). It is chosen now: it cannot be changed later.") : L("La clave corta con que las reglas y los registros se refieren a este ambiente. No se cambia: las reglas y el historial la usan.", "The short key that the rules and the logs use for this climate. It cannot be changed: the rules and the history use it."))),
    h("h3", {class: "subtitulo"}, L("Objetivo por fase", "Target per phase")),
    h("p", {class: "mute"}, L("Vacío en temperatura y humedad = el de la fase.", "Empty for temperature and humidity = the phase's.")),
    h("div", {class: "targets"}, h("div", {class: "targets-fila targets-cab"}, h("span", {}), h("span", {}, insigniaFranja("day")), h("span", {}, insigniaFranja("night"))),
      ...targets.map((t) => {
        const falta = h("span", {class: "mute", hidden: true}, L(" · Falta", " · Missing"));
        faltasCo2.push({falta, t});
        t.day.addEventListener("input", () => updateExtras());
        return h("div", {class: "targets-fila"}, h("span", {class: "targets-fase"}, nombreFase(t.phase), falta), celda(t.day, L("Día", "Day"), t.phase), celda(t.night, L("Noche", "Night"), t.phase));
      })),
    h("label", {class: "chk"}, promedioOn, L("Promediar la medición", "Average the measurement")), campoPromedio,
    h("p", {class: "mute"}, L("Promedia la lectura de los últimos minutos antes de decidir. Retrasa la reacción alrededor de la mitad de la ventana. Sirve cuando el equipo mueve la variable despacio y el sensor tiene ruido, por ejemplo un deshumidificador contra el ciclo del split. Para cortar un vaivén periódico, poné una ventana igual al período. No lo uses en controles rápidos, como la válvula de CO₂: se pasa de dosis mientras el promedio alcanza.",
      "Averages the reading over the last minutes before deciding. It delays the reaction by about half the window. It helps when the equipment moves the variable slowly against sensor noise, for example a dehumidifier against the split cycle. To cut a periodic back-and-forth, use a window equal to its period. Do not use it on fast controls such as the CO₂ valve: it overdoses while the average catches up.")),
    cicloAvanzado = h("div", {class: "ciclo-fijo"}, h("label", {class: "chk"}, cicloOn, L("Ciclo fijo", "Fixed cycle")), campoCiclo,
      h("p", {class: "mute"}, L("Anda una parte de cada ciclo, la que haga falta. Conviene cuando el equipo mueve la variable despacio y se pasa de la banda, como un deshumidificador: queda más pareja, a cambio de hasta un arranque por ciclo.",
        "Runs a share of each cycle, as much as needed. Useful when the equipment moves the variable slowly and overshoots the band, such as a dehumidifier: it stays steadier, at the cost of up to one start per cycle."))),
    co2Avanzado = h("div", {class: "co2-avanzado"}, h("h3", {class: "subtitulo"}, "CO₂"),
      h("label", {class: "chk"}, co2Noche, L("Inyectar también de noche", "Inject at night too")),
      h("p", {class: "mute"}, L("De fábrica no inyecta con las luces apagadas: de noche las plantas no lo usan y la sala suele tener de sobra. Tildado, de noche rige el objetivo de noche y, si está vacío, el de día.",
        "By default it does not inject with the lights off: at night the plants do not use it and the room usually has plenty. Ticked, at night the night target applies and, if empty, the day one.")),
      h("p", {class: "mute"}, L("El pulso crece con la distancia al objetivo: el mínimo cerca del objetivo, el máximo en 400\u00a0ppm o menos, y en el medio, proporcional.",
        "The pulse grows with the distance to the target: the minimum close to the target, the maximum at 400\u00a0ppm or lower, and proportional in between.")),
      h("div", {class: "grid2", id: "extras-" + (++helpId)}, field(L("Pulso mínimo s", "Minimum pulse s"), pulse), field(L("Pulso máximo s", "Maximum pulse s"), pulseMax), field(L("Espera de mezcla s", "Mixing wait s"), wait)),
      ...valvulas.filter((x) => x.campos.length).map(({d, campos}) => {
        const aplicar = h("button", {type: "button", class: "ghost", onclick: async () => {
          if (!v.refresh()) return;
          const cambios = campos.filter((c) => fval(c.input) !== c.base);
          if (!cambios.length) { toast(L("No hay cambios para aplicar", "There are no changes to apply")); return; }
          try {
            for (const c of cambios) { await api("devices/setting", {device: d.id, entity: c.s.entity, value: fval(c.input)}); c.base = fval(c.input); }
            toast(L("Aplicado al equipo: ", "Applied to the device: ") + cambios.map((c) => c.rotulo).join(", "));
          } catch (err) { toast(L("No se aplicó al equipo: ", "Not applied to the device: ") + err.message); }
        }}, L("Aplicar al equipo", "Apply to device"));
        return h("div", {class: "co2-equipo"},
          h("p", {class: "mute"}, L("Válvula en ", "Valve on ") + (d.name || d.id) + L(": el equipo corta cada apertura al pulso máximo y no abre más que el tope en ninguna hora, aunque el master no esté. Se aplican con su botón, aparte de Guardar.",
            ": the device cuts each opening at the maximum pulse and never opens longer than the cap in any hour, even without the master. They are applied with their own button, apart from Save.")),
          h("div", {class: "grid2"}, ...campos.map((c) => field(c.rotulo, c.input))), aplicar);
      }))),
    acciones));
  f.el._acciones = acciones;
  const updateExtras = () => {
    co2Avanzado.hidden = variable.value !== "co2";
    cicloAvanzado.hidden = variable.value === "co2";
    for (const {falta, t} of faltasCo2) falta.hidden = variable.value !== "co2" || t.day.value.trim() !== "";
  };
  // En un ambiente nuevo, la banda sin tocar sigue a la variable (10 % de HR no sirve como 10 kPa de VPD).
  let bandaPrevia = BANDA_DE_FABRICA[c.variable];
  variable.addEventListener("change", () => {
    if (c.nuevo && Number(band.value) === bandaPrevia && BANDA_DE_FABRICA[variable.value] !== undefined) band.value = BANDA_DE_FABRICA[variable.value];
    bandaPrevia = BANDA_DE_FABRICA[variable.value];
    updateExtras(); repintarSalidas(); points.aplicar(variable.value); f.actualizar(); v.refresh(); cambio(); }); updateExtras();
  points.aplicar(variable.value);
  nombre.addEventListener("input", () => cambio());
  f.actualizar();
  // la cabecera es una vista previa de lo que se edita; mientras difiera de lo guardado, lo dice.
  const foto = () => { try { return JSON.stringify(f.collect()); } catch { return "?"; } };
  const base = foto();
  f.pintarBorrador = () => { f.borrador.hidden = !c.nuevo && foto() === base; };
  return f;
}

