const nombreAtajoEnIdioma = (atajo) => {
  const fabrica = atajo && ATAJOS_DE_FABRICA[atajo.id];
  return IDIOMA === "en" && fabrica && atajo.name === fabrica.es ? fabrica.en : atajo?.name;
};
const chipManual = (o) => h("span", {class: "chip manual"}, icono("mano"),
  o.manual_remaining_s === null ? L("Manual · sin vencimiento", "Manual · no expiry") : cuenta(o.manual_remaining_s, L("Manual · quedan ", "Manual · "), L("", " left")));
const ICONO_SALIDA = {luz: "lampara", aire: "aire", deshumidificador: "gota", humidificador: "gota", calefactor: "termometro", extractor: "aire", ventilador: "aire", co2: "co2", co2_valvula: "co2"};
const ICONOS_ATAJOS = {"": L("Sin ícono", "No icon"), gota: L("Gota", "Drop"), lampara: L("Lámpara", "Lamp"),
  aire: L("Aire", "Air"), termometro: L("Termómetro", "Thermometer"), co2: "CO₂", enchufe: L("Enchufe", "Plug"),
  mano: L("Mano", "Hand"), sol: L("Sol", "Sun"), luna: L("Luna", "Moon"), pausa: L("Pausa", "Pause")};
const iconoGuardado = (valor) => typeof valor === "string" && Object.hasOwn(ICONOS_ATAJOS, valor) ? valor : "";

function selectorIcono(nombre, valor) {
  const opciones = Object.entries(ICONOS_ATAJOS).map(([clave, rotulo]) =>
    h("label", {title: rotulo}, h("input", {type: "radio", class: "sr-only", name: nombre, value: clave,
      checked: clave === iconoGuardado(valor), "aria-label": rotulo}),
      h("span", {}, clave ? icono(clave) : rotulo)));
  const el = h("fieldset", {class: "selector-icono"}, h("legend", {}, L("Ícono", "Icon")),
    h("div", {class: "selector-icono-opciones"}, opciones));
  return {el, value: () => el.querySelector("input:checked").value};
}
const cuentaAtajo = (hasta) => h("span", {class: "cuenta-atajo", "data-hasta": String(hasta)}, tiempoAtajo((hasta - Date.now()) / 1000));

function vestirAtajo(el, nombre, glifo, tiempo, href) {
  el.classList.add("atajo-icono");
  const marca = glifo && glifo !== "+" ? icono(glifo) : glifo || Array.from(String(nombre).trim().normalize("NFC"))[0]?.toLocaleUpperCase();
  el.append(h("span", {class: "atajo-glifo" + (glifo ? "" : " atajo-inicial"), "data-icono": glifo || null, "aria-hidden": "true"}, marca),
    h("span", {class: "atajo-nombre", title: nombre}, nombre));
  if (tiempo) el.append(tiempo);
  if (!href) return el;
  let pulsacion, ignorarClick = false;
  const soltar = () => {
    if (!pulsacion) return;
    clearTimeout(pulsacion.timer);
    pulsacion = null;
    delete el.dataset.atajoPulsando;
  };
  const editar = () => {
    soltar();
    ignorarClick = true;
    if (el.isConnected) location.hash = href;
  };
  el.addEventListener("pointerdown", (e) => {
    if (!e.isPrimary || e.button !== 0) return;
    soltar();
    ignorarClick = false;
    el.dataset.atajoPulsando = "";
    pulsacion = {x: e.clientX, y: e.clientY, id: e.pointerId, timer: setTimeout(editar, 550)};
  });
  el.addEventListener("pointermove", (e) => {
    if (e.pointerId === pulsacion?.id && Math.hypot(e.clientX - pulsacion.x, e.clientY - pulsacion.y) > 10) {
      ignorarClick = true;
      soltar();
    }
  });
  for (const evento of ["pointerup", "pointercancel", "pointerleave"]) el.addEventListener(evento, (e) => {
    if (e.pointerId === pulsacion?.id) soltar();
  });
  el.addEventListener("contextmenu", (e) => { e.preventDefault(); editar(); });
  el.addEventListener("keydown", (e) => {
    if (e.key === "ContextMenu" || (e.shiftKey && e.key === "F10")) { e.preventDefault(); editar(); }
  });
  el.addEventListener("click", (e) => {
    if (ignorarClick) { ignorarClick = false; e.preventDefault(); e.stopImmediatePropagation(); }
  }, true);
  return el;
}

