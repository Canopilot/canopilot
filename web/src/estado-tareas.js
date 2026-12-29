// Guardar una tarea sólo persiste. Al ejecutar se verifica lo que mostraba la tarjeta.
let editarTareaId = null, tareaEditorAbierto = false, revisionEditorTarea = 0;
// El editor siembra sus borradores con los valores de partida: hay cambios sólo si un borrador difiere de su semilla.
const semillasTarea = {};
const tareaSucia = () => Object.keys(drafts).some((k) => k.startsWith("tarea:") && drafts[k] !== (semillasTarea[k] ?? ""));
let tasksLoaded = false, tasksSnapshot = [], tasksError = null, savingTasks = false;
const canonTareas = (v) => Array.isArray(v) ? v.map(canonTareas) : v && typeof v === "object"
  ? Object.fromEntries(Object.keys(v).sort().map((k) => [k, canonTareas(v[k])])) : v;
const mismasTareas = (a, b) => JSON.stringify(canonTareas(a)) === JSON.stringify(canonTareas(b));
const borradorDuracionTarea = (task) => "tarea-run:" + task.id;
async function leerTareas() {
  const data = await api("tasks");
  if (!Array.isArray(data.tasks)) throw new Error(L("El master no devolvió una lista de tareas.", "The master did not return a task list."));
  tasksSnapshot = data.tasks;
  tasksError = null; tasksLoaded = true;
  return tasksSnapshot;
}
// Guarda la lista completa en el master; si la respuesta se pierde, relee y compara antes de dar el guardado por hecho.
async function persistirTareas(mias) {
  const base = tasksSnapshot, tasks = fusionarPorId(base, mias, await leerTareas());
  try {
    const saved = await api("tasks", {tasks});
    tasksSnapshot = Array.isArray(saved.tasks) ? saved.tasks : tasks;
    tasksError = null; tasksLoaded = true;
    return true;
  } catch (postError) {
    try {
      if (mismasTareas(await leerTareas(), tasks)) return true;
      toast(L("La lista leída del master no coincide; revisar el borrador antes de reintentar.", "The list read from the master does not match; check the draft before retrying."));
      return false;
    } catch (getError) {
      tasksError = getError; tasksLoaded = true;
      throw postError;
    }
  }
}
async function recargarTareas(draw) {
  try { await leerTareas(); }
  catch (e) { tasksError = e; tasksLoaded = true; }
  await draw();
}
async function guardarTareas(tasks, draw) {
  if (savingTasks) return false;
  savingTasks = true;
  let confirmado = false;
  try { confirmado = await persistirTareas(tasks); return confirmado; }
  finally { savingTasks = false; if (!confirmado) await draw(); }
}
// Lo que va a hacer la tarea, antes de Ejecutar: «apaga Ventiladores · 9999 min».
function textoTarea(task) {
  const body = task?.body && typeof task.body === "object" ? task.body : {};
  if (task?.path === "irrigate") {
    const cuanto = body.seconds !== undefined ? body.seconds + " s" : body.ml !== undefined ? body.ml + " ml" : "";
    return L("riega zona ", "irrigates zone ") + (body.zone ?? "") + (cuanto ? " · " + cuanto : "");
  }
  const nombre = nombreSalidaVisible(body.output) || body.output || L("salida", "output");
  const accion = body.on === false ? L("apaga ", "turns off ") : L("prende ", "turns on ");
  const plazo = Number.isFinite(Number(body.minutes)) ? " · " + body.minutes + " min" : "";
  return accion + nombre + plazo;
}
async function confirmarPlazoLargo(ancla, path, body) {
  const larga = path === "irrigate" ? Number(body?.seconds) > 86400 || Number(body?.minutes) > 1440 : Number(body?.minutes) > 1440;
  if (!larga) return true;
  return confirmarAqui(ancla, L("Esta tarea dura más de un día. ¿Ejecutarla de todos modos?", "This task lasts more than a day. Run it anyway?"),
    L("Ejecutar igual", "Run anyway"), ancla.closest(".atajos") || ancla);
}
const faltaSalidaTarea = (task, outputs) => task.path === "manual" && !!task.body?.output && !outputs.some((o) => o.key === task.body.output);
// La primera versión de Atajos guardaba el ícono de tarea dentro del cuerpo.
const iconoElegidoTarea = (task) => iconoGuardado(task?.icon ?? task?.body?.icon);

