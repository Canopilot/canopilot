const salidasAbiertas = new Set();

// Las órdenes de una misma salida se serializan, incluso durante un refresco o navegación.
const pendingOrders = new Set(), manualHistory = new Map();
function orderButton(key, label, send, style = "ghost") {
  return requiereMaster(h("button", {class: style, "data-order": key, disabled: pendingOrders.has(key), onclick: send}, label));
}
function sincronizarBotonOrden(b) {
  const locked = pendingOrders.has(b.dataset.order);
  b.disabled = locked || !!b._bloqueo || (b._validator ? b._validator.errors > 0 : false);
  if (locked) b.setAttribute("aria-busy", "true"); else b.removeAttribute("aria-busy");
  pintarDisponibilidadMaster(b);
}
function lockOrder(key, locked) {
  if (locked) pendingOrders.add(key); else pendingOrders.delete(key);
  document.querySelectorAll("[data-order]").forEach((b) => {
    if (b.dataset.order !== key) return;
    sincronizarBotonOrden(b);
  });
}
async function order(key, path, body, undo, draw, message = L("Orden pedida", "Command requested"), onSent, onError) {
  if (pendingOrders.has(key)) return;
  lockOrder(key, true);
  let sent = false;
  try {
    const res = await api(path, body);
    if (onSent) onSent();
    sent = true;
    lockOrder(key, false);
    // Una nueva orden vuelve obsoleto el Deshacer anterior sobre la misma salida.
    document.querySelectorAll(".toast[data-order]").forEach((t) => { if (t.dataset.order === key) t.remove(); });
    toast(typeof message === "function" ? message(res) : message, undo ? async () => {
      if (pendingOrders.has(key)) throw new Error(L("Esperar a que termine la orden en vuelo", "Wait for the command in flight to finish"));
      lockOrder(key, true);
      try { await undo(); } finally { lockOrder(key, false); }
      await draw();
    } : null);
    document.querySelector(".toast:last-child").dataset.order = key;
    await draw();
  } catch (e) {
    if (onError && await onError(e)) return;
    if (e.uncertain && draw) {
      try { await draw(); } catch { /* el aviso de resultado incierto sigue siendo lo principal */ }
    }
    toast(e.message);
  }
  finally { if (!sent) lockOrder(key, false); }
}
async function riegoOrder(path, body, draw, message) {
  const key = "riego";
  if (pendingOrders.has(key)) return;
  lockOrder(key, true);
  try {
    const res = await api(path, body);
    // En cola todavía no salió agua: no se dice que ya se ejecutó.
    toast(res && res.queued ? L("En cola", "Queued") : typeof message === "function" ? message(res) : message);
    await draw();
  }
  catch (e) {
    if (e.uncertain) {
      try { await draw(); } catch { /* conservar el aviso aunque falle la consulta */ }
    }
    toast(e.message);
  }
  finally { lockOrder(key, false); }
}

// Deshacer restaura las órdenes conocidas por esta sesión.
function manualPrevio(o) {
  const prev = manualHistory.get(o.key);
  return o.manual && prev && (prev.until === null || prev.until > Date.now()) ? prev : null;
}
async function restaurarManual(o, prev) {
  if (prev) {
    const minutes = prev.until === null ? 0 : Math.max(1 / 60, (prev.until - Date.now()) / 60000);
    if (prev.until !== null && prev.until <= Date.now()) { await api("auto", {output: o.key}); manualHistory.delete(o.key); return; }
    await api("manual", {...prev.body, minutes}); manualHistory.set(o.key, prev);
  } else { await api("auto", {output: o.key}); manualHistory.delete(o.key); }
}
const volverAutomatico = (o, draw) => {
  const prev = manualPrevio(o);
  return order(o.key, "auto", {output: o.key}, () => restaurarManual(o, prev), draw,
    prev ? L("Automático activado", "Automatic on") : L("Automático activado · Deshacer conserva automático: faltan detalles del manual previo", "Automatic on · Undo keeps automatic: details of the previous manual are missing"));
};
function avisoPedidoManual(o, request, prev) {
  return L("Pedido ", "Requested ") + (request.on ? "ON" : "OFF") +
    (o.manual && !prev ? L(" · Deshacer vuelve a automático", " · Undo returns to automatic") : "");
}
// El master suma al plazo vigente sin reenviar ni reconstruir la orden manual.
async function extenderManual(o, draw) {
  if (pendingOrders.has(o.key)) return;
  lockOrder(o.key, true);
  try {
    const r = await api("manual/extend", {key: o.key, minutes: 15});
    const prev = manualPrevio(o);
    if (prev) manualHistory.set(o.key, {...prev, until: Date.now() + r.manual_remaining_s * 1000});
    document.querySelectorAll(".toast[data-order]").forEach((t) => { if (t.dataset.order === o.key) t.remove(); });
    toast(L("Manual extendido 15\u00a0min", "Manual extended 15 min"));
    await draw();
  } catch (e) { toast(e.message); }
  finally { lockOrder(o.key, false); }
}
// Un aire va en frío o calor con temperatura, o apagado. Sin casilla explícita siempre hay duración.
// corto: la portada rotula ON/AUTO/OFF y no lleva nota (el plazo está en «Cambiar duración»); Control y Equipos dicen qué hace cada botón.
let arrastrandoNivel = false;
function estadoCorteLuz(power) {
  if (Number.isFinite(power.resume_in_s))
    return L("Alimentación cortada · Vuelve al horario en ", "Power cut · Schedule resumes in ") + dur(power.resume_in_s);
  if (Number.isFinite(power.resume_at_s))
    return L("Alimentación cortada · Vuelve al horario cuando el master recupere la hora y venza el plazo",
      "Power cut · Schedule resumes when the master clock returns and the timer expires");
  return L("Alimentación cortada (mantenimiento) · Tocar Reanudar", "Power cut (maintenance) · Tap Resume");
}