// El panel de alcance conserva su atajo mientras Estado se redibuja.
let alcanceAbierto = null;
function tarjetaAtajos(shortcuts, activo, draw, alcance) {
  const lista = [...shortcuts];
  // La copia activa sigue siendo cancelable si se quitó su configuración mientras corría.
  if (activo?.active && !lista.some((a) => a.id === activo.id)) lista.push(activo);
  if (!lista.length) return null;
  const fila = h("div", {class: "atajos"});
  // Antes de lanzar un atajo con acciones sin salida se dice cuáles actúan y cuáles no. Sin ninguna que actúe, o con un
  // nivel de luz sin luz regulable (el master lo rechaza), no hay botón de lanzar: sólo el motivo.
  // Lo que cada acción hace mientras dura el atajo. Sólo «off» tiene texto propio; el resto dice que queda como pide el atajo.
  const PARA_OFF = {co2: L("no inyecta CO₂ mientras dura, así no hay gas en la sala con gente", "no CO₂ while it runs, so no gas builds up with people in the room"),
    extractor: L("lo apaga mientras dura, el aire de la sala no sale", "off while it runs, room air is not exhausted"),
    ventilador: L("lo apaga mientras dura, no mueve el aire", "off while it runs, it does not move the air"),
    luz: L("la apaga mientras dura", "off while it runs"),
    riego: L("frena el riego mientras dura", "stops irrigation while it runs")};
  const queHace = (a) => (a.do === "off" && PARA_OFF[a.target]) || L("queda como pide el atajo mientras dura", "set as the shortcut asks while it runs");
  const alcanceDe = (atajo) => {
    if (!alcance || !atajo.actions?.length) return null;
    const acciones = atajo.actions, nombre = (a) => DESTINOS_ATAJOS[a.target] || a.target;
    const sin = acciones.filter((a) => !alcance.destinos.includes(a.target));
    const sinBrillo = acciones.filter((a) => conPorcentaje(a.target, a.do) && alcance.destinos.includes(a.target) && !alcance.nivelLuz);
    const actuan = acciones.filter((a) => !sin.includes(a) && !sinBrillo.includes(a));
    return {actuan: actuan.map((a) => ({nombre: nombre(a), que: queHace(a)})), sin: sin.map(nombre), sinBrillo: sinBrillo.map(nombre), lanzable: !sinBrillo.length && actuan.length > 0};
  };
  const panel = h("div", {class: "notice", "data-atajo-alcance": "", hidden: true});
  const mostrarAlcance = (atajo, a, lanzar, baldosa, enfocar = true) => {
    panel.replaceChildren(...[h("p", {}, h("b", {}, nombreAtajoEnIdioma(atajo))),
      Number.isFinite(atajo.minutes) ? h("p", {"data-alcance-duracion": ""}, L("Dura ", "Lasts ") + atajo.minutes + " min") : null,
      a.actuan.length ? h("div", {"data-alcance-actuan": ""}, h("p", {}, L("Actúan:", "Will act:")),
        ...a.actuan.map((x) => h("p", {"data-alcance-accion": ""}, x.nombre + ": " + x.que))) : null,
      a.sin.length ? h("p", {"data-alcance-sin": ""}, L("No hacen nada, esta sala no tiene la salida: ", "Do nothing, this room has no such output: ") + a.sin.join(", ")) : null,
      a.sinBrillo.length ? h("p", {"data-alcance-brillo": ""}, L("Sin una luz regulable el master no lo activa: ", "Without a dimmable light the master will not start it: ") + a.sinBrillo.join(", ")) : null,
      h("div", {class: "acciones"},
        a.lanzable ? h("button", {type: "button", "data-atajo-lanzar": atajo.id, onclick: () => { panel.hidden = true; alcanceAbierto = null; lanzar(); }}, a.sin.length ? L("Lanzar igual", "Start anyway") : L("Lanzar", "Start")) : null,
        h("button", {type: "button", class: "ghost", onclick: () => { panel.hidden = true; alcanceAbierto = null; }}, a.lanzable ? L("Cancelar", "Cancel") : L("Cerrar", "Close")))].filter(Boolean));
    alcanceAbierto = {id: atajo.id, gen: generation};
    panel.hidden = false;
    panel.tabIndex = -1;
    // La baldosa ya está en la grilla aunque la tarjeta todavía no se haya montado: after() necesita ese padre.
    (baldosa?.parentNode ? baldosa : fila).after(panel);
    if (enfocar) panel.focus();
  };
  for (const atajo of lista) {
    const on = !!activo?.active && atajo.id === activo.id;
    const mostrado = on ? activo : atajo;
    const nombre = nombreAtajoEnIdioma(mostrado) || nombreAtajoEnIdioma(atajo) || atajo.id;
    const tiempo = on && Number.isFinite(activo.remaining_s) ? cuentaAtajo(Date.now() + activo.remaining_s * 1000) : null;
    const b = h("button", {type: "button", class: "ghost" + (on ? " activo" : ""), "data-shortcut": atajo.id,
      "data-order": "shortcut", disabled: pendingOrders.has("shortcut"),
      "aria-pressed": String(on), "aria-label": on ? L("Parar ", "Stop ") + nombre : nombre,
      title: on && !tiempo ? nombre + " · " + L("El master no tiene hora para contar el tiempo; el atajo sigue activo hasta Parar.", "The master has no clock to count the time; the shortcut stays active until Stop.") : nombre,
      onclick: async () => {
        if (pendingOrders.has("shortcut")) return;
        const a = on ? null : alcanceDe(atajo);
        if (a) { mostrarAlcance(atajo, a, lanzar, b); return; }
        await lanzar();
      }});
    const lanzar = async () => {
        if (pendingOrders.has("shortcut")) return;
        lockOrder("shortcut", true);
        try {
          await api(on ? "shortcut/stop" : "shortcut", on ? {} : {id: atajo.id});
          await draw();
        } catch (e) {
          toast(e.message);
          // Un fallo al persistir puede haber aplicado la orden en RAM; /state es quien lo confirma.
          try { await draw(); } catch { /* queda el último estado hasta el próximo refresco */ }
        }
        finally { lockOrder("shortcut", false); }
    };
    // Un atajo borrado que todavía corre puede pararse, pero ya no tiene editor propio.
    const href = shortcuts.some((a) => a.id === atajo.id) ? hashControl("atajos", atajo.id) : null;
    fila.append(vestirAtajo(requiereMaster(b), nombre, iconoGuardado(atajo.icon), tiempo, href));
    // Un sondeo rehizo la fila: si este atajo tenía el panel abierto, se vuelve a mostrar junto a su baldosa.
    if (alcanceAbierto?.id === atajo.id) {
      const a = on || alcanceAbierto.gen !== generation ? null : alcanceDe(atajo);
      if (a) mostrarAlcance(atajo, a, lanzar, b, false); else alcanceAbierto = null;
    }
  }
  const agregar = L("Agregar", "Add");
  fila.append(vestirAtajo(h("a", {class: "atajo-agregar", href: "#control/atajos", "data-atajos-agregar": ""}), agregar, "+"));
  // Cerrado también vive en la grilla: al volver a Estado el test (y el lector) lo encuentran oculto.
  if (!panel.parentNode) fila.append(panel);
  return h("div", {class: "card atajos-card"}, h("h2", {}, T.atajos), fila);
}

