// La regla entera en una frase: «Cuando las luces se prenden, si la fase es Vegetativo, prender Deshumidificador por 10 min.»
const fraseRegla = (r) => {
  const dato = (x) => x === undefined || x === null || x === "" || (typeof x === "number" && !Number.isFinite(x)) ? "…" : x;
  const salida = (k) => k ? nombreHumanoSalida(k) : "…";
  const lugares = (CTX.sensores || []).map(lugarDe);
  const sensor = (k) => {
    if (!k) return L("el sensor", "the sensor");
    const n = rotuloEntidad(k) || bajo(nombreMedicion(k)), p = nombrePunto(lugarDe(k), lugares);
    return L((CTX.binarios.get(k) === "puerta" ? "la " : "") + n + " de " + p, p + " " + n);
  };
  const comparar = (c) => variableDe(c.key || "") === "lux"
    ? L("la luz medida ", "measured light ") + (c.compare === "below" ? L("baja de ", "drops below ") : L("supera ", "exceeds ")) + umbral(c)
    : sensor(c.key) + (c.compare === "below" ? L(" está por debajo de ", " is below ") : L(" está por encima de ", " is above ")) + umbral(c);
  const estadoBin = (k, c) => CTX.binarios.get(k) === "puerta" ? (c === "below" ? L("cerrada", "closed") : L("abierta", "open")) : (c === "below" ? L("apagado", "off") : L("prendido", "on"));
  const umbral = (c) => dato(c.value) === "…" ? "…" : conUnidad(Number(c.value), variableDe(c.key || ""));
  const cuando = (w) => w.kind === "time" ? L("Cuando son las ", "When it is ") + dato(w.at)
    : w.kind === "light" ? (Number(w.offset_min) < 0 ? Math.abs(w.offset_min) + L("\u00a0min antes de que se ", " min before the lights turn ") + (w.light === "off" ? L("apaguen las luces", "off") : L("prendan las luces", "on"))
      : Number(w.offset_min) > 0 ? w.offset_min + L("\u00a0min después de que se ", " min after the lights turn ") + (w.light === "off" ? L("apagan las luces", "off") : L("prenden las luces", "on"))
      : L("Cuando las luces se ", "When the lights turn ") + (w.light === "off" ? L("apagan", "off") : L("prenden", "on")))
    : w.kind === "sensor" ? L("Cuando ", "When ") + (binario(w.key) ? sensor(w.key) + " " + rotulosBinario(w.key)[w.compare === "below" ? "below" : "above"] : comparar(w)) + (w.sustain_ramp ? L(" durante la rampa de luces más 1\u00a0min", " for the duration of the light ramp plus 1 min") : Number(w.sustain_min) > 0 ? L(" por ", " for ") + w.sustain_min + "\u00a0min" : "")
    : w.kind === "device" ? L("Cuando ", "When ") + salida(w.output) + L(" pasa a ", " turns ") + (w.state === "off" ? L("apagado", "off") : L("prendido", "on"))
    : L("Cada ", "Every ") + dato(w.minutes) + "\u00a0min";
  const si = (c) => c.kind === "lights" ? L("las luces están ", "the lights are ") + (c.on === false || c.on === "false" ? L("apagadas", "off") : L("prendidas", "on"))
    : c.kind === "phase" ? L("la fase es ", "the phase is ") + (c.phase ? nombreFase(c.phase) : "…")
    : c.kind === "between" ? c.all_day === true ? L("es todo el día", "it is all day") : L("es entre las ", "it is between ") + dato(c.from) + L(" y las ", " and ") + dato(c.to)
    : c.kind === "sensor" ? (binario(c.key) ? sensor(c.key) + L(" está ", " is ") + estadoBin(c.key, c.compare) : comparar(c))
    : c.kind === "day" ? L("es ", "it is ") + (c.from != null && c.from !== "" ? (c.to != null && c.to !== "" ? L("entre el día ", "between day ") + c.from + L(" y el ", " and ") + c.to : L("desde el día ", "from day ") + c.from) : L("hasta el día ", "up to day ") + dato(c.to)) + (c.of === "phase" ? L(" de la fase activa", " of the active phase") : L(" del ciclo", " of the cycle"))
    : salida(c.output) + L(" está ", " is ") + (c.on === false || c.on === "false" ? L("apagado", "off") : L("prendido", "on"));
  const objetivo = (a) => {
    const nombre = CTX.nombresControl?.get(a.controller) || dato(a.controller);
    const magnitud = CTX.variablesControl?.get(a.controller);
    const unidad = (valor) => conUnidad(Number(valor), magnitud);
    const dia = dato(a.day), noche = dato(a.night);
    const valores = noche === "…" || dia === noche ? (dia === "…" ? dia : unidad(dia))
      : dia === "…" ? unidad(noche) + L(" (noche)", " (night)")
      : unidad(dia) + L(" (día) / ", " (day) / ") + unidad(noche) + L(" (noche)", " (night)");
    return L("objetivo de ", "target of ") + nombre + L(" a ", " to ") + valores;
  };
  const si2 = (a) => a.kind === "switch" ? (a.on === false || a.on === "false" ? L("apagar ", "turn off ") : L("prender ", "turn on ")) + "«" + (a.group || salida(a.output)) + "»" + (Number(a.minutes) > 0 ? L(" por ", " for ") + a.minutes + "\u00a0min" : "")
    : a.kind === "target" ? objetivo(a)
    : a.kind === "dim" ? L("atenuar ", "dim ") + salida(a.output) + L(" al ", " to ") + dato(a.percent) + "\u00a0%"
    : a.kind === "ir" ? L("poner el aire IR en ", "set the IR air conditioner to ") + dato(a.mode)
    : a.kind === "notify" ? L("avisar por Telegram", "notify by Telegram")
    : a.kind === "setting" ? L("poner ", "set ") + "«" + (a.output ? nombreAjuste(a) : "…") + "»" + L(" en ", " to ") + dato(valorAjuste(a))
    : (a.on === false || a.on === "false" ? L("desactivar", "disable") : L("activar", "enable")) + L(" la regla ", " rule ") + dato(a.rule);
  return cuando(r.when) + (r.if.length ? L(", si ", ", if ") + r.if.map(si).join(L(" y ", " and ")) : "") + (r.do.length ? ": " + r.do.map(si2).join(L(" y ", " and ")) : "") + ".";
};
// Dos reglas habilitadas con plazo (switch con minutos > 0) sobre la misma salida con órdenes distintas se pisan: se avisa a ambas.
// Puntual (minutos 0) y salidas de Ambiente no cuentan.
const conflictosPlazo = (lista) => {
  const porSalida = new Map();
  for (const r of lista) {
    if (!r.enabled) continue;
    for (const a of r.do || []) {
      if (a.kind !== "switch" || !(Number(a.minutes) > 0)) continue;
      const orden = a.on === false || a.on === "false" ? "off" : "on";
      for (const output of salidasDeAccion(a)) porSalida.set(output, [...(porSalida.get(output) || []), {id: r.id, orden}]);
    }
  }
  const en = new Set();
  for (const grupo of porSalida.values()) for (const x of grupo) for (const y of grupo) if (x.id !== y.id && x.orden !== y.orden) { en.add(x.id); en.add(y.id); }
  return en;
};

