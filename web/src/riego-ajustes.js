// Presostato: con presostato la bomba queda prendida y cada riego sólo abre la válvula. Se guarda aparte del programa.
const AYUDA_PRESOSTATO = L("Con presostato la bomba queda prendida y cada riego sólo abre la válvula. Sin presostato, cada riego abre la válvula y prende la bomba.", "With a pressure switch, the pump stays on and each irrigation only opens the valve. Without a pressure switch, each irrigation opens the valve and turns on the pump.");
function bloquePresostato(s, draw) {
  const sel = kept("riego:presostato", select({si: L("Sí", "Yes"), no: "No"}, s.irrigation.pressure_switch ? "si" : "no"));
  const guardar = h("button", {type: "button", class: "guardar", onclick: async () => {
    try { await api("irrigation/pump", {pressure_switch: sel.value === "si"}); toast(L("Presostato guardado", "Pressure switch saved")); await draw(); }
    catch (e) { toast(e.message); }
  }}, L("Guardar", "Save"));
  return h("div", {class: "presostato"}, field(L("La bomba tiene presostato", "The pump has a pressure switch"), sel, AYUDA_PRESOSTATO), h("div", {class: "action"}, guardar));
}

// Avanzado (Ajustes): flujo, caudal mínimo y margen de vencido. Guardar manda sólo los campos que cambiaron frente al master, así no pisa los demás.
let avanzadoRiegoAbierto = false;
const AYUDA_AVANZADO = {
  flow_check_s: L("Segundos con la bomba prendida hasta el chequeo de flujo.", "Seconds with the pump on until the flow check."),
  flow_min: L("Umbral de la señal de flujo sí/no.", "Threshold of the yes/no flow signal."),
  grace_s: L("Un turno vencido hace más que esto no se recupera.", "A slot that went overdue longer ago than this is not made up.")
};
function bloqueAvanzadoRiego(s, draw, validadores) {
  const ir = s.irrigation, vr = validator();
  validadores.push(vr);
  const CAMPOS = [
    {key: "flow_check_s", label: L("Chequeo de flujo (s)", "Flow check (s)"), paso: "1", min: 5, max: 120, unidad: " s"},
    {key: "flow_min", label: L("Caudal mínimo", "Minimum flow"), paso: "0.1", min: 0.1, max: 10, unidad: ""},
    {key: "grace_s", label: L("Margen de vencido (s)", "Overdue margin (s)"), paso: "1", min: 0, max: 3600, unidad: " s"}
  ];
  const campos = CAMPOS.map((c) => {
    const input = kept("riego:avanzado:" + c.key, num(ir[c.key], c.paso));
    vr.check(input, RULE.varias(RULE.requerido(L("Ingresar un número", "Enter a number")), RULE.entre(c.min, c.max, c.unidad)));
    return {c, input};
  });
  const guardar = vr.guard(h("button", {type: "button", class: "guardar", onclick: async () => {
    const cambios = {};
    for (const {c, input} of campos) if (Number(input.value) !== Number(ir[c.key])) cambios[c.key] = Number(input.value);
    if (!Object.keys(cambios).length) { toast(L("Sin cambios en Avanzado", "No changes in Advanced")); return; }
    try { await api("irrigation/settings", cambios); toast(L("Avanzado guardado", "Advanced saved")); await draw(); }
    catch (e) { toast(e.message); }
  }}, L("Guardar", "Save")));
  return h("details", {class: "secundario", "data-riego": "avanzado", open: avanzadoRiegoAbierto, ontoggle: (e) => { avanzadoRiegoAbierto = e.currentTarget.open; }},
    sumFlecha(L("Caudal y chequeo de flujo", "Flow rate and flow check")),
    campos.map(({c, input}) => field(c.label, input, AYUDA_AVANZADO[c.key])),
    h("div", {class: "action"}, guardar));
}

