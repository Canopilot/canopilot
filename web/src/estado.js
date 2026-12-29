const MARGEN_TEMPERATURA_ESTADO = 1;

async function pedirDatosEstado(request, tareasCargadas, ultimos, ultimosHora, sigueSiendoActual) {
  let recibido;
  const tareasPendientes = tareasCargadas ? Promise.resolve(null) : api("tasks").then((data) => ({data}), (error) => ({error}));
  // Un pedido caído se pinta con lo último que llegó de ese endpoint; la primera vez, sin esa parte. El state no entra:
  // su falla con dato previo es la de siempre (dato de hace X), y sin dato no hay portada que pintar.
  const caidos = [];
  const pedir = (ruta, sinDato) => api(ruta).then((v) => { if (sigueSiendoActual()) { if (ruta === "alerts") v = conservarHistorialAvisos(v, ultimos.get(ruta)); ultimos.set(ruta, v); ultimosHora.set(ruta, Date.now()); } return v; },
    () => { caidos.push(ruta); return ultimos.has(ruta) ? ultimos.get(ruta) : sinDato; });
  const [s, {devices}, fasesData, controlData, shortcutsData, alertasData, tareasRecibidas] = await Promise.all([
    api("state").then((s) => { recibido = performance.now(); return s; }), pedir("devices", {devices: []}), pedir("phases", {phases: [], unavailable: true}),
    pedir("controllers", null), pedir("shortcuts", {shortcuts: []}), pedir("alerts", {unavailable: true, active: [], history: []}), tareasPendientes]);
  return {s, devices, fasesData, controlData, shortcutsData, alertasData, recibido, tareasRecibidas, caidos};
}