const DESTINOS_ATAJOS = {co2: "CO₂", riego: L("Riego", "Irrigation"), luz: L("Luz", "Light"), extractor: L("Extractor", "Exhaust fan"), ventilador: L("Ventilador", "Fan"),
  deshumidificador: L("Deshumidificador", "Dehumidifier"), humidificador: L("Humidificador", "Humidifier"), calefactor: L("Calefactor", "Heater")};
// Acciones que llevan porcentaje: `level`, y `on` de la luz (prende al N %).
const conPorcentaje = (destino, accion) => accion === "level" || (accion === "on" && destino === "luz");
function destinosAtajos(devices, state, controllers) {
  const salidas = new Set(state.outputs.map((o) => o.key)), roles = new Set();
  const links = devices.flatMap((d) => d.links || []).filter((l) => salidas.has(l.key));
  links.forEach((l) => roles.add(l.role));
  const co2Roles = new Set(controllers.filter((c) => c.variable === "co2").flatMap((c) => (c.outputs || []).filter((o) => o.direction === "raises").map((o) => o.role)));
  const hayCo2 = state.outputs.some((o) => /\/co2$/.test(o.key)) || links.some((l) => l.role === "co2" || l.role === "co2_valvula" || co2Roles.has(l.role));
  const hayRiego = links.some((l) => /^(bomba|zona[1-8])$/.test(l.role));
  const keysLuz = new Set(links.filter((l) => l.role === "luz").map((l) => l.key));
  const nivelLuz = state.outputs.some((o) => keysLuz.has(o.key) && o.dimmable === true);
  return {destinos: Object.keys(DESTINOS_ATAJOS).filter((k) => k === "co2" ? hayCo2 : k === "riego" ? hayRiego : roles.has(k)), nivelLuz};
}
// Salidas que toca cada destino para la línea «toca:»: mismas reglas de rol que destinosAtajos, pero con las claves.
function salidasDeDestinos(devices, state, controllers) {
  const salidas = new Set(state.outputs.map((o) => o.key));
  const rolDe = new Map(devices.flatMap((d) => d.links || []).filter((l) => salidas.has(l.key)).map((l) => [l.key, l.role]));
  const co2Roles = new Set(controllers.filter((c) => c.variable === "co2").flatMap((c) => (c.outputs || []).filter((o) => o.direction === "raises").map((o) => o.role)));
  const claves = state.outputs.map((o) => o.key);
  const co2 = claves.filter((k) => /\/co2$/.test(k) || ["co2", "co2_valvula"].includes(rolDe.get(k)) || co2Roles.has(rolDe.get(k)));
  const riego = claves.filter((k) => /^(bomba|zona[1-8])$/.test(rolDe.get(k) || ""));
  return (destino) => destino === "co2" ? co2 : destino === "riego" ? riego : claves.filter((k) => rolDe.get(k) === destino);
}
async function atajos(gen = generation) {
  const [{shortcuts}, {devices}, st, {controllers}] = await Promise.all([api("shortcuts"), api("devices"), api("state"), api("controllers")]);
  if (gen !== generation) return;
  const {destinos, nivelLuz} = destinosAtajos(devices, st, controllers), forms = [], v = validator(), box = h("div", {"data-shortcuts-editor": ""}), salidasDe = salidasDeDestinos(devices, st, controllers), nombresDe = nombresDeSalidasPorRol(st.outputs, devices);
  const recolectar = () => forms.filter((f) => !f.removed).map((f) => f.collect());
  let vig;
  const actualizar = () => {
    agregar.disabled = forms.filter((f) => !f.removed).length >= 4;
    topeAlcanzado.hidden = !agregar.disabled;
    vacio.hidden = forms.some((f) => !f.removed);
    v.refresh(); pintarPendiente?.();
  };
  const crear = (atajo, nuevo = false) => {
    const f = {removed: false}, nombre = text(atajo.name), minutos = num(atajo.minutes, 1), filas = [];
    nombre.maxLength = 40;
    minutos.required = true;
    if (LIM) { minutos.min = LIM.atajo_minutos.min; minutos.max = LIM.atajo_minutos.max; }
    nombre.dataset.shortcutName = atajo.id; minutos.dataset.shortcutMinutes = atajo.id;
    v.check(nombre, (s) => !s ? L("Ingresar un nombre", "Enter a name") : new TextEncoder().encode(s).length > 96 ? L("El nombre es demasiado largo", "The name is too long") : null, {text: true});
    v.check(minutos, RULE.varias(RULE.requerido(L("Ingresar cuántos minutos", "Enter how many minutes")), entreLim(LIM?.atajo_minutos.min, LIM?.atajo_minutos.max, "\u00a0min"), (n) => Number.isInteger(n) ? null : L("Usar minutos enteros", "Use whole minutes")));
    const titulo = h("h2", {}, atajo.name || L("Nuevo atajo", "New shortcut"));
    // Una fila por acción: sólo se ofrecen destinos con salidas. Un destino guardado que ya no tiene salidas
    // se conserva en su fila, marcado: guardar no lo borra, y al activar esa acción no hace nada. Cada destino va una sola vez.
    const lista = h("div", {class: "atajo-acciones"}), sinAcciones = h("p", {class: "mute"}, L("Sin acciones: el botón no hace nada.", "No actions: the button does nothing.")), toca = h("p", {class: "mute atajo-toca", hidden: true});
    const vivas = () => filas.filter((x) => !x.removed);
    // Resumen del pliegue: acciones vivas y minutos, si hay un número escrito.
    const resumen = h("span", {class: "mute"}), resumir = () => {
      const n = vivas().length, mins = minutos.value.trim() === "" ? NaN : Number(minutos.value);
      resumen.textContent = n + (n === 1 ? L(" acción", " action") : L(L(" acciones", " actions"), " actions")) + (Number.isFinite(mins) ? " · " + mins + " min" : "");
    };
    const refrescar = () => {
      const usados = new Set(vivas().map((x) => x.destino.value));
      for (const x of vivas()) for (const o of x.destino.options) o.disabled = !!o.value && o.value !== x.destino.value && usados.has(o.value);
      const libres = destinos.filter((k) => !usados.has(k)).length;
      agregarAccion.disabled = vivas().filter((x) => !x.destino.value).length >= libres;
      sinAcciones.hidden = vivas().length > 0;
      const nombres = [...new Set(vivas().flatMap((x) => salidasDe(x.destino.value)).map((k) => nombresDe.get(k) || k))].sort();
      toca.textContent = nombres.length ? L("toca: ", "affects: ") + nombres.join(", ") : ""; toca.hidden = !nombres.length;
      resumir();
    };
    const fila = (accion) => {
      const x = {removed: false};
      // Los destinos sin salidas van en su propio grupo: el nombre entra entero en el celular.
      const todos = Object.keys(DESTINOS_ATAJOS), grupo = (rotulo, ks) => ks.length ? h("optgroup", {label: rotulo},
        ks.map((k) => h("option", {value: k, selected: k === accion.target}, DESTINOS_ATAJOS[k]))) : null;
      const destinoVacio = accion.target ? null : h("option", {value: ""}, L("Salida", "Output"));
      x.destino = h("select", {required: true, "aria-label": L("Destino", "Target")}, destinoVacio,
        grupo(L("En la sala", "In the room"), todos.filter((k) => destinos.includes(k))),
        grupo(L("Sin salidas todavía", "No outputs yet"), todos.filter((k) => !destinos.includes(k) && k === accion.target)));
      x.accion = h("select", {required: true, "aria-label": L("Acción", "Action")});
      x.percent = num(accion.percent, 1); x.percent.required = true;
      v.check(x.destino, (s) => s ? null : L("Elegir la salida", "Choose the output"), {text: true});
      v.check(x.accion, (s) => s ? null : L("Elegir la acción", "Choose the action"), {text: true});
      v.check(x.percent, RULE.varias(RULE.requerido(L("Ingresar el porcentaje", "Enter the percentage")), RULE.entre(1, 100, " %"), (n) => Number.isInteger(n) ? null : L("Usar un porcentaje entero", "Use a whole percentage")));
      const controlNivel = campoNivelLuz(x.percent, L("Porcentaje", "Percentage"));
      const nivel = h("div", {class: "atajo-nivel"}, controlNivel.el), aviso = h("p", {class: "mute atajo-aviso"});
      const quitar = quitarBoton(L("Quitar acción", "Remove action"), () => { x.removed = true; el.remove(); refrescar(); actualizar(); });
      quitar.classList.add("quitar-accion");
      const elegir = h("a", {class: "btn ghost", "data-shortcut-rol": "", hidden: true});
      const el = h("div", {class: "atajo-accion"}, h("div", {}, x.destino, nota(x.destino)),
        h("div", {}, x.accion, nota(x.accion)), nivel, aviso, elegir, quitar);
      const pintar = (valor) => {
        const t = x.destino.value, opciones = {};
        if (t) opciones.off = L("Apagar", "Turn off");
        if (t && !["co2", "riego", "luz"].includes(t)) opciones.on = L("Prender", "Turn on");
        // El nivel sólo se ofrece con una luz regulable; uno guardado se conserva y avisa.
        if (t === "luz" && (nivelLuz || valor === "on")) opciones.on = L("Prender al X %", "Turn on at X %");
        if (t === "luz" && (nivelLuz || valor === "level")) opciones.level = L("Luz al X %", "Light at X %");
        const elegida = Object.hasOwn(opciones, valor);
        const lista = Object.entries(opciones).map(([k, rotulo]) => h("option", {value: k}, rotulo));
        if (!elegida) lista.unshift(h("option", {value: ""}, L("Acción", "Action")));
        x.accion.replaceChildren(...lista);
        x.accion.value = elegida ? valor : "";
        x.accion.disabled = !t;
        el.dataset.shortcutAction = t; x.accion.dataset.shortcutTarget = t; x.percent.dataset.shortcutPercent = t;
        nivel.hidden = !conPorcentaje(t, x.accion.value); x.percent.disabled = nivel.hidden || !nivelLuz;
        controlNivel.refrescar();
        const sinSalida = !!t && !destinos.includes(t), sinBrillo = conPorcentaje(t, x.accion.value) && !nivelLuz;
        // Sin salidas, esta acción no hace nada y el resto del atajo se aplica; nivel sin luz regulable traba el atajo (400).
        aviso.textContent = sinSalida ? L("Sin salidas todavía: se guarda, y al activar el atajo esta acción no hace nada.", "No outputs yet: it is saved, and this action does nothing when the shortcut starts.")
          : sinBrillo ? L("Sin una luz regulable, el atajo no se activa.", "Without a dimmable light, the shortcut will not start.") : "";
        aviso.hidden = !aviso.textContent;
        if (sinSalida || sinBrillo) aviso.dataset.shortcutInactive = t; else delete aviso.dataset.shortcutInactive;
        elegir.hidden = !sinSalida;
        if (sinSalida) { elegir.href = "#dispositivos?rol=" + encodeURIComponent(t); elegir.textContent = L("Elegir qué salida es", "Choose which output is") + " «" + DESTINOS_ATAJOS[t] + "» →"; }
      };
      x.destino.addEventListener("change", () => { pintar(""); refrescar(); });
      x.accion.addEventListener("change", () => pintar(x.accion.value));
      pintar(accion.do);
      filas.push(x); lista.append(el);
      return el;
    };
    const agregarAccion = h("button", {type: "button", class: "ghost", "data-shortcut-action-add": atajo.id, onclick: () => {
      added(fila({})); refrescar(); actualizar();
    }}, L("Agregar acción", "Add action"));
    const glifo = selectorIcono("icono-atajo:" + atajo.id, atajo.icon);
    const card = h("details", {class: "card", "data-shortcut-editor": atajo.id}, sumFlecha(titulo, resumen),
      h("div", {class: "grid2"}, field(L("Nombre", "Name"), nombre), field(L("Minutos", "Minutes"), minutos)),
      glifo.el, h("h3", {}, L("Acciones", "Actions")), lista, sinAcciones, toca);
    (atajo.actions || []).forEach(fila);
    if (st.shortcut?.active && st.shortcut.id === atajo.id) card.append(h("p", {class: "mute"}, L("El atajo activo conserva sus acciones hasta que lo pares o arranques otro.", "The active shortcut keeps its actions until you stop it or start another one.")));
    card.append(h("div", {class: "row atajo-botones"}, agregarAccion, quitarBoton(L("Quitar atajo", "Remove shortcut"), () => { f.removed = true; card.remove(); actualizar(); })));
    refrescar();
    card.addEventListener("input", () => { titulo.textContent = nombre.value.trim() || L("Nuevo atajo", "New shortcut"); resumir(); actualizar(); });
    card.addEventListener("change", actualizar);
    f.collect = () => {
      const icon = glifo.value();
      return {id: atajo.id, name: nombre.value.trim(), minutes: Number(minutos.value), ...(icon ? {icon} : {}),
        actions: vivas().map((x) => ({target: x.destino.value, do: x.accion.value, ...(conPorcentaje(x.destino.value, x.accion.value) ? {percent: Number(x.percent.value)} : {})}))};
    };
    forms.push(f); box.append(card); if (nuevo) added(card);
  };
  const vacio = empty(L("Todavía no hay atajos. Por ejemplo: pausar el CO₂ al entrar a la sala y recuperar el automático al terminar.", "No shortcuts yet. For example: pause CO₂ when entering the room and resume automatic control when finished.")), agregar = h("button", {type: "button", class: "agregar", "data-shortcut-add": "", "aria-describedby": "atajos-tope", onclick: () => {
    if (forms.filter((f) => !f.removed).length >= 4) return;
    const usados = new Set(forms.filter((f) => !f.removed).map((f) => f.collect().id));
    let n = 1; while (usados.has("atajo" + n)) n++;
    crear({id: "atajo" + n, name: "", actions: []}, true); actualizar();
  }}, L("Agregar atajo", "Add shortcut"));
  const topeAlcanzado = h("p", {class: "mute", id: "atajos-tope", hidden: true}, L("Máximo 4 atajos", "Up to 4 shortcuts"));
  (shortcuts || []).forEach((a) => crear(a));
  vig = vigilar(recolectar);
  const barra = barraGuardar(vig, async () => {
    if (!v.refresh()) return;
    const lista = recolectar(), enviado = JSON.stringify(lista);
    const fusionada = fusionarPorId(vig.base(), lista, (await api("shortcuts")).shortcuts || []);
    await api("shortcuts", {shortcuts: fusionada});
    if (gen !== generation) return;
    // Guardar no toca el atajo activo: si se editó, se dice que sigue con sus acciones hasta pararlo.
    const activo = st.shortcut?.active ? lista.find((a) => a.id === st.shortcut.id) : null;
    const cambio = activo && JSON.stringify(activo.actions) !== JSON.stringify(st.shortcut.actions ?? []);
    vig.guardado("", enviado);
    if (!vig.hay() && JSON.stringify(fusionada) !== enviado) go();  // otro cambió la lista: se muestra como quedó
    toast(cambio ? L("Guardado. El atajo activo sigue con sus acciones anteriores hasta que lo pares o arranques otro.", "Saved. The active shortcut keeps its previous actions until you stop it or start another one.") : T.guardado);
  }, () => v.errors === 0, v);
  renderApp(gen, box, vacio, agregar, topeAlcanzado, barra);
  actualizar();
}