function controlesCorteLuz(o, draw, power, esAlimentacion) {
  const pedir = (body, texto) => order(o.key, "light/maintenance", body, null, draw, texto);
  const reanudar = power.maintenance ? orderButton(o.key, L("Reanudar", "Resume"),
    () => pedir({on: false}, L("Reanudación pedida", "Resume requested"))) : null;
  const timed = esAlimentacion && (!power.maintenance || Number.isFinite(power.resume_at_s)) ?
    orderButton(o.key, L("Apagar por 30 min", "Turn off for 30 min"),
      () => pedir({on: true, minutes: 30}, L("Apagado por 30 min pedido", "30-minute shutoff requested"))) : null;
  // Panel de confirmación en el lugar, como panelQuitar (equipos.js); el texto de impacto es el del confirm anterior.
  const corte = h("div", {class: "notice warning corte-panel", "data-corte-panel": "", hidden: true},
    h("p", {}, L("¿Cortar la alimentación hasta Reanudar?", "Cut the power until Resume?")),
    h("div", {class: "acciones"},
      orderButton(o.key, L("Confirmar corte", "Confirm cut"), () => { corte.hidden = true; return pedir({on: true}, L("Corte de alimentación pedido", "Power cut requested")); }, "danger"),
      h("button", {class: "ghost", type: "button", onclick: () => { corte.hidden = true; }}, T.cancelar)));
  const maintenance = esAlimentacion && (!power.maintenance || Number.isFinite(power.resume_at_s)) ?
    orderButton(o.key, L("Cortar alimentación (mantenimiento)", "Cut power (maintenance)"), () => { corte.hidden = false; }) : null;
  return h("div", {class: "manual", "data-corte": ""},
    power.maintenance ? h("p", {}, estadoCorteLuz(power)) : null, h("div", {class: "acciones"}, timed, maintenance, reanudar), maintenance ? corte : null);
}