function ruleForm(r, v) {
  const f = {removed: false};
  let revisada = r.review !== true;
  // La descripción no repite el id: una regla sin nombre lo trae igual al id y se muestra vacía.
  const id = text(r.id), name = text(r.name === r.id ? "" : r.name, L("Qué hace", "What it does")), enabled = h("input", {type: "checkbox", checked: r.enabled && revisada, "aria-label": L("Habilitar regla", "Enable rule")});
  f._problemas = [];
  let bloqueado = false;
  const pintarInterruptor = () => { enabled.disabled = bloqueado || !revisada || f._problemas.length > 0 && !enabled.checked; };
  f.bloquearInterruptor = (valor) => { bloqueado = valor; pintarInterruptor(); };
  enabled.addEventListener("change", () => {
    if ((!revisada || f._problemas.length) && enabled.checked) enabled.checked = false;
    pintarInterruptor();
  });
  v.check(id, (s) => s.trim() ? null : L("Falta el nombre corto", "The short name is missing"), {text: true});
  const when = partEditor({...r.when}, WHEN, "", null, v, "cuando");
  const ifs = [], dos = [];
  const part = (list, obj, kinds, prefix) => {
    const p = partEditor(obj, kinds, prefix, () => { list.splice(list.indexOf(p), 1); p.el.remove(); if (list === dos) pintarFlechas(); v.refresh(); }, v, prefix ? "si" : "hacer", list === dos ? (dir) => mover(p, dir) : null);
    list.push(p);
    return p;
  };
  r.if.forEach((c) => part(ifs, {...c}, IF, "if-"));
  r.do.forEach((a) => part(dos, {...a}, tiposDeAccion(a), ""));
  const ifBox = h("div", {}, ifs.map((p) => p.el));
  const doBox = h("div", {}, dos.map((p) => p.el));
  // Reordenar cambia collect() (el orden de do): vigilar lo marca como cambio sin guardar.
  const mover = (p, dir) => {
    const i = dos.indexOf(p), j = i + dir;
    if (j < 0 || j >= dos.length) return;
    [dos[i], dos[j]] = [dos[j], dos[i]];
    pintarFlechas();
    (dir < 0 ? p.flechas.subir : p.flechas.bajar).focus();
    v.refresh();
  };
  const pintarFlechas = () => dos.forEach((p, i) => { doBox.appendChild(p.el); p.flechas.subir.disabled = i === 0; p.flechas.bajar.disabled = i === dos.length - 1; });
  pintarFlechas();
  f.collect = () => ({id: val(id), name: val(name), enabled: enabled.checked, when: when.collect(),
    if: ifs.map((p) => p.collect()), do: dos.map((p) => p.collect()), ...(r.review === true ? {review: !revisada} : {})});
  const revision = r.review === true ? h("div", {class: "notice", "data-rule-review": ""},
    h("p", {}, L("Revisar que el evento, las condiciones y las acciones sigan bien. Al confirmar queda apagada hasta activarla.", "Check that the event, conditions and actions are still right. Once confirmed it stays off until you activate it.")),
    h("button", {type: "button", class: "ghost", "data-rule-reviewed": "", onclick: () => confirmarRevision()}, L("Confirmar revisión", "Confirm review"))) : null;
  // Cerrada dice por qué está pausada; el botón abre el editor, donde se confirma.
  const porRevisar = r.review === true ? h("div", {class: "regla-revisar", "data-regla-revisar": ""}, icono("alerta", "small"),
    h("span", {}, r.do.some((a) => opcionAusente(a)) ? L("Pausada: el equipo ya no tiene la opción elegida", "Paused: the device no longer has the chosen option") : L("Pausada: cambió una salida que usa", "Paused: an output it uses changed")),
    h("button", {type: "button", class: "ghost", onclick: (e) => { e.preventDefault(); f.el.querySelector("details.editor").open = true; revision.querySelector("button").focus(); }}, L("Revisar", "Review"))) : null;
  const confirmarRevision = () => {
    revisada = true;
    if (revision) revision.hidden = porRevisar.hidden = true;
    f.actualizar(); v.refresh(); pintarPendiente?.();
  };
  const frase = h("p", {class: "resumen frase-regla"});
  const noFunciona = h("p", {class: "regla-no-funciona", hidden: true});
  const aviso = h("p", {class: "notice regla-aviso", hidden: true}, icono("alerta", "small"), L("Otra regla con plazo sobre esta salida pide la orden contraria: gana la más reciente.", "Another timed rule on this output asks for the opposite command: the most recent one wins."));
  // Una regla activa que avisa por Telegram sin Telegram configurado no avisa: triángulo junto al título (el detalle está en el editor).
  const marca = marcaProblema(null);
  // Con «Pendiente» la etiqueta no dice «Activa»: la casilla queda desactivada y el motivo va en la línea de arriba.
  const etiquetaRegla = h("span", {}, L("Activa", "Active"));
  // «Elegí qué salida es X»: abre el editor y deja con foco el selector de esa salida.
  const elegirSalida = (k) => {
    const editor = f.el.querySelector("details.editor"); if (editor) editor.open = true;
    [...f.el.querySelectorAll("select")].find((s) => s.value === k)?.focus();
  };
  f.actualizar = (enConflicto = false, problemas = null) => {
    if (Array.isArray(problemas)) f._problemas = problemas;
    try {
      // Incompleta = desactivada: nunca «Activa» junto a «Pendiente». Se guarda así y no bloquea a las demás.
      if (f._problemas.length) enabled.checked = false;
      const datos = f.collect();
      rotulo.textContent = datos.name ? inicial(nombreFabrica(datos.name)) : r.nuevo ? L("Regla nueva", "New rule") : nombreClave(datos.id);
      enabled.setAttribute("aria-label", L("Habilitar ", "Enable ") + rotulo.textContent);
      frase.textContent = fraseRegla(datos);
      const texto = f._problemas.length ? L("Pendiente: ", "Pending: ") + f._problemas.join(", ") : "";
      const salidasFaltan = []; if (f._problemas.length) problemasRegla(datos, CTX, salidasFaltan);
      noFunciona.textContent = texto; noFunciona.hidden = !texto;
      // Salida que no existe: enlace en la fila de la lista (la que se ve sin abrir la regla).
      noFunciona.append(...salidasFaltan.map((k) => h("button", {type: "button", class: "ghost", "data-regla-salida": k, onclick: (e) => { e.preventDefault(); elegirSalida(k); }},
        L("Elegir qué salida es", "Choose which output is") + " «" + nombreHumanoSalida(k) + "» →")));
      pintarInterruptor();
      etiquetaRegla.textContent = f._problemas.length ? L("Pendiente", "Pending") : typeof r.running === "boolean" && enabled.checked === r.enabled
        ? r.running ? L("Activa por otra regla", "Active by another rule") : L("Pausada por otra regla", "Paused by another rule")
        : enabled.checked ? L("Activa", "Active") : L("Pausada", "Paused");
      // Activa o pausada ya lo dice el interruptor: la etiqueta se ve sólo cuando agrega algo.
      etiquetaRegla.parentElement?.classList.toggle("sr-only", !f._problemas.length && [L("Activa", "Active"), L("Pausada", "Paused")].includes(etiquetaRegla.textContent));
      pintarProblema(marca, datos.enabled && !CTX.telegram && datos.do.some((a) => a.kind === "notify") ? L("Avisa por Telegram, que no está configurado", "Notifies by Telegram, which is not set up") : null);
    } catch { frase.textContent = ""; }
    aviso.hidden = !enConflicto;
  };
  const rotulo = h("span");
  const titulo = h("h2", {}, rotulo, marca);
  const interruptor = h("label", {class: "chk regla-interruptor", onclick: (e) => e.stopPropagation()}, enabled);
  const cabecera = h("summary", {class: "regla-cabecera"},
    h("div", {class: "regla-resumen"}, h("div", {class: "regla-titulo"}, titulo, h("span", {class: "pill"}, etiquetaRegla)), frase, porRevisar, noFunciona, aviso), interruptor);
  const acciones = h("div", {class: "regla-pie"},
    h("button", {class: "ghost", type: "button", onclick: () => { added(doBox.appendChild(part(dos, {kind: "notify", text: ""}, tiposDeAccion({}), "").el)); pintarFlechas(); v.refresh(); }}, L("Agregar acción", "Add action")),
    quitarBoton(L("Quitar regla", "Remove rule"), () => { f.removed = true; f.el.remove(); f.el._trasQuitar?.(); v.refresh(); }, {chico: true}));
  f.el = h("div", {class: "card", "data-regla": r.id},
    h("details", {class: "editor", open: !!r.nuevo}, cabecera, revision,
    field(L("Nombre", "Name"), name),
    h("details", {class: "avanzado"}, sumFlecha(L("Avanzado", "Advanced")), field(L("ID", "ID"), id, L("Nombre interno de la regla: otras reglas la nombran con él en «activar regla». Tiene que ser único.", "Internal name of the rule: other rules refer to it by this name in «enable rule». It must be unique."))),
    h("div", {class: "section-label"}, h("b", {}, L("Cuando", "When")), ayuda(L("El evento que dispara la regla. Hay uno solo por regla.", "The event that fires the rule. There is only one per rule."), L("Cuando", "When"))), when.el,
    h("div", {class: "section-label"}, h("b", {}, L("Si", "If")), help(L("Condiciones", "Conditions"))),
    ifBox, h("button", {class: "ghost", onclick: () => { added(ifBox.appendChild(part(ifs, {kind: "lights", on: true}, IF, "if-").el)); v.refresh(); }}, L("Agregar condición", "Add condition")),
    h("div", {class: "section-label"}, h("b", {}, L("Hacer", "Do")), ayuda(L("Lo que hace la sala cuando ocurre el evento y se cumplen las condiciones. Puede haber varias acciones.", "What the room does when the event happens and the conditions hold. There can be several actions."), L("Hacer", "Do"))), doBox, acciones));
  f.el._acciones = acciones;
  if (r.review === true) {
    const editor = f.el.querySelector("details.editor");
    editor.addEventListener("input", confirmarRevision);
    editor.addEventListener("change", confirmarRevision);
  }
  f.actualizar();
  return f;
}