// Uso de las últimas 24 h de una salida, día y noche por separado (outputs[].duty_24h del master). Un tramo sin cobertura no se muestra.
// En Estado, las mismas barras día/noche que las tarjetas de clima: de un vistazo se ve si un equipo no para.
// El % es sobre lo medido: tras un reinicio, 10 min prendida darían «100 %». Con menos de USO_COBERTURA_MIN_S medidos, el tramo no se dibuja.
const USO_COBERTURA_MIN_S = 3600;
function barrasUso24h(duty, titulo = true) {
  const filas = [["day", duty?.day], ["night", duty?.night]].filter(([, tramo]) => Number.isFinite(tramo?.pct) && !(tramo.covered_s < USO_COBERTURA_MIN_S)).map(([n, tramo]) => {
    const p = Math.max(0, Math.min(100, tramo.pct));
    const medido = Number.isFinite(tramo.covered_s) ? L("sobre ", "over ") + fmt(tramo.covered_s / 3600, 1) + L(" h medidas", " h measured") : null;
    return h("div", {class: "en-banda-fila", "data-franja": n, title: medido}, insigniaFranja(n), h("div", {class: "barra-banda", role: "progressbar", "aria-label": n === "day" ? L("Tiempo encendido de día", "On time by day") : L("Tiempo encendido de noche", "On time by night"),
      "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": String(Math.round(p))}, h("i", {style: "width:" + p.toFixed(1) + "%"})), h("b", {}, fmt(p, 0) + "\u00a0%"));
  });
  return filas.length ? h("div", {class: "uso-franjas", "data-uso-24h": ""}, titulo ? h("div", {class: "eyebrow"}, L("Tiempo encendido en 24 h", "On time in 24 h")) : null, ...filas) : null;
}
function usoSalida24h(duty) {
  const partes = [[L("d\u00eda", "day"), duty?.day], [L("noche", "night"), duty?.night]].filter(([, tramo]) => Number.isFinite(tramo?.pct))
    .map(([nombre, tramo]) => nombre + " " + Math.round(tramo.pct) + "\u00a0%");
  return partes.length ? T.uso24 + " " + partes.join(" \u00b7 ") : null;
}