function textoPruebaEnCurso(ir) {
  if (!ir.test) return "";
  return ir.test.kind === "pump"
    ? L("Prueba en curso: bomba sin válvula, restan ", "Test running: pump without valve, remaining ") + ir.test.remaining_s + " s"
    : L("Prueba en curso: zona ", "Test running: zone ") + ir.test.zone + L(", restan ", ", remaining ") + ir.test.remaining_s + " s";
}
function actualizarPruebaRiego(s) {
  const box = document.querySelector("[data-prueba-curso]");
  if (!box) return;
  const ir = s.irrigation || {};
  box.hidden = !ir.test;
  const p = box.querySelector("[data-prueba-texto]");
  if (p) p.textContent = textoPruebaEnCurso(ir);
  const enCurso = !!(ir.running || ir.test);
  document.querySelectorAll('[data-riego="probar"] button[data-order="riego"]').forEach((b) => {
    if (b.hasAttribute("data-parar-prueba")) return;
    b._bloqueo = b.dataset.bloqueoBase === "1" || enCurso;
    sincronizarBotonOrden(b);
  });
}
// Pruebas de salidas: abre una válvula sin bomba, o prende la bomba sin válvula, unos segundos. Cada fila tiene su validador: un error en una no frena a la otra.
const AVISO_BOMBA = L("Sin válvula abierta la bomba empuja contra cerrado: unos segundos y nada más.", "With no valve open, the pump pushes against a closed line: a few seconds and no more.");
const MOTIVO_PRESOSTATO = L("Con presostato la bomba queda prendida: no se prueba sola.", "With a pressure switch, the pump stays on: it is not tested on its own.");
function tarjetaPruebas({s, zonas, draw, validadores, sinSalida = () => false}) {
  const ir = s.irrigation;
  const enCurso = !!(ir.running || ir.test);
  const fila = ({id, rotulo, defecto, max, boton, enviar, bloqueo, bloqueoBase = false, mensaje, extra = null, estilo = "ghost"}) => {
    const seg = kept("probar:" + id, num(defecto, 1));
    const vf = validator();
    validadores.push(vf);
    vf.check(seg, RULE.varias(RULE.requerido(L("Ingresar cuántos segundos", "Enter how many seconds")), entreLim(1, max, " s")));
    const b = orderButton("riego", boton, () => riegoOrder("irrigation/test", enviar(Number(seg.value)), draw, mensaje), estilo);
    b.dataset.bloqueoBase = bloqueoBase ? "1" : "0";
    b._bloqueo = bloqueo;
    vf.guard(b);
    return h("div", {class: "prueba"}, h("div", {class: "acciones"}, field(rotulo, seg), b), extra);
  };
  const parar = orderButton("riego", L("Parar prueba", "Stop test"), () => riegoOrder("irrigation/test/stop", {}, draw, L("Prueba cortada", "Test stopped")), "danger");
  parar.dataset.pararPrueba = "";
  const cortar = h("div", {class: "riego-activo", "data-prueba-curso": "", hidden: !ir.test},
    h("p", {"data-prueba-texto": ""}, textoPruebaEnCurso(ir)), parar);
  const filas = zonas.map((n) => fila({id: "zona:" + n, rotulo: L("Segundos con la zona abierta", "Seconds with the zone open"), defecto: 30,max: LIM?.prueba_riego_max_s, boton: L("Abrir zona ", "Open zone ") + n + L(" sin bomba", " without pump"),
    enviar: (sg) => ({zone: n, seconds: sg}), bloqueo: enCurso || sinSalida(n), bloqueoBase: sinSalida(n), mensaje: L("Prueba de zona ", "Zone ") + n + L(" pedida", " test requested")}));
  filas.push(fila({id: "bomba", rotulo: L("Segundos de bomba", "Pump seconds"), defecto: 3,max: LIM?.prueba_bomba_max_s, boton: L("Probar bomba sin válvula", "Test pump without valve"), estilo: "danger peligro",
    enviar: (sg) => ({pump: true, seconds: sg}), bloqueo: enCurso || !!ir.pressure_switch, bloqueoBase: !!ir.pressure_switch, mensaje: L("Prueba de bomba pedida", "Pump test requested"),
    extra: h("div", {}, ir.pressure_switch ? h("p", {class: "mute"}, MOTIVO_PRESOSTATO) : null, h("p", {class: "mute"}, AVISO_BOMBA))}));
  return h("div", {class: "card", "data-riego": "probar"}, h("h2", {}, L("Probar salidas", "Test outputs")), cortar, filas);
}