// Un deslizador, una casilla o un selector quedan con el foco después del toque: ahí nadie escribe y el sondeo sigue (el repintado
// les devuelve el foco). Sí esperan el deslizador que se arrastra y el selector con la lista abierta, que repintado se cerraría.
const editandoEstado = (raiz) => {
  if (arrastrandoNivel) return true;
  const el = document.activeElement;
  if (!editandoEn(raiz) || el.matches("[type=range], [type=checkbox]")) return false;
  try { return !el.matches("select:not(:open)"); } catch { return true; }  // navegador sin :open: el selector cuenta siempre
};
async function estado(gen = generation) {
  const puedeRepintar = () => sondeoPuedeRepintar(gen, editandoEstado);
  // Cada visita arranca sin editor de tarea abierto ni borradores de tareas de la visita anterior: la lista y el editor salen del master.
  editarTareaId = null; tareaEditorAbierto = false;
  for (const k of Object.keys(drafts)) if (k.startsWith("tarea:")) delete drafts[k];
  let poll = 0, lastData = null, polling = false, mostrarSalidaArranque = false;
  let reglasArranque = null, consultandoReglasArranque = false, pintarReglasArranque;
  const ultimos = new Map();  // último valor bueno por endpoint de la portada: lo que se pinta si el pedido falla
  const ultimosHora = new Map();  // cuándo llegó cada uno: la edad que muestra la tarjeta caída
  // Los puntos virtuales cambian a mano: se piden una vez por visita.
  const pedidoVirtuales = api("virtuals").then((d) => d?.virtuals || [], () => []);
  // Lista de tareas guardadas: vive en el módulo (la comparten Estado y Control › Tareas); cada visita la vuelve a pedir.
  tasksLoaded = false; tasksSnapshot = []; tasksError = null; savingTasks = false;
  // Tendencias por sensor, sólo de esta visita a la pantalla: el historial del master (6 h, baldes de 1 min) da el tramo
  // de la ventana al entrar, y cada sondeo agrega un punto. sentidos guarda la última tendencia de cada clave (histéresis).
  const tendencias = new Map(), sentidos = new Map();
  let historialTendenciaPedido = false;
  const tendenciaClave = (clave, variable, ahora) => {
    const t = tendenciaDe(tendencias.get(clave) || [], variable, ahora, sentidos.get(clave));
    sentidos.set(clave, t);
    return t;
  };
  const anotarTendencias = (sensores, ahora) => {
    for (const x of sensores) {
      if (typeof x.value !== "number" || !Number.isFinite(x.value) || TENDENCIA_UMBRAL_H[variableDe(x.key)] === undefined) continue;
      const puntos = tendencias.get(x.key) || [];
      puntos.push({t: ahora, v: x.value});
      tendencias.set(x.key, puntos.filter((p) => p.t > ahora - TENDENCIA_VENTANA_MS));
    }
  };
  const cargarHistorialTendencia = async (sensores) => {
    const claves = sensores.map((x) => x.key).filter((k) => TENDENCIA_UMBRAL_H[variableDe(k)] !== undefined);
    for (let i = 0; i < claves.length; i += 16) {  // el master acepta hasta 16 claves por consulta
      const lote = claves.slice(i, i + 16), pedido = Date.now();
      const datos = await api("history?hours=6&keys=" + lote.map(encodeURIComponent).join(","));
      for (const clave of lote) {
        for (const [t, v] of datos.series?.[clave] || []) {
          // t es el inicio del balde en hora del master: su centro, medido desde la consulta, da la hora de este navegador.
          const puntos = tendencias.get(clave) || [];
          puntos.push({t: pedido - (datos.to - (t + datos.bucket_s / 2)) * 1000, v});
          tendencias.set(clave, puntos);
        }
      }
    }
  };
  const connection = h("p", {id: "conexion", class: "connection", role: "status"});
  // Esta tarjeta se conserva al redibujar: también mientras un POST está pendiente.
  const nota = kept("nota", h("textarea", {rows: 2, placeholder: L("Ej.: cambio de agua", "E.g.: Changed the water"), "aria-label": L("Nota", "Note")}));
  const cuentaNota = h("span", {class: "notas-cuenta"}, "0/512");
  let guardandoNota = false;
  // Cuenta bytes UTF-8 (un emoji vale 4); más de 512 deshabilita Guardar.
  const actualizarNota = () => {
    const bytes = new TextEncoder().encode(nota.value).length;
    cuentaNota.textContent = bytes + "/512";
    cuentaNota.classList.toggle("warn", bytes > 512);
    guardarNota.disabled = guardandoNota || !nota.value.trim() || bytes > 512;
  };
  const guardarNota = h("button", {type: "button", onclick: async () => {
    const borrador = nota.value, texto = borrador.trim();
    if (!texto || guardandoNota) return;
    guardandoNota = true; actualizarNota();
    try {
      await api("note", {text: texto});
      if (nota.value === borrador) { nota.value = ""; delete drafts.nota; }
      toast(L("Nota guardada", "Note saved"));
      cargarNotas();
    } catch (e) { toast(e.message); }
    finally { guardandoNota = false; actualizarNota(); }
  }}, L("Guardar nota", "Save note"));
  nota.addEventListener("input", actualizarNota);
  actualizarNota();
  // Las últimas notas del master (hasta 50; el CSV guarda todas). Se piden al entrar y al guardar, no en cada sondeo.
  const listaNotas = h("div", {class: "notas-lista"});
  const cargarNotas = () => api("notes").then((d) => { if (gen === generation) pintarNotas(listaNotas, Array.isArray(d.notes) ? d.notes : []); }, () => {});
  cargarNotas();
  const cardNotas = marcarTarjetaPortada("notas", h("details", {class: "card plegable", "data-notas": ""}, sumFlecha(h("h2", {}, L("Notas", "Notes"))), nota, cuentaNota, guardarNota, listaNotas));
  const limpiarAvisos = async (items) => {
    try { await api("alerts/dismiss", {items}); }
    catch (e) { toast(e.message); }
    await draw();
  };
  const draw = async (sondeo = false) => {
    const request = ++poll;
    let s, devices, fasesData, controlData, shortcutsData, alertasData, recibido, tareasRecibidas, caidos;
    try {
      ({s, devices, fasesData, controlData, shortcutsData, alertasData, recibido, tareasRecibidas, caidos} =
        await pedirDatosEstado(request, tasksLoaded, ultimos, ultimosHora, () => request === poll));
    }
    catch (e) {
      if (gen !== generation || request !== poll) return;
      if (!lastData) throw e;
      const age = segs(Math.max(0, Math.round((Date.now() - lastData.getTime()) / 1000)));
      const failedHttp = Number.isFinite(e.status) && e.status >= 400;
      errorActualizacion = failedHttp ? e.message : null;
      pintarFrescura();
      connection.className = "connection bad";
      $("#app").dataset.masterOffline = "true";
      connection.textContent = (failedHttp ? L("Falló la actualización", "Update failed") + " · " + e.message : textoSinConexionMaster()) + L(" · dato de ", " · data from ") + hace(age);
      return;
    }
    if (gen !== generation || request !== poll) return;
    // Un binary_sensor llega como 0/1 y se lee con palabras: la puerta, abierta o cerrada; el resto, sí o no.
    const binarios = new Map(devices.flatMap((d) => (d.links || []).filter((l) => /^binary_sensor\//.test(l.entity || "") && l.role !== "flujo").map((l) => [l.key, l.role || ""])));
    const lectura = (x) => variableDe(x.key) === "flujo" && x.value === 0 ? L("Sin flujo", "No flow")
      : binarios.has(x.key) ? (binarios.get(x.key) === "puerta" ? (x.value > 0.5 ? L("Abierta", "Open") : L("Cerrada", "Closed")) : (x.value > 0.5 ? L("Sí", "Yes") : "No"))
      : conUnidad(x.value, variableDe(x.key));
    const activos = avisosActivos(alertasData);
    const clavesAvisos = new Set(activos.map((a) => a.key));
    const vencido = (x) => clavesAvisos.has("sin-lectura:" + x.key);
    if (sondeo && !puedeRepintar()) {
      const porClave = new Map(s.sensors.map((x) => [x.key, x]));
      for (const el of $("#app").querySelectorAll("[data-valor-medicion]")) {
        const x = porClave.get(el.dataset.valorMedicion);
        if (!x || !Number.isFinite(x.value) || vencido(x)) continue;
        const texto = lectura(x);
        if (el.textContent !== texto) el.textContent = texto;
      }
      return;
    }
    s = {...s, outputs: filtrarSalidasDisponibles(s.outputs, devices)};
    if (tareasRecibidas) {
      tasksLoaded = true;
      if (tareasRecibidas.error) tasksError = tareasRecibidas.error;
      else { tasksSnapshot = Array.isArray(tareasRecibidas.data.tasks) ? tareasRecibidas.data.tasks : []; tasksError = null; }
    }
    const paresTempRh = puntosConParTempRh(devices, s.room);
    const calculados = slotsVisiblesTempRh(paresTempRh, slotsPuntosGuardados);
    slotsPuntosVisibles = calculados.visible;
    if (calculados.needsSave && !guardandoSlotsPunto && Date.now() >= reintentarSlotsPuntoDesde) {
      guardandoSlotsPunto = true; reintentarSlotsPuntoDesde = Number.MAX_SAFE_INTEGER;
      api("point-slots", {}).then((r) => {
        if (r.point_slots && typeof r.point_slots === "object" && !Array.isArray(r.point_slots) && Object.keys(r.point_slots).length) {
          slotsPuntosGuardados = Object.assign(Object.create(null), r.point_slots);
          slotsPuntosVisibles = slotsVisiblesTempRh(paresTempRh, slotsPuntosGuardados).visible;
          if (puedeRepintar()) draw(true);
        } else reintentarSlotsPuntoDesde = Date.now() + 60000;
      }).catch((e) => { toast(L("No se pudo guardar la asignación A/B: ", "The A/B assignment could not be saved: ") + e.message); reintentarSlotsPuntoDesde = Date.now() + 60000; })
        .finally(() => { guardandoSlotsPunto = false; });
    }
    if (controlData) s.controllers = conNombres(s.controllers, controlData.controllers);
    lastData = new Date();
    errorActualizacion = null;
    connection.className = "connection";
    // Una parte que no respondió va pintada con lo último que llegó; la línea lo dice, sin toast.
    $("#app").dataset.masterOffline = "false";
    connection.textContent = L("Actualizado ", "Updated ") + (horaDelMaster(s.time) || L("sin hora del master", "master clock not set")) +
      (ultimoCorteMaster ? L(" · Último corte de conexión: ", " · Last connection outage: ") + ultimoCorteMaster.desde + (ultimoCorteMaster.hasta ? "–" + ultimoCorteMaster.hasta : "") : "") +
      (caidos.length ? L(" · sin respuesta de ", " · no response from ") + caidos.join(", ") : "");
    const co2 =new Set(devices.flatMap((d) => d.links.filter((l) => l.role === "co2_valvula").map((l) => l.key)));
    $("#titulo").textContent = s.room;
    pintarFrescura();
    if (!historialTendenciaPedido) {
      historialTendenciaPedido = true;
      await cargarHistorialTendencia(s.sensors).catch(() => {});  // sin historial, la flecha se arma con los sondeos
      if (gen !== generation || (sondeo && !puedeRepintar())) return;
    }
    const virtuales = await pedidoVirtuales;
    if (gen !== generation || (sondeo && !puedeRepintar())) return;
    const ahoraMs = Date.now();
    anotarTendencias(s.sensors, ahoraMs);
    // <salida>_duty no es un sensor: se oculta de la lista; su uso 24 h va junto a la salida (outputs[].duty_24h).
    const sensores = s.sensors.filter((x) => !x.key.endsWith("_duty"));
    const lugares = [...new Set(sensores.map((x) => lugarDe(x.key)))];
    const validadores = [];
    const nombres = nombresSalidas(s.outputs);
    // Qué tiene la sala: la pantalla sale de sus equipos, no de una lista universal de tarjetas.
    const clavesRiego = new Set(devices.flatMap((d) => d.links.filter((l) => ROL_RIEGO.test(l.role || "")).map((l) => l.key)));
    // Lo que el equipo informa distinto de lo que se le ordenó es una alerta, igual que la hora, el disco y las señales perdidas.
    // La alimentación sin dueño publica el estado esperado en on, aunque no se haya enviado una orden.
    // Sin dueño y sin orden no hay orden con qué comparar (sinOrden, la misma regla de la evidencia).
    const distintas = s.outputs.flatMap((o) => {
      if (sinOrden(o)) return [];
      const esperado = o.key === s.light?.power?.key ? o.effective_command?.on ?? o.command?.on : o.on;
      return typeof esperado === "boolean" && typeof o.observed === "boolean" && o.observed !== esperado ? [{...o, on: esperado}] : [];
    });
    const guardia = s.co2_guard || {blocks: [], weak: false};
    const conCausa = (clase, texto, avisoObj) => { const causa = causaAviso(avisoObj, devices); return aviso(clase, causa ? [texto, " ", causa] : texto); };
    const alertas = [
      // Bloqueos del CO2: se sueltan solos cuando la falla pasa. El kind elige el campo; el texto no.
      // La puerta es un corte buscado, no una falla: amarillo, con su causa igual.
      ...guardia.blocks.map((b) => conCausa(b.kind === "puerta" ? "warning" : "error", avisoEnIdioma(b.text),{key: "co2-" + (b.kind || "")})),
      guardia.weak ? conCausa("warning", L("El CO2 no sube con los pulsos: ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde? Sigue dosificando.", "CO2 is not rising with the pulses: empty cylinder, closed valve, undersized regulator or a leaky room? It keeps dosing."), {key: "co2-no-sube"}) : null,
      !s.time.valid ? aviso("warning", T.sinHora) : null,
      s.time.est ? aviso("warning", T.horaEstimada) : null,
      // El texto es el enlace: un botón aparte le suma un renglón y, en un celular, saca el VPD de la primera pantalla.
      !s.storage.ok ? aviso("warning", h("a", {class: "causa-aviso", href: hashAncla("ajustes", "historial")}, textoHistorial(s.storage))) : null,
      s.storage.system_card ? aviso("warning", L("Los datos van a la microSD donde arranca el sistema: un corte de luz puede dañarla y el master no vuelve a arrancar. Pasarlos a un pendrive o disco USB.", "The data goes to the microSD the system boots from: a power cut can damage it and the master will not boot again. Move it to a USB stick or drive.")) : null,
      s.dropped > 0 ? aviso("warning", L("Se descartaron ", "Dropped ") + s.dropped + L(" mensajes internos desde el arranque (cola llena)", " internal messages since startup (queue full)")) : null,
      s.leaf_wet_min > 0 ? aviso("warning", L("Hoja mojada ", "Wet leaf ") + fmt(s.leaf_wet_min, 0) + L(" min hoy (VPD de hoja ≤ 0)", " min today (leaf VPD ≤ 0)")) : null,
      ...(s.config_errors || []).map((e) => aviso("error", L("Config al arrancar: ", "Config at startup: ") + e)),
      s.devices.new ? aviso("warning", [(s.devices.new === 1 ? L("1 equipo nuevo para dar de alta. ", "1 new device to add. ") : s.devices.new + L(" equipos nuevos para dar de alta. ", " new devices to add. ")), ...devices.filter((d) => d.status === "new").flatMap((d) => [" ", h("a", {class: "causa-aviso btn ghost chico", href: hashAncla("dispositivos", d.id)}, nombreEquipo(d))])]) : null,
      s.devices.silent.length ? aviso("error", [L("Sin señal: ", "No signal: "), ...s.devices.silent.flatMap((id, i) => [i ? ", " : "", h("a", {class: "causa-aviso btn ghost chico", href: hashAncla("dispositivos", id, "host")}, equipoVisible(id))])]) : null].filter(Boolean);
    // Los sensores van agrupados por punto (clima/temp y clima/rh son del punto Clima).
    const grupos = new Map();
    for (const x of sensores) {
      const lugar = lugarDe(x.key);
      if (!grupos.has(lugar)) grupos.set(lugar, []);
      grupos.get(lugar).push(x);
    }
    // Representa la sala el promedio de sus Clima si está armado (Clima General); si no, el punto «clima» o el primer Clima. El
    // resto queda en «Más mediciones».
    const climas = puntosComparables(sensores.map((x) => x.key), devices);
    const medidos = virtuales.map((v) => v.id).filter((id) => ["temp", "rh"].every((v) => sensores.some((x) => x.key === id + "/" + v)));
    const general = puntoGeneral([...climas, ...medidos], virtuales) || [...grupos.keys()][0];
    // Arriba se puede mirar otro sensor, contra el mismo objetivo. Dura mientras la app esté abierta: al entrar está el que representa la sala.
    const conSusPuntos = (puntos) => puntos.flatMap((p) => [p, ...(virtuales.find((v) => v.id === p)?.points || [])]);
    const elegibles = [...new Set([general, ...(virtuales.find((v) => v.id === general)?.points || []), ...medidos, ...climas])].filter((p) => climas.includes(p) || medidos.includes(p));
    const principal = elegibles.includes(sensorEstado) ? sensorEstado : general, otroSensor = principal !== general;
    const ordenMediciones = ["temp", "rh", "vpd", "co2", "lux"];
    const prioridadMedicion = (key) => {
      const indice = ordenMediciones.indexOf(variableDe(key));
      return indice < 0 ? ordenMediciones.length : indice;
    };
    const ordenPuntos = [...grupos].sort(([a], [b]) => {
      if (a === principal || b === principal) return a === principal ? -1 : 1;
      return nombrePunto(a, lugares).localeCompare(nombrePunto(b, lugares), IDIOMA);
    });
    const edadDePunto = (lugar) => Math.min(...(grupos.get(lugar) || []).filter((x) => Number.isFinite(x.value) && Number.isFinite(x.age_s)).map((x) => x.age_s), Infinity);
    const edadIndividual = (x) => Number.isFinite(x.age_s) && x.age_s !== edadDePunto(lugarDe(x.key)) ? edadLectura(x.age_s, recibido) : null;
    const grupoDe = ([lugar, xs]) => {
      const titulo = h("h3", {}, nombrePunto(lugar, lugares));
      const nombre = text("", L("Usar nombre automático", "Use the automatic name")); nombre.maxLength = 64;
      const estadoNombre = h("p", {class: "mute", role: "status"});
      const renombrar = h("button", {class: "icon-btn", type: "button", title: L("Renombrar", "Rename"), "aria-label": L("Renombrar ", "Rename ") + titulo.textContent, onclick: () => {
        editor.hidden = false; renombrar.hidden = true; nombre.value = nombresPuntosGuardados[lugar] || ""; nombre.focus();
      }}, icono("lapiz", "small"));
      const editor = h("div", {class: "punto-nombre-editor", "data-editor-app": "", hidden: true},
        field(L("Nombre visible", "Display name"), nombre, L("El nombre cambia sólo cómo se muestra este punto. Dejar vacío para volver al automático.", "The name only changes how this point is shown. Leave it empty to go back to the automatic one.")),
        h("div", {class: "row"},
          h("button", {type: "button", onclick: async () => {
            try {
              const saved = await api("point-name", {point: lugar, name: nombre.value.trim()});
              if (saved.name) nombresPuntosGuardados[lugar] = saved.name; else delete nombresPuntosGuardados[lugar];
              editor.hidden = true; renombrar.hidden = false; estadoNombre.textContent = "";
              await draw();
            } catch (e) { estadoNombre.textContent = e.message; }
          }}, L("Guardar nombre", "Save name")),
          h("button", {class: "ghost", type: "button", onclick: () => { editor.hidden = true; renombrar.hidden = false; estadoNombre.textContent = ""; }}, L("Cancelar", "Cancel"))),
        estadoNombre);
      const nombreEditable = !nombresPuntosVisibles[lugar];
      const ordenadas = [...xs].sort((a, b) => prioridadMedicion(a.key) - prioridadMedicion(b.key)
        || nombreMedicion(a.key).localeCompare(nombreMedicion(b.key), IDIOMA));
      const edad = edadLectura(edadDePunto(lugar), recibido);
      return h("section", {class: "grupo", "data-punto": lugar},
        h("div", {class: "punto-cabeza"}, titulo, nombreEditable ? renombrar : null, edad),
        nombreEditable ? editor : null,
        h("div", {class: "list"}, ordenadas.map((x) => {
          const valor = vencido(x) ? h("span", {class: "pill bad"}, L("Vencido", "Out of date"))
            : Number.isFinite(x.value) ? h("b", {"data-valor-medicion": x.key}, lectura(x)) : h("span", {class: "mute"}, L("Sin lectura", "No reading"));
          return h("div", {class: "medicion-fila"}, h("span", {class: "medicion-nombre"}, nombreMedicion(x.key)),
            h("div", {class: "medicion-valor"}, valor, Number.isFinite(x.value) && !vencido(x) ? edadIndividual(x) : null));
        })));
    };
    const sensoresVencidos = sensores.filter(vencido).length;
    const sensoresSinAviso = sensores.filter((x) => !Number.isFinite(x.value) && !vencido(x)).length;
    const motivoSensores = sensoresVencidos ? (sensoresVencidos === 1 ? L("Un sensor vencido", "One sensor out of date") : sensoresVencidos + L(" sensores vencidos", " sensors out of date")) : null;
    const cardSensores = marcarTarjetaPortada("sensores", sensores.length ? h("details", {class: "card plegable", open: medicionesAbiertas,
      ontoggle: (e) => { medicionesAbiertas = e.currentTarget.open; }},
      sumFlecha(h("h2", {}, L("Más mediciones", "More readings")), marcaProblema(motivoSensores),
        motivoSensores ? h("span", {class: "problema-resumen"}, motivoSensores) : null,
        sensoresSinAviso ? h("small", {class: "mute sensores-sin-lectura"}, sensoresSinAviso + L(" sin lectura", " without readings")) : null),
      // con dos fuentes de temperatura y humedad, verlas juntas en Gráficos.
      climas.length >= 2 ? h("p", {"data-comparar-puntos": ""},
        h("a", {class: "btn ghost chico", href: "#graficos?comparar"}, L("Comparar en Gráficos", "Compare in Charts"))) : null,
      h("div", {class: "grupos-sensores"}, ordenPuntos.map(grupoDe))) : null);


    // Referencias de cada métrica: el objetivo de la franja que rige y, si un control tiene uno propio, el suyo.
    const dia = s.light.state === "on", cuando = dia ? "day" : "night";
    const propio = (variable, control) => {
      for (const c of (controlData ? controlData.controllers : [])) {
        if (c.variable !== variable || c.id !== control?.id) continue;
        const t = (c.targets || []).find((x) => x.phase === s.phase), v = t ? t[cuando] : undefined;
        if (v !== undefined && v !== null) return v;
      }
      return undefined;
    };
    const fp = fasesData.phases.find((x) => x.name === s.phase);
    const sp = (fasesData.today?.name === s.phase ? fasesData.today : fp)?.[cuando];
    // Tarjeta de una medición: el rótulo con la marca de su estado, el número en su color, la curva de 24 h y el objetivo. El
    // enlace del número cubre la tarjeta y abre su gráfico; el del objetivo lleva a cambiarlo.
    const metric = (nombre, ic, valor, unidad, pie, clase = "", estado = {clase: "neutral", texto: null}, control = null, extra = {}, flecha = null) => {
      const marca = extra.pausa ? "pausa" : {ok: "check", warn: "alerta", bad: "alerta"}[estado.clase];
      const deNoche = (extra.franjaObjetivo ?? extra.franja) === "night";
      return h("div", {class: "metric " + clase, "data-metrica": ic, "data-estado": estado.clase},
        h("div", {class: "mute metric-label"}, nombre, extra.nota ? h("small", {"data-nota-metrica": ""}, extra.nota) : null, marca && !extra.avisado ? h("span", {class: "marca-estado", "aria-hidden": "true"}, icono(marca, "small")) : null),
        h("div", {class: "big", hidden: valor === null}, valor !== null
          ? h(extra.grafico ? "a" : "span", {class: "valor", ...(extra.grafico ? {href: extra.grafico, title: L("Ver en Gráficos", "See in Charts")} : {})}, valor, unidad ? h("span", {class: "unit"}, "\u00a0" + unidad) : null, flecha) : null),
        // El desvío se lee en el número, su color y el objetivo de abajo: en palabras queda para el lector de pantalla.
        estado.texto ? h("span", {class: "chip estado-metrica " + estado.clase + (estado.clase === "ok" || estado.desvio ? " sr-only" : "")}, estado.texto) : null,
        h("div", {class: "curva", "data-curva": extra.clave || null}),
        extra.objetivo || extra.pausa ? h(extra.editar ? "a" : "span", {class: "objetivo-al-lado", "data-objetivo": "", ...(extra.editar ? {href: extra.editar, title: L("Cambiar objetivo", "Change target")} : {})},
          h("span", {},
            extra.objetivo ? h("span", {class: extra.pausa || extra.sigue ? "sr-only" : null}, L("Objetivo ", "Target ")) : null,
            extra.objetivo ? h("span", {class: "sr-only"}, deNoche ? L("de noche ", "at night ") : L("de día ", "by day ")) : null,
            extra.objetivo ? h("span", {class: extra.pausa ? "sr-only" : null}, extra.objetivo + (extra.sigue || "")) : null,
            extra.pausa ? h("span", {"data-pausado": "", title: extra.pausa.title}, extra.pausa.texto) : null),
          extra.editar ? icono("lapiz", "small") : null) : null,
        h("div", {class: "pie-metrica"},
          control?.members && control.members.used < control.members.expected
            ? h("div", {class: "mute metric-foot members"}, control.members.used + L(" de ", " of ") + control.members.expected + L(" puntos", " points")) : null,
          control?.members?.backup ? h("div", {class: "mute metric-foot members"}, L("usando el respaldo", "using the backup")) : null,
          pie.map((t) => h("div", {class: "mute metric-foot"}, t))));
    };
    // El módulo Aire maneja el aire (siempre prendido, mueve la consigna): la temperatura se compara con su objetivo.
    const aireManda = () => !!s.aire?.enabled && !s.aire.idle && Number.isFinite(s.aire.setpoint);
    const valido = (x) => typeof x.value === "number" && Number.isFinite(x.value);
    // Si el punto que representa la sala publica la variable, la tarjeta es sólo suya: sin dato queda en "—", no toma
    // otro punto (un clima suelto bajo las mesas, o el segundo Clima, no pasa por la lectura de la sala).
    const reading = (variable) => sensores.some((x) => x.key === principal + "/" + variable)
      ? sensores.find((x) => x.key === principal + "/" + variable && valido(x)) : sensores.find((x) => variableDe(x.key) === variable && valido(x));
    const claveDe = (variable) => (reading(variable) || sensores.find((x) => x.key === principal + "/" + variable) || sensores.find((x) => variableDe(x.key) === variable))?.key;
    const graficoDe = (clave) => clave ? "#graficos?senal=" + encodeURIComponent(clave) : null;
    const ICONO_VAR = {temp: "termometro", rh: "gota", vpd: "aire"};
    const controlDe = (v) => s.controllers.find((c) => c.variable === v);
    // /state trae el valor y el objetivo; /controllers trae la banda, por id.
    // El id manda. Si el vivo no está en la config (otro id, la misma variable), hoy y la banda salen de esa config.
    const configDe = (control) => control && (controlData?.controllers.find((cfg) => cfg.id === control.id)
      || controlData?.controllers.find((cfg) => cfg.variable === control.variable) || control);
    // Rótulo "VPD de hoja" sólo mientras se usa: el offset de la sala con las luces prendidas (leaf_offset_now distinto de 0).
    const vpdDeHoja = () => Number.isFinite(s.leaf_offset_now) && s.leaf_offset_now !== 0;
    // La HR que da el objetivo de VPD con la temperatura de ahora (lo que el control persigue en este momento).
    const valorAhora = (v) => { const c = otroSensor ? null : controlDe(v); return c && valido(c) && !c.no_data && c.why !== "no_data" ? lecturaDe(c) : reading(v)?.value; };
    const rhPorVpdAhora = () => {
      const t = valorAhora("temp"), cv = controlDe("vpd");
      const vpd = Number.isFinite(cv?.target) ? cv.target : propio("vpd", cv) ?? sp?.vpd;
      if (!Number.isFinite(t) || !Number.isFinite(vpd)) return undefined;
      const rh = rhParaVpdHoja(t, vpd, Number.isFinite(s.leaf_offset_now) ? s.leaf_offset_now : 0);
      return rh >= 0 && rh <= 100 ? {objetivo: rh, band: configDe(cv)?.band * 100 / svp(t)} : undefined;
    };
    // Si la humedad sigue al VPD, el objetivo y la banda se expresan en % a la temperatura actual.
    const hrSigueVpd = () => !controlDe("rh") && (!!controlDe("vpd") || (sp && sp.vpd !== undefined && sp.rh === undefined));
    const objetivoFase = (v) => sp && (Number.isFinite(sp[v]) ? sp[v] : v === "rh" ? sp.derived_rh : v === "vpd" ? sp.derived_vpd : undefined);
    const controlCo2 = controlDe("co2");
    const hayCo2 = controlCo2 || sensores.some((x) => variableDe(x.key) === "co2");
    const rCo2 = controlCo2 && (controlCo2.no_data || controlCo2.why === "no_data") ? null : controlCo2 && valido(controlCo2) ? controlCo2 : reading("co2");
    // Telegram lo manda el master a los 10 min (sin-lectura); acá se ve en cuanto falta.
    if (hayCo2 && !rCo2) {
      const esSensorCo2 = (l) => l && typeof l.key === "string" && l.role !== "co2_valvula" && (l.role === "co2" || /\/co2$/.test(l.key) || variableDe(l.key) === "co2");
      const sensoresCo2 = devices.flatMap((d) => (d.links || []).filter(esSensorCo2));
      const mudosCo2 = new Set(s.devices.silent || []);
      const equiposCo2 = devices.filter((d) => (d.links || []).some(esSensorCo2));
      // El equipo ya figura en «Sin señal»: no se repite con «Sin lectura de CO₂».
      if (!(equiposCo2.length && equiposCo2.every((d) => mudosCo2.has(d.id))))
        alertas.push(sensoresCo2.length === 1 ? conCausa("warning", L("Sin lectura de CO₂", "No CO₂ reading"), {key: "sin-lectura:" + sensoresCo2[0].key}) : aviso("warning", L("Sin lectura de CO₂", "No CO₂ reading")));
    }
    alertas.push(...avisosCalibracionCo2(devices).map((a) => aviso("warning", [a.texto, " ",
      h("a", {class: "causa-aviso btn ghost chico", href: hashAncla("dispositivos", a.id, CAMPO_CALIBRAR_CO2)}, L("Calibrar", "Calibrate"))])));
    // Cada aviso de arriba se cierra con la cruz y queda cerrado mientras diga lo mismo; si se va y vuelve, aparece de nuevo.
    const vigentes = new Set(alertas.map((a) => a.textContent));
    const cerrados = avisosCerrados().filter((t) => vigentes.has(t));
    guardarAvisosCerrados(cerrados);
    const abiertas = alertas.filter((a) => !cerrados.includes(a.textContent));
    for (const a of abiertas) {
      const texto = a.textContent;
      a.append(h("button", {type: "button", class: "icon-btn", "data-cerrar-aviso": "", "aria-label": L("Cerrar aviso", "Close notice"),
        onclick: () => { guardarAvisosCerrados([...avisosCerrados(), texto]); draw(); }}, icono("cerrar", "small")));
    }
    const salud = abiertas.length ? h("div", {class: "salud", role: "status"}, abiertas) : null;
    // Las barreras de luz/extractor se evalúan antes del objetivo: en esos estados /state puede omitirlo.
    const configCo2 = configDe(controlCo2);
    const diaCo2 = configCo2 && (configCo2.targets || []).find((t) => t.phase === s.phase);
    const objetivoCo2 = controlCo2 && Number.isFinite(controlCo2.target) ? controlCo2.target
      : diaCo2?.day ?? objetivoFase("co2");
    // Lo que el CO₂ está haciendo va en su fila de Equipos; el resto (frenos, sin lectura), al pie de la tarjeta.
    const CO2_ACTIVO = [L("Inyectando", "Injecting"), L("Mezclando", "Mixing")];
    const FRENO_LUCES_CO2 = L("Frenado por luces apagadas", "Held back by lights off");
    const accionCo2 = () => {
      if (s.shortcut?.active && s.shortcut.actions?.some((a) => a.target === "co2" && a.do === "off")) return L("Frenado por ", "Held back by ") + (s.shortcut.name || "atajo");
      if (controlCo2) {
        if (controlCo2.no_data || controlCo2.why === "no_data") return L("Sin lectura", "No reading");
        if (controlCo2.why === "in_band" || controlCo2.why === "out_of_band") return null;
        const causas = {demand: controlCo2.active ? L("Inyectando", "Injecting") : L("Ambiente inactivo", "Climate inactive"), disabled: L("Ambiente apagado", "Climate off"),
          co2_wait: L("Mezclando", "Mixing"), co2_lights_off: FRENO_LUCES_CO2, co2_exhaust: L("Frenado por extractor", "Held back by exhaust fan")};
        return causas[controlCo2.why] || inicial(WHY[controlCo2.why] || L("Ambiente inactivo", "Climate inactive"));
      }
      return rCo2 ? h("span", {}, L("Sólo lectura", "Read only"), " ", h("a", {class: "metric-link btn ghost chico", href: "#control/ambiente", onclick: () => { pedirAmbienteCo2 = true; }}, L("Poner objetivo", "Set target"))) : L("Sin lectura", "No reading");
    };
    const puntosEnMetricas = new Set([principal]);
    const pieLectura = (r, rotulo) => {
      if (!r?.key || !Number.isFinite(r.value)) return [];
      const lugar = lugarDe(r.key), nuevo = !puntosEnMetricas.has(lugar);
      puntosEnMetricas.add(lugar);
      // El lugar «CO₂» en la tarjeta CO₂ repite el rótulo: va sólo la edad.
      const lugarTexto = nuevo ? nombrePunto(lugar, lugares) : null;
      // La edad se dice cuando la lectura se atrasa: la del punto ya está en el encabezado.
      return [lugarTexto && lugarTexto !== rotulo ? lugarTexto : null, r.age_s >= 60 ? edadLectura(r.age_s, recibido) : null].filter(Boolean);
    };
    const sensorCo2 = reading("co2");
    const metricas = marcarTarjetaPortada("mediciones", h("div", {class: "metrics" + (hayCo2 ? " con-co2" : "")}, ["temp", "vpd", "rh"].map((v) => {
      const sensor = reading(v), control = controlDe(v);
      const r = otroSensor ? sensor : control?.no_data || control?.why === "no_data" ? null : control && valido(control) ? sensor?.value === lecturaDe(control) ? sensor : {value: lecturaDe(control)} : sensor;
      // El número grande es el del control cuando no coincide con el sensor. La flecha y la edad son de la lectura
      // del sensor: van al pie, junto a ese valor, y no al lado del número del control.
      const ambienteVpd = v === "vpd" && r && control && valido(control);
      const distinto = !!(sensor && r && r !== sensor && (v === "vpd"
        ? Math.abs(sensor.value - r.value) + 1e-9 >= 0.05
        : fmt(sensor.value, VARS[v].dec) !== fmt(r.value, VARS[v].dec)));
      const flechaDe = (x) => x ? flechaTendencia(tendenciaClave(x.key, v, ahoraMs), v) : null;
      const flecha = distinto || (ambienteVpd && r !== sensor) ? null : flechaDe(sensor);
      const pieSensor = [...pieLectura(distinto ? sensor : r)].filter(Boolean);
      const aire = v === "temp" && !control && aireManda() && Number.isFinite(s.aire.target) ? s.aire : null;
      const humedadVpd = v === "rh" && hrSigueVpd() ? rhPorVpdAhora() : null;
      const cfgControl = configDe(control);
      const bandaEstado = v === "temp"
        ? {band: Number.isFinite(cfgControl?.band) && cfgControl.band > 0 ? cfgControl.band : 2 * MARGEN_TEMPERATURA_ESTADO}
        : humedadVpd ?? cfgControl;
      const objetivo = control ? Number.isFinite(control.target) ? control.target : propio(v, control) ?? objetivoFase(v) : aire?.target ?? objetivoFase(v);
      const objetivoHumedad = v === "rh" && hrSigueVpd() ? humedadVpd?.objetivo : objetivo;
      // El color sale del valor que usa el control (su promedio), como en Control; el de otro sensor, de su lectura.
      const decide = (c, x) => !otroSensor && x && c && valido(c) ? c.value : x?.value;
      // La humedad que sigue al VPD está bien cuando el VPD está bien: es el mismo aire y el mismo control.
      const cVpd = humedadVpd && !otroSensor ? controlDe("vpd") : null, juezVpd = cVpd && valido(cVpd) && !cVpd.no_data && cVpd.why !== "no_data" ? cVpd : null;
      const propia = juezVpd && r
        ? {clase: veredictoLectura("vpd", juezVpd.value, Number.isFinite(juezVpd.target) ? juezVpd.target : propio("vpd", juezVpd) ?? objetivoFase("vpd"), configDe(juezVpd), dia).clase, texto: null}
        : veredictoLectura(v, decide(control, r), objetivoHumedad, bandaEstado, dia, undefined, r?.value);
      // El módulo Aire y la humedad que sigue al VPD ya tienen su propio estado: ahí alcanza el color del número.
      // La temperatura que sólo se compara con la fase lleva la píldora (En objetivo / el desvío).
      if (r && !control && ((v === "temp" && aire) || humedadVpd)) propia.texto = null;
      // Un objetivo sin ambiente se muestra con su valor y un acceso para armar el control.
      // La temperatura que maneja el módulo Aire tiene control aunque no haya ambiente.
      const sinAmbiente = !control && !(v === "temp" && aireManda()) && !(v === "rh" && hrSigueVpd() && controlDe("vpd")) && Number.isFinite(objetivoHumedad);
      const avisoSinControl = sinAmbiente ? alertaTocable(L("Sin control: ningún ambiente la corrige.", "No control: no climate corrects it."), "sin-control",
        {texto: L("Armar ambiente", "Set up a climate"), destino: "#control/ambiente"}) : null;
      // la píldora dice cuán cerca está del objetivo; esto, si el ambiente de verdad regula.
      const motivosCtl = control ? motivosAmbiente(configDe(control), control, s.outputs || [], devices, {lugares}) : [];
      const avisoControl = avisoSinControl || (motivosCtl.length ? alertaTocable(motivosCtl.map((m) => m.texto).join(" · ") + L(": no regula.", ": not regulating."),
        "control-no-efectivo", {texto: motivosCtl[0].accion, destino: motivosCtl[0].destino}) : null);
      const estado = !r && !propia.texto ? {clase: "neutral", texto: L("Sin lectura", "No reading")} : propia;
      if (v === "vpd" && control && Number.isFinite(r?.value) && Number.isFinite(objetivo) && estado.clase !== "ok" && estado.clase !== "neutral") {
        const sentido = decide(control, r) < objetivo ? "raises" : "lowers";
        const salidas = configDe(control)?.outputs || [];
        if (!salidas.some((o) => o.direction === sentido && (s.outputs || []).some((out) => out.role === o.role || devices.some((d) => (d.links || []).some((l) => l.key === out.key && l.role === o.role)))))
          // VPD alto: el equipo que falta es el Humidificador. Si existe fuera de este ambiente, se ofrece sumarlo en vez de decir que no hay equipo.
          if (sentido === "lowers" && (s.outputs || []).some((out) => out.role === "humidificador"))
            pieSensor.push(h("span", {}, L("El Humidificador no está en el ambiente", "The Humidifier is not in the climate"), " · ", h("a", {class: "metric-link btn ghost chico", href: "#control/ambiente/" + encodeURIComponent(control.id)}, L("Sumarlo", "Add it"))));
          // Sin equipo en ese sentido no se dice nada: el chip ya marca el desvío.
      }
      const objetivoVer = v === "rh" ? objetivoHumedad : objetivo;
      // La humedad que sigue al VPD muestra el % equivalente (contra él sale el color) y el pie dice de dónde viene.
      const sigueVpd = v === "rh" && hrSigueVpd();
      const clave = claveDe(v);
      return [v, metric([v === "vpd" && vpdDeHoja() ? L("VPD de hoja", "Leaf VPD") : inicial(VARS[v].nombre), avisoControl], ICONO_VAR[v], r ? fmt(r.value, VARS[v].dec) : null, r ? VARS[v].unidad : "",
        [...pieSensor, control && /^phase_by_(vpd|rh)$/.test(control.why) ? inicial(WHY[control.why]) : null].filter(Boolean),
        v === "vpd" ? "vpd" + (!hayCo2 ? " wide" : "") : v, estado, otroSensor ? null : control,
        {clave, grafico: graficoDe(clave), avisado: !!avisoControl,
          objetivo: Number.isFinite(objetivoVer) ? conUnidad(objetivoVer, v) : null, franja: Number.isFinite(objetivoVer) ? cuando : null,
          sigue: sigueVpd ? L(", sigue al VPD", ", follows VPD") : null,
          editar: control ? "#control/ambiente/" + encodeURIComponent(control.id) : v === "temp" && aire ? "#aire"
            : sigueVpd && controlDe("vpd") ? "#control/ambiente/" + encodeURIComponent(controlDe("vpd").id) : null}, flecha)];
    }).sort((a, b) => ["temp", "rh", "vpd"].indexOf(a[0]) - ["temp", "rh", "vpd"].indexOf(b[0])).map(([, el]) => el), hayCo2 ? metric("CO₂", "co2", rCo2 ? fmt(lecturaDe(rCo2), 0) : null, rCo2 ? "ppm" : "",
      rCo2 ? [...pieLectura(rCo2, "CO₂"), Number.isFinite(objetivoCo2) ? null : L("Sin objetivo", "No target"), ...[accionCo2()].filter((a) => !CO2_ACTIVO.includes(a) && a !== FRENO_LUCES_CO2)].filter(Boolean) : [],
      "co2", veredictoLectura("co2", rCo2?.value, objetivoCo2, configCo2, dia, controlCo2?.why, lecturaDe(rCo2)), controlCo2, {clave: claveDe("co2"), grafico: graficoDe(claveDe("co2")),
        objetivo: Number.isFinite(objetivoCo2) ? conUnidad(objetivoCo2, "co2") : null, franja: Number.isFinite(objetivoCo2) ? (dia ? "day" : "night") : null, franjaObjetivo: "day",
        nota: rCo2 && co2SinCalibrar(devices, conSusPuntos(configCo2?.source?.points || [lugarDe(sensorCo2?.key || "")])) ? L("sin calibrar", "not calibrated") : null,
        pausa: rCo2 && accionCo2() === FRENO_LUCES_CO2 ? {texto: L("Pausado sin luz", "Paused, no light"), title: L("No se inyecta: las luces no están prendidas", "No injection: the lights are not on")} : null, editar: controlCo2 ? "#control/ambiente/" + encodeURIComponent(controlCo2.id) : null},
      sensorCo2 ? flechaTendencia(tendenciaClave(sensorCo2.key, "co2", ahoraMs), "co2") : null) : null));
    const edadPunto = edadDePunto(principal);
    const elegirSensor = elegibles.length > 1 ? h("select", {"aria-label": L("Sensor", "Sensor"), "data-sensor-estado": "", onchange: (e) => { sensorEstado = e.currentTarget.value; draw(); }},
      ...elegibles.map((p) => h("option", {value: p}, nombrePunto(p, lugares)))) : null;
    if (elegirSensor) elegirSensor.value = principal;
    const cabPunto = marcarTarjetaPortada("mediciones", principal ? h("div", {class: "point-head", "data-punto-sala": principal}, elegirSensor || h("strong", {}, nombrePunto(principal, lugares)),
      h("span", {}, L("últimas 24 h, ", "last 24 h, "), Number.isFinite(edadPunto) ? edadLectura(edadPunto, recibido) : L("sin lectura", "no reading"))) : null);
    // Cuánto del día y de la noche estuvo cada variable en su objetivo, según cada control.
    const cardObjetivo = marcarTarjetaPortada("objetivo", tarjetaObjetivoHoy(["temp", "rh", "vpd", "co2"].map((v) => [v, configDe(controlDe(v))])));

    // Cada fila dice quién la maneja y cómo está; tocarla sólo la abre. Abierta, abajo va el selector ON/AUTO/OFF (el mismo
    // de Control). Lo normal va plegado.
    const mudos = new Set(s.devices.silent || []);
    const sinSenal = (o) => devices.some((d) => mudos.has(d.id) && (d.links || []).some((l) => l.key === o.key));
    const problemaDe = (o) => evidenciaSalida(o, sinSenal(o)).problema;
    const equiposSinRespuesta = [...mudos].map((id) => {
      const d = devices.find((equipo) => equipo.id === id);
      return d ? nombreEquipo(d) : equipoPunto(id);
    });
    const contactoEquipos = equiposSinRespuesta.length ? h("p", {class: "notice error", "data-equipos-sin-respuesta": ""},
      equiposSinRespuesta.join(", ") + L(" · sin respuesta", " · no response")) : null;
    // Un equipo que ahora reporta otro tipo de firmware: sus sensores viejos desaparecen sin más aviso. Reasignar abre su ficha.
    const avisosReflasheo = devices.map((d) => avisoReflasheo(d, h("button", {class: "ghost", type: "button", "data-reasignar": d.id,
      onclick: () => { location.hash = hashReasignar(d.id); }}, L("Reasignar", "Reassign")))).filter(Boolean);
    // Con los roles de Control (riego, CO₂ y su bloqueo): sin ellos la bomba mostraría ON/OFF y el CO₂ prendería sin plazo.
    // Sin un /devices que haya respondido no sé si una salida es riego o CO₂: un ON genérico la prendería sin plazo.
    const sinListaEquipos = caidos.includes("devices") && !ultimos.has("devices");
    const conRoles = new Map(salidasConRoles(s, devices).outputs.map((o) => [o.key, o]));
    const controles = (o) => sinListaEquipos
      ? h("p", {class: "mute", "data-sin-equipos": ""}, L("Sin la lista de equipos no muestro controles.", "Without the device list I do not show controls."))
      : manualControls(conRoles.get(o.key) || o, draw, validadores, true);
    const filaBase = filaSalidaDe({s, recibido, co2, nombres, breve: true, controles, sinContacto: sinSenal, reglas: reglasArranque || [],
      haciendo: (o) => co2.has(o.key) && CO2_ACTIVO.includes(accionCo2()) ? accionCo2().toLowerCase() : null,
      alAutomatico: (o) => volverAutomatico(o, draw)});
    const filaSalida = (o) => {
      const fila = filaBase(o);
      // El texto rojo queda para lo que falla; el desacuerdo con la orden ya lo dice la segunda línea de la fila.
      const problema = problemaDe(o);
      if (problema && problema !== ORDEN_DISTINTA) fila.querySelector(".salida-texto")?.append(h("span", {class: "salida-problema"}, problema));
      return fila;
    };
    // «No la uso» (sin rol, sin nombre y apagada sin dueño) no se lista: el master la tiene apagada. Si aparece prendida
    // o en manual, vuelve a la lista para que se vea.
    const enlaceDe = new Map(devices.flatMap((d) => (d.links || []).map((l) => [l.key, l])));
    const noLaUso = (o) => {
      const l = enlaceDe.get(o.key);
      return !!l && !l.role && !l.label && l.apagar_sin_dueno !== false && !o.on && !o.manual;
    };
    const aireAparte = hayTarjetaAire(s.aire) ? s.aire.output : null;
    const ordenadas = sinAlimentacionDeLuz(s, ordenarSalidas(s.outputs)).filter((o) => !noLaUso(o) && o.key !== aireAparte);
    // Qué salidas van a la vista lo elegís vos (botón en cada fila); hasta que elijas, arriba van las que tienen algo.
    // Una lista guardada que no nombra ninguna salida de ahora (otra visita, u otra sala) no es una elección:
    // si no, todo lo que tiene un problema cae en «Ver más».
    const guardadas = leerPreferencias(s.room).salidasVista;
    const clavesAhora = new Set(ordenadas.map((o) => o.key));
    // Si no nombra ninguna salida de ahora, es otra visita: no es una elección. Las claves que ya no están se ignoran.
    // Una lista vacía sí es una elección: mandaste todas a «Ver más».
    const elegidas = guardadas && (!guardadas.length || guardadas.some((k) => clavesAhora.has(k))) ? guardadas : null;
    const aireAlerta = (o) => s.aire && s.aire.output === o.key && (s.aire.emergency || (s.aire.idle && s.aire.idle !== "apagado"));
    // Un manual desplaza al automático: queda a la vista hasta volver a automático, aunque la hayas mandado a «Ver más».
    const aLaVista = (o) => o.manual || aireAlerta(o) || !!textoArranque(o.starts_in_s) || !!salidasVisita?.includes(o.key) || (elegidas ? elegidas.includes(o.key) : !!problemaDe(o));
    const moverSalida = (key, verla) => {
      const pref = leerPreferencias(s.room);
      // La lista guardada parte del criterio habitual, sin la visita transitoria: la recién configurada entra sólo por su propio problema.
      const actuales = pref.salidasVista ?? ordenadas.filter((o) => aireAlerta(o) || o.manual || !!problemaDe(o)).map((o) => o.key);
      pref.salidasVista = verla ? [...new Set([...actuales, key])] : actuales.filter((k) => k !== key);
      if (!verla && salidasVisita) salidasVisita = salidasVisita.filter((k) => k !== key);
      escribirPreferencias(s.room, pref); draw();
    };
    const conMover = (o) => {
      const fila = filaSalida(o), verla = !aLaVista(o);
      if (o.manual) return fila;
      fila.querySelector(".salida-acciones")?.append(h("button", {type: "button", class: "ghost", "data-mover-salida": verla ? "vista" : "mas",
        onclick: () => moverSalida(o.key, verla)}, verla ? L("Dejar siempre a la vista", "Always show") : L("Pasar a «Ver más»", "Move to “See more”")));
      return fila;
    };
    const atencion = ordenadas.filter(aLaVista), normales = ordenadas.filter((o) => !aLaVista(o));
    // Estado muestra todas las salidas, también las de riego (sólo informan); la tarjeta Riego chica no las lista.
    const sinRespaldo = devices.filter((d) => d.status === "confirmed" && !d.cp_node && (d.links || []).some((l) =>
      salidaDisponible(l, d) && ["humidificador", "deshumidificador", "calefactor", "aire"].includes(l.role)));
    const avisosSalidas = devices.map((d) => avisoFirmwareSalidas(d)).filter(Boolean);
    const filaDelAire = filaAire(s), hayALaVista = !!filaDelAire || atencion.length > 0;
    const cardSalidas = marcarTarjetaPortada("salidas", (ordenadas.length || filaDelAire || sinRespaldo.length || avisosSalidas.length)
      ? h("div", {class: "card col-izq"}, h("h2", {}, L("Equipos", "Devices")), avisosSalidas,
      sinRespaldo.length ? h("p", {class: "notice", "data-outputs-no-backup": ""},
        L("Humedad o temperatura sin respaldo si se apaga el master", "Humidity or temperature has no fallback if the master goes down"),
        " · ", sinRespaldo.map(nombreEquipo).join(", ")) : null,
      hayALaVista ? h("div", {class: "list salidas-atencion"}, filaDelAire, atencion.map(conMover)) : null,
        normales.length ? h("details", {class: "salidas-normales secundario", open: salidasNormalesAbiertas,
          ontoggle: (e) => { salidasNormalesAbiertas = e.currentTarget.open; }},
          sumFlecha(hayALaVista ? L("Ver ", "See ") + normales.length + L(" más", " more") : L("Ver los ", "See all ") + normales.length), h("div", {class: "list"}, normales.map(conMover))) : null) : null);

    const ir = s.irrigation, hayRiego = clavesRiego.size > 0 || ir.running;
    const cardRiego = marcarTarjetaPortada("riego", hayRiego ? tarjetaRiegoPortada(s, devices) : null);

    const alcanceAtajos = destinosAtajos(devices, s, controlData?.controllers || []);
    const cardAtajos = marcarTarjetaPortada("atajos", tarjetaAtajos(shortcutsData.shortcuts || [], s.shortcut, draw, alcanceAtajos));
    // Una tarjeta de la portada cuyo endpoint falló pinta la edad de su último dato bueno; sin dato previo, no pinta nada.
    const datoHace = (card, ruta) => {
      if (card && caidos.includes(ruta) && ultimosHora.has(ruta))
        card.append(h("p", {class: "meta", "data-dato-hace": ""}, L("dato de ", "data from ") + hace(segs(Math.max(0, Math.round((Date.now() - ultimosHora.get(ruta)) / 1000))))));
    };
    datoHace(cardSalidas, "devices"); datoHace(cardRiego, "controllers");

    const verSalida = (clave) => {
      if (!cardSalidas.isConnected) {
        mostrarSalidaArranque = true;
        cardArranque.after(cardSalidas);
        observarColumnasEstado();
      }
      const fila = [...cardSalidas.querySelectorAll("details[data-key]")].find((e) => e.dataset.key === clave);
      if (!fila) return;
      abrirPlegados(fila);
      fila.querySelector("summary").focus({preventScroll: true});
      fila.scrollIntoView({block: "center"});
    };
    const ctx = {sensores: s.sensors.map((x) => x.key), salidas: s.outputs.map((o) => o.key),
      grupos: gruposDeSalidasOtro(s.outputs, devices), controladores: caidos.includes("controllers") ? null : controlData?.controllers.map((c) => c.id),
      fases: fasesData?.phases?.map((fase) => fase.name) ?? null,
      dimmables: new Set(s.outputs.filter((o) => o.dimmable).map((o) => o.key)),
      aires: new Set(s.outputs.filter((o) => o.climate).map((o) => o.key))};
    const reglasPendientes = () => (reglasArranque || []).filter((r) => r.enabled !== false && problemasRegla(r, ctx).length).map((r) => nombreFabrica(r.name || r.id));
    // La lista se pide al entrar en la guía. Sus destinos se cotejan en cada sondeo sin bloquear los controles.
    if (reglasArranque === null && !consultandoReglasArranque) {
      consultandoReglasArranque = true;
      api("rules").then(({rules}) => { reglasArranque = rules || []; }, () => {}).finally(() => {
        consultandoReglasArranque = false;
        if (gen === generation) pintarReglasArranque?.();
      });
    }
    const {destinos, nivelLuz} = alcanceAtajos;
    const atajosPendientes = !caidos.includes("shortcuts") && !caidos.includes("controllers") && (shortcutsData.shortcuts || []).filter((a) => a.actions?.some((x) =>
      !destinos.includes(x.target) || (conPorcentaje(x.target, x.do) && !nivelLuz))).map((a) => a.name || a.id);
    const pendientes = h("section", {class: "pendientes-config", hidden: true});
    pintarReglasArranque = () => {
      const reglas = reglasPendientes();
      pendientes.hidden = !reglas.length && !atajosPendientes?.length;
      pendientes.replaceChildren(...[
        h("h3", {}, L("Pendientes de configuración", "Setup pending")),
        reglas.length ? h("p", {class: "mute", "data-arranque-reglas": ""},
          L("Reglas con señales o salidas pendientes: ", "Rules with missing signals or outputs: ") + reglas.join(", "),
          h("a", {class: "enlace", href: "#control/reglas"}, L("Revisar reglas", "Review rules"))) : null,
        atajosPendientes?.length ? h("p", {class: "mute", "data-arranque-atajos": ""},
          L("Atajos con salidas pendientes: ", "Shortcuts with missing outputs: ") + atajosPendientes.join(", "),
          h("a", {class: "enlace", href: "#control/atajos"}, L("Revisar atajos", "Review shortcuts"))) : null].filter(Boolean));
    };
    pintarReglasArranque();
    const avisosSalida = distintas.map((o) => h("li", {"data-aviso": "salida-distinta:" + o.key},
      h("div", {class: "fila-texto"}, h("span", {}, nombres.get(o.key) + ": " + L("Estado reportado distinto de la orden", "Reported state differs from command"))),
      h("a", {class: "causa-aviso btn ghost chico", href: hashSalida(o.key)}, L("Ver el equipo", "See the device"))));
    const paso = !caidos.includes("devices") && pasoArranque(s, devices, ordenadas.map((o) => conRoles.get(o.key)), sinSenal, verSalida);
    // Antes de la primera lectura de la sala no hay qué medir ni vigilar: la portada es el paso, los avisos
    // y fallas reales, y el plan como referencia plegada. Las tarjetas de datos vuelven con el primer dato. Un ambiente
    // armado ya es instalación: si se queda sin dato es una falla y su tarjeta se ve.
    const sinDatos = paso && !["asignar", "verificar"].includes(paso[0]) && !(s.controllers || []).length &&
      !s.sensors.some((x) => Number.isFinite(x.value ?? x.last_value));
    // «Sólo monitorear» (decisión 2): se elige y se retoma desde acá, por sala y en /views; no toca la configuración.
    const elegirMonitoreo = (si) => {
      const pref = leerPreferencias(s.room);
      pref.monitorear = si;
      escribirPreferencias(s.room, pref);
      draw();
    };
    const monitoreo = paso && ["asignar", "verificar"].includes(paso[0]) && leerPreferencias(s.room).monitorear;
    const cardAvisos = marcarTarjetaPortada("avisos", avisosCard(alertasData, devices.filter((d) => d.watch_paused === true), devices, limpiarAvisos, pendientes, avisosSalida, !sinDatos));
    const cardArranque = !paso ? null : monitoreo
      ? h("section", {class: "card", "data-arranque-monitoreo": ""}, h("p", {}, L("Sólo monitoreo.", "Monitoring only."), " ",
        h("button", {type: "button", class: "ghost chico", onclick: () => elegirMonitoreo(false)}, L("Retomar la puesta en marcha", "Resume the setup"))))
      : h("section", {class: "card", "data-arranque-paso": paso[0], "data-vigente-master": ""},
        h("h2", {}, paso[1]), h("p", {}, paso[2]), h("div", {class: "acciones"}, paso[3],
          ["asignar", "verificar"].includes(paso[0]) ? h("button", {type: "button", class: "ghost", "data-solo-monitorear": "", onclick: () => elegirMonitoreo(true)},
            L("Sólo monitorear", "Monitor only")) : null),
        paso[0] === "asignar" ? h("details", {"data-arranque-recorridos": ""}, sumFlecha(L("Elegir recorrido", "Choose a path")),
          h("div", {class: "acciones"},
            h("a", {class: "btn ghost", href: "#graficos"}, L("Ver mediciones", "View readings")),
            h("a", {class: "btn ghost", href: "#control/ambiente"}, L("Regular un ambiente", "Control climate")),
            h("a", {class: "btn ghost", href: hayRiego ? "#riego" : "#riego-config/instalacion"}, L("Preparar riego", "Set up irrigation")))) : null,
        identidadArranque(s));
    const planInicial = sinDatos ? marcarTarjetaPortada("fase", h("details", {class: "card secundario", "data-plan-inicial": ""},
      // Sin «de fábrica»: una sala restaurada o con las fases ya editadas trae su propio plan antes de la primera lectura.
      sumFlecha(L("Plan · Fase ", "Plan · Phase ") + nombreFase(s.phase)),
      h("p", {}, fotoperiodoDe(s, fp) ? L("Luz ", "Light ") + fotoperiodoDe(s, fp) + ". " : "",
        h("a", {class: "enlace", href: "#fases"}, L("Ver o cambiar el plan", "See or change the plan"))))) : null;
    const avance = s.phase_progress, ciclo = s.cycle && Number.isFinite(s.cycle.day) && s.cycle.entries?.length >= 2 ? s.cycle : null;
    const semana = (n) => Number.isFinite(n) ? L(", semana ", ", week ") + n : "";
    const faseCard = sinDatos ? planInicial : marcarTarjetaPortada("fase", h("div", {class: "card phase-card"},
      h("a", {class: "phase-link", href: "#fases", title: L("Ver las fases", "See the phases")},
        h("span", {class: "phase-line"}, h("b", {}, nombreFase(s.phase)),
          avance?.day ? h("span", {class: "phase-dia", "data-fase-avance": ""}, L("día ", "day ") + avance.day + semana(avance.week)) : null,
          avance && avance.started_on == null ? h("span", {class: "phase-dia", "data-sin-inicio": ""}, L("sin fecha de inicio", "no start date")) : null),
        ciclo ? h("span", {class: "phase-ciclo"}, L("Ciclo: día ", "Cycle: day ") + ciclo.day + semana(ciclo.week)) : null, flechaMarca()),
      avance && avance.started_on == null ? inicioDeCiclo(s, fasesData, fp, draw) : null,
      cicloDeLuz(s, fp), avisoLuz(s, fp, devices) || proximaLuz(s, devices)));
    // El orden de fábrica es el orden de estos huecos: aplicarPortada mete cada tarjeta en el hueco, no reordena el DOM.
    const cards = [connection, contactoEquipos, ...avisosReflasheo, salud, cardArranque,
      ...(sinDatos ? [] : [cabPunto, metricas]), faseCard, sinDatos ? null : cardObjetivo, cardSalidas,
      devices.length ? cardAtajos : null, cardAvisos, cardRiego, sinDatos ? null : cardSensores, cardNotas]; // sin equipos un atajo no tiene qué mover

    const portada = aplicarPortada(cards, s.room);
    if (paso && !monitoreo && mostrarSalidaArranque && !portada.includes(cardSalidas)) portada.splice(portada.indexOf(cardArranque) + 1, 0, cardSalidas);
    const yAntes = scrollY;
    renderApp(gen, ...portada);
    pintarDatosSinMaster();
    pintarCurvasEstado();
    if (!sinDatos) pedirCurvasEstado([...document.querySelectorAll("#app [data-curva]")].map((el) => el.dataset.curva), horarioDeLuz(s, fp));
    observarColumnasEstado(yAntes);
    pintarReloj();
    pintarEdades();
    validadores.forEach((x) => x.refresh());
  };
  await draw();
  if (gen !== generation) return;
  timer = setInterval(async () => {
    if (polling || gen !== generation || arrastrandoNivel) return;
    polling = true;
    try { await draw(true); } finally { polling = false; }
  }, STATE_MS);
}