// controles (opcional): lo que va adentro de la fila abierta, abajo de lo observado (Estado pone ON/AUTO/OFF).
// breve (Estado): abierta muestra el uso y los botones; lo reportado y la causa, sólo si algo no coincide.
// Un manual en Estado se ve sin abrir la fila: el plazo si lo tiene y «Volver a automático».
function lineaManualSalida(o, alAutomatico) {
  return h("div", {class: "salida-manual", "data-salida-manual": o.key},
    Number.isFinite(o.manual_remaining_s) ? cuenta(o.manual_remaining_s, L("Quedan ", ""), L("", " left")) : null,
    orderButton(o.key, T.auto, () => alAutomatico(o)));
}
// «3 min», «1 h 5 min», «4 días»: hace cuánto que una salida está así.
function tiempoCorto(s) {
  if (s < 60) return Math.round(s) + "\u00a0s";
  if (s < 3600) return Math.floor(s / 60) + "\u00a0min";
  const horas = Math.floor(s / 3600), minutos = Math.floor(s % 3600 / 60), dias = Math.floor(s / 86400);
  return dias ? dias + (dias === 1 ? L("\u00a0día", "\u00a0day") : L("\u00a0días", "\u00a0days")) : horas + "\u00a0h" + (minutos ? " " + minutos + "\u00a0min" : "");
}
function filaSalidaDe({s, recibido, co2, nombres, controles, breve = false, sinContacto = () => false, reglas = [], alAutomatico = null, haciendo = () => null}) {
  return (o) => {
    const quien = quienManda(o, s.controllers, reglas);
    const contactoPerdido = sinContacto(o);
    // El estado, el problema y el desacuerdo salen de evidenciaSalida, la misma de Equipos: el verde queda para lo confirmado
    // y en la gracia del master no hay problema todavía.
    const evidencia = evidenciaSalida(o, contactoPerdido), problema = evidencia.problema;
    const reportado = breve ? null : (evidencia.desacuerdo ? L("estado reportado ", "reported state ") + (o.observed ? "ON" : "OFF") : null);
    const detalle = breve ? reportado : [o.owner ? hace(segs(o.since_s)) : null, reportado, usoSalida24h(o.duty_24h),
      o.starts_today != null ? T.arranquesHoy + "\u00a0" + o.starts_today : null].filter(Boolean).join(" · ");
    const porVencer = o.manual && o.manual_remaining_s !== null && o.manual_remaining_s <= POR_VENCER_S;
    const observacion = detalleObservacionSalida(o, recibido);
    const alerta = !!problema || contactoPerdido || porVencer;
    const indicador = o.manual || alerta ? h("span", {class: "salida-aviso", role: "img",
      "aria-label": o.manual ? "Manual" : problema || (contactoPerdido ? NODO_SIN_RESPUESTA : CONFIRMACION_PENDIENTE)},
      icono(o.manual ? "mano" : "alerta", "small")) : null;
    const aire = s.aire && s.aire.output === o.key ? s.aire : null;
    const confirmacion = o.manual ? estadoManualSalida(o, contactoPerdido, recibido) : null;
    const etiqueta = o.manual ? estadoManualSalida(o, contactoPerdido, recibido, true)
      : h("span", {class: "salida-estado " + evidencia.clase, "data-salida-estado": o.key}, estadoVisibleSalida(o, evidencia));
    const arranque = textoArranque(o.starts_in_s);
    // Segunda línea: quién la maneja y desde cuándo está así. Si informa otra cosa que la ordenada, eso.
    // Una orden suelta que no es la ventilación no tiene un automático detrás. De un atajo el master publica desde cuándo rige lo de abajo, y 0 es que no lo sabe.
    const maneja = o.manual ? L("a mano", "by hand") : !o.owner ? bajo(T.sinOrdenes) : o.owner === "base" && !CAUSA_VENTILACION.has(o.cause) ? DUENO.base
      : o.owner === "atajo" ? L("por un atajo", "by a shortcut") : L("automático", "automatic");
    const sub = [maneja, arranque ? null : haciendo(o), evidencia.desacuerdo ? (o.on ? L("se le pidió prender", "asked to turn on") : L("se le pidió apagar", "asked to turn off"))
      : !arranque && o.owner && o.owner !== "atajo" && !(o.owner === "base" && !o.since_s) && Number.isFinite(o.since_s) ? hace(tiempoCorto(o.since_s)) : null].filter(Boolean).join(", ");
    return h("div", {}, h("details", {class: "salida" + (porVencer ? " por-vencer" : ""), "data-key": o.key, "data-vence": "", open: salidasAbiertas.has(o.key),
      ontoggle: (e) => { if (e.currentTarget.open) salidasAbiertas.add(o.key); else salidasAbiertas.delete(o.key); }},
      h("summary", {}, icono(co2.has(o.key) ? "co2" : ICONO_SALIDA[o.role] || ICONO_SALIDA[variableDe(o.key)] || "enchufe"),
        h("span", {class: "salida-texto"}, h("span", {class: "nombre"}, nombres.get(o.key)),
          h("span", {class: "salida-sub" + (evidencia.desacuerdo ? " bad" : "")}, sub, arranque ? h("span", {"data-arranque-en": o.key}, ", " + arranque.toLowerCase()) : null)),
        indicador, etiqueta, flechaMarca()),
      // Con lo reportado detallado abajo, la pastilla sólo aparece si algo no coincide (si no, dice dos veces lo mismo).
      !breve ? h("div", {class: "detalle"}, !o.manual && (problema || !observacion) ? chipEvidenciaSalida(o, {sinSenal: contactoPerdido, recibido}) : null, confirmacion, o.manual ? chipManual(o) : null, h("span", {class: "mute causa"}, quien))
        // En AUTO la causa dice quién la maneja; en manual sobra (la mano y la pastilla ya lo dicen).
        // En Estado no va quién la maneja («Ambiente X · pide»): la pastilla ya dice Auto o Manual.
        // El plazo y «Volver a automático» del manual van una sola vez, en su línea de abajo.
        : problema || confirmacion ? h("div", {class: "detalle"}, confirmacion, !o.manual && problema ? chipEvidenciaSalida(o, {sinSenal: contactoPerdido, recibido}) : null) : null,
      detalle ? h("div", {class: "mute detalle"}, inicial(detalle)) : null,
      breve ? barrasUso24h(o.duty_24h) : null,
      // Un manual que el master no puede cumplir (bloqueo) también se explica: pedido, orden y motivo.
      breve && !problema && !(o.manual && o.manual_cmd && o.effective_command && o.manual_cmd.on !== o.effective_command.on) ? null : observacion,
      controles ? controles(o) : null,
      // Las salidas de la fila van como botones en una fila propia (Estado agrega acá el de mover la salida).
      h("div", {class: "acciones salida-acciones"},
        h("a", {class: "btn ghost salida-equipo", href: "#dispositivos?salida=" + encodeURIComponent(o.key),
          "aria-label": L("Ver ", "See ") + nombres.get(o.key) + L(" en Equipos", " in Devices")}, L("Ver en Equipos", "See in Devices")),
        aire ? h("a", {class: "btn ghost", href: "#aire"}, L("Abrir Aire", "Open Air")) : null)),
      breve && o.manual && alAutomatico ? lineaManualSalida(o, alAutomatico) : null);
  };
}