// Total por zona del día: el ml es estimado (la señal de flujo es sí/no), así que el rótulo va siempre; sin ml, "sin caudal".
function bloqueEstimadoHoy(zonas) {
  if (!zonas || !zonas.length) return null;
  return h("div", {class: "estimado-hoy", "data-hoy": "estimado"}, h("p", {class: "mute"}, L("Estimado: no hay medición de caudal", "Estimated: there is no flow rate measurement")),
    zonas.map((z) => h("p", {"data-hoy-estimado": String(z.zone)}, nombreZona(z.zone) + " · " + cantidadTxt(z.s, false) + " · " + (z.ml != null ? L("estimado ", "estimated ") + cantidadTxt(z.ml, true) : L("sin caudal", "no flow rate")))));
}
function textoLineaHoy(x) {
  return x.at + " · " + L("pedido ", "requested ") + cantidadTxt(x.s, false) + (x.ml != null ? " · " + cantidadTxt(x.ml, true) : "") + (x.uncertain ? "" : " · " + (Number.isFinite(x.effective_s) ? L("efectivo ", "effective ") + cantidadTxt(x.effective_s, false) + (x.estimated ? L(" (estimado)", " (estimated)") : "") : L("sin dato efectivo", "no effective data"))) + (!x.uncertain && Number.isFinite(x.effective_ml) ? " · " + L("estimado ", "estimated ") + cantidadTxt(x.effective_ml, true) : "") + " · " + (x.origin === "manual" ? L("Manual", "Manual") : L("Programa", "Program")) + (x.uncertain ? L(" · interrumpido · efectivo incierto (≤ ", " · interrupted · effective uncertain (≤ ") + cantidadTxt(Number.isFinite(x.effective_max_s) ? x.effective_max_s : 0, false) + ")"
    : x.stopped ? L(" · Detenido", " · Stopped") : x.interrupted ? L(" · Interrumpido", " · Interrupted") : x.completed ? L(" · Hecho", " · Done") : "");
}
// Hoy: lo que sale hoy por zona (con total en s y ml) y lo próximo. El sondeo reescribe chip, cuenta y líneas, sin rehacer la tarjeta.
function tarjetaHoy(s, programa, sinLuz = false) {
  const avisoLuz = h("p", {class: "mute", "data-hoy-sin-luz": "", hidden: true});
  const cuerpo = h("div", {"data-hoy-cuerpo": ""});
  const el = h("div", {class: "card", "data-riego": "hoy"}, h("h2", {}, L("Hoy", "Today")), programa, avisoLuz, cuerpo);
  const pintar = (estado, sin = false) => {
    const ir = estado.irrigation || {}, hoy = ir.today || [], prox = ir.next || [];
    avisoLuz.hidden = !(sin && !ir.program_note);
    if (!avisoLuz.hidden) avisoLuz.textContent = L("Sin riego programado: la fase activa tiene 0 h de luz.", "No scheduled irrigation: the active phase has 0 h of light.");
    const zonasEst = ir.today_zones || [];
    let est = cuerpo.querySelector('[data-hoy="estimado"]');
    if (!zonasEst.length) est?.remove();
    else if (!est) cuerpo.prepend(bloqueEstimadoHoy(zonasEst));
    else {
      const lineas = [...est.querySelectorAll("[data-hoy-estimado]")];
      zonasEst.forEach((z, i) => {
        const t = nombreZona(z.zone) + " · " + cantidadTxt(z.s, false) + " · " + (z.ml != null ? L("estimado ", "estimated ") + cantidadTxt(z.ml, true) : L("sin caudal", "no flow rate"));
        if (lineas[i]) { lineas[i].textContent = t; lineas[i].dataset.hoyEstimado = String(z.zone); }
        else est.append(h("p", {"data-hoy-estimado": String(z.zone)}, t));
      });
      for (let i = zonasEst.length; i < lineas.length; i++) lineas[i].remove();
    }
    const zonasHoy = [...new Set([...hoy, ...prox].map((x) => x.zone))].sort((a, b) => a - b);
    const vacio = cuerpo.querySelector("[data-hoy-vacio]");
    if (!zonasHoy.length) {
      cuerpo.querySelectorAll("[data-hoy-zona]").forEach((n) => n.remove());
      if (!vacio) cuerpo.append(h("p", {class: "mute", "data-hoy-vacio": ""}, L("No hay riegos hoy ni próximos.", "No irrigation today and none upcoming.")));
    } else {
      vacio?.remove();
      for (const z of zonasHoy) {
        const riegos = hoy.filter((x) => x.zone === z), luego = prox.filter((x) => x.zone === z);
        let caja = cuerpo.querySelector(`[data-hoy-zona="${z}"]`);
        if (!caja) cuerpo.append(caja = h("div", {class: "riego-hoy-zona", "data-hoy-zona": String(z)}, h("h3", {}, nombreZona(z))));
        const efectivos = riegos.filter((x) => !x.uncertain && Number.isFinite(x.effective_s));
        const conMl = riegos.filter((x) => !x.uncertain && Number.isFinite(x.effective_ml));
        const totalS = efectivos.reduce((a, x) => a + x.effective_s, 0), totalMl = conMl.reduce((a, x) => a + x.effective_ml, 0);
        const estimado = riegos.some((x) => x.estimated || !Number.isFinite(x.effective_s));
        const total = efectivos.length ? (estimado ? L("total estimado ", "estimated total ") : L("total efectivo ", "effective total ")) + cantidadTxt(totalS, false) + (conMl.length ? " · " + cantidadTxt(totalMl, true) : "") + (efectivos.length < riegos.length ? L(" · parcial: faltan datos efectivos", " · partial: effective data missing") : "") : L("sin dato efectivo", "no effective data");
        const textoProx = luego.length ? L("Próximo: ", "Next: ") + luego.map((x) => x.at + " (" + (x.ml != null ? cantidadTxt(x.ml, true) : cantidadTxt(x.s, false)) + ")").join(", ") : "";
        let proximo = caja.querySelector(".riego-hoy-proximo");
        if (!textoProx) proximo?.remove();
        else if (proximo) proximo.textContent = textoProx;
        else caja.append(h("p", {class: "riego-hoy-proximo"}, textoProx));
        const textoCuenta = riegos.length ? riegos.length + (riegos.length === 1 ? L(" riego hoy · ", " irrigation today · ") : L(" riegos hoy · ", " irrigations today · ")) + total : "";
        let cuenta = caja.querySelector("[data-hoy-cuenta]");
        if (!textoCuenta) cuenta?.remove();
        else if (cuenta) cuenta.textContent = textoCuenta;
        else caja.append(h("p", {"data-hoy-cuenta": ""}, textoCuenta));
        let lineasBox = caja.querySelector("[data-hoy-lineas]");
        if (!lineasBox) caja.append(lineasBox = h("div", {"data-hoy-lineas": ""}));
        const nodos = [...lineasBox.querySelectorAll("[data-hoy-linea]")];
        riegos.forEach((x, i) => {
          const t = textoLineaHoy(x);
          if (nodos[i]) nodos[i].textContent = t;
          else lineasBox.append(h("p", {class: "mute", "data-hoy-linea": ""}, t));
        });
        for (let i = riegos.length; i < nodos.length; i++) nodos[i].remove();
      }
      const vigentes = new Set(zonasHoy.map(String));
      cuerpo.querySelectorAll("[data-hoy-zona]").forEach((n) => { if (!vigentes.has(n.dataset.hoyZona)) n.remove(); });
      // Una zona que aparece en el sondeo entra en su orden, no al final.
      const cajas = [...cuerpo.querySelectorAll("[data-hoy-zona]")];
      if (cajas.some((n, i) => n.dataset.hoyZona !== String(zonasHoy[i]))) zonasHoy.forEach((z) => cuerpo.append(cuerpo.querySelector(`[data-hoy-zona="${z}"]`)));
    }
  };
  el._pintarHoy = pintar;
  pintar(s, sinLuz);
  return el;
}

// La marca de reinicio es diagnóstico persistido: nunca una corrida que se pueda reanudar.
function avisoRiegoReinicio(ir) {
  const marca = ir.interrupted_boot;
  if (!marca) return null;
  const etapas = {
    valve_open: L("válvula abierta", "valve open"), pumping: L("regando", "irrigating"),
    pump_stopped: L("bomba apagada", "pump off"), valve_closed: L("válvula cerrada", "valve closed"),
    paused: L("pausado", "paused")
  };
  const etapa = etapas[marca.stage];
  return h("div", {class: "notice", "data-riego": "reinicio"},
    h("strong", {}, L("Interrumpido por reinicio", "Interrupted by restart")),
    h("p", {}, nombreZona(marca.zone) + " · " + (etapa ? L("Última etapa confirmada: ", "Last confirmed stage: ") + etapa : L("Sin etapa confirmada", "No confirmed stage"))),
    h("p", {}, L("El riego anterior no se reanuda automáticamente.", "The previous irrigation does not resume automatically.")));
}

