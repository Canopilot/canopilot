async function reglas(gen = generation) {
  const [{rules}, s, {controllers}, {phases}, tg, {devices}] = await Promise.all([api("rules"), api("state"), api("controllers"), api("phases"), api("telegram"), api("devices")]);
  if (gen !== generation) return;
  CTX = {telegram: !!tg.configured, salidas: s.outputs.map((o) => o.key).sort(), salidasAccion: s.outputs.map((o) => o.key).filter((k) => !(s.irrigation?.outputs || []).includes(k)).sort(), sensores: s.sensors.map((x) => x.key).sort(), controladores: controllers.map((c) => c.id),
    grupos: gruposDeSalidasOtro(s.outputs, devices),
    ventiladores: new Set(devices.flatMap((d) => (d.links || []).filter((l) => l.role === "ventilador" && s.outputs.some((o) => o.key === l.key)).map((l) => l.key))),
    co2: new Set(salidasConRoles(s, devices).outputs.filter((o) => o.co2).map((o) => o.key)),
    dimmables: new Set(s.outputs.filter((o) => o.dimmable).map((o) => o.key)),
    aires: new Set(s.outputs.filter((o) => o.climate).map((o) => o.key)),
    // El master marca con rule_output los ajustes que una regla puede cambiar: la lista permitida vive sólo allá.
    ajustes: devices.flatMap((d) => (d.settings || []).filter((x) => x.rule_output && x.options?.length).map((x) => ({output: x.rule_output, entity: x.entity, name: x.name, options: x.options}))),
    nombresControl: new Map(controllers.map((c, i) => [c.id, nombresControladores(controllers)[i]])),
    variablesControl: new Map(controllers.map((c) => [c.id, c.variable])), fases: phases.map((p) => p.name), reglas: rules.map((r) => r.id),
    binarios: new Map(devices.flatMap((d) => (d.links || []).filter((l) => /^binary_sensor\//.test(l.entity || "")).map((l) => [l.key, l.role || ""])))};
  const v = validator();
  const forms = rules.map((r) => ruleForm(r, v));
  const vig = vigilar(() => forms.filter((f) => !f.removed).map((f) => f.collect()));
  const pintarBase = pintarPendiente;
  const sincronizarInterruptores = () => sincronizarInterruptoresDeLista(forms);
  pintarPendiente = () => {
    pintarBase();
    const vivas = forms.filter((f) => !f.removed).map((f) => ({f, datos: f.collect()}));
    const enConflicto = conflictosPlazo(vivas.map((x) => x.datos));
    const base = new Map(vivas.map(({datos}) => [datos.id, problemasRegla(datos)]));
    const nombreRegla = (id) => { const x = vivas.find((v) => v.datos.id === id); return x && x.datos.name && x.datos.name !== x.datos.id ? nombreFabrica(x.datos.name) : nombreClave(id); };
    const final = new Map(base);
    for (const {datos} of vivas) {
      const extra = [];
      for (const a of datos.do || []) {
        if (a.kind !== "rule" || a.on === false || a.on === "false" || !a.rule) continue;
        if (!base.has(a.rule)) extra.push(nombreRegla(a.rule));
        else if (base.get(a.rule).length) extra.push(L("reparar ", "fix ") + nombreRegla(a.rule));
      }
      if (extra.length) final.set(datos.id, [...base.get(datos.id), ...extra]);
    }
    vivas.forEach(({f, datos}) => f.actualizar(enConflicto.has(datos.id), final.get(datos.id)));
    sincronizarInterruptores();
  };
  const barra = barraGuardar(vig, async () => {
    const lista = forms.filter((f) => !f.removed).map((f) => f.collect()), enviado = JSON.stringify(lista);
    await api("rules", {rules: fusionarPorId(vig.base(), lista, (await api("rules")).rules)});
    if (gen !== generation) return;
    vig.guardado("", enviado);
    if (!vig.hay()) go();
    toast(T.guardado);
  }, () => v.refresh(), v);
  // El id se propone libre entre las reglas vivas: tras quitar una y guardar, forms.length + 1 puede ser el de una que sigue.
  const add = () => { let n = forms.length + 1; const usados = new Set(forms.filter((x) => !x.removed).map((x) => x.collect().id));
    while (usados.has("regla" + n)) n++;
    const f = ruleForm({nuevo: true, id: "regla" + n, name: "", enabled: true,
    when: {kind: "light", light: "on", offset_min: -60}, if: [], do: [{kind: "notify", text: ""}]}, v);
    f.el._cancelarBorrador = () => { f.removed = true; f.el.remove(); v.refresh(); };
    forms.push(f); return f.el; };
  const alta = altaEditor(L("Agregar regla", "Add rule"), add, () => draw());
  const draw = () => {
    const filas = forms.filter((f) => !f.removed && !alta.contains(f.el)).map((f) => f.el);
    renderApp(gen,
      filas.length ? h("div", {class: "lista"}, ...filas) : null, forms.some((f) => !f.removed) ? null : empty(L("No hay reglas. Agregar una para reaccionar a una lectura, un horario o un cambio de la sala. Por ejemplo: enviar un aviso cuando sube la temperatura.", "No rules. Add one to react to a reading, a schedule or a change in the room. For example: send an alert when the temperature rises.")),
      alta, barra);
    for (const f of forms) f.el.addEventListener("toggle", sincronizarInterruptores, true);
    alta.addEventListener("toggle", sincronizarInterruptores);
    v.refresh();
    pintarPendiente();
  };
  draw();
}

// Cada parte de una regla es un objeto plano; el formulario edita sus campos según el tipo.
const WHEN = {time: L("a una hora", "at a time"), light: L("evento de luz", "light event"), sensor: L("un sensor cruza un umbral", "a sensor crosses a threshold"), device: L("un equipo cambia", "a device changes"), every: L("cada N minutos", "every N minutes")};
const IF = {lights: L("luces", "lights"), phase: L("la fase es", "the phase is"), between: L("entre horas", "between times"), sensor: L("un sensor", "a sensor"), device: L("un equipo", "a device"), day: L("día del ciclo o de la fase", "day of the cycle or of the phase")};
const DO = {switch: L("prender/apagar", "turn on/off"), target: L("cambiar objetivo", "change target"), dim: L("Regular intensidad (%)", "Set intensity (%)"), ir: L("Controlar aire acondicionado", "Control air conditioner"), notify: L("avisar por Telegram", "notify by Telegram"), rule: L("activar regla", "enable rule"), setting: L("cambiar un ajuste", "change a setting")};
const FIELDS = {
  time: [["at", L("hora", "time"), "time"]], light: [["light", L("luces", "lights"), {on: L("se prenden", "on"), off: L("se apagan", "off")}], ["offset_min", L("minutos antes (−) o después (+)", "minutes before (−) or after (+)"), "number"]],
  sensor: [["key", "sensor", "@sensores"], ["compare", "", {above: L("por encima de", "above"), below: L("por debajo de", "below")}], ["value", L("valor", "value"), "number"], ["sustain_min", L("sostenido min", "sustained min"), "number"], ["sustain_ramp", L("Sostener durante la rampa de luces más 1 min", "Hold for the light ramp plus 1 min"), "checkbox"]],
  device: [["output", L("equipo", "device"), "@salidas"], ["state", L("pasa a", "turns"), {on: L("prendido", "on"), off: L("apagado", "off")}]], every: [["minutes", L("minutos", "minutes"), "number"]],
  lights: [["on", L("luces", "lights"), {true: L("prendidas", "on"), false: L("apagadas", "off")}]], phase: [["phase", L("fase", "phase"), "@fases"]], between: [["from", L("desde", "from"), "time"], ["to", L("hasta", "to"), "time"], ["all_day", L("Todo el día (24 h)", "All day (24 h)"), "checkbox"]],
  day: [["of", L("cuenta", "counts"), {cycle: L("días del ciclo", "days of the cycle"), phase: L("días de la fase activa", "days of the active phase")}], ["from", L("desde el día", "from day"), "number", L("sin límite", "no limit")], ["to", L("hasta el día", "up to day"), "number", L("sin límite", "no limit")]],
  "if-sensor": [["key", "sensor", "@sensores"], ["compare", "", {above: L("por encima de", "above"), below: L("por debajo de", "below")}], ["value", L("valor", "value"), "number"]],
  "if-device": [["output", L("equipo", "device"), "@salidas"], ["on", L("está", "is"), {true: L("prendido", "on"), false: L("apagado", "off")}]],
  switch: [["output", L("equipo", "device"), "@salidasSwitch"], ["on", "", {true: L("prender", "turn on"), false: L("apagar", "turn off")}], ["minutes", L("por min", "for min"), "number", L("0 = puntual", "0 = one-off")]],
  target: [["controller", L("ambiente", "climate"), "@controladores"], ["phase", L("fase", "phase"), "@fasesOpc"], ["day", L("día", "day"), "number"], ["night", L("noche", "night"), "number"]],
  dim: [["output", L("equipo", "device"), "@salidasAccion"], ["percent", "%", "number"], ["ramp_min", L("rampa min", "ramp min"), "number"]],
  ir: [["output", L("equipo", "device"), "@salidasAccion"], ["mode", L("modo", "mode"), {cool: L("frío", "cool"), heat: L("calor", "heat"), dry: L("seco", "dry"), fan: L("ventilar", "fan"), auto: "auto", off: L("apagar", "turn off")}], ["temp", "°C", "number"]],
  setting: [["output", L("ajuste", "setting"), "@ajustes"], ["value", L("valor", "value"), "@valoresAjuste"]],
  notify: [["text", L("mensaje", "message")]], rule: [["rule", L("regla", "rule"), "@reglas"], ["on", "", {true: L("activar", "enable"), false: L("desactivar", "disable")}]]
};

// Qué es cada tipo de evento, condición y acción, y los campos que no se explican solos ("tipo.campo").
const AYUDA_TIPO = {
  cuando: {
    time: L("Dispara la regla todos los días a la hora indicada (la de la sala).", "Fires the rule every day at the time you set (the room's time)."),
    light: L("Dispara la regla cuando las luces se prenden o se apagan; el desplazamiento la adelanta o la atrasa respecto del cambio. En luz continua de 24 horas, el encendido usa la referencia diaria de la fase; no hay apagado.", "Fires the rule when the lights turn on or off; the offset moves it earlier or later than the change. With 24-hour continuous light, turning on uses the phase's daily reference; there is no turning off."),
    sensor: L("Dispara la regla cuando un sensor cruza un valor y se queda de ese lado el tiempo indicado.", "Fires the rule when a sensor crosses a value and stays on that side for the time you set."),
    device: L("Dispara la regla cuando un equipo (una salida) pasa a prendido o apagado, lo haya cambiado quien lo haya cambiado.", "Fires the rule when a device (an output) turns on or off, whoever changed it."),
    every: L("Dispara la regla una y otra vez, cada tantos minutos.", "Fires the rule again and again, every so many minutes.")
  },
  si: {
    lights: L("Sólo sigue si las luces están prendidas (o apagadas) cuando ocurre el evento.", "It only goes on if the lights are on (or off) when the event happens."),
    phase: L("Sólo sigue si la sala está en esa fase de cultivo cuando ocurre el evento.", "It only goes on if the room is in that growth phase when the event happens."),
    between: L("Sólo sigue si la hora del evento cae dentro de ese rango.", "It only goes on if the time of the event falls within that range."),
    sensor: L("Sólo sigue si un sensor está por encima o por debajo de un valor cuando ocurre el evento.", "It only goes on if a sensor is above or below a value when the event happens."),
    device: L("Sólo sigue si un equipo está prendido o apagado cuando ocurre el evento.", "It only goes on if a device is on or off when the event happens."),
    day: L("Sólo sigue si el día del ciclo o de la fase activa cae dentro del rango indicado. El día 1 es el día de inicio. Si no hay ciclo registrado, o la fase activa no tiene fecha de inicio, no se cumple.", "It only goes on if the day of the cycle or of the active phase falls within the range you set. Day 1 is the start day. If there is no recorded cycle, or the active phase has no start date, it does not hold.")
  },
  hacer: {
    switch: L("Prende o apaga un equipo. Con minutos mantiene la orden ese tiempo; sin minutos envía una orden puntual. Para apagar un ventilador, indicar una duración: después vuelve a prenderse solo.", "Turns a device on or off. With minutes, it keeps the command for that time; without minutes, it sends a one-off command. To turn a fan off, give a duration: afterwards it turns back on by itself."),
    target: L("Cambia el objetivo de día y de noche de un ambiente, para una fase o para la que esté activa.", "Changes a climate's day and night target, for one phase or for whichever is active."),
    dim: L("Lleva un equipo regulable a un porcentaje, de una vez o con una rampa.", "Takes a dimmable device to a percentage, at once or with a ramp."),
    ir: L("Envía una orden por infrarrojo al aire acondicionado: modo y temperatura.", "Sends an infrared command to the air conditioner: mode and temperature."),
    notify: L("Envía un mensaje por Telegram cuando se dispara la regla. Se pueden incluir valores de la sala en el texto. Se configura en Ajustes.", "Sends a Telegram message when the rule fires. You can include room values in the text. It is set up in Settings."),
    rule: L("Activa o desactiva otra regla: una regla desactivada no se dispara. Dura hasta que se cambie a mano o el master reinicie.", "Enables or disables another rule: a disabled rule does not fire. It lasts until you change it or the master restarts."),
    setting: L("Cambia un ajuste de un equipo. Lo repite hasta que el equipo lo confirma, 6 veces por hora como máximo. En manual no lo cambia.", "Changes a device setting. It repeats it until the device confirms it, 6 times per hour at most. In manual mode it does not change it.")
  }
};
const AYUDA_CAMPOS = {
  "time.at": L("Hora de la sala (la que figura arriba en la pantalla).", "Room time (the one shown at the top of the screen)."),
  "sensor.key": L("Lectura que se vigila. Las opciones son las que publica la sala: punto y variable, por ejemplo clima/temp.", "Reading that is watched. The options are the ones the room publishes: point and variable, for example clima/temp."),
  "if-sensor.key": L("Lectura que se mira cuando ocurre el evento: punto y variable, por ejemplo clima/rh.", "Reading that is checked when the event happens: point and variable, for example clima/rh."),
  "every.minutes": L("Cada cuántos minutos se repite el evento; tiene que ser al menos 1.", "Every how many minutes the event repeats; it must be at least 1."),
  "between.from": L("Hora desde la que se cumple la condición.", "Time from which the condition holds."),
  "between.to": L("Hora hasta la que se cumple la condición.", "Time until which the condition holds."),
  "day.of": L("Ciclo: cuenta desde el inicio del ciclo. Fase activa: cuenta desde que empezó la fase que está activa.", "Cycle: counts from the start of the cycle. Active phase: counts from when the phase that is active began."),
  "day.from": L("Primer día del rango, de 1 a 999. El día 1 es el día de inicio. Dejar vacío si el rango no tiene inicio.", "First day of the range, from 1 to 999. Day 1 is the start day. Leave it empty if the range has no start."),
  "day.to": L("Último día del rango, incluido, de 1 a 999. Dejar vacío si el rango no tiene fin.", "Last day of the range, included, from 1 to 999. Leave it empty if the range has no end."),
  "target.controller": L("Ambiente cuyo objetivo se cambia.", "Climate whose target is changed."),
  "target.phase": L("Fase a la que se le cambia el objetivo. Sin elegir, la fase activa en ese momento.", "Phase whose target is changed. If none is picked, the phase active at that moment."),
  "target.day": L("Nuevo objetivo de día, en la unidad de lo que mira el ambiente (°C, % o kPa).", "New day target, in the unit of what the climate watches (°C, % or kPa)."),
  "target.night": L("Nuevo objetivo de noche, en la unidad de lo que mira el ambiente (°C, % o kPa).", "New night target, in the unit of what the climate watches (°C, % or kPa)."),
  "dim.percent": L("Nivel al que se lleva el equipo, un entero de 1 a 100\u00a0%.", "Level the device is taken to, an integer from 1 to 100 %."),
  "dim.ramp_min": L("Minutos que tarda en llegar al nivel nuevo. Con 0 cambia de inmediato.", "Minutes it takes to reach the new level. With 0, it changes at once."),
  "ir.mode": L("Modo que se envía al aire: frío, calor, seco, ventilar, auto o apagado.", "Mode the air conditioner is sent with: cool, heat, dry, fan, auto or off."),
  "ir.temp": L("Temperatura pedida al aire, de 5 a 40\u00a0°C.", "Temperature asked of the air conditioner, from 5 to 40 °C."),
  "notify.text": L("Lo que llega por Telegram. {hora} pone la hora (HH:MM) y {punto/variable}, una lectura, por ejemplo {clima/temp}: sale con coma y unidad (24,5\u00a0°C), o — si no hay dato. El mismo texto no se repite dentro de 10\u00a0min: el segundo queda «(silenciado)» aunque el valor haya cambiado.", "What arrives by Telegram. {hora} puts the time (HH:MM) and {punto/variable}, a reading, for example {clima/temp}: it comes out with a decimal comma and the unit (24,5 °C), or — if there is no data. The same text is not repeated within 10 min: the second one shows «(silenciado)» even if the value changed."),
  "rule.rule": L("Regla que se activa o se desactiva.", "Rule that is enabled or disabled.")
};

// Límites de los números de una regla, por "tipo.campo" (lo que no figura acá no se valida).
// Límite del texto de un aviso en bytes, el del servidor (config_json.cpp:982). Lo usan el validador y el contador.
const AVISO_MAX = 512;
const VALIDAR = {
  "notify.text": (text, input) => !text ? L('"Hacer" avisar: falta el texto', '"Do" notify: the text is missing') : new TextEncoder().encode(input.value).length > AVISO_MAX ? L("El aviso supera ", "The alert goes over ") + AVISO_MAX + " bytes" : null,
  "light.offset_min": RULE.varias(RULE.entre(-720, 720, "\u00a0min"), (n) => n === null || Number.isInteger(n) ? null : L("Usar minutos enteros", "Use whole minutes")),
  "sensor.value": RULE.requerido(L("Falta el valor", "The value is missing")), "if-sensor.value": RULE.requerido(L("Falta el valor", "The value is missing")),
  "sensor.sustain_min": RULE.noNegativo(L("Los minutos no pueden ser negativos", "The minutes cannot be negative")),
  "every.minutes": RULE.varias(RULE.requerido(L("Falta cada cuántos minutos", "The interval in minutes is missing")), RULE.mayorQue(0, L("Tiene que ser al menos 1 minuto", "It must be at least 1 minute"))),
  "switch.minutes": RULE.noNegativo(L("Los minutos no pueden ser negativos", "The minutes cannot be negative")),
  "switch.minutes.co2": RULE.varias(RULE.requerido(L("Ingresar cuántos minutos para CO₂", "Enter how many minutes for CO₂")), RULE.mayorQue(0, L("Los minutos tienen que ser mayores que 0", "The minutes must be greater than 0")), RULE.entre(0, 5, " min")),
  "dim.percent": RULE.varias(RULE.entre(1, 100, "\u00a0%"), (n) => n !== null && !Number.isInteger(n) ? L("Usar un porcentaje entero", "Use a whole percentage") : null), "dim.ramp_min": RULE.noNegativo(L("La rampa no puede ser negativa", "The ramp cannot be negative")),
  "ir.temp": RULE.entre(5, 40, " °C"),
  "setting.output": (clave) => clave ? null : L("Elegir el ajuste", "Choose the setting"),
  "setting.value": (valor) => valor ? null : L("Elegir el valor", "Choose the value"),
  "day.from": RULE.varias(RULE.entre(1, 999), (n) => n === null || Number.isInteger(n) ? null : L("Usar un día entero", "Use a whole day")),
  "day.to": RULE.varias(RULE.entre(1, 999), (n) => n === null || Number.isInteger(n) ? null : L("Usar un día entero", "Use a whole day"))
};

// Lo que hay en la sala para elegir en las reglas: se carga al abrir la pantalla. Un valor guardado que ya no
// está en la lista sigue a la vista (marcado) para que guardar no lo borre en silencio.
let CTX = {telegram: true, salidas: [], sensores: [], controladores: [], fases: [], reglas: [], ventiladores: new Set(), binarios: new Map(), dimmables: new Set(), aires: new Set(), ajustes: []};
// Sensor binario (0/1) del equipo: una puerta se abre o se cierra; el resto se prende o se apaga. La regla lo guarda como umbral 0,5.
const binario = (k) => CTX.binarios.has(k);
const rotulosBinario = (k) => CTX.binarios.get(k) === "puerta" ? {above: L("se abre", "opens"), below: L("se cierra", "closes")} : {above: L("se prende", "turns on"), below: L("se apaga", "turns off")};
// "clima/temp" se lee "Clima · Temperatura"; si dos sensores darían el mismo nombre, el segundo lleva su clave para distinguirlos.
function nombresSensores(claves) {
  const lugares = [...new Set(claves.map(lugarDe))], vistos = new Map(), out = new Map();
  for (const k of claves) {
    const n = (lugarDe(k) ? nombrePunto(lugarDe(k), lugares) + " · " : "") + nombreMedicion(k);
    vistos.set(n, (vistos.get(n) || 0) + 1);
    out.set(k, n);
  }
  for (const [k, n] of out) if (vistos.get(n) > 1) out.set(k, n + " (" + k + ")");
  return out;
}
function quitarClave(nombre, k) {
  const sufijo = " (" + k + ")";
  return nombre && nombre.endsWith(sufijo) ? nombre.slice(0, -sufijo.length) : (nombre || "");
}
function nombreHumanoSensor(k) {
  if (!k) return L("el sensor", "the sensor");
  return quitarClave(nombresSensores([k, ...(CTX.sensores || [])]).get(k), k) || L("el sensor", "the sensor");
}
function nombreHumanoSalida(k) {
  if (!k) return L("la salida", "the output");
  return nombresSalidas([...new Set([k, ...(CTX.salidas || [])])].map((key) => ({key}))).get(k) || L("la salida", "the output");
}
const salidasDeAccion = (a) => a.group ? (CTX.grupos?.get(a.group) || []) : [a.output];
function selectorSalidaSwitch(value, group) {
  const s = pick("salidasAccion", group ? "" : value), grupos = new Map(CTX.grupos || []);
  const miembros = new Set([...grupos.values()].flat());
  for (const o of [...s.options]) if (miembros.has(o.value) && (group || o.value !== value)) o.remove();
  if (group && !grupos.has(group)) grupos.set(group, []);
  const usados = new Set([...s.options].map((o) => o.value));
  for (const [titulo, salidas] of grupos) {
    // Sólo es un valor del DOM. El JSON guarda {group: título}, nunca este valor ni claves de miembros.
    let key = "@grupo:" + titulo;
    while (usados.has(key)) key = "@" + key;
    usados.add(key);
    const cantidad = salidas.length === 1 ? L("1 salida", "1 output") : salidas.length + L(" salidas", " outputs");
    s.append(h("option", {value: key, "data-group": titulo, selected: group === titulo}, titulo + (salidas.length ? " (" + cantidad + ")" : L(" (sin salidas)", " (no outputs)"))));
  }
  return s;
}
// Un ajuste se nombra como en la página de su equipo; uno sin entrada acá, con el nombre que publica.
const NOMBRE_AJUSTE = {"select/Ventilador": {nombre: L("Velocidad del ventilador", "Fan speed"), valor: (v) => rotuloVentilador(v)}};
const ajusteDe = (a, contexto = CTX) => (contexto.ajustes || []).find((x) => x.output === a.output && x.entity === a.entity);
const nombreAjuste = (a) => nombreHumanoSalida(a.output) + " · " + (NOMBRE_AJUSTE[a.entity]?.nombre || ajusteDe(a)?.name || String(a.entity || "").replace(/^[^/]*\//, ""));
const valorAjuste = (a, valor = a.value) => valor && NOMBRE_AJUSTE[a.entity] ? NOMBRE_AJUSTE[a.entity].valor(valor) : valor;
// Sin opciones publicadas (el nodo está callado) no se sabe: no es una falta.
const opcionAusente = (a, contexto = CTX) => { const x = a.kind === "setting" && a.value && ajusteDe(a, contexto); return !!x && !x.options.includes(a.value); };
const tiposDeAccion = (a) => CTX.ajustes?.length || a.kind === "setting" ? DO : Object.fromEntries(Object.entries(DO).filter(([k]) => k !== "setting"));
function selectorAjuste(a) {
  const lista = [...(CTX.ajustes || [])];
  if (a.output && a.entity && !ajusteDe(a)) lista.push({output: a.output, entity: a.entity});
  // Si hay uno solo no hay nada que elegir.
  if (!a.entity && lista.length === 1) Object.assign(a, {output: lista[0].output, entity: lista[0].entity});
  return h("select", {}, h("option", {value: ""}, L("— Elegir —", "— Pick —")), ...lista.map((x) =>
    h("option", {value: x.output + " " + x.entity, "data-output": x.output, "data-entity": x.entity, selected: x.output === a.output && x.entity === a.entity}, nombreAjuste(x))));
}
function selectorValorAjuste(a) {
  const opts = Object.assign(Object.create(null), {"": L("— Elegir —", "— Pick —")});
  for (const o of ajusteDe(a)?.options || []) opts[o] = valorAjuste(a, o);
  const v = String(a.value ?? "");
  if (!Object.hasOwn(opts, v)) opts[v] = valorAjuste(a, v) + (opcionAusente(a) ? L(" (no existe)", " (does not exist)") : "");
  return select(opts, v);
}
function esSenalTecnica(k) {
  const v = variableDe(k);
  return k.endsWith("_duty") || v === "rssi" || v === "wifi" || v === "uptime" || /wifi|rssi/i.test(k);
}
function selectorSensor(value) {
  const elegido = String(value ?? "");
  const claves = [...CTX.sensores];
  if (elegido && !claves.includes(elegido)) claves.push(elegido);
  const nombres = nombresSensores(claves), lugares = claves.map(lugarDe);
  const grupos = new Map(), tecnicas = [];
  const tecnico = L("Avanzado", "Advanced");
  for (const k of claves) {
    if (esSenalTecnica(k)) { tecnicas.push(k); continue; }
    const g = lugarDe(k) ? nombrePunto(lugarDe(k), lugares) : L("Sueltos", "Unplaced");
    if (!grupos.has(g)) grupos.set(g, []);
    grupos.get(g).push(k);
  }
  if (tecnicas.length) grupos.set(tecnico, tecnicas);
  const s = h("select", {}, h("option", {value: ""}, L("— Elegir —", "— Pick —")));
  for (const [g, ks] of grupos) {
    const og = h("optgroup", {label: g});
    for (const k of ks) {
      const falta = !CTX.sensores.includes(k);
      const texto = (falta ? quitarClave(nombres.get(k), k) : nombres.get(k)) + (falta ? L(" (no existe)", " (does not exist)") : "");
      og.append(h("option", {value: k, selected: k === elegido}, texto));
    }
    s.append(og);
  }
  return s;
}
function pick(list, value, group) {
  if (list === "salidasSwitch") return selectorSalidaSwitch(value, group);
  if (list === "sensores") return selectorSensor(value);
  const opts = Object.assign(Object.create(null), list === "fasesOpc" ? {"": L("La fase activa", "The active phase")} : {"": L("— Elegir —", "— Pick —")});
  // Sensores y salidas con su nombre visible, como en Estado.
  const nombres = list === "salidas" || list === "salidasAccion" ? nombresSalidas(CTX[list].map((key) => ({key}))) : null;
  for (const v of CTX[list === "fasesOpc" ? "fases" : list]) opts[v] = nombres ? nombres.get(v) : list === "fases" || list === "fasesOpc" ? nombreFase(v) : list === "controladores" && CTX.nombresControl ? CTX.nombresControl.get(v) || v : v;
  const v = String(value ?? "");
  if (!Object.hasOwn(opts, v)) {
    const humano = list === "salidas" || list === "salidasAccion" ? nombreHumanoSalida(v)
      : list === "controladores" ? ((CTX.nombresControl && CTX.nombresControl.get(v)) || L("el ambiente", "the climate")) : "";
    opts[v] = (humano || v) + L(" (no existe)", " (does not exist)");
  }
  return select(opts, v);
}
// Lo que le falta a la regla para funcionar. No mira si hay lectura ahora, ni reescribe las claves.
function problemasRegla(datos, contexto = CTX, claves = null) {
  const falta = [];
  const sensorAusente = (k) => { if (k && !(contexto.sensores || []).includes(k)) falta.push(nombreHumanoSensor(k)); };
  const salidaAusente = (k) => {
    if (!k || (contexto.salidas || []).includes(k)) return false;
    falta.push(nombreHumanoSalida(k));
    claves?.push(k);
    return true;
  };
  const faseAusente = (k) => { if (k && Array.isArray(contexto.fases) && !contexto.fases.includes(k)) falta.push(nombreFase(k)); };
  const w = datos.when || {};
  if (w.kind === "sensor") sensorAusente(w.key);
  if (w.kind === "device") salidaAusente(w.output);
  for (const c of datos.if || []) {
    if (c.kind === "sensor") sensorAusente(c.key);
    if (c.kind === "device") salidaAusente(c.output);
    if (c.kind === "phase") faseAusente(c.phase);
  }
  for (const a of datos.do || []) {
    if (a.kind === "switch") {
      if (a.group) { if (!contexto.grupos?.get(a.group)?.length) falta.push(a.group + L(" (sin salidas)", " (no outputs)")); }
      else salidaAusente(a.output);
    }
    else if (a.kind === "dim") {
      if (!salidaAusente(a.output) && a.output && !contexto.dimmables?.has(a.output))
        falta.push(L("regular intensidad en ", "set intensity on ") + nombreHumanoSalida(a.output));
    } else if (a.kind === "ir") {
      if (!salidaAusente(a.output) && a.output && !contexto.aires?.has(a.output))
        falta.push(L("controlar aire acondicionado en ", "control air conditioner on ") + nombreHumanoSalida(a.output));
    } else if (a.kind === "setting") {
      if (!salidaAusente(a.output) && opcionAusente(a, contexto)) falta.push(nombreAjuste(a) + " " + valorAjuste(a));
    } else if (a.kind === "target" && a.controller && contexto.controladores && !contexto.controladores.includes(a.controller))
      falta.push(contexto.nombresControl?.get(a.controller) || L("el ambiente", "the climate"));
    if (a.kind === "target") faseAusente(a.phase);
  }
  return falta;
}

// Lo de "Avisar por Telegram" que no es un campo: si Telegram no está configurado lo dice, y Probar manda ese texto ya.
function avisoTelegram(textoInput) {
  const estado = h("p", {class: "mute", role: "status"});
  const boton = h("button", {class: "ghost chico", type: "button"}, L("Probar", "Test"));
  boton.addEventListener("click", async () => {
    const texto = textoInput() ? textoInput().value.trim() : "";
    if (!texto) { estado.textContent = L("Escribir el mensaje para probarlo.", "Write the message to test it."); return; }
    const t0 = Date.now(), gen = generation;
    boton.disabled = true;
    estado.textContent = L("Probando…", "Testing…");
    try {
      await api("telegram/test", {text: texto});
      const dicho = await tgResultado(gen, t0);
      if (dicho !== null) estado.textContent = dicho;
    } catch (e) { estado.textContent = e.message; }
    finally { boton.disabled = false; }
  });
  // Cuenta en bytes, como el servidor; pasado el límite se marca en warn y el validador del campo no deja guardar.
  const cuenta = h("span", {class: "aviso-cuenta"});
  const contar = () => { const input = textoInput(), n = input ? new TextEncoder().encode(input.value).length : 0; cuenta.textContent = n + "/" + AVISO_MAX; cuenta.classList.toggle("warn", n > AVISO_MAX); };
  if (textoInput()) textoInput().addEventListener("input", contar);
  contar();
  return h("div", {class: "aviso-telegram"},
    CTX.telegram ? null : h("p", {class: "notice telegram-falta"}, L("Telegram no está configurado: el aviso no va a salir. ", "Telegram is not set up: the alert will not go out. "), h("a", {class: "btn ghost chico", href: "#ajustes"}, L("Configurarlo en Ajustes", "Set it up in Settings"))),
    h("div", {class: "row"}, boton, cuenta), estado);
}
const ROTULO_TIPO = {cuando: L("Evento", "Event"), si: L("Condición", "Condition"), hacer: L("Tipo de acción", "Action type")};
function partEditor(obj, kinds, prefix, onRemove, v, rol, mover) {
  const box = h("div", {class: "sub"});
  // ↑/↓ sólo en las acciones de Hacer (mover != null): reordenan en el padre, que decide cuál puede subir o bajar.
  const flechas = mover ? {subir: h("button", {type: "button", class: "ghost chico icono-orden", "aria-label": L("Subir acción", "Move action up"), onclick: () => mover(-1)}, "↑"), bajar: h("button", {type: "button", class: "ghost chico icono-orden", "aria-label": L("Bajar acción", "Move action down"), onclick: () => mover(1)}, "↓")} : null;
  const quitar = onRemove ? quitarBoton(rol === "si" ? L("Quitar condición", "Remove condition") : L("Quitar acción", "Remove action"), onRemove, {compacto: true}) : null;
  const kind = select(cap(kinds), obj.kind);
  const inputs = {};
  const render = () => {
    obj.kind = kind.value;
    const nombre = (prefix && FIELDS[prefix + obj.kind]) ? prefix + obj.kind : obj.kind;
    const spec = FIELDS[nombre] || [];
    let controlNivel;
    const filas = {}, els = spec.map(([k, label, type, placeholder]) => {
      let input;
      const lista = typeof type === "string" && type[0] === "@" ? type.slice(1) : null;
      if (type === "checkbox") input = h("input", {type: "checkbox", checked: obj[k] === true});
      else if (lista === "ajustes") input = selectorAjuste(obj);
      else if (lista === "valoresAjuste") input = selectorValorAjuste(obj);
      else if (lista) input = pick(lista, obj[k], obj.kind === "switch" ? obj.group : undefined);
      else if (type && typeof type === "object") input = select(cap(type), String(obj[k] ?? Object.keys(type)[0]));
      else input = h("input", {type: type === "number" ? "number" : type === "time" ? "time" : "text", step: "any", value: obj[k] ?? "", placeholder: placeholder || null});
      inputs[k] = [input, lista ? "text" : type];
      if (v && VALIDAR[nombre + "." + k]) {
        const regla = nombre === "switch" && k === "minutes" ? RULE.varias(VALIDAR["switch.minutes"],
          (n) => inputs.on[0].value === "false" && CTX.ventiladores.has(inputs.output[0].value) && !(n > 0)
            ? L("Para apagar un ventilador, indicar una duración mayor que 0; después vuelve a prenderse solo", "To turn a fan off, give a duration greater than 0; afterwards it turns back on by itself") : null,
          (n) => inputs.on[0].value !== "false" && CTX.co2.has(inputs.output[0].value) ? VALIDAR["switch.minutes.co2"](n) : null) : VALIDAR[nombre + "." + k];
        v.check(input, regla, {text: type !== "number"});
      }
      const f = nombre === "dim" && k === "percent" ? (controlNivel = campoNivelLuz(input, label, AYUDA_CAMPOS["dim.percent"])).el
        : type === "checkbox" ? h("label", {class: "chk"}, input, label)
        : field(label || (k === "compare" ? L("Comparación", "Comparison") : k === "on" ? L("Acción", "Action") : L("Tipo", "Type")), input, AYUDA_CAMPOS[nombre + "." + k]);
      if (lista) f.className = "wide";
      if (lista === "sensores") {
        const buscar = h("input", {type: "search", class: "buscar-sensor", placeholder: L("Buscar por equipo o magnitud", "Search by device or magnitude"), "aria-label": L("Buscar sensor", "Search sensor")});
        const filtrar = () => {
          const q = buscar.value.trim().toLowerCase();
          for (const og of input.querySelectorAll("optgroup")) {
            let alguno = false;
            for (const o of og.querySelectorAll("option")) {
              const coincide = !q || o.selected || o.textContent.toLowerCase().includes(q) || (og.label || "").toLowerCase().includes(q);
              o.hidden = !coincide;
              if (coincide) alguno = true;
            }
            og.hidden = !alguno;
          }
        };
        buscar.addEventListener("input", filtrar);
        input.after(buscar);
      }
      filas[k] = f;
      return f;
    });
    if (controlNivel) {
      const ajustarNivel = () => {
        inputs.percent[0].disabled = !CTX.dimmables.has(inputs.output[0].value);
        controlNivel.refrescar();
        if (v && box.isConnected) v.refresh();
      };
      inputs.output[0].addEventListener("change", ajustarNivel);
      ajustarNivel();
    }
    if (v && obj.kind === "switch") {
      for (const key of ["output", "on"]) for (const ev of ["input", "change"]) inputs[key][0].addEventListener(ev, () => v.refresh());
    }
    if (obj.kind === "setting") inputs.output[0].addEventListener("change", () => {  // otro ajuste, otras opciones
      const elegido = inputs.output[0].selectedOptions[0].dataset;
      Object.assign(obj, {output: elegido.output || "", entity: elegido.entity || "", value: ""});
      render();
    });
    if (obj.kind === "between") {
      const from = inputs.from[0], to = inputs.to[0], full = inputs.all_day[0];
      const showFull = () => { if (full.checked) from.value = to.value = "00:00"; from.disabled = to.disabled = full.checked; if (v && box.isConnected) v.refresh(); };
      if (v) for (const input of [from, to]) v.check(input, (text) => !text ? L("Falta la hora", "The time is missing") : !full.checked && from.value === to.value ? L("Elegir todo el día o ingresar dos horas distintas", "Pick all day or enter two different times") : null, {text: true});
      full.addEventListener("change", showFull);
      showFull();
    }
    if (nombre === "sensor") {  // el "Cuando" de sensor; el "Si" de sensor (if-sensor) no tiene sostenido
      // Con la rampa de luces el sostenido lo pone el master: los minutos no aplican.
      const ramp = inputs.sustain_ramp[0], min = inputs.sustain_min[0];
      const showRamp = () => { min.disabled = ramp.checked; if (v && box.isConnected) v.refresh(); };
      ramp.addEventListener("change", showRamp);
      showRamp();
    }
    if (nombre === "sensor" || nombre === "if-sensor") {
      // Binario: el selector dice se abre / se cierra (o se prende / se apaga) y el valor numérico no aplica; collect() guarda 0,5.
      const clave = inputs.key[0], cmp = inputs.compare[0], rotulos = new Map([...cmp.options].map((o) => [o.value, o.textContent]));
      const ajustar = () => {
        const bin = binario(clave.value);
        for (const o of cmp.options) o.textContent = bin ? rotulosBinario(clave.value)[o.value] : rotulos.get(o.value);
        filas.value.hidden = bin;
        const unidad = VARS[variableDe(clave.value)]?.unidad;
        filas.value.querySelector("label").firstChild.textContent = L("Valor", "Value") + (unidad ? " (" + unidad + ")" : "");
        if (v && box.isConnected) v.refresh();
      };
      clave.addEventListener("change", ajustar);
      ajustar();
    }
    if (obj.kind === "day" && v) {
      // Desde o hasta: al menos uno, y desde no mayor que hasta.
      const desde = inputs.from[0], hasta = inputs.to[0];
      const falta = (otro) => (n) => n === null && otro.value.trim() === "" ? L("Ingresar desde o hasta el día", "Enter the from day or the to day") : null;
      v.check(desde, RULE.varias(falta(hasta), (n) => n !== null && hasta.value.trim() !== "" && n > Number(hasta.value) ? L("Desde tiene que ser menor o igual que hasta", "From must be less than or equal to To") : null));
      v.check(hasta, falta(desde));
    }
    if (obj.kind === "notify") {
      filas.text.classList.add("wide");
      filas.text.append(avisoTelegram(() => inputs.text?.[0]));
    }
    if (obj.kind === "switch") filas.output.classList.add("wide");
    box.replaceChildren(
      h("div", {class: "bloque-cabecera"}, field(ROTULO_TIPO[rol], kind, AYUDA_TIPO[rol][obj.kind]),
        flechas || quitar ? h("div", {class: "bloque-acciones"}, flechas?.subir, flechas?.bajar, quitar) : null),
      h("div", {class: obj.kind === "switch" ? "grid2 regla-accion-par" : "gridx"}, els));
    if (v && box.isConnected) v.refresh();
  };
  kind.addEventListener("change", () => { for (const k of Object.keys(inputs)) delete inputs[k]; render(); });
  render();
  const collect = () => {
    const out = {kind: kind.value};
    for (const [k, [input, type]] of Object.entries(inputs)) {
      let v = input.value;
      if (type === "checkbox") v = input.checked;
      else if (type === "number") v = v === "" ? null : Number(v);
      else if (v === "true" || v === "false") v = v === "true";
      out[k] = v;
    }
    if (inputs.key && inputs.value && binario(out.key)) out.value = 0.5;
    const group = kind.value === "switch" ? inputs.output[0].selectedOptions[0]?.dataset.group : undefined;
    if (group !== undefined) { out.group = group; delete out.output; }
    if (kind.value === "setting") {
      const {output = "", entity = ""} = inputs.output[0].selectedOptions[0]?.dataset || {};
      Object.assign(out, {output, entity});
    }
    return out;
  };
  return {el: box, collect, flechas};
}