function nuevoIdTarea() {
  return globalThis.crypto?.randomUUID?.() || "tarea-" + Date.now().toString(36) + Math.random().toString(36).slice(2);
}
function botonEjecutarTarea(outputs, task, label, draw, override) {
  const key = "task:" + task.id;
  const boton = orderButton(key, task.review === true ? L("Revisar", "Review") : label, async () => {
    if (pendingOrders.has(key)) return;
    lockOrder(key, true);
    try { await ejecutarTareaGuardada(outputs, task, override?.value || "", draw, boton); }
    finally { lockOrder(key, false); }
  });
  if (task.review === true) { boton._bloqueo = true; boton.disabled = true; boton.title = L("Cambió la función de su salida. Editar y guardar la tarea para revisarla.", "Its output changed role. Edit and save the task to review it."); }
  return boton;
}
// El master publica el manual de una salida, pero no el id de la tarea que lo pidió.
const tareasEnMarcha = new Map();
function tareaManualEnMarcha(id, output) {
  const curso = tareasEnMarcha.get(id);
  if (!curso || curso.until <= Date.now() || manualHistory.get(curso.key)?.body !== curso.body ||
      output?.key !== curso.key || !output.manual || !(output.manual_remaining_s > 0)) return null;
  const cmd = output.manual_cmd;
  if (cmd?.on !== curso.body.on || (curso.body.mode ?? null) !== (cmd.mode ?? null) ||
      (curso.body.temp ?? null) !== (cmd.temp ?? null) || (curso.body.level ?? null) !== (cmd.level ?? null)) return null;
  const hasta = Date.now() + output.manual_remaining_s * 1000;
  // El plazo del master arranca entre el pedido y el acuse. Se tolera el redondeo de /state a segundos.
  return hasta >= curso.desde - 1000 && hasta <= curso.until + 2000 ? curso : null;
}
async function deshacerTarea(id, curso, draw, verificar = false) {
  if (pendingOrders.has(curso.key)) return;
  lockOrder(curso.key, true);
  try {
    if (verificar) {
      const s = await api("state");
      if (tareaManualEnMarcha(id, s.outputs.find((o) => o.key === curso.key)) !== curso) {
        tareasEnMarcha.delete(id);
        toast(L("La tarea ya no controla esa salida.", "The task no longer controls that output."));
        return;
      }
    }
    await curso.undo();
    tareasEnMarcha.delete(id);
    toast(L("Orden deshecha", "Command undone"));
  } catch (e) { toast(e.message); }
  finally { lockOrder(curso.key, false); await draw(); }
}
async function ejecutarTareaGuardada(outputs, task, override, draw, ancla) {
  const revisar = async () => {
    try { return (await leerTareas()).find((t) => t?.id === task.id) ?? null; }
    catch { toast(L("No se pudo revalidar la tarea: no se ejecutó.", "I could not revalidate the task: I did not run it.")); }
  };
  const refrescar = async (vigente) => {
    delete drafts[borradorDuracionTarea(task)];
    toast(vigente ? L("La tarea cambió. Volver a tocar Ejecutar para usar la versión actual.", "The task changed. Tap Run again to use the current version.")
      : L("Esa tarea ya no está: no se ejecutó.", "That task is no longer there: I did not run it."));
    await draw();
  };
  const vigente = await revisar();
  if (vigente === undefined) return;
  if (vigente?.review === true) { toast(L("Revisar y guardar esta tarea antes de ejecutarla: cambió la función de su salida.", "Review and save this task before running it: its output changed role.")); await draw(); return; }
  if (!mismasTareas(task, vigente)) return refrescar(vigente);
  // También puede cambiar después de esta lectura. El master compara al admitir el pedido.
  const onError = async (e) => {
    if (e.status !== 409 || e.campo !== "task") return false;
    const actual = await revisar();
    if (actual !== undefined) await refrescar(actual);
    return true;
  };
  const body = {...task.body};
  const pedido = {task};
  if (task.path === "irrigate") {
    if (!(await confirmarPlazoLargo(ancla, task.path, body))) return;
    return order("riego", "tasks/run", pedido, null, draw, L("Riego pedido", "Irrigation requested"), null, onError);
  }
  const mins = override.trim() === "" ? Number(body.minutes) : Number(override);
  if (!Number.isFinite(mins) || !Number.isInteger(mins) || mins < 1 || mins > 10080) {
    toast(L("Para ejecutar, indicar una duración entera entre 1 y 10080 minutos.", "To run it, enter a whole duration between 1 and 10080 minutes.")); return;
  }
  if (task.path !== "manual" || typeof body.output !== "string" || !body.output || typeof body.on !== "boolean") {
    toast(L("La tarea manual guardada no tiene una salida y acción válidas.", "The saved manual task does not have a valid output and action.")); return;
  }
  const o = outputs.find((item) => item.key === body.output);
  if (!o) { toast(L("La salida de esta tarea ya no está publicada en esta sala.", "This task's output is no longer published in this room.")); return; }
  if (o.climate && body.on && (!['cool', 'heat'].includes(body.mode) || !Number.isFinite(Number(body.temp)) || Number(body.temp) < 5 || Number(body.temp) > 40)) {
    toast(L("La tarea del aire necesita modo frío/calor y temperatura entre 5 y 40\u00a0°C.", "The air conditioner task needs cool/heat mode and a temperature between 5 and 40 °C.")); return;
  }
  if (body.on && o.co2 && mins > 5) {
    toast(L("CO₂: el manual no pasa de 5 min.", "CO₂: manual on does not go past 5 min."));
    return;
  }
  body.minutes = mins;
  if (!(await confirmarPlazoLargo(ancla, task.path, body))) return;
  if (override.trim() !== "") pedido.minutes = mins;
  const prev = manualPrevio(o), undo = () => restaurarManual(o, prev), duracion = mins * 60000;
  const desde = Date.now() + duracion;
  return order(o.key, "tasks/run", pedido, undo, draw, L("Tarea pedida · Deshacer restaura el control anterior", "Task requested · Undo restores the previous control"),
    () => {
      const until = Date.now() + duracion;
      manualHistory.set(o.key, {body, until});
      // El Deshacer también queda en la fila mientras la tarea corre; el toast dura 6 s.
      tareasEnMarcha.set(task.id, {key: o.key, body, desde, until, undo});
    }, onError);
}

