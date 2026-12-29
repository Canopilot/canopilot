// Ahora: regar a mano una zona por segundos o por ml, y pausar, reanudar o parar.
// Cierre de la tarjeta Riego de su pantalla (no el riegoAbierto de la portada): arranca abierta.
let riegoPantallaAbierto = true;
// «Último:» va en un hueco fijo: el sondeo la pone, la cambia o la saca sin rehacer la tarjeta.
const lineaUltimoRiego = (ir) => !ir.running && textoUltimoRiego(ir) ? h("p", {class: "mute", "data-ultimo-riego": ""}, textoUltimoRiego(ir)) : null;
// Pausar entra y sale con la corrida. El hueco queda montado para no rehacer la tarjeta en el sondeo.
function sincronizarAccionRiego(card, ir, draw) {
  const caja = card.querySelector("[data-accion-riego]");
  if (!caja) return;
  const esperandoPausa = ir.stage === "pause_requested" || ir.stage === "pausing";
  const esperandoReanudar = ir.stage === "resume_requested";
  const etiqueta = !ir.running || pedidoRiego || ir.stopping ? ""
    : esperandoPausa ? L("Pausando…", "Pausing…")
    : esperandoReanudar ? L("Reanudando…", "Resuming…")
    : ir.stage === "paused" ? L("Reanudar", "Resume")
    : L("Pausar", "Pause");
  if (!etiqueta) { caja.hidden = true; caja.replaceChildren(); delete caja.dataset.etiqueta; return; }
  caja.hidden = false;
  if (caja.dataset.etiqueta === etiqueta && caja.querySelector("button")) return;
  caja.dataset.etiqueta = etiqueta;
  const boton = etiqueta === L("Pausar", "Pause")
    ? orderButton("riego", etiqueta, () => riegoOrder("irrigate/pause", {}, draw, L("Pausa pedida", "Pause requested")))
    : etiqueta === L("Reanudar", "Resume")
    ? orderButton("riego", etiqueta, () => riegoOrder("irrigate/resume", {}, draw, L("Reanudación pedida", "Resume requested")))
    : h("button", {type: "button", disabled: true}, etiqueta);
  caja.replaceChildren(boton);
}
// «Regué»: anota un riego hecho a mano (manguera, regadera) con litros y hora opcionales. Es sólo un registro: no abre
// válvulas ni toca programas. La hora va como minutos atrás (hasta 48 h) para no depender del reloj del navegador.
const REGUE_MAX_MIN = 2880;
function tarjetaRegue(draw) {
  const litros = kept("regue:litros", num("", "any")), cuando = kept("regue:cuando", h("input", {type: "datetime-local"}));
  litros.min = "0";
  const vr = validator();
  vr.check(litros, RULE.mayorQue(0, L("Tiene que ser mayor que 0", "It must be greater than 0")));
  const haceMin = () => cuando.value ? Math.round((Date.now() - new Date(cuando.value).getTime()) / 60000) : 0;
  vr.check(cuando, () => { const m = haceMin(); return !Number.isFinite(m) || m < 0 ? L("No puede ser futura", "It cannot be in the future")
    : m > REGUE_MAX_MIN ? L("Hasta 48 h atrás", "Up to 48 h back") : null; }, {text: true});
  const enviar = orderButton("regue", L("Anotar", "Log"), () => {
    const body = {};
    if (litros.value !== "") body.liters = Number(litros.value);
    if (cuando.value) body.ago_min = haceMin();
    order("regue", "irrigation/hand", body, null, async () => { drafts["regue:litros"] = ""; drafts["regue:cuando"] = ""; await draw(); }, L("Riego anotado", "Irrigation logged"));
  }, "");
  vr.guard(enviar);
  vr.refresh();
  return h("details", {class: "card", "data-riego": "regue"}, sumFlecha(h("h2", {}, L("Anotar riego", "Log watering"))),
    h("p", {class: "mute"}, L("Anota un riego a mano. No abre válvulas.", "Logs a hand watering. It opens no valves.")),
    h("div", {class: "grid2"}, h("div", {}, field(L("Litros", "Liters"), litros)), h("div", {}, field(L("Hora (vacío: ahora)", "Time (empty: now)"), cuando))),
    h("div", {class: "action"}, enviar));
}
function tarjetaRiego({s, sensores, recibido, co2, nombres, salidasRiego, draw, validadores, zonas, caudal, cebado, regando, devices, infoZona = () => null, prepZona = () => null}) {
  const filaSalida = filaSalidaDe({s, recibido, co2, nombres}), problema = problemaRiego(s, salidasRiego, devices);
  // Riego puntual: sólo zonas con la válvula instalada. Un programa guardado sin salida no se elige acá.
  const instaladas = [...new Set(zonas)].filter((n) => Number.isInteger(n) && n >= 1).sort((a, b) => a - b);
  const pre = instaladas.length === 1 ? String(instaladas[0]) : "";
  const opciones = {};
  if (instaladas.length !== 1) opciones[""] = instaladas.length ? L("Elegir una zona", "Pick a zone") : L("Sin zonas instaladas", "No installed zones");
  for (const n of instaladas) opciones[String(n)] = nombreZona(n);
  const zone = kept("riego:zona", select(opciones, pre));
  zone.dataset.zonaRiego = "";
  const zonaValida = (v) => instaladas.some((n) => String(n) === v);
  if (instaladas.length === 1) zone.value = pre;
  else if (!zonaValida(zone.value)) zone.value = "";
  if (drafts["riego:zona"] !== zone.value) drafts["riego:zona"] = zone.value;
  const cant = kept("riego:cant", num(1));
  const unidad = kept("riego:unidad", select({min: L("minutos", "minutes"), s: L("segundos", "seconds"), ml: "ml"}, "min"));
  const calibrar = h("button", {type: "button", class: "ghost", "data-calibrar": "", hidden: true, onclick: () => { location.hash = enlaceCalibracionZona(zonaPedido()); }}, L("Calibrar", "Calibrate"));
  const aSegundos = (n) => Number(n) * (unidad.value === "min" ? 60 : 1);
  const maxCantidad = () => {
    const limite = segundosDisponiblesZona(infoZona(zone.value), cebado(Number(zone.value)));
    if (limite === null) return null;
    if (unidad.value === "ml") return sinCaudal() ? null : limite * caudal(Number(zone.value)) / 60;
    return unidad.value === "min" ? limite / 60 : limite;
  };
  const pasaMaximo = (valor) => {
    const max = maxCantidad();
    return max !== null && Number(valor) > max;
  };
  const mlOpt = () => unidad.querySelector('option[value="ml"]');
  const sinCaudal = () => !(caudal(Number(zone.value)) > 0);
  const motivoMl = h("p", {class: "mute", "data-ml": "motivo"});
  const pintarMl = () => {
    const sin = sinCaudal();
    mlOpt().disabled = sin;
    const medir = zonaValida(zone.value) && sin;
    calibrar.hidden = !medir;
    motivoMl.hidden = !medir;
    motivoMl.textContent = medir ? L("ml se habilita cuando la zona tenga caudal medido en Calibración.", "ml becomes available when the zone's flow rate is measured in Calibration.") : "";
  };
  pintarMl();
  zone.addEventListener("input", pintarMl);
  zone.addEventListener("change", pintarMl);
  const vrZona = validator(), vr = validator();
  validadores.push(vrZona, vr);
  const reglaZona = (z) => !instaladas.length ? L("No hay zonas con salida instalada", "There are no zones with an installed output") : zonaValida(z) ? null : L("Elegir una zona", "Pick a zone");
  vrZona.check(zone, reglaZona, {text: true});
  vr.check(zone, reglaZona, {text: true});
  vr.check(unidad, (u) => u === "ml" && sinCaudal() ? L("Esta zona no tiene caudal: medirlo en Calibración para regar en ml", "This zone has no flow rate: measure it in Calibration to irrigate in ml") : null, {text: true});
  vr.check(cant, RULE.varias(RULE.requerido(L("Ingresar cuánto regar", "Enter how much to irrigate")), RULE.mayorQue(0, L("Tiene que ser mayor que 0", "It must be greater than 0")),
    (n) => pasaMaximo(n) ? L("La cantidad con cebado supera el máximo de la zona", "Amount with priming exceeds the zone maximum") : null,
    RULE.avisar((n) => unidad.value !== "ml" && aSegundos(n) > 7200, L("Más de 2 horas de riego seguidas", "More than 2 hours of irrigation in a row"))));
  const ir = s.irrigation;
  reconciliarPedidoRiego(ir);
  const flujo = sensores.find((x) => variableDe(x.key) === "flujo" && x.value !== null);
  const esperandoPausa = ir.stage === "pause_requested" || ir.stage === "pausing";
  const esperandoReanudar = ir.stage === "resume_requested";
  const mensajeTiempo = pedidoRiego || ir.stopping || ir.confirmed === false || ir.remaining_s === null ? L("Esperando al equipo", "Waiting for the device")
    : ir.stage === "paused" ? L("Restan ", "") + dur(ir.remaining_s) + L("; el tiempo está detenido", " left; the time is stopped")
    : esperandoPausa ? L("Pausa solicitada; el tiempo quedó detenido mientras se confirma el apagado", "Pause requested; the time is stopped while the shutdown is confirmed")
    : esperandoReanudar ? L("Reanudando con ", "Resuming with ") + dur(ir.remaining_s) + L(" restantes", " left")
    : L("Quedan ", "") + dur(ir.remaining_s) + L(" en esta etapa", " left in this stage");
  const zonaPedido = () => Number(zone.value);
  const enviar = () => unidad.value === "ml" ? {zone: zonaPedido(), ml: Number(cant.value)} : {zone: zonaPedido(), seconds: aSegundos(cant.value)};
  // El botón y el aviso dicen la cantidad: «Regar 30 s», «Riego de 30 s pedido». Primario (style ""), no ghost.
  const cuanto = () => cant.value + " " + ({min: "min", s: "s", ml: "ml"})[unidad.value];
  const avisoPedido = (r) => L("Riego de ", "Irrigation of ") + cuanto() + (r && r.queued ? L(" en cola", " queued") : L(" pedido", " requested"));
  // «Regar -3 min» no; la cantidad va en el botón sólo si se puede pedir.
  const textoRegar = () => cant.value === "" || !(Number(cant.value) > 0) || pasaMaximo(cant.value) ? T.regar : T.regar + " " + cuanto();
  const regar = orderButton("riego", textoRegar(), () => enviarRiegoConfirmado("irrigate", enviar(), draw, avisoPedido), "");
  // Propiedades, no addEventListener: cant y unidad se reusan entre redibujos y los listeners no deben acumularse.
  regar.classList.add("regar-ya"); // ancho completo en celular, como el resto de las acciones principales
  const notaTope = h("p", {class: "mute", "data-riego-tope": "", hidden: true});
  // Con la preparación de la zona a la vista, el máximo se dice ahí una sola vez (con su «Cambiar»): ni la nota ni el
  // aviso de máximo lo repiten. Sin ella (master anterior) quedan como estaban.
  let conPreparacion = false;
  const pintarTope = () => {
    const z = infoZona(zone.value), max = maxCantidad();
    if (max === null) cant.removeAttribute("max");
    else cant.max = String(max);
    notaTope.hidden = conPreparacion || !(z?.maxS > 0);
    notaTope.textContent = notaTope.hidden ? "" : textoTopeZona(z);
    regar.textContent = textoRegar();
  };
  regar._pintarTope = pintarTope;
  cant.oninput = () => { regar.textContent = textoRegar(); };
  unidad.oninput = unidad.onchange = () => { pintarTope(); vr.refresh(); };
  const motivoAhora = h("p", {class: "mute", "data-bloqueo-regar": "", hidden: true});
  // El aviso de máximo (0 s o sin dato) va abajo con «Cambiar máximo» del equipo de la zona elegida; se reemplaza al cambiar de zona.
  const avisoAhora = h("div", {"data-caja-max": ""});
  // Preparación de la zona elegida: la misma función que Programas e Instalación.
  const prepAhora = h("div", {"data-caja-prep": ""});
  const aplicarBloqueoAhora = () => {
    const prep = zone.value ? prepZona(zone.value) : null;
    conPreparacion = !!prep;
    prepAhora.replaceChildren(...[prep].filter(Boolean));
    pintarTope();
    vrZona.refresh();
    aplicarBloqueoRegar(regar, motivoAhora, prep ? null : avisoAhora, infoZona(zone.value), s, false);
    if (prep) avisoAhora.replaceChildren(...[avisoLimitePerdido(infoZona(zone.value))].filter(Boolean));
  };
  vr.guard(regar);
  zone.onchange = aplicarBloqueoAhora;
  aplicarBloqueoAhora();
  // Pausar, reanudar y parar no dependen de la cantidad: un 409 de corrida activa lo muestra el pedido, no se esconde el control.
  // El hueco queda siempre: el sondeo mete o saca Pausar sin rehacer la tarjeta.
  const cola = ir.queue || [];
  const proximo = textoProximo(ir);
  const marca = marcaProblema(problema);
  marca.setAttribute("data-aviso-mudo", "");
  const parar = orderButton("riego-stop", T.parar, () => enviarRiegoConfirmado("irrigate/stop", {}, draw, L("Parada pedida", "Stop requested")), "danger");
  parar.dataset.pararRiego = "";
  parar.hidden = !(ir.running || pedidoRiego || cola.length);
  parar._bloqueo = pedidoRiego === "stop" || !!ir.stopping;
  parar.disabled = parar.disabled || parar._bloqueo;
  const el = h(ir.running ? "div" : "details", {class: "card irrigation col-der", open: !ir.running && riegoPantallaAbierto, ontoggle: (e) => { if (!ir.running) riegoPantallaAbierto = e.currentTarget.open; }},
    ir.running ? h("div", {class: "card-head"}, h("h2", {}, T.riego), marca, chipRiego(ir, regando), cuadrosZonas(regando))
      : sumFlecha(h("h2", {}, L("Riego manual", "Manual irrigation")), marca, chipRiego(ir, regando), cuadrosZonas(regando), proximo ? h("span", {class: "fila-sub"}, proximo) : null),
    ir.running ? h("div", {class: "riego-activo"},
      h("p", {"data-etapa-riego": ir.stage || ""}, ir.stage === "paused" ? L("Riego pausado · zona ", "Irrigation paused · zone ") + ir.zone + (ir.pausa_s != null ? L(" · desde hace ", " · for ") + dur(ir.pausa_s) : "") : estadoRiego(ir, regando) + " · " + nombreZona(ir.zone)),
      h("p", {class: "mute", "data-tiempo-riego": ""}, mensajeTiempo),
      esperandoPausa ? h("p", {class: "mute"}, L("El estado cambia a pausado después de confirmar bomba apagada y válvula cerrada.", "The status changes to paused after confirming the pump is off and the valve is closed.")) : null,
      flujo ? h("p", {class: "mute"}, L("Flujo: ", "Flow: ") + (flujo.value === 0 ? L("Sin flujo", "No flow") : fmt(flujo.value, 1))) : null,
      cola.length ? h("p", {class: "mute"}, L("En cola: ", "Queued: ") + cola.map((j) => L("zona ", "zone ") + j.zone + " (" + fmt(j.minutes, 1) + " min)").join(", ")) : null,
      cola.length || ir.total_remaining_s > 0 ? h("p", {class: "mute"}, L("Tiempo de riego pendiente: ", "Irrigation time pending: ") + dur(ir.total_remaining_s)) : null)
      : h("p", {class: "mute", "data-etapa-riego": ""}, (estadoRiego(ir, regando) === L("Detenido", "Stopped") ? L("Riego detenido", "Irrigation stopped") : estadoRiego(ir, regando)) + ". " + L("Elegir una zona instalada e ingresar cuánto regar.", "Pick an installed zone and set how much to irrigate.")),
    h("div", {"data-hueco-ultimo": ""}, lineaUltimoRiego(ir)),
    field(T.zona, zone),
    prepAhora,
    h("div", {class: "grid2 riego-cantidad"}, h("div", {}, field(L("Unidad", "Unit"), unidad), calibrar), h("div", {}, field(L("Cantidad", "Amount"), cant), notaTope)),
    motivoMl,
    h("div", {class: "action"}, regar),
    motivoAhora,
    avisoAhora,
    h("div", {class: "action", "data-accion-riego": "", hidden: true}),
    parar,
    salidasRiego.length ? h("details", {class: "secundario", open: bombaAbierta, ontoggle: (e) => { bombaAbierta = e.currentTarget.open; }},
      sumFlecha(L("Bomba y válvulas (", "Pump and valves (") + salidasRiego.length + ")", marcaProblema(problema)), h("div", {class: "list"}, salidasRiego.map(filaSalida))) : null);
  sincronizarAccionRiego(el, ir, draw);
  return el;
}