function manualControls(o, draw, validadores, corto = false, nombreEnBoton = "", nombreAria = "") {
  const v = validator();
  if (validadores) validadores.push(v);
  const seleccionado = () => !o.manual ? "AUTO" : (o.manual_cmd?.on ?? o.on) ? "ON" : "OFF";
  const boton = (modo, texto, send, validar = false) => {
    const b = orderButton(o.key, texto, send);
    b.setAttribute("aria-pressed", String(modo === seleccionado()));
    b.dataset.modo = modo;
    if (validar) v.guard(b);
    return b;
  };
  // Bomba y válvulas las maneja la secuencia: en vez de botones muertos, el camino para regar a mano.
  if (o.riego) return h("div", {class: "manual"},
    h("p", {class: "mute bloqueo-riego"}, L("La secuencia de riego maneja esta salida. ", "The irrigation sequence drives this output. "),
      h("a", {class: "btn ghost chico", href: "#riego"}, L("Regar a mano en Riego", "Water by hand in Irrigation"))));
  // Sin `state.light` esto no corre: el OFF/ON manual queda como hoy. `dimmable` omitido no cuenta (sólo true explícito).
  const power = luzVigente?.power;
  const esAlimentacion = !!power?.key && o.key === power.key;
  if (esAlimentacion || (power?.maintenance && o.dimmable === true))
    return controlesCorteLuz(o, draw, power, esAlimentacion);
  const nombre = nombreEnBoton || nombreAria || nombreSalidaVisible(o.key);
  const textoOff = L("Apagar ", "Turn off ") + nombre;
  const mins = kept("min:" + o.key, h("input", {type: "number", min: 1, max: 10080, step: 1, value: 30}));
  if (!o.co2) v.check(mins, RULE.entre(1, 10080, "\u00a0min"));
  // Sin borrador, el manual es sin plazo: lo frena AUTO u otra orden, no un vencimiento que nadie mira. Sólo un manual
  // vigente con plazo arranca mostrando minutos (los 30 de fábrica quedan para cuando destildás «sin plazo»).
  // La luz regulable es la excepción: un ON manual le gana al horario, y sin plazo dejaría las luces prendidas de noche.
  const sinPlazoDeFabrica = () => o.manual === true ? !Number.isFinite(o.manual_remaining_s) : o.dimmable !== true;
  const forever = h("input", {type: "checkbox", checked: !o.co2 && (drafts["forever:" + o.key] ?? sinPlazoDeFabrica()) === true, "data-draft": "forever:" + o.key});
  // El borrador se guarda sólo cuando lo tocás: dibujar no lo fija, así el próximo manual vuelve a mandar en el arranque.
  const duration = () => { mins.disabled = forever.checked && !o.co2; };
  forever.addEventListener("change", () => { drafts["forever:" + o.key] = forever.checked && !o.co2; duration(); v.refresh(); }); duration();
  const temp = kept("temp:" + o.key, h("input", {type: "number", step: "0.5", value: 24}));
  const modo = kept("mode:" + o.key, select({cool: L("Frío", "Cool"), heat: L("Calor", "Heat")}, "cool"));
  if (o.climate) v.check(temp, RULE.varias(RULE.requerido(L("Falta la temperatura", "The temperature is missing")), RULE.entre(5, 40, "\u00a0°C"),
    RULE.avisar((n) => n < 16 || n > 30, L("Fuera de 16 a 30\u00a0°C: poco habitual para un aire", "Outside 16 to 30 °C: unusual for an air conditioner"))));
  const send = (on, level) => {
    if (!v.refresh()) return;
    // CO₂ no tiene campo Minutos: su OFF no lleva plazo (queda hasta AUTO). El ON va por el paso de segundos.
    const minutes = o.co2 ? 0 : forever.checked ? 0 : mins.value.trim() === "" ? 30 : Number(mins.value);
    if (minutes !== 0 && (!Number.isFinite(minutes) || minutes <= 0 || minutes > 10080) || minutes === 0 && !forever.checked && !o.co2) {
      toast(L("Indicar minutos mayores que 0, hasta 10080", "Enter minutes greater than 0, up to 10080")); return;
    }
    const prev = manualPrevio(o);
    const request = {output: o.key, minutes, on, ...(o.climate && on ? {mode: modo.value, temp: Number(temp.value)} : {}), ...(on && Number.isFinite(level) ? {level} : {})};
    return order(o.key, "manual", request, () => restaurarManual(o, prev), draw,
      avisoPedidoManual(o, request, prev),
      () => manualHistory.set(o.key, {body: request, until: minutes === 0 ? null : Date.now() + minutes * 60000}));
  };
  // CO₂: ON sólo muestra el plazo en segundos; OK envía. Nada sale a la red antes del OK.
  const vPlazo = validator();
  if (validadores) validadores.push(vPlazo);
  const seg = o.co2 ? kept("seg:" + o.key, h("input", {type: "number", min: 1, max: 300, step: 1, value: 60})) : null;
  if (seg) vPlazo.check(seg, RULE.varias(RULE.requerido(L("Ingresar cuántos segundos", "Enter how many seconds")), RULE.entre(1, 300, " s")));
  const enviarPlazo = () => {
    if (o.gasBloqueo || !vPlazo.refresh()) return;
    const segundos = Number(seg.value);
    const prev = manualPrevio(o);
    const request = {output: o.key, minutes: segundos / 60, on: true};
    return order(o.key, "manual", request, () => restaurarManual(o, prev), draw,
      avisoPedidoManual(o, request, prev),
      () => { panelPlazo.hidden = true; manualHistory.set(o.key, {body: request, until: Date.now() + segundos * 1000}); });
  };
  const okPlazo = o.co2 ? orderButton(o.key, "OK", enviarPlazo) : null;
  if (okPlazo) vPlazo.guard(okPlazo);
  const panelPlazo = o.co2 ? h("div", {class: "co2-plazo", "data-editor-app": "", hidden: true}, field(L("Segundos", "Seconds"), seg), okPlazo) : null;
  const abrirPlazo = () => { panelPlazo.hidden = false; vPlazo.refresh(); };
  const botonOn = boton("ON", "ON", o.co2 ? abrirPlazo : () => send(true), !o.co2);
  const bloqueoGas = o.co2 ? h("p", {class: "notice co2-sin-manual", role: "status", hidden: true}) : null;
  const botonOff = boton("OFF", textoOff, () => send(false), !o.co2);
  botonOff.setAttribute("aria-label", textoOff);
  // El botón dice qué hace y por cuánto: el plazo que muestra es el que manda send(). CO₂ pide sus segundos aparte.
  const nota = h("p", {class: "mute nota-manual"});
  // El plazo del próximo ON/OFF queda a la vista también en Estado, donde la nota no va: un OFF de 30 min no es un OFF para siempre.
  const plazoSum = h("span", {class: "plazo-sum"});
  // En la fila de Equipos entra sólo el plazo; el texto completo queda para el lector.
  const plazoCorto = h("span", {class: "plazo-corto", "aria-hidden": "true"});
  const rotular = () => {
    botonOff.textContent = nombreEnBoton ? textoOff : "OFF";
    if (o.co2) return;
    const plazo = forever.checked ? L("sin plazo", "with no limit") : dur((Number(mins.value) > 0 ? Number(mins.value) : 30) * 60);
    plazoSum.textContent = " · " + plazo;
    plazoCorto.textContent = forever.checked ? L("Sin plazo", "No limit") : L("Plazo ", "For ") + plazo;
    nota.textContent = (o.climate ? "ON = " + modo.selectedOptions[0]?.textContent + L(" a ", " at ") + temp.value + "\u00a0°C. " : "") +
      (forever.checked ? L("ON y OFF, sin plazo: OFF también detiene el automático hasta tocar AUTO.", "ON and OFF, with no limit: OFF also holds the automatic until you tap AUTO.")
        : L("ON y OFF por ", "ON and OFF for ") + plazo + L(": OFF también detiene el automático durante ese plazo.", ": OFF also holds the automatic for that time."));
  };
  // Una luz regulable lleva su nivel: soltar el slider manda ON a ese nivel, con el mismo plazo que el botón ON.
  const regulable = o.dimmable === true;
  const nivelActual = () => [o.manual ? o.manual_cmd?.level : null, o.reported?.level, luzVigente?.level_pct].find((n) => Number.isFinite(n) && n >= 1);
  const deslizador = regulable ? h("input", {type: "range", min: 1, max: 100, step: 1, value: Math.round(nivelActual() ?? 100),
    "data-nivel-salida": o.key, "aria-label": L("Nivel de ", "Level of ") + nombreSalidaVisible(o.key)}) : null;
  const nivelTexto = regulable ? h("span", {class: "nivel-valor"}, deslizador.value + "\u00a0%") : null;
  if (regulable) {
    // Mientras lo arrastrás, el refresco de Estado espera: si no, rehace la fila y el slider se suelta solo.
    deslizador.addEventListener("pointerdown", () => { arrastrandoNivel = true; });
    for (const ev of ["pointerup", "pointercancel", "blur"]) deslizador.addEventListener(ev, () => { arrastrandoNivel = false; });
    deslizador.addEventListener("input", () => { nivelTexto.textContent = deslizador.value + "\u00a0%"; });
    deslizador.addEventListener("change", () => {
      arrastrandoNivel = false;
      // El horario la dejó apagada: mover el nivel no es un ON. Si no, el slider le gana al horario.
      if (o.cause === "luz:horario" && o.on !== true && o.manual !== true) {
        deslizador.value = String(Math.round(nivelActual() ?? 100));
        nivelTexto.textContent = deslizador.value + "\u00a0%";
        toast(L("El nivel no prende una luz apagada por el horario.", "The level does not turn on a light that is off by schedule."));
        return;
      }
      send(true, Number(deslizador.value));
    });
  }
  mins.addEventListener("input", rotular); forever.addEventListener("change", rotular);
  temp.addEventListener("input", rotular); modo.addEventListener("change", rotular); rotular();
  const panel = h("div", {class: "manual"},
    // El botón elegido va en verde si la salida está prendida y en rojo si está apagada, también en AUTO.
    h("div", {class: "selector-salida", role: "group", "data-salida-on": String(o.observed), "aria-label": L("Modo de ", "Mode of ") + nombreSalidaVisible(o.key)},
      botonOn, boton("AUTO", "AUTO", () => volverAutomatico(o, draw)), botonOff),
    regulable ? h("label", {class: "nivel-salida"}, h("span", {}, L("Nivel", "Level")), deslizador, nivelTexto) : null,
    bloqueoGas,
    panelPlazo,
    // Abierto o cerrado sobrevive al refresco (Control repinta los manuales cada 5 s): si no, se cierra mientras lo usás.
    h("details", {class: "campos-manual", open: drafts["abierto:" + o.key] === true,
      ontoggle: (e) => { drafts["abierto:" + o.key] = e.currentTarget.open; }}, sumFlecha(h("span", {class: "plazo-largo"}, o.climate ? L("Cambiar duración y modo", "Change duration and mode") : L("Cambiar duración", "Change duration"), o.co2 ? null : plazoSum), o.co2 ? null : plazoCorto),
      o.co2 || corto ? null : nota,
      h("div", {class: "grid2"}, o.co2 ? null : field(L("Minutos", "Minutes"), mins), o.climate ? field(L("Temperatura °C", "Temperature °C"), temp) : null,
        o.climate ? field(L("Modo", "Mode"), modo) : null),
      o.co2 ? h("p", {class: "mute"}, L("CO₂: Prender pide segundos (hasta 5\u00a0min); Apagar no tiene plazo y queda hasta Automático.", "CO₂: Turn on takes seconds (up to 5 min); Turn off has no time limit and stays until Automatic.")) : h("label", {class: "chk"}, forever, L("Sin vencimiento", "No expiry"))));
  panel._actualizarManual = (nuevo) => {
    o = nuevo;
    const selector = panel.firstElementChild;
    selector.dataset.salidaOn = String(o.observed);
    for (const b of selector.children) b.setAttribute("aria-pressed", String(b.dataset.modo === seleccionado()));
    botonOn._bloqueo = !!o.gasBloqueo;
    botonOn.title = o.gasBloqueo || "";
    sincronizarBotonOrden(botonOn);
    if (okPlazo) {
      okPlazo._bloqueo = !!o.gasBloqueo;
      sincronizarBotonOrden(okPlazo);
    }
    if (bloqueoGas) {
      bloqueoGas.hidden = !o.gasBloqueo;
      bloqueoGas.textContent = o.gasBloqueo ? L("Prender deshabilitado: ", "Turn on disabled: ") + o.gasBloqueo.replace(/\.$/, "") + "." : "";
    }
    if (drafts["forever:" + o.key] === undefined && forever !== document.activeElement) {
      forever.checked = !o.co2 && sinPlazoDeFabrica();
      duration();
    }
    if (deslizador && !arrastrandoNivel && deslizador !== document.activeElement) {
      deslizador.value = String(Math.round(nivelActual() ?? 100));
      nivelTexto.textContent = deslizador.value + "\u00a0%";
    }
    rotular();
  };
  panel._actualizarManual(o);
  return panel;
}

// El catálogo identifica CO₂ y riego; una clave que termina en /co2 cuenta como CO₂ aunque no tenga rol.
// Sin lectura de CO₂ válida, en el tope o con un bloqueo del guardián, el gas no abre: el ON manual sale deshabilitado
// con ese motivo (gasBloqueo). Tampoco abre la válvula cuyo borne el nodo todavía no confirmó (valve_port del master).
function salidasConRoles(s, devices) {
  const roles = new Map(devices.flatMap((d) => (d.links || []).map((l) => [l.key, l.role])));
  const guardia = s.co2_guard || {};
  const gasBloqueo = avisoEnIdioma(guardia.reading_block || ((guardia.blocks || [])[0] || {}).text || "");
  const sinBorne = L("Falta que el nodo confirme el borne de la válvula", "The node has not confirmed the valve channel yet");
  return {...s, outputs: (s.outputs || []).map((o) => {
    const co2 = ["co2", "co2_valvula"].includes(roles.get(o.key)) || /\/co2$/.test(o.key);
    return {...o, co2, gasBloqueo: co2 ? (o.valve_port?.confirmed === false ? sinBorne : gasBloqueo) : "", riego: ROL_RIEGO.test(roles.get(o.key) || "")};
  })};
}