function tareasGuardadasCard(s, tasks, error, saving, draw, reloadTasks, devices = []) {
  const outputs = salidasConRoles(s, devices).outputs.filter((o) => o && typeof o.key === "string" && o.key.length > 0);
  const id = editarTareaId || "nueva";
  const prefijo = "tarea:" + id + ":";
  const clavesBorrador = () => Object.keys(drafts).filter((k) => k.startsWith(prefijo));
  const existente = (tasks || []).find((t) => t.id === editarTareaId);
  const inicial = (clave, valor) => {
    const k = prefijo + clave;
    if (drafts[k] === undefined && valor !== undefined && valor !== null) drafts[k] = semillasTarea[k] = String(valor);
    return k;
  };
  const nombre = kept(inicial("nombre", existente?.name || ""), text(existente?.name || "", L("Ej.: Ventilar 10\u00a0min", "E.g.: Ventilate 10 min")));
  const minutos = kept(inicial("minutos", existente ? (existente.body?.minutes ?? "") : 30), h("input", {type: "number", min: 1, max: 10080, step: 1}));
  const salidaPerdida = existente && faltaSalidaTarea(existente, outputs);
  const salidaInicial = salidaPerdida ? "" : existente?.body?.output || outputs[0]?.key || "";
  const nombresDeSalidas = nombresDeSalidasPorRol(outputs, devices);
  const opcionesSalidas = Object.fromEntries(outputs.map((o) => [o.key, nombresDeSalidas.get(o.key) || o.key]));
  const salida = kept(inicial("salida", salidaInicial), select(salidaPerdida
    ? {"": L("Elegir una salida sustituta…", "Choose a replacement output…"), ...opcionesSalidas} : opcionesSalidas, salidaInicial));
  if (salidaPerdida) salida.dataset.taskReplacement = "";
  const output = outputs.find((o) => o.key === salida.value);
  const accionInicial = existente?.body?.on === false ? "off" : existente?.body?.mode || (output?.climate ? "cool" : "on");
  const acciones = output?.climate ? {cool: L("Frío", "Cool"), heat: L("Calor", "Heat"), off: L("Apagar", "Turn off")} : {on: L("Prender", "Turn on"), off: L("Apagar", "Turn off")};
  const accion = kept(inicial("accion", accionInicial), select(acciones, accionInicial));
  // CO₂ prendido no pasa de 5 min. No se reescribe un borrador de 30: al guardar se rechaza.
  // Va después de output y accion: si no, la pantalla de tareas no llega a dibujarse.
  if (output?.co2 && accion.value !== "off") minutos.max = "5";
  const temperatura = kept(inicial("temp", existente?.body?.temp ?? 24), h("input", {type: "number", step: "0.5", min: 5, max: 40}));
  const borradorIcono = inicial("icono", iconoElegidoTarea(existente));
  const glifo = selectorIcono(borradorIcono, drafts[borradorIcono]);
  glifo.el.addEventListener("change", () => { drafts[borradorIcono] = glifo.value(); });
  const tipoInicial = existente?.path === "irrigate" ? "riego" : "manual";
  const tipo = kept(inicial("tipo", tipoInicial), select({manual: L("Salida manual", "Manual output"), riego: L("Regar zona", "Irrigate zone")}, tipoInicial));
  const esRiego = tipo.value === "riego";
  // La zona se elige entre las conectadas (enlaces zonaN de los equipos); una tarea guardada conserva la suya aunque ya no tenga salida.
  const zonasConectadas = [...new Set(devices.flatMap((d) => (d.links || []).map((l) => /^zona(\d+)$/.exec(l.role || "")).filter(Boolean).map((m) => Number(m[1]))))].sort((a, b) => a - b);
  const zonaGuardada = existente?.body?.zone;
  const opcionesZona = Object.fromEntries([...new Set([...zonasConectadas, ...(zonaGuardada != null ? [zonaGuardada] : [])])].sort((a, b) => a - b)
    .map((n) => [n, L("Zona ", "Zone ") + n + (zonasConectadas.includes(n) ? "" : L(" (sin salida)", " (no output)"))]));
  const zonaInicial = String(zonaGuardada ?? zonasConectadas[0] ?? "");
  const zona = kept(inicial("zona", zonaInicial), select(opcionesZona, zonaInicial));
  const medidaInicial = existente?.body?.ml !== undefined ? "ml" : "seconds";
  const medida = kept(inicial("medida", medidaInicial), select({seconds: L("Segundos", "Seconds"), ml: L("Mililitros", "Milliliters")}, medidaInicial));
  const cantidad = kept(inicial("cantidad", existente ? (existente.body?.[medidaInicial] ?? "") : 30), h("input", {type: "number", min: 0, step: "any"}));
  const guardar = async () => {
    if (savingTasks) return;
    const name = nombre.value.trim();
    if (!name) { toast(L("Ingresar un nombre para la tarea.", "Enter a name for the task.")); return; }
    let path, body;
    if (esRiego) {
      const zone = Number(zona.value), unidad = medida.value === "ml" ? "ml" : "seconds", cant = Number(cantidad.value);
      if (!Number.isInteger(zone) || zone < 1 || zone > 8) { toast(L("No hay zonas conectadas: asignar una a la salida de una válvula en Equipos.", "No zones connected: assign one to a valve output in Devices.")); return; }
      if (!Number.isFinite(cant) || cant <= 0 || (unidad === "seconds" && cant > 86400)) { toast(L("Indicar cuánto regar: segundos de 1 a 86400 o mililitros mayores que 0.", "Enter how much to irrigate: seconds from 1 to 86400 or milliliters greater than 0.")); return; }
      path = "irrigate"; body = {zone, [unidad]: cant};
    } else {
      const minutes = Number(minutos.value);
      if (!Number.isFinite(minutes) || !Number.isInteger(minutes) || minutes < 1 || minutes > 10080) { toast(L("La duración guardada debe ser de 1 a 10080 minutos.", "The saved duration must be from 1 to 10080 minutes.")); return; }
      path = "manual";
      if (!output) { toast(L("Esta sala no publica una salida manual para la tarea.", "This room does not publish a manual output for the task.")); return; }
      const mode = accion.value, on = mode !== "off";
      if (on && output.co2 && minutes > 5) { toast(L("CO₂: el manual no pasa de 5 min.", "CO₂: manual on does not go past 5 min.")); return; }
      body = {output: output.key, minutes, on};
      if (output.climate && on) {
        const temp = Number(temperatura.value);
        if (!['cool', 'heat'].includes(mode) || !Number.isFinite(temp) || temp < 5 || temp > 40) { toast(L("El aire requiere frío/calor y temperatura entre 5 y 40\u00a0°C.", "The air conditioner needs cool/heat and a temperature between 5 and 40 °C.")); return; }
        body.mode = mode; body.temp = temp;
      }
      if (!output.climate && on && mode !== "on") { toast(L("La acción elegida no coincide con esta salida.", "The chosen action does not match this output.")); return; }
    }
    const icon = glifo.value();
    const task = {id: existente?.id || nuevoIdTarea(), name, path, body, ...(icon ? {icon} : {}),
      ...(existente?.review === true ? {review: false} : {})};
    const next = [...(tasks || [])], index = next.findIndex((t) => t.id === task.id);
    if (index < 0) next.push(task); else next[index] = task;
    const enviados = new Map(clavesBorrador().map((k) => [k, drafts[k]]));
    const gen = generation, revision = revisionEditorTarea;
    botonGuardar.disabled = true;
    botonGuardar.textContent = L("Guardando…", "Saving…");
    try {
      const ok = await guardarTareas(next, draw);
      if (!ok || gen !== generation) return;
      if (revision !== revisionEditorTarea) { await draw(); return; }
      const posteriores = new Map(clavesBorrador().filter((k) => drafts[k] !== enviados.get(k)).map((k) => [k, drafts[k]]));
      for (const k of clavesBorrador()) { delete drafts[k]; delete semillasTarea[k]; }
      for (const [k, valor] of posteriores) {
        const destino = "tarea:" + task.id + ":" + k.slice(prefijo.length);
        drafts[destino] = valor;
        semillasTarea[destino] = enviados.get(k) ?? "";
      }
      if (editarTareaId === (existente?.id ?? null) && (tareaEditorAbierto || existente)) {
        editarTareaId = posteriores.size ? task.id : null;
        tareaEditorAbierto = posteriores.size > 0;
      }
      toast(L("Tarea guardada · guardar no ejecuta la orden", "Task saved · saving does not run the command"));
      await draw();
    } catch (e) { toast(L("No se pudo confirmar el guardado: ", "The save could not be confirmed: ") + e.message); }
    finally {
      botonGuardar.disabled = false;
      botonGuardar.textContent = rotuloGuardar;
    }
  };
  const cancelar = async () => {
    revisionEditorTarea++;
    for (const k of clavesBorrador()) { delete drafts[k]; delete semillasTarea[k]; }
    editarTareaId = null; tareaEditorAbierto = false; await draw();
  };
  const rotuloGuardar = existente ? L("Guardar cambios", "Save changes") : L("Guardar tarea", "Save task");
  const botonGuardar = h("button", {type: "button", disabled: saving || !!error, onclick: guardar}, saving ? L("Guardando…", "Saving…") : rotuloGuardar);
  const botones = h("div", {class: "row"}, botonGuardar,
    h("button", {type: "button", class: "ghost", onclick: cancelar}, L("Cancelar", "Cancel")));
  const editor = h("div", {class: "tareas-editor", hidden: !tareaEditorAbierto && !existente}, h("h3", {}, existente ? L("Editar tarea", "Edit task") : L("Nueva tarea", "New task")),
    salidaPerdida ? h("p", {class: "notice", "data-task-review": ""}, L("La salida anterior ya no está disponible. Elegir su sustituta y revisar la acción y la duración.", "The previous output is unavailable. Choose its replacement and check the action and duration."))
      : existente?.review === true ? h("p", {class: "notice", "data-task-review": ""}, L("Cambió la función de la salida. Revisar la salida, la acción y la duración antes de guardar.", "The output changed role. Check the output, action and duration before saving.")) : null,
    h("p", {class: "mute"}, L("Guardar sólo conserva estos datos en el master; no envía ninguna orden.", "Save only keeps this data in the master; it does not send any command.")),
    h("div", {class: "grid2"}, field(L("Nombre de tarea", "Task name"), nombre), field(L("Tipo", "Type"), tipo),
      ...(esRiego ? [field(L("Zona", "Zone"), zona), ...(Object.keys(opcionesZona).length ? [] : [h("p", {class: "mute"}, L("Todavía no hay zonas: se dan de alta en Equipos", "No zones yet: they are added in Devices"))]), field(L("Medida", "Measure"), medida), field(L("Cantidad", "Amount"), cantidad)]
        : [field(L("Salida", "Output"), salida), field(L("Estado", "Status"), accion), field(L("Minutos", "Minutes"), minutos), output?.climate && accion.value !== "off" ? field(L("Temperatura °C", "Temperature °C"), temperatura) : null])), glifo.el, botones);
  accion.addEventListener("change", draw);
  tipo.addEventListener("change", draw);
  salida.addEventListener("change", () => {
    // kept sólo anota el input. Un change (el ensayo y algunos navegadores) tiene que dejar la salida elegida
    // antes de redibujar: si no, vuelve la anterior y el tope de CO₂ no se entera.
    drafts["tarea:" + id + ":salida"] = salida.value;
    const seleccionado = outputs.find((o) => o.key === salida.value);
    // Un aire también se apaga: sólo «Prender» necesita un modo (Frío). «Apagar» sigue siendo apagar.
    if (seleccionado?.climate && accion.value === "on") drafts["tarea:" + id + ":accion"] = "cool";
    if (!seleccionado?.climate && (accion.value === "cool" || accion.value === "heat")) drafts["tarea:" + id + ":accion"] = "on";
    draw();
  });
  const lista = (tasks || []).map((task) => {
    const body = task.body && typeof task.body === "object" ? task.body : {};
    const esRiegoTask = task.path === "irrigate";
    const resumen = esRiegoTask ? L("Regar zona ", "Irrigate zone ") + body.zone + " · " + (body.seconds !== undefined ? body.seconds + " s" : body.ml + " ml") : "Manual · " + (nombresDeSalidas.get(body.output) || body.output || L("salida desconocida", "unknown output")) + " · " + (body.on === false ? L("apagar", "turn off") : (modosReportados[body.mode] || body.mode || L("prender", "turn on")) + (typeof body.temp === "number" && Number.isFinite(body.temp) ? L(" a ", " at ") + String(body.temp).replace(".", ",") + " °C" : "")) + " · " + (body.minutes ?? L("sin duración", "no duration")) + "\u00a0min";
    const draftKey = borradorDuracionTarea(task);
    const override = esRiegoTask ? null : kept(draftKey, h("input", {type: "number", min: 1, max: 10080, step: 1, placeholder: L("Usar duración guardada", "Use the saved duration")}));
    const falta = faltaSalidaTarea(task, outputs);
    const ejecutar = falta ? null : botonEjecutarTarea(outputs, task, L("Ejecutar una vez", "Run once"), draw, override);
    if (ejecutar) { const corto = textoTarea(task); ejecutar.title = corto; ejecutar.setAttribute("aria-description", corto); }
    // Deshacer en la fila mientras la tarea corre: vence con el plazo o cuando otra orden cambia la salida.
    const enCurso = tareasEnMarcha.get(task.id);
    const deshacer = enCurso && enCurso.until > Date.now() && manualHistory.get(enCurso.key)?.body === enCurso.body ? requiereMaster(h("button", {type: "button", class: "ghost", "data-deshacer-tarea": task.id, disabled: pendingOrders.has(enCurso.key), onclick: () => deshacerTarea(task.id, enCurso, draw, true)}, L("Deshacer", "Undo"))) : null;
    const duplicar = h("button", {type: "button", class: "ghost", disabled: saving || !!error, onclick: async () => {
      try {
        const copia = {id: nuevoIdTarea(), name: task.name ? task.name + L(" (copia)", " (copy)") : L("Tarea (copia)", "Task (copy)"),
          path: task.path, body: {...body}, ...(task.icon ? {icon: task.icon} : {}), ...(task.review === true ? {review: true} : {})};
        const ok = await guardarTareas([...(tasks || []), copia], draw); if (!ok) return;
        toast(L("Tarea duplicada · no se envió ninguna orden", "Task duplicated · no command was sent")); await draw();
      } catch (e) { toast(L("No se pudo confirmar la copia: ", "The copy could not be confirmed: ") + e.message); }
    }}, L("Duplicar", "Duplicate"));
    const quitar = quitarBoton(L("Quitar tarea", "Remove task"), async () => {
      try { const ok = await guardarTareas(tasks.filter((t) => t.id !== task.id), draw); if (!ok) return; delete drafts[draftKey]; if (editarTareaId === task.id) editarTareaId = null; toast(L("Tarea quitada · no se envió ninguna orden", "Task removed · no command was sent")); await draw(); }
      catch (e) { toast(L("No se pudo confirmar el cambio: ", "The change could not be confirmed: ") + e.message); }
    });
    quitar.disabled = saving || !!error;
    return h("div", {class: "task-row", "data-task-id": task.id}, h("div", {}, h("b", {}, task.name || task.id), h("p", {class: "mute"}, resumen)),
      h("div", {class: "row"}, override ? field(L("Duración para esta ejecución (min)", "Duration for this run (min)"), override) : null, ejecutar, deshacer,
        h("button", {type: "button", class: "ghost", onclick: async () => {
          editarTareaId = task.id; tareaEditorAbierto = true; await draw();
          if (falta) $("#app [data-task-replacement]")?.focus();
        }}, falta || task.review === true ? L("Revisar", "Review") : L("Editar", "Edit")),
        duplicar, quitar));
  });
  return h("div", {class: "card", "data-saved-tasks": ""}, h("h2", {}, L("Tareas guardadas", "Saved tasks")),
    error ? h("div", {role: "status"}, h("p", {class: "mute"}, L("No se pudo cargar la lista de tareas del master: ", "The master's task list could not be loaded: ") + error.message), h("button", {type: "button", onclick: reloadTasks}, L("Reintentar", "Retry")))
      : null,
    error ? null : h("div", {class: "list"}, lista.length ? lista : h("p", {class: "mute"}, L("Todavía no hay tareas guardadas. Por ejemplo: guardar un riego puntual de una zona para repetirlo cuando haga falta.", "No saved tasks yet. For example: save a one-off irrigation for a zone to repeat whenever you need it."))),
    error || tareaEditorAbierto || existente ? null : h("button", {class: "agregar", type: "button", onclick: async () => { editarTareaId = null; tareaEditorAbierto = true; await draw(); }}, L("Nueva tarea", "New task")),
    editor);
}

