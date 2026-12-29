const vpdHoja = (t, rh, off) => svp(t + off) - rh / 100 * svp(t);
// VPD y HR con la hoja `off` °C respecto del aire (0 = VPD del aire).
// Una franja (día o noche) fija la temperatura y UNA humedad: VPD o HR. La otra sale derivada a esa temperatura, se ve
// como texto y no se edita. `offset()` es el offset de hoja que vale en la franja: el de la sala de día (luces
// prendidas) y 0 de noche, así el VPD de la fase es el mismo con el que decide el master.
function franja(titulo, sp, offset, v, rampaAbierta) {
  const temp = num(sp.temp, "0.5"), tempFinal = num(sp.final?.temp, "0.5");
  const modo = select({vpd: "VPD", rh: L("HR", "RH")}, sp.vpd !== undefined ? "vpd" : "rh");
  const valor = num(sp[modo.value]), valorFinal = num(sp.final?.[modo.value]);
  tempFinal.setAttribute("data-final-temp", "");
  valorFinal.setAttribute("data-final-humidity", "");
  const etiqueta = () => modo.value === "vpd" ? (offset() ? L("VPD de hoja (kPa)", "Leaf VPD (kPa)") : "VPD (kPa)") : L("HR (%)", "RH (%)");
  const campoTemp = field(L("Temperatura °C", "Temperature °C"), temp);
  const campoTempFinal = field(L("Temperatura final °C", "Final temperature °C"), tempFinal);
  const campoValor = field(etiqueta(), valor), campoValorFinal = field(etiqueta(), valorFinal);
  const campoModo = field(L("Humedad por", "Humidity by"), modo);
  const derivada = h("p", {class: "mute derivada"});
  const cajaDerivada = h("div", {class: "derivada-caja"}, derivada);
  const refrescar = () => {
    const t = Number(temp.value), x = Number(valor.value), off = offset();
    const listo = temp.value !== "" && valor.value !== "" && Number.isFinite(t) && Number.isFinite(x);
    const otra = !listo ? NaN : modo.value === "vpd" ? rhParaVpdHoja(t, x, off) : vpdHoja(t, x, off);
    const posible = Number.isFinite(otra) && (modo.value === "rh" || (otra >= 0 && otra <= 100));
    derivada.textContent = !posible ? "" : (modo.value === "vpd" ? "≈ " + fmt(otra, 0) + L("\u00a0% HR", " % RH") : "≈ " + fmt(otra, 2) + L("\u00a0kPa de VPD", " kPa VPD") + (off ? L(" de hoja", " (leaf)") : "")) + L(" a ", " at ") + fmt(t, 1) + "\u00a0°C";
    campoValor.querySelector("label").firstChild.textContent = etiqueta();
    campoValorFinal.querySelector("label").firstChild.textContent = etiqueta();
    valor.step = valorFinal.step = modo.value === "vpd" ? "0.05" : "1";
    tempFinal.placeholder = temp.value;
    valorFinal.placeholder = valor.value;
  };
  // Al cambiar de modo el valor se convierte, para que el objetivo físico siga siendo el mismo.
  modo.addEventListener("change", () => {
    for (const [input, t] of [[valor, temp.value], [valorFinal, tempFinal.value || temp.value]]) {
      if (input.value === "" || t === "") continue;
      const y = modo.value === "vpd" ? vpdHoja(Number(t), Number(input.value), offset()) : rhParaVpdHoja(Number(t), Number(input.value), offset());
      if (Number.isFinite(y)) input.value = redondo(y, modo.value === "vpd" ? 2 : 1);
    }
    refrescar();
    v.refresh();
  });
  for (const [input, final] of [[temp, tempFinal], [valor, valorFinal]]) {
    let anterior = fval(input);
    input.addEventListener("input", () => {
      if (!rampaAbierta() && anterior !== null && fval(final) === anterior) final.value = input.value;
      anterior = fval(input);
      refrescar();
    });
    modo.addEventListener("change", () => { anterior = fval(input); });
  }
  const tempOk = RULE.varias(RULE.requerido(L("Falta la temperatura", "The temperature is missing")), RULE.entre(0, 50, "\u00a0°C"),
    RULE.avisar((n) => n < 15 || n > 32, L("Temperatura poco habitual para un cultivo", "Unusual temperature for a crop")));
  v.check(temp, tempOk);
  v.check(tempFinal, (n) => n === null ? null : tempOk(n));
  const humedadOk = (n, temperatura) => {
    if (n === null) return modo.value === "vpd" ? L("Falta el VPD", "The VPD is missing") : L("Falta la HR", "The RH is missing");
    if (modo.value === "rh") return n < 1 || n > 100 ? L("La HR tiene que estar entre 1 y 100\u00a0%", "The RH must be between 1 and 100 %") : n < 30 || n > 85 ? {warn: L("HR poco habitual (30 a 85\u00a0%)", "Unusual RH (30 to 85 %)")} : null;
    if (!(n > 0 && n <= 5)) return L("El VPD tiene que ser mayor que 0 y hasta 5\u00a0kPa", "The VPD must be greater than 0 and up to 5 kPa");
    const t = Number(temperatura), max = svp(t + offset());
    if (temperatura !== "" && t >= 0 && t <= 50 && n > max) return L("A ", "At ") + fmt(t, 1) + L("\u00a0°C el VPD máximo posible es ", " °C the maximum possible VPD is ") + fmt(max, 2) + "\u00a0kPa";
    return n < 0.4 || n > 2 ? {warn: L("VPD poco habitual (0,4 a 2\u00a0kPa)", "Unusual VPD (0.4 to 2 kPa)")} : null;
  };
  v.check(valor, (n) => humedadOk(n, temp.value));
  v.check(valorFinal, (n) => n === null && tempFinal.value === "" ? null
    : humedadOk(n ?? fval(valor), tempFinal.value || temp.value));
  refrescar();
  return {
    el: h("div", {class: "sub franja"}, h("b", {}, titulo),
      h("div", {class: "grid2"}, campoTemp, campoModo),
      h("div", {class: "grid2"}, campoValor, cajaDerivada)),
    final: h("div", {class: "sub"}, h("b", {}, titulo),
      h("div", {class: "grid2"}, campoTempFinal, campoValorFinal)),
    collect() {
      return {temp: Number(temp.value), [modo.value]: Number(valor.value),
        final: {temp: fval(tempFinal), [modo.value]: fval(valorFinal)}};
    }
  };
}

// Ciclo de cultivo: fechas AAAA-MM-DD en UTC para que la zona no corra un día.
const cicloDia = (iso) => { const [a, m, d] = iso.split("-").map(Number); return new Date(Date.UTC(a, m - 1, d)); };
// El calendario es una proyección del borrador, no una segunda programación guardada.
const calendarioFases = (phases, active, scheduled) => {
  const porNombre = new Map(phases.map((p) => [p.name, p])), filas = [], vistos = new Set(), pasadas = new Map();
  let fase = porNombre.get(active), desde = fase?.started_on || null, anterior = null;
  while (fase && !vistos.has(fase.name)) {
    vistos.add(fase.name);
    const pasada = (pasadas.get(fase.name) || 0) + 1;
    pasadas.set(fase.name, pasada);
    filas.push({fase, desde, anterior, pasada, override: !!anterior && filas.length === 1 && !!scheduled});
    const puntual = filas.length === 1 && scheduled;
    const destino = porNombre.get(puntual ? scheduled.name : fase.next);
    const dias = fase.duration_days;
    const fechaFin = desde && Number.isInteger(dias) && dias > 0 ? new Date(cicloDia(desde).getTime() + dias * 864e5) : null;
    const fin = puntual ? scheduled.on : fechaFin && Number.isFinite(fechaFin.getTime()) && fechaFin.getUTCFullYear() <= 9999
      ? fechaFin.toISOString().slice(0, 10) : null;
    if (!destino) { filas.push({fin: true, fase, pasada, desde: fin, anterior: filas[filas.length - 1]}); break; }
    // El salto puntual puede reabrir la activa; el grafo automático del destino
    // sigue siendo finito aunque vuelva a una fase anterior a ese salto.
    if (puntual) vistos.clear();
    anterior = filas[filas.length - 1];
    fase = destino;
    desde = fin;
  }
  return filas;
};
// qué cambia al empezar «nombre» hoy, sacado del mismo calendario: la fecha de inicio y el próximo
// cambio de fase (por plan o por la transición puntual que sigue vigente), o lo que falta para fecharlo.
// El master cambia de fase sólo con el cambio automático activado (plan y transición puntual): apagado, no promete
// ningún cambio. `plan` es el GET /phases (phases, scheduled, automatic); `unavailable` = no se pudo leer.
function efectoDeIniciar(plan, nombre, hoy) {
  if (!hoy) return [L("El master no tiene hora: no se puede fechar el inicio.", "The master has no time: the start cannot be dated.")];
  const inicio = L("Inicio: ", "Start: ") + ddmm(cicloDia(hoy)) + L(", día 1 de ", ", day 1 of ") + nombreFase(nombre) + ".";
  if (plan?.unavailable) return [inicio, L("No se pudo leer el plan de fases: no se sabe el próximo cambio.", "Could not read the phase plan: the next change is unknown.")];
  if (plan?.automatic !== true) return [inicio, L("Sin cambio automático: el cambio de fase es manual.", "No automatic change: phase changes are manual.")];
  const scheduled = plan.scheduled;
  const [, sigue] = calendarioFases((plan.phases || []).map((p) => p.name === nombre ? {...p, started_on: hoy} : p), nombre,
    scheduled && scheduled.name !== nombre ? scheduled : null);
  if (!sigue || sigue.fin) return [inicio, L("Sin cambio automático: ", "No automatic change: ") + nombreFase(nombre) + L(" no tiene fase siguiente.", " has no next phase.")];
  return [inicio, L("Próximo cambio: ", "Next change: ") + nombreFase(sigue.fase.name) + (sigue.desde ? L(" el ", " on ") + ddmm(cicloDia(sigue.desde)) + "."
    : L(", sin fecha: ", ", no date: ") + nombreFase(nombre) + L(" no tiene duración.", " has no duration."))];
}
const ddmm = (f) => String(f.getUTCDate()).padStart(2, "0") + "/" + String(f.getUTCMonth() + 1).padStart(2, "0");
const sumarDia = (iso) => iso === "9999-12-31" ? "" : new Date(cicloDia(iso).getTime() + 864e5).toISOString().slice(0, 10);
const errorDiaMes = () => L("Ingresar un día y mes válidos (DD/MM).", "Enter a valid day and month (DD/MM).");
const resolverDiaMes = (texto, minimo) => {
  const conAnio = /^(\d{1,2})\/(\d{1,2})\/(\d{4})$/.exec(texto.trim());
  if (conAnio && minimo) {
    const d = Number(conAnio[1]), m = Number(conAnio[2]), anio = Number(conAnio[3]), fecha = cicloDia(minimo);
    if (m < 1 || m > 12 || d < 1 || d > 31) return "";
    fecha.setUTCFullYear(anio, m - 1, d);
    if (fecha.getUTCMonth() !== m - 1 || fecha.getUTCDate() !== d) return "";
    const iso = fecha.toISOString().slice(0, 10);
    return iso >= minimo ? iso : "";
  }
  const partes = /^(\d{1,2})\/(\d{1,2})$/.exec(texto.trim());
  if (!partes || !minimo) return "";
  const [, d, m] = partes.map(Number), fecha = cicloDia(minimo), inicio = fecha.getUTCFullYear();
  if (m < 1 || m > 12 || d < 1 || d > 31) return "";
  // Ocho años cubren el salto máximo entre dos 29/02 en el calendario gregoriano.
  for (let anio = inicio; anio <= Math.min(9999, inicio + 8); anio++) {
    fecha.setUTCFullYear(anio, m - 1, d);
    if (fecha.getUTCMonth() === m - 1 && fecha.getUTCDate() === d) {
      const iso = fecha.toISOString().slice(0, 10);
      if (iso >= minimo) return iso;
    }
  }
  return "";
};
const campoDiaMes = (attrs = {}) => {
  const input = h("input", {type: "text", inputmode: "numeric", placeholder: "DD/MM", maxlength: 10, ...attrs});
  input.addEventListener("input", () => {
    if (/^\d{3,4}$/.test(input.value)) input.value = input.value.slice(0, 2) + "/" + input.value.slice(2);
  });
  return input;
};
const diasTexto = (n) => n + (n === 1 ? L(" día", " day") : L(" días", " days"));
// Transición programada: "pasa a flora el 20/10 a las 06:00"; sin hora, la de encendido de la fase nueva.
const transicionTexto = (s, fases) => {
  const hora = s.at || (fases.find((p) => p.name === s.name)?.lights_on ?? "");
  return L("pasa a ", "switches to ") + nombreFase(s.name) + L(" el ", " on ") + ddmm(cicloDia(s.on)) + (hora ? L(" a las ", " at ") + hora : "");
};
// Master::tick activa el destino al llegar su referencia diaria (o el `at` de clientes anteriores).
// Room::set_phase aplica su horario completo: las horas de luz no se interpolan entre fases.
const horarioTransicion = (actual, destino, fecha, at = "") => L("El horario de ", "The light schedule for ") + nombreFase(actual.name)
  + L(" sigue en ", " stays at ") + fmt(actual.light_minutes / 60, 1)
  + L(" h de luz por día hasta el ", " h of light per day until ") + ddmm(cicloDia(fecha))
  + L(" a las ", " at ") + (at || destino.lights_on) + ". "
  + L("Después se aplica el de ", "It then switches to ") + nombreFase(destino.name) + L(", con ", ", with ")
  + fmt(destino.light_minutes / 60, 1) + L(" h por día. El cambio es directo, sin ajuste gradual.", " h per day. The change is immediate, with no gradual adjustment.");
const resumenCambioLuz = (antes, despues) => antes.light_minutes === despues.light_minutes ? ""
  : L("La luz pasa de ", "Light goes from ") + fmt(antes.light_minutes / 60, 1) + L(" a ", " to ") + fmt(despues.light_minutes / 60, 1) + L("\u00a0h por día.", " h per day.");
// Las cerradas van de inicio a inicio + días − 1; la fase activa va en cicloActual.
const cicloFechas = (e) => {
  if (!e.started_on) return L("sin fecha", "no date");
  const desde = cicloDia(e.started_on);
  if (!Number.isFinite(e.days)) return L("desde ", "since ") + ddmm(desde);
  const fin = cicloDia(e.started_on); fin.setUTCDate(fin.getUTCDate() + e.days - 1);
  return ddmm(desde) + L(" a ", " to ") + ddmm(fin) + ", " + diasTexto(e.days);
};
const cicloLinea = (e) => nombreFase(e.phase) + " · " + cicloFechas(e);
// Línea de la fase activa: fase · día de la fase · desde (su días es el día de la fase, que sigue abierta).
const cicloActual = (e) => [nombreFase(e.phase), Number.isFinite(e.days) ? L("día ", "day ") + e.days : null,
  e.started_on ? L("desde ", "since ") + ddmm(cicloDia(e.started_on)) : null].filter(Boolean).join(" · ");
// El ciclo entero (día y semana desde que empezó): sólo con dos fases o más, si no repite la línea de la fase.
const cicloTotal = (c) => (c.entries || []).length < 2 || !Number.isFinite(c.day) ? null
  : L("Día ", "Day ") + c.day + L(" del ciclo", " of the cycle") + (Number.isFinite(c.week) ? " (" + L("semana ", "week ") + c.week + ")" : "")
    + (c.started_on ? L(" · empezó el ", " · started on ") + ddmm(cicloDia(c.started_on)) : "");
// Ciclo archivado: fin es el día en que empezó el ciclo siguiente (excluido); la fila muestra hasta fin − 1 día.
const rangoCiclo = (c) => {
  const ultimo = c.fin ? cicloDia(c.fin) : null;
  if (ultimo) ultimo.setUTCDate(ultimo.getUTCDate() - 1);
  return L("Ciclo ", "Cycle ") + c.n + " · " + (c.inicio ? ddmm(cicloDia(c.inicio)) : L("sin inicio", "no start")) + " – " + (ultimo ? ddmm(ultimo) : L("sin fin", "no end")) +
    " · " + (Number.isFinite(c.dias) ? diasTexto(c.dias) : L("sin días", "no days"));
};
// Resumen (JSON) de un ciclo archivado: ciclo-N-AAAA-MM-DD.json, con la fecha de inicio en el nombre.
async function descargarResumenCiclo(c) {
  try {
    const resumen = await api("cycle/archive?n=" + c.n);
    const url = URL.createObjectURL(new Blob([JSON.stringify(resumen, null, 2)], {type: "application/json"}));
    const link = h("a", {href: url, download: "ciclo-" + c.n + (c.inicio ? "-" + c.inicio : "") + ".json"});
    link.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
  } catch (e) { toast(L("No se pudo descargar el ciclo ", "Could not download cycle ") + c.n + ": " + e.message); }
}
// Datos (CSV) de un ciclo archivado: baja el CSV diario de cada día del ciclo (el de Gráficos, /cp/api/export) y los une
// con un solo encabezado en ciclo-N-AAAA-MM-DD.csv. Un día sin datos (404) se saltea y se lista al final; otro error corta.
async function descargarDatosCiclo(c, boton, estado) {
  if (!c.inicio || !c.fin) { toast(L("El ciclo ", "Cycle ") + c.n + L(" no tiene fechas completas para el CSV", " does not have complete dates for the CSV")); return; }
  const primero = cicloDia(c.inicio), ultimo = cicloDia(c.fin);
  ultimo.setUTCDate(ultimo.getUTCDate() - 1);
  const total = Math.round((ultimo - primero) / 86400000) + 1, faltan = [], filas = [];
  let encabezado = null;
  boton.disabled = true; estado.hidden = false; estado.textContent = "";
  try {
    for (let i = 0; i < total; i++) {
      const dia = new Date(primero.getTime() + i * 86400000), fecha = dia.toISOString().slice(0, 10);
      estado.textContent = L("día ", "day ") + (i + 1) + L(" de ", " of ") + total;
      const r = await fetch("/cp/api/export?" + new URLSearchParams({date: fecha}));
      if (r.status === 404) { faltan.push(ddmm(dia)); continue; }
      if (!r.ok) { const j = await r.json().catch(() => ({})); throw new Error(j.error || "error " + r.status + L(" el ", " on ") + ddmm(dia)); }
      const lineas = (await r.text()).split("\n");
      if (encabezado === null && lineas[0]) encabezado = lineas[0];
      filas.push(...lineas.filter((l) => l !== "" && l !== encabezado));
    }
    if (encabezado === null) { estado.textContent = L("Sin datos en el ciclo", "No data in the cycle"); toast(L("No hay datos en el ciclo ", "There is no data in cycle ") + c.n); return; }
    const url = URL.createObjectURL(new Blob([[encabezado, ...filas].join("\n") + "\n"], {type: "text/csv"})),
      link = h("a", {href: url, download: "ciclo-" + c.n + "-" + c.inicio + ".csv"});
    link.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
    estado.textContent = L("Listo", "Done") + (faltan.length ? L(". Días sin datos: ", ". Days without data: ") + faltan.join(", ") : "");
  } catch (e) { estado.textContent = ""; toast(L("No se pudo bajar el CSV del ciclo ", "Could not download the CSV of cycle ") + c.n + ": " + e.message); }
  finally { boton.disabled = false; }
}

function validarCo2Fases({co2s, co2Inputs, valorCo2}) {
  for (const c of co2s) {
    for (const fase of co2Inputs.keys()) {
      const texto = String(valorCo2(c.id, fase)).trim();
      if (texto === "") continue;
      const n = Number(texto);
      if (!Number.isFinite(n) || n < 0 || n > 5000)
        return L("El CO₂ de ", "The CO₂ of ") + (c.name || c.id) + L(" tiene que estar entre 0 y 5000 ppm", " must be between 0 and 5000 ppm");
    }
  }
  return "";
}

async function guardarFasesParcial({
  co2Invalido, fasesEditadas, opcionesEditadas, co2s, co2Inputs, valorCo2, diaCo2,
  targetsDe, fotoCo2, api, vigente, vig, cards, borradoresCo2, L, toast, T
}) {
  const invalido = co2Invalido();
  if (invalido) throw new Error(invalido);
  const editadas = fasesEditadas();
  const opciones = opcionesEditadas();
  const sucios = co2s.filter((c) => [...co2Inputs.keys()].some((fase) => valorCo2(c.id, fase) !== diaCo2(c.id, fase)));
  const pedidoCo2 = sucios.map((c) => ({id: c.id, targets: targetsDe(c)}));
  const fotoEnviada = JSON.stringify(fotoCo2());
  let fasesGuardadas = false;
  if (editadas.phases.length || Object.keys(opciones).length) {
    await api("phases", editadas.phases.length ? {patch: true, phases: editadas.phases, ...opciones} : opciones);
    if (!vigente()) return;
    fasesGuardadas = true;
    for (const c of cards) {
      const foto = editadas.bases.get(c._info.p.name);
      if (foto) c._info.base = foto;
    }
    vig.guardado("fases", "[" + cards.map((c) => c._info.base).join(",") + "]");
    for (const [clave, valor] of Object.entries(opciones)) vig.guardado(clave, JSON.stringify(valor));
  }
  if (pedidoCo2.length) {
    try {
      await api("controllers", {patch: true, controllers: pedidoCo2});
    } catch (e) {
      if (!fasesGuardadas) throw e;
      throw new Error(L("Horario guardado. No se pudo guardar el CO₂. ", "Schedule saved. CO₂ could not be saved. ") + (e.message || ""));
    }
    if (!vigente()) return;
    for (const pedido of pedidoCo2) {
      const i = co2s.findIndex((c) => c.id === pedido.id);
      if (i >= 0) co2s[i] = {...co2s[i], targets: pedido.targets};
      borradoresCo2.delete(pedido.id);
    }
    vig.guardado("co2", fotoEnviada);
  }
  toast(T.guardado);
}

// Barra del plan: un tramo por fase, del ancho de sus días. Las cerradas y lo que va de la activa se ven llenos, y el
// palito marca hoy, como en la barra de luz. Sin duración no hay hasta dónde medir: la fase se ve llena y sin palito;
// sin fecha de inicio no se sabe qué día es: tampoco hay palito.
function barraPlan(tramos) {
  if (tramos.length < 2 && !tramos[0]?.dias) return null;
  const conDias = tramos.map((t) => t.dias).filter((d) => d > 0);
  const medio = conDias.length ? conDias.reduce((a, b) => a + b, 0) / conDias.length : 1;  // sin duración: un tramo del ancho medio
  const ancho = (t) => Math.max(t.dias || medio, t.dia || 0);
  const lleno = (t) => t.pasada ? 100 : !t.activa ? 0 : t.dias ? Math.min(100, 100 * (t.dia || 0) / ancho(t)) : 100;
  return h("ol", {class: "plan-barra" + (tramos.length > 4 ? " muchas" : ""), role: "list", "data-plan-barra": "",
    style: "grid-template-columns:" + tramos.map((t) => "minmax(" + (tramos.length > 4 ? "0" : "min-content") + "," + redondo(ancho(t), 1) + "fr)").join(" ")},
    tramos.map((t) => h("li", {class: t.activa ? "activa" : null, "aria-current": t.activa ? "step" : null, title: t.nombre},
      h("i", {"aria-hidden": "true"}, h("i", {style: "width:" + redondo(lleno(t), 1) + "%"})),
      t.activa && t.dias && t.dia ? h("i", {class: "plan-hoy", "aria-hidden": "true", style: "left:" + redondo(lleno(t), 1) + "%"}) : null,
      h("b", {}, t.nombre), h("span", {}, t.desde ? ddmm(cicloDia(t.desde)) : L("sin fecha", "no date")))));
}
function crearTarjetaEditorFase(p, ctx) {
  const {
    v, L, num, field, offsetDia, franja, regulable, cambiaObjetivo,
    data, co2s, co2Inputs, diaCo2, sumFlecha, save, go,
    enCiclo, T, nombreFase, flechaMarca, campoNivelLuz, fval
  } = ctx;
  const horario = camposHorarioLuz(p, v);
  const rampa = h("details", {class: "avanzado", "data-rampa-fase": ""}, sumFlecha(L("Rampa de clima", "Climate ramp")),
    h("p", {class: "mute"}, L("Objetivos al final de la fase. Usa la duración del plan.", "Targets at the end of the phase. Uses the plan duration.")));
  const dia = franja(L("Día", "Day"), p.day, offsetDia, v, () => rampa.open);
  const noche = franja(L("Noche", "Night"), p.night, () => 0, v, () => rampa.open);
  rampa.append(h("div", {class: "fase-dianoche"}, dia.final, noche.final));
  rampa.open = [p.day, p.night].some((sp) => ["temp", "rh", "vpd"].some((campo) => cambiaObjetivo(sp, campo)));
  const duration = num(p.duration_days, "1");
  duration.setAttribute("data-duration-days", "");
  duration.placeholder = L("Sin duración", "No duration");
  const campoDuration = field(L("Dura (días)", "Lasts (days)"), duration);
  const siguiente = select(Object.fromEntries([["", L("Ninguna", "None")],
    ...data.phases.filter((f) => f.name !== p.name).map((f) => [f.name, nombreFase(f.name)])]), p.next || "");
  siguiente.setAttribute("data-next-phase", "");
  const campoSiguiente = field(L("Siguiente fase", "Following phase"), siguiente);
  // Empieza: mover la fecha cambia los días de la fase anterior. Sólo en las que siguen en el plan.
  const empieza = campoDiaMes({"data-plan-fecha": p.name});
  const campoEmpieza = field(L("Empieza el", "Starts on"), empieza, L("Mover esta fecha cambia los días de la fase anterior.", "Moving this date changes how many days the previous phase lasts."));
  const notaPlan = h("p", {class: "mute", "data-plan-preview": "", hidden: true});
  campoEmpieza.hidden = true;
  const tiempos = h("div", {}, h("div", {class: "fase-tiempos", "data-fase-tiempos": p.name}, campoEmpieza, campoDuration, campoSiguiente), notaPlan);
  v.check(siguiente, () => {
    const vistos = new Set([p.name]);
    let nombre = siguiente.value;
    while (nombre) {
      if (vistos.has(nombre)) return L("La cadena de fases no puede formar un ciclo", "The phase chain cannot form a cycle");
      vistos.add(nombre);
      const fase = data.phases.find((f) => f.name === nombre);
      nombre = (fase?._collect?.() || fase)?.next;
    }
    return null;
  }, {text: true});
  v.check(duration, (n) => n === null || (Number.isInteger(n) && n > 0 && n <= 2147483647) ? null
    : L("Ingresar una cantidad entera de días mayor que cero", "Enter a positive whole number of days"));
  // Nivel de luces: sólo con salida dimmeable. Oculto, no entra en _collect, así el PATCH no lo toca.
  const nivel = num(p.light_pct ?? "", "1");
  nivel.placeholder = L("sin consigna", "no setting");
  nivel.setAttribute("data-nivel", "");
  const campoNivel = campoNivelLuz(nivel, L("Nivel de luces %", "Light level %"), L("Orden al dimmer, de 1 a 100. Vacío: sin consigna. No es la luz medida.", "Command to the dimmer, from 1 to 100. Empty: no setting. It is not measured light."));
  campoNivel.el.hidden = !regulable;
  v.check(nivel, (n) => n === null ? null : !Number.isInteger(n) || n < 1 || n > 100 ? L("El nivel es un entero de 1 a 100", "The level is an integer from 1 to 100") : null);
  p._collect = () => {
    return {name: p.name, lights_on: horario.inicio(), light_minutes: horario.minutos(),
      day: dia.collect(), night: noche.collect(), duration_days: fval(duration), next: siguiente.value || null, ...(regulable ? {light_pct: fval(nivel)} : {})};
  };
  // Las fases entran plegadas, con su resumen, sus cambios y sus errores a la vista.
  const resumen = h("div", {class: "mute resumen"}), conCambios = h("span", {class: "pill warn", hidden: true}, L("Cambios sin guardar", "Unsaved changes")), conError = h("span", {class: "pill bad", hidden: true}, L("Con errores", "With errors"));
  const esActiva = p.name === data.active;
  const co2In = num(diaCo2(ctx.co2Id, p.name), "1");
  co2In.setAttribute("data-co2", p.name);
  co2Inputs.set(p.name, co2In);
  if (!co2s.length) co2In.disabled = true;
  v.check(co2In, (n) => n === null ? null : n < 0 || n > 5000 ? L("El CO₂ tiene que estar entre 0 y 5000 ppm", "CO₂ must be between 0 and 5000 ppm") : null);
  const co2Texto = h("p", {class: "mute", "data-co2-fase": ""});
  const pintarCo2 = () => {
    co2Texto.textContent = !co2s.length ? L("CO₂: sin ambiente de CO₂.", "CO₂: no CO₂ climate.")
      : co2In.value.trim() === "" ? L("CO₂: sin objetivo propio (la fase no trae CO₂).", "CO₂: no target of its own (the phase does not bring CO₂).")
      : L("CO₂: propio ", "CO₂: own ") + co2In.value.trim() + " ppm";
  };
  co2In.addEventListener("input", pintarCo2);
  pintarCo2();
  const campoCo2 = field(L("CO₂ ppm", "CO₂ ppm"), co2In);
  if (!co2s.length) campoCo2.hidden = true;
  // Las dos franjas tienen la misma estructura: en escritorio a la par, en celular apiladas.
  // Fase que ya está en el ciclo: antes de reactivarla, pregunta si arranca un ciclo nuevo o sigue el mismo.
  const confirmar = esActiva ? null : h("div", {class: "nota warn", "data-ciclo-confirmar": "", hidden: true},
    h("p", {}, nombreFase(p.name) + L(" ya estuvo en este ciclo. ¿Empezar uno nuevo?", " was already in this cycle. Start a new one?")),
    h("div", {class: "row"},
      h("button", {type: "button", onclick: (e) => ctx.cerrarCiclo(e.currentTarget, "phases/activate", {name: p.name, new_cycle: true})}, L("Ciclo nuevo", "New cycle")),
      h("button", {class: "ghost", type: "button", onclick: () => save("phases/activate", {name: p.name}, go)}, L("Mismo ciclo", "Same cycle")),
      h("button", {class: "ghost", type: "button", onclick: () => { confirmar.hidden = true; }}, T.cancelar)));
  // Activar muestra antes lo que aplica (horario, objetivos y riego); sólo al confirmar pregunta por el ciclo o manda el POST.
  const resumenActivar = esActiva ? null : h("div", {class: "cambio-resumen", "data-activar-resumen": "", hidden: true});
  const confirmarActivar = () => { if (enCiclo(p.name)) { resumenActivar.hidden = true; confirmar.hidden = false; return; } save("phases/activate", {name: p.name}, go); };
  const mostrarResumenActivar = () => {
    resumenActivar.replaceChildren(h("p", {}, L("Al activar ", "Activating ") + nombreFase(p.name) + L(" se aplica:", " applies:")),
      h("p", {}, h("span", {class: "mute"}, L("Horario y objetivos: ", "Schedule and targets: ")), ctx.resumenFase(p._collect())),
      h("p", {}, co2Texto.textContent),
      h("p", {}, h("span", {class: "mute"}, L("Riego: ", "Irrigation: ")), ctx.riegoTexto(p.name)),
      ...efectoDeIniciar(ctx.data, p.name, ctx.hoy).map((t) => h("p", {"data-efecto-inicio": ""}, t)),
      h("div", {class: "row"},
        h("button", {type: "button", "data-activar-confirmar": "", onclick: confirmarActivar}, L("Activar ahora", "Activate now")),
        h("button", {class: "ghost", type: "button", onclick: () => { resumenActivar.hidden = true; }}, T.cancelar)));
  };
  // La pregunta aparece donde se la pidió: en esta fase o en «Cambiar de fase», arriba.
  const confirmacion = esActiva ? null : h("div", {class: "fase-confirmacion"}, confirmar, resumenActivar);
  const pedirActivar = (lugar) => { lugar.append(confirmacion); confirmar.hidden = true; mostrarResumenActivar(); resumenActivar.hidden = false; };
  const lugarActivar = h("div", {});
  const activar = esActiva ? null : h("button", {class: "ghost", type: "button", onclick: () => pedirActivar(lugarActivar)}, T.activar);
  const falta = esActiva ? null : h("p", {class: "nota warn", hidden: true}, L("Guardar los cambios antes de activar esta fase: activarla ahora los descartaría.", "Save the changes before activating this phase: activating it now would discard them."));
  const flecha = flechaMarca();
  // Orden y nombre los guarda el master (phases/order y phases/rename); con cambios sin guardar esperan, como Activar.
  const pos = data.phases.indexOf(p), nombres = data.phases.map((f) => f.name);
  const mover = (paso) => h("button", {class: "ghost", type: "button", "data-fase-mover": paso < 0 ? "subir" : "bajar",
    "aria-label": (paso < 0 ? L("Subir ", "Move up ") : L("Bajar ", "Move down ")) + nombreFase(p.name),
    disabled: pos + paso < 0 || pos + paso >= nombres.length, onclick: (e) => {
      e.preventDefault(); e.stopPropagation();
      ctx.seguirReordenando();
      const orden = [...nombres];
      [orden[pos], orden[pos + paso]] = [orden[pos + paso], orden[pos]];
      save("phases/order", {names: orden}, go);
    }}, paso < 0 ? "↑" : "↓");
  const subir = mover(-1), bajar = mover(1);
  const nombreNuevo = text(nombreFase(p.name));
  if (LIM?.fase_nombre_max) nombreNuevo.maxLength = LIM.fase_nombre_max;
  const renombrar = h("button", {class: "ghost", type: "button", "data-fase-renombrar": "", disabled: true,
    onclick: () => save("phases/rename", {from: p.name, to: nombreNuevo.value}, go)}, L("Renombrar", "Rename"));
  nombreNuevo.addEventListener("input", () => ctx.pintar());
  const faltaNombre = h("p", {class: "nota warn", hidden: true}, L("Guardar los cambios antes de renombrar o mover la fase.", "Save the changes before renaming or moving the phase."));
  const filaNombre = h("div", {class: "plan-alta-campos", "data-fase-nombre": ""},
    field(L("Nombre", "Name"), nombreNuevo), renombrar, faltaNombre);
  const cuando = h("span", {class: "mute fase-cuando", "data-plan-resumen": ""});
  const det = h("details", {class: "card fase", "data-fase-editor": p.name},
    h("summary", {class: "fase-resumen"}, h("div", {class: "fase-texto"},
      h("div", {class: "cab"}, h("h2", {}, nombreFase(p.name)), esActiva ? h("span", {class: "pill activa"}, T.activa) : null, cuando, conCambios, conError), resumen),
    h("span", {class: "fase-mover"}, subir, bajar), flecha),
    activar ? h("div", {class: "fase-activar"}, activar, falta, lugarActivar) : null, tiempos, horario.el, campoNivel.el,
    campoCo2, co2s.length ? null : co2Texto, h("div", {class: "fase-dianoche"}, dia.el, noche.el), rampa,
    ctx.sinRiego() ? null : h("p", {class: "mute", "data-fase-riego": ""}, L("Riego: ", "Irrigation: ") + ctx.riegoTexto(p.name)), filaNombre);
  // Sin cambios pendientes: los extremos no se mueven y Renombrar pide un nombre distinto del que se ve.
  const pintarNombre = (cambios) => {
    subir.disabled = cambios || pos === 0;
    bajar.disabled = cambios || pos === nombres.length - 1;
    renombrar.disabled = cambios || nombreNuevo.value.trim() === nombreFase(p.name);
    faltaNombre.hidden = !cambios;
  };
  det._info = {p, base: JSON.stringify(p._collect()), resumen, conCambios, conError, activar, falta, confirmar, resumenActivar, pintarCo2, rampa, duration, siguiente, pintarNombre,
    cuando, empieza, campoEmpieza, notaPlan, co2In, pedirActivar};
  return det;
}

// Mover una fase recarga la pantalla: las flechas siguen a la vista para mover la siguiente.
let reordenandoFases = false;
async function fases(gen = generation) {
  // El archivo de ciclos no tapa Fases si falla: la tarjeta lo dice en su lugar.
  const [data, sala, st, archivo, ctrls, devs, riego] = await Promise.all([api("phases"), api("room"), api("state"), api("cycle/archive").catch(() => null), api("controllers").catch(() => ({controllers: []})), api("devices").catch(() => ({devices: []})), api("irrigation/programs").catch(() => null)]);
  if (gen !== generation) return;
  const v = validator();
  // El nivel de luces sólo se edita si hay una salida dimmeable (mismo criterio que luces.js).
  const regulable = hayRegulable(devs.devices || []);
  let guardandoFases = false;
  const automatico = h("input", {type: "checkbox", checked: data.automatic === true, "data-fases-automatic": "", "aria-describedby": "fases-automatic-nota"});
  const degrade = h("input", {type: "checkbox", checked: data.gradient === true, "data-fases-gradient": ""});
  const cambiaObjetivo = (sp, campo) => Number.isFinite(sp.final?.[campo]) && sp.final[campo] !== sp[campo];
  // El offset se edita en Ambiente › Medición. Acá la franja de día sólo lo lee (de noche la franja usa 0).
  const offsetDia = () => { const n = Number(sala.leaf_offset); return Number.isFinite(n) && Math.abs(n) <= 15 ? n : 0; };
  const co2s = (ctrls.controllers || []).filter((c) => c && c.variable === "co2");
  let co2Id = co2s[0] ? co2s[0].id : "";
  let selCo2 = null;
  const co2Inputs = new Map();
  const diaCo2 = (id, fase) => {
    const c = co2s.find((x) => x.id === id);
    const t = c && (c.targets || []).find((x) => x.phase === fase);
    return t && t.day !== undefined && t.day !== null && t.day !== "" ? String(t.day) : "";
  };
  // Borrador por ambiente y fase. El visible se lee del input; los otros, de lo último que se escribió ahí.
  const borradoresCo2 = new Map();
  const valorGuardado = (id, fase) => {
    const guardado = borradoresCo2.get(id);
    if (guardado && guardado.has(fase)) return guardado.get(fase);
    return diaCo2(id, fase);
  };
  const valorCo2 = (id, fase) => {
    if (id === co2Id) {
      const input = co2Inputs.get(fase);
      if (input) return input.value;
    }
    return valorGuardado(id, fase);
  };
  function pintarOpciones() {
    if (!selCo2) return;
    for (const c of co2s) {
      const opcion = [...selCo2.options].find((o) => o.value === c.id);
      if (!opcion) continue;
      const sucio = [...co2Inputs.keys()].some((fase) => valorCo2(c.id, fase) !== diaCo2(c.id, fase));
      opcion.textContent = (c.name || c.id) + (sucio ? L(" · sin guardar", " · unsaved") : "");
    }
  }
  // El master entrega las fases en orden, incluidas las personalizadas y Flora tardía.
  const fasesPosteriores = () => {
    const activa = data.phases.findIndex((p) => p.name === data.active);
    return activa < 0 ? [] : data.phases.slice(activa + 1);
  };
  const proxima = select(Object.fromEntries([["", L("Elegir fase", "Pick a phase")], ...fasesPosteriores().map((p) => [p.name, nombreFase(p.name)])]), "");
  const hoy = st.time.valid ? st.time.local.slice(0, 10) : "";
  const manana = hoy ? sumarDia(hoy) : "";
  const fechaVista = (iso, minimo = manana || hoy) => {
    const base = ddmm(cicloDia(iso));
    const anio = String(minimo || "").slice(0, 4);
    return anio && iso.slice(0, 4) !== anio ? base + "/" + iso.slice(0, 4) : base;
  };
  const fecha = campoDiaMes();
  const fechaPuntual = () => resolverDiaMes(fecha.value, manana);
  // Sin `at`, el master usa la referencia diaria del destino. La API sigue aceptando horas de clientes anteriores.
  const programar = h("button", {class: "ghost", disabled: true, onclick: () => save("phases/schedule", {name: proxima.value, on: fechaPuntual()}, go)}, L("Programar transición", "Schedule transition"));
  const cancelar = data.scheduled ? h("button", {class: "ghost", onclick: () => save("phases/schedule", {scheduled: null}, go)}, L("Cancelar transición", "Cancel transition")) : null;
  const explicacion = h("p", {class: "mute", "data-transicion-explicacion": "", "aria-live": "polite"});
  let cambios = false;
  const actualizarTransicion = () => {
    const on = fechaPuntual(), invalida = !!(hoy && fecha.value && !on);
    programar.disabled = cambios || !proxima.value || !on;
    if (invalida) fecha.setAttribute("aria-invalid", "true"); else fecha.removeAttribute("aria-invalid");
    if (cancelar) cancelar.disabled = cambios;
    const editando = !!(proxima.value || fecha.value);
    const programada = editando ? {name: proxima.value, on} : data.scheduled;
    const leer = (nombre) => { const p = data.phases.find((fase) => fase.name === nombre); return p?._collect?.() || p; };
    const actual = leer(data.active), destino = leer(programada?.name);
    const lista = actual && destino && programada?.on;
    explicacion.hidden = !st.time.valid || (!invalida && !lista);
    explicacion.textContent = !st.time.valid ? "" : invalida ? errorDiaMes() : lista ? (cambios ? L("Vista previa con cambios sin guardar. ", "Preview with unsaved changes. ") : "")
      + (fechaVista(programada.on).length > 5 ? fechaVista(programada.on) + " · " : "")
      + horarioTransicion(actual, destino, programada.on, programada.at)
      + (sala.light_mode === "sensor" ? L(" En modo sensor, el día y la noche se determinan por la lectura de luz.", " In sensor mode, day and night are determined by the light reading.") : "")
      : "";
  };
  proxima.addEventListener("change", actualizarTransicion);
  fecha.addEventListener("input", actualizarTransicion);
  fecha.addEventListener("blur", () => { const on = fechaPuntual(); if (on) fecha.value = fechaVista(on, manana); });
  const transicion = h("details", {class: "avanzado", "data-cambio-puntual": ""},
    sumFlecha(L("Programar para una fecha", "Schedule for a date")),
    data.scheduled ? h("p", {class: "mute"}, L("Programada: ", "Scheduled: ") + nombreFase(data.scheduled.name) + " · " + fechaVista(data.scheduled.on) + (data.scheduled.at ? " · " + data.scheduled.at : "")) : null,
    !st.time.valid ? h("p", {class: "mute"}, L("El master necesita hora válida para programar una transición.", "The master needs a valid time to schedule a transition.")) : null,
    h("div", {class: "grid2"}, field(L("Próxima fase", "Next phase"), proxima),
      field(L("Fecha de transición", "Transition date"), fecha, L("Se usa la primera fecha futura con ese día y mes.", "Uses the first future date matching this day and month."))), explicacion,
    h("div", {class: "row"}, programar, cancelar));
  // Tarjeta "Ciclo": una línea por entrada; enCiclo decide si Activar pregunta antes de reabrir una fase.
  const cicloEstado = st.cycle || {}, entradasCiclo = cicloEstado.entries || [];
  // Filas del ciclo para la tarjeta y el editor: sin entradas, la fase activa es la fila implícita (así la tarjeta
  // no dice "sin fases" mientras una está Activa). Con entradas, cada una tal cual.
  const filasCiclo = entradasCiclo.length ? entradasCiclo : [{
    phase: data.active, started_on: cicloEstado.started_on || data.phases.find((p) => p.name === data.active)?.started_on
  }];
  const enCiclo = (n) => entradasCiclo.some((e) => e.phase === n);
  // Ciclo nuevo y Guardar mandan POST cycle, que recarga la pantalla: con cambios sin guardar en las fases esperan, como Activar.
  const cicloNota = h("div", {class: "nota warn", hidden: true}, L("Guardar los cambios de las fases antes de modificar el ciclo: recargar la pantalla los descartaría.", "Save the phase changes before touching the cycle: reloading the screen would discard them."));
  let cierreEnCurso = false;
  const cerrarCiclo = async (ancla, path, body, pregunta, aceptar) => {
    if (cierreEnCurso || cambios) return;
    cierreEnCurso = true;
    try {
      if (pregunta && !await confirmarAqui(ancla, pregunta, aceptar)) return;
      if (!ancla.isConnected || cambios) return;
      const texto = h("textarea", {rows: 2, "aria-label": L("Notas finales del ciclo", "Final cycle notes")});
      const cuenta = h("span", {class: "mute"}, "0/512");
      const respuesta = confirmarAqui(ancla, h("div", {}, field(L("Notas finales del ciclo (opcional)", "Final cycle notes (optional)"), texto), cuenta), L("Guardar nota y continuar", "Save note and continue"));
      const [guardar, omitir] = ancla.nextElementSibling.querySelectorAll("button");
      omitir.textContent = L("Continuar sin nota", "Continue without a note");
      texto.addEventListener("input", () => {
        const bytes = new TextEncoder().encode(texto.value.trim()).length;
        cuenta.textContent = bytes + "/512";
        guardar.disabled = bytes > 512;
      });
      const guardarNota = await respuesta;
      // Cancelar acá omite la nota; la confirmación del cierre ya fue aceptada.
      if (!ancla.isConnected || cambios) return;
      if (guardarNota && texto.value.trim()) {
        try { await api("note", {text: texto.value.trim()}); }
        catch (e) { toast(L("No se guardó la nota: ", "Note was not saved: ") + e.message); }
      }
      if (!ancla.isConnected || cambios) return;
      botonPulsado = ancla;
      await save(path, body, go);
    } finally { cierreEnCurso = false; }
  };
  const cicloNuevo = h("button", {class: "ghost", type: "button", "data-ciclo-nuevo": "", onclick: () => {
    cerrarCiclo(cicloNuevo, "cycle", {new: true}, L("¿Ciclo nuevo desde hoy con ", "New cycle from today with ") + nombreFase(data.active)
      + L("? Se archiva el ciclo actual si existe. ", "? The current cycle is archived if there is one. ") + efectoDeIniciar(data, data.active, hoy).join(" "), L("Ciclo nuevo", "New cycle"));
  }}, L("Ciclo nuevo", "New cycle"));
  const cicloTerminar = h("button", {class: "ghost", type: "button", "data-ciclo-terminar": "", onclick: () => {
    cerrarCiclo(cicloTerminar, "cycle", {end: true}, L("¿Terminar ciclo? Se archiva y se detienen los cambios automáticos de fase. La fase y sus ajustes se conservan.", "End cycle? It is archived and automatic phase changes stop. The phase and its settings are preserved."), L("Terminar ciclo", "End cycle"));
  }}, L("Terminar ciclo", "End cycle"));
  const cicloEmpezado = Boolean(cicloEstado.started_on) || entradasCiclo.some((e) => e.started_on);
  cicloTerminar.hidden = !cicloEmpezado;
  // Corregir el historial: la última entrada siempre corresponde a la fase activa.
  const cicloFilas = [], cicloLista = h("div", {class: "ciclo-filas"});
  const filaCiclo = (fase, fecha, fija) => {
    const opciones = [["", L("Elegir fase", "Pick a phase")], ...data.phases.map((p) => [p.name, nombreFase(p.name)])];
    if (fase && !data.phases.some((p) => p.name === fase)) opciones.push([fase, nombreFase(fase)]);
    const sel = select(Object.fromEntries(opciones), fase);
    const dia = h("input", {type: "date", value: fecha || "", max: st.time.valid ? st.time.local.slice(0, 10) : ""});
    sel.disabled = fija;
    const fila = {sel, dia};
    fila.el = h("div", {class: "ciclo-fila"}, field(fija ? L("Fase activa", "Active phase") : L("Fase anterior", "Previous phase"), sel),
      field(L("Empezó el", "Started on"), dia),
      fija ? null : quitarBoton(L("Quitar", "Remove"), () => { cicloFilas.splice(cicloFilas.indexOf(fila), 1); fila.el.remove(); }));
    return fila;
  };
  const armarCiclo = () => {
    cicloFilas.length = 0;
    filasCiclo.forEach((e, i) => { const fija = i === filasCiclo.length - 1; cicloFilas.push(filaCiclo(fija ? data.active : e.phase, e.started_on, fija)); });
    cicloLista.replaceChildren(...cicloFilas.map((f) => f.el));
  };
  const agregarCiclo = () => {
    const ultima = cicloFilas[cicloFilas.length - 1];
    const nueva = filaCiclo("", "", false);
    cicloFilas.splice(cicloFilas.length - 1, 0, nueva);
    ultima.el.before(nueva.el);
    nueva.sel.focus();
  };
  const cicloGuardar = h("button", {type: "button", "data-ciclo-guardar": "", onclick: () => {
    const entries = cicloFilas.map((f) => ({phase: f.sel.value, started_on: f.dia.value}));
    const faltaFase = cicloFilas.find((f) => !f.sel.value), faltaFecha = cicloFilas.find((f) => !f.dia.value);
    if (faltaFase) { toast(L("Elegir la fase anterior", "Pick the previous phase")); faltaFase.sel.focus(); return; }
    if (faltaFecha) { toast(L("Falta una fecha en el historial", "A date is missing in the history")); faltaFecha.dia.focus(); return; }
    const futura = cicloFilas.find((f) => f.dia.validity.rangeOverflow);
    if (futura) { toast(L("Elegir una fecha de hoy o anterior", "Pick today or an earlier date")); futura.dia.focus(); return; }
    const desorden = entries.findIndex((e, i) => i > 0 && e.started_on < entries[i - 1].started_on);
    if (desorden >= 0) { toast(L("Ordenar las fechas de la más antigua a la más reciente", "Put the dates in order from oldest to newest")); cicloFilas[desorden].dia.focus(); return; }
    save("cycle", {entries}, go);
  }}, L("Guardar historial", "Save history"));
  const cicloEditor = h("div", {"data-ciclo-editor": "", hidden: true}, cicloLista,
    h("button", {class: "ghost", type: "button", onclick: agregarCiclo}, L("Agregar fase anterior", "Add previous phase")),
    h("div", {class: "row"}, h("button", {class: "ghost", type: "button", onclick: () => mostrarEditor(false)}, T.cancelar), cicloGuardar));
  const cicloEditar = h("button", {class: "ghost", type: "button", "data-ciclo-editar": "", "aria-expanded": "false",
    "aria-controls": "fases-historial-editor", onclick: () => mostrarEditor(cicloEditor.hidden)}, L("Corregir fechas del historial", "Correct history dates"));
  cicloEditor.id = "fases-historial-editor";
  const historial = h("ul", {class: "ciclo-historial-lista"}, filasCiclo.map((e, i) =>
    h("li", {}, i === filasCiclo.length - 1 ? cicloActual(e) : cicloLinea(e))));
  const mostrarEditor = (abrir) => {
    if (abrir) armarCiclo();
    cicloEditar.hidden = abrir;
    cicloEditor.hidden = !abrir;
    historial.hidden = abrir;
    cicloEditar.setAttribute("aria-expanded", abrir);
    if (!abrir) cicloEditar.focus();
  };
  // Ciclos anteriores: una fila por ciclo archivado, con Resumen (JSON).
  const anteriores = archivo ? archivo.ciclos || [] : null;
  const seccionAnteriores = h("details", {class: "card ajustes-seccion", "data-ciclos-anteriores": ""}, sumFlecha(L("Ciclos anteriores", "Previous cycles")),
    anteriores === null ? h("div", {class: "mute"}, L("No se pudieron leer los ciclos anteriores.", "The previous cycles could not be read."))
      : anteriores.length ? anteriores.map((c) => {
        const estado = h("span", {class: "mute", hidden: true, "data-ciclo-csv-estado": ""});
        const datos = h("button", {class: "ghost", type: "button", "data-ciclo-csv": "", onclick: () => descargarDatosCiclo(c, datos, estado)}, L("Datos (CSV)", "Data (CSV)"));
        return h("div", {class: "row", "data-ciclo-anterior": ""}, h("span", {}, rangoCiclo(c)),
          h("button", {class: "ghost", type: "button", onclick: () => descargarResumenCiclo(c)}, L("Resumen (JSON)", "Summary (JSON)")), datos, estado);
      })
        : h("div", {class: "mute"}, L("Todavía no hay ciclos archivados.", "No archived cycles yet.")));
  // Días enteros hasta la transición (0 = hoy); sin hora válida no hay "hoy" y no se dice cuánto falta.
  const faltan = data.scheduled && st.time.valid ? Math.round((cicloDia(data.scheduled.on) - cicloDia(st.time.local.slice(0, 10))) / 864e5) : null;
  const sufijo = faltan === null || faltan < 0 ? "" : faltan === 0 ? L(" · hoy", " · today") : L(" · faltan ", " · in ") + diasTexto(faltan);
  const total = cicloTotal(cicloEstado);
  const calendarioNota = h("p", {class: "mute", "data-calendario-nota": "", "aria-live": "polite", hidden: true}, L("Vista previa con cambios sin guardar.", "Preview with unsaved changes."));
  // Qué sigue, en una frase: el próximo cambio con su fecha, o qué falta para que lo haya.
  const notaAutomatica = h("p", {class: "mute", id: "fases-automatic-nota", "data-transicion": ""});
  const rotuloDegrade = L("Degradé entre fases", "Gradient between phases");
  const ayudaDegrade = ayuda(L("Clima y nivel de luz van cambiando durante la fase hasta llegar a los de la siguiente. El nivel de luz cambia sólo si las dos fases lo tienen cargado. La rampa de clima de una fase tiene prioridad. Las horas de luz y el CO₂ cambian de una vez, al pasar de fase.", "Climate and light level change during the phase until they reach the next phase's. Light level blends only if both phases set it. A phase's climate ramp takes priority. Light hours and CO₂ switch at once, when the phase changes."), rotuloDegrade);
  ayudaDegrade.id = "fases-gradient-nota";
  degrade.setAttribute("aria-describedby", ayudaDegrade.querySelector("[role=tooltip]").id);
  const seccionAutomatica = filaInterruptor(rotuloDegrade, degrade, ayudaDegrade);
  seccionAutomatica.setAttribute("data-fases-automatic-section", "");
  const interruptores = h("div", {class: "lista"}, filaInterruptor(L("Cambio automático por fecha", "Change automatically by date"), automatico), seccionAutomatica);
  // Cambiar de fase: ahora, con el resumen de lo que aplica, o en una fecha.
  const cambiarA = select(Object.fromEntries([["", L("Elegir fase", "Pick a phase")], ...data.phases.filter((p) => p.name !== data.active).map((p) => [p.name, nombreFase(p.name)])]), "");
  cambiarA.setAttribute("data-cambiar-a", "");
  const lugarCambio = h("div", {});
  const verCambio = h("button", {type: "button", class: "ghost", "data-ver-cambio": "", disabled: true, onclick: () => {
    lugarCambio.replaceChildren();
    cards.find((c) => c._info.p.name === cambiarA.value)?._info.pedirActivar(lugarCambio);
  }}, T.activar);
  const cambioNota = h("p", {class: "nota warn", hidden: true}, L("Guardar los cambios de las fases antes de activar otra.", "Save the phase changes before activating another one."));
  const pintarCambio = () => { verCambio.disabled = cambios || !cambiarA.value; if (cambios) lugarCambio.replaceChildren(); };
  cambiarA.addEventListener("change", () => { lugarCambio.replaceChildren(); pintarCambio(); });
  const panelCambio = h("div", {class: "cambio-panel", id: "fases-cambio", hidden: true},
    h("div", {class: "plan-alta-campos"}, field(L("Pasar ahora a", "Switch now to"), cambiarA), verCambio), cambioNota, lugarCambio, transicion);
  const abrirCambio = h("button", {type: "button", class: "ghost", "data-cambiar-fase": "", "aria-expanded": "false", "aria-controls": panelCambio.id, onclick: () => {
    panelCambio.hidden = !panelCambio.hidden;
    abrirCambio.setAttribute("aria-expanded", String(!panelCambio.hidden));
  }}, L("Cambiar de fase", "Change phase"));
  const historialCiclo = h("details", {class: "card ajustes-seccion", "data-ciclo-historial": ""}, sumFlecha(L("Historial del ciclo", "Cycle history")),
    total ? h("p", {"data-ciclo-total": ""}, total) : null, historial, cicloEditar, cicloEditor);
  const cierreCiclo = h("details", {class: "card ajustes-seccion", "data-ciclo-cierre": ""}, sumFlecha(L("Ciclo nuevo o terminar", "New or end cycle")),
    cicloNota, h("div", {class: "row ciclo-cierre"}, cicloNuevo, cicloTerminar));
  const tituloFase = h("p", {class: "ciclo-activo"}), barra = h("div", {}), dondeVa = h("p", {class: "mute", hidden: true});
  const tarjetaCiclo = h("div", {class: "card", "data-ciclo": ""},
    h("div", {class: "ciclo-cab"}, tituloFase, abrirCambio), barra, notaAutomatica, dondeVa, calendarioNota, panelCambio);
  const zonasRiego = elegirZonas(devs.devices || [], null);
  const riegoTexto = (nombre) => {
    if (riego === null) return L("sin dato", "no data");
    if (!zonasRiego.size) return L("sin configurar", "not set up");
    const programas = riego.phase_programs || {};
    const propio = riego.programs_by_phase === true && Object.hasOwn(programas, nombre);
    const zonas = propio ? programas[nombre]?.zones : riego.zones;
    if (!(zonas || []).some((z) => z.enabled && zonasRiego.has(z.zone) && z.blocks?.length))
      return L("sin programa activo", "no active program");
    return propio ? L("programa de esta fase", "this phase’s program") : L("general", "general");
  };
  const tarjetaCtx = {v, RULE, L, num, field, offsetDia, franja, regulable, cambiaObjetivo,
    riegoTexto, hoy,
    sinRiego: () => !zonasRiego.size,
    data, co2s, co2Inputs, diaCo2, sumFlecha, save, go, enCiclo, T, cerrarCiclo,
    nombreFase, flechaMarca, campoNivelLuz, fval,
    pintar: () => pintarPendiente?.(),
    seguirReordenando: () => { reordenandoFases = true; },
    get co2Id() { return co2Id; },
    get resumenFase() { return resumenFase; }};
  const crearTarjeta = (p) => crearTarjetaEditorFase(p, tarjetaCtx);
  const cards = data.phases.map(crearTarjeta);
  // Las fechas del plan salen del borrador: cada fase muestra la suya y la deja mover si sigue en el plan.
  const porFase = new Map(cards.map((c) => [c._info.p.name, {info: c._info}]));
  for (const {info} of porFase.values()) {
    const vista = porFase.get(info.p.name);
    v.check(info.empieza, () => vista.invalida ? errorDiaMes() : null, {text: true});
    info.empieza.addEventListener("input", () => {
      const on = resolverDiaMes(info.empieza.value, vista.minimo);
      vista.invalida = !!(info.empieza.value && !on);
      if (!on || !vista.fila?.anterior) { v.refresh(); return; }
      const {anterior} = vista.fila, previa = porFase.get(anterior.fase.name).info;
      previa.duration.value = String(Math.round((cicloDia(on) - cicloDia(anterior.desde)) / 864e5));
      previa.duration.dispatchEvent(new Event("input", {bubbles: true}));
    });
    info.empieza.addEventListener("blur", () => {
      if (!vista.invalida) info.empieza.value = vista.fila?.desde ? fechaVista(vista.fila.desde, vista.minimo || manana) : "";
    });
  }
  const cerradas = entradasCiclo.slice(0, -1);
  const diaActivo = filasCiclo.at(-1)?.days;
  let filasPlan = [];
  const pintarCalendario = () => {
    const fases = data.phases.map((p) => ({...p, ...p._collect()}));
    filasPlan = calendarioFases(fases, data.active, data.scheduled);
    for (const [nombre, vista] of porFase) {
      const {info} = vista, fase = fases.find((p) => p.name === nombre);
      const fila = vista.fila = filasPlan.find((x) => !x.fin && x.fase.name === nombre) || null;
      const desdeMinima = fila?.anterior?.desde ? sumarDia(fila.anterior.desde) : "";
      const editable = !!desdeMinima && !fila.override;
      if (!editable) vista.invalida = false;
      info.campoEmpieza.hidden = !editable;
      info.empieza.disabled = !editable;
      vista.minimo = editable ? (desdeMinima > manana ? desdeMinima : manana) : "";
      if (document.activeElement !== info.empieza && !vista.invalida) info.empieza.value = fila?.desde ? fechaVista(fila.desde, vista.minimo || manana) : "";
      const pasada = fila ? null : cerradas.findLast((e) => e.phase === nombre && e.started_on);
      const dias = fase.duration_days > 0 ? diasTexto(fase.duration_days) : L("sin duración", "no duration");
      info.cuando.textContent = pasada ? cicloFechas(pasada)
        : [fila?.desde ? (fila.anterior ? "" : L("desde ", "since ")) + ddmm(cicloDia(fila.desde)) : null, dias].filter(Boolean).join(", ");
      info.notaPlan.textContent = !fila?.anterior ? "" : fila.desde
        ? [resumenCambioLuz(fila.anterior.fase, fila.fase), sala.light_mode === "sensor" ? L("El día y la noche los marca el sensor de luz.", "The light sensor sets day and night.") : ""].filter(Boolean).join(" ")
        : L("Sin fecha todavía: depende de cuánto dure la fase anterior.", "No date yet: it depends on how long the previous phase lasts.");
      info.notaPlan.hidden = !info.notaPlan.textContent;
    }
    const activa = fases.find((p) => p.name === data.active);
    tituloFase.replaceChildren(h("b", {}, nombreFase(data.active)), Number.isFinite(diaActivo) ? h("span", {}, L("día ", "day ") + diaActivo
      + (activa?.duration_days > 0 ? L(" de ", " of ") + activa.duration_days : "")) : "");
    barra.replaceChildren(barraPlan([
      ...cerradas.map((e) => ({nombre: nombreFase(e.phase), desde: e.started_on, dias: e.days, pasada: true})),
      ...filasPlan.filter((x) => !x.fin).map((x) => ({nombre: nombreFase(x.fase.name), desde: x.desde, dias: x.fase.duration_days, activa: !x.anterior, dia: diaActivo}))
    ]) || "");
    // Cambiar la siguiente fase puede retirar una fecha inválida después del refresh del evento.
    v.refresh();
  };
  // Con el cambio automático: «Sigue X el … a las …» y qué pasa al final del plan.
  const fraseDelPlan = () => {
    const [, sigue] = filasPlan, fin = filasPlan.at(-1);
    const partes = [];
    if (data.scheduled) partes.push(transicionTexto(data.scheduled, data.phases).replace(/^./, (c) => c.toUpperCase()) + sufijo + ".");
    else if (sigue && !sigue.fin && sigue.desde) {
      partes.push(L("Sigue ", "Next is ") + nombreFase(sigue.fase.name) + L(" el ", " on ") + ddmm(cicloDia(sigue.desde)) + L(" a las ", " at ") + sigue.fase.lights_on + ".",
        resumenCambioLuz(sigue.anterior.fase, sigue.fase));
    }
    if (fin?.fin && fin.desde) partes.push(L("El ", "On ") + ddmm(cicloDia(fin.desde)) + L(" avisa que vence y sigue en ", " it sends a reminder and stays in ") + nombreFase(fin.fase.name) + ".");
    return partes.filter(Boolean).join(" ");
  };
  // Cada tarjeta dice sus cambios y sus errores; con cambios pendientes Activar espera (activar redibuja la pantalla y los descartaría).
  const frDe = (sp, duration) => {
    const campos = ["temp", sp.vpd !== undefined ? "vpd" : "rh"];
    const rampa = (u) => duration > 0 && cambiaObjetivo(sp, u);
    const valor = (u) => {
      if (!Number.isFinite(sp[u])) return "—";
      const numero = (n) => u === "vpd" ? fmt(n, 2) : fmt(n, VARS[u].dec);
      return numero(sp[u]) + (rampa(u) ? L(" a ", " to ") + numero(sp.final[u]) : "") + "\u00a0" + VARS[u].unidad;
    };
    return campos.map(valor).join(", ");
  };
  // Un renglón por cosa: día, noche, luz y, si la fase lo trae, CO₂.
  const resumenFase = (c) => {
    const horas = Number.isFinite(c.light_minutes) ? fmt(c.light_minutes / 60, 1) + "\u00a0h" : "—";
    const luz = c.light_minutes === 0 ? L("sin luz", "no light") : c.light_minutes === 1440 ? L("continua", "continuous") : (c.lights_on || "—") + ", " + horas;
    const co2 = co2s.length ? String(valorCo2(co2Id, c.name)).trim() : "";
    const fila = (rotulo, valor) => h("span", {}, h("span", {class: "mute"}, rotulo), h("b", {}, valor));
    return h("div", {class: "fase-cols"}, fila(L("Día", "Day"), frDe(c.day, c.duration_days)), fila(L("Noche", "Night"), frDe(c.night, c.duration_days)),
      fila(L("Luz", "Light"), luz + (regulable && c.light_pct ? ", " + c.light_pct + "\u00a0%" : "")), co2 ? fila("CO₂", co2 + "\u00a0ppm") : null);
  };
  // Agregar fase guarda las otras fases en el master: con cambios sin guardar espera, como Ciclo nuevo y Activar.
  let agregarBtn = null, vig = null;
  const agregarNota = h("div", {class: "nota warn", hidden: true}, L("Guardar los cambios de las fases antes de agregar una fase: agregarla ahora los guardaría.", "Save the phase changes before adding a phase: adding it now would save them."));
  const fotoCo2 = () => co2s.flatMap((c) => [...co2Inputs.keys()].map((fase) => [c.id, fase, valorCo2(c.id, fase)]));
  const co2DeFase = (nombre) => { const input = co2Inputs.get(nombre); return !!input && input.value !== diaCo2(co2Id, nombre); };
  const pintarFases = () => {
    pintarOpciones();
    const co2Sucio = !!(vig && vig.sucio("co2"));
    const opcionesSucias = vig.sucio("automatic") || vig.sucio("gradient");
    const algunCambio = vig.sucio("fases") || co2Sucio || opcionesSucias;
    cambios = algunCambio || guardandoFases;
    seccionAutomatica.hidden = transicion.hidden = !automatico.checked;
    cambioNota.hidden = !algunCambio;
    pintarCambio();
    actualizarTransicion();
    pintarCalendario();
    const planSucio = cards.some(({_info: {p, base}}) => {
      const {duration_days, next} = p._collect(), guardada = JSON.parse(base);
      return duration_days !== guardada.duration_days || next !== guardada.next;
    });
    calendarioNota.hidden = !planSucio && !opcionesSucias;
    automatico.disabled = degrade.disabled = guardandoFases;
    const activa = data.phases.find((p) => p.name === data.active);
    const borradorActivo = activa?._collect();
    const faltantes = data.scheduled ? [] : [
      !activa?.started_on ? L("fecha de inicio", "start date") : null,
      !(borradorActivo?.duration_days > 0) ? L("duración", "duration") : null,
    ].filter(Boolean);
    notaAutomatica.textContent = !automatico.checked ? L("La fase cambia sólo a mano.", "The phase changes only when you change it.")
      : faltantes.length ? L("Sin cambio automático. Falta ", "No automatic change. Missing ") + faltantes.join(L(" y ", " and ")) + "."
      : !st.time.valid ? L("En espera de hora válida en el master.", "Waiting for a valid master time.")
      : fraseDelPlan();
    dondeVa.hidden = !automatico.checked || !!activa?.started_on || !!data.scheduled;
    dondeVa.textContent = L("La fecha de inicio se carga en Historial del ciclo.", "Set the start date in Cycle history.");
    cicloNuevo.disabled = cicloTerminar.disabled = cicloGuardar.disabled = cambios; cicloNota.hidden = !algunCambio;
    agregarNota.hidden = !algunCambio;
    if (agregarBtn) { agregarBtn._bloqueo = cambios; v.refresh(); }
    for (const c of cards) {
      const i = c._info, ahora = i.p._collect(), error = !!c.querySelector('[aria-invalid="true"]');
      i.resumen.replaceChildren(resumenFase(ahora));
      i.pintarCo2();
      i.conCambios.hidden = JSON.stringify(ahora) === i.base && !co2DeFase(i.p.name);
      i.conError.hidden = !error;
      if (error) {
        c.open = true;
        if (i.rampa.querySelector('[aria-invalid="true"]')) i.rampa.open = true;
      }
      if (i.activar) { i.activar.disabled = cambios; i.falta.hidden = !algunCambio; }
      i.pintarNombre(cambios);
      if (i.confirmar && cambios) i.confirmar.hidden = true;
      if (i.resumenActivar && cambios) i.resumenActivar.hidden = true;
    }
  };
  const opciones = {automatic: automatico, gradient: degrade};
  vig = vigilar(null, {fases: () => data.phases.map((p) => p._collect()), co2: fotoCo2,
    automatic: () => automatico.checked, gradient: () => degrade.checked});
  const pintarGlobal = pintarPendiente;
  pintarPendiente = () => { pintarFases(); pintarGlobal(); };
  const newName = text("", "");
  // El CO₂ va por la API de ambientes. El inicio de la pasada y el modo quedan en el master.
  const tabla = () => ({phases: data.phases.map((p) => p._collect())});
  // El objetivo de noche no se edita acá: se reenvía el del ambiente. El día vacío lo omite y así se borra.
  const targetsDe = (c) => {
    const prev = new Map((c.targets || []).map((t) => [t.phase, t]));
    const targets = [];
    for (const fase of co2Inputs.keys()) {
      const texto = String(valorCo2(c.id, fase)).trim();
      const viejo = prev.get(fase) || {};
      const night = viejo.night;
      const tieneNoche = night !== undefined && night !== null && night !== "";
      if (texto === "" && !tieneNoche) continue;
      const t = {phase: fase};
      if (texto !== "") t.day = Number(texto);
      if (tieneNoche) t.night = night;
      targets.push(t);
    }
    for (const t of c.targets || []) if (!co2Inputs.has(t.phase)) targets.push(t);
    return targets;
  };
  const fasesEditadas = () => {
    const phases = [], bases = new Map();
    for (const c of cards) {
      const ahora = c._info.p._collect();
      const base = JSON.parse(c._info.base);
      const o = {name: ahora.name};
      let cambio = false;
      for (const k of ["lights_on", "light_minutes", "duration_days", "next", "day", "night", "light_pct"]) {
        if (JSON.stringify(ahora[k]) !== JSON.stringify(base[k])) { o[k] = ahora[k]; cambio = true; }
      }
      if (!cambio) continue;
      phases.push(o);
      bases.set(ahora.name, JSON.stringify(ahora));
    }
    return {phases, bases};
  };
  const co2Invalido = () => validarCo2Fases({co2s, co2Inputs, valorCo2});
  const saveAll = async () => {
    automatico.disabled = degrade.disabled = guardandoFases = true;
    pintarPendiente();
    try {
      return await guardarFasesParcial({
        co2Invalido, fasesEditadas,
        opcionesEditadas: () => Object.fromEntries(Object.entries(opciones)
          .filter(([clave]) => vig.sucio(clave)).map(([clave, input]) => [clave, input.checked])),
        co2s, co2Inputs, valorCo2, diaCo2,
        targetsDe, fotoCo2, api, vigente: () => gen === generation,
        vig, cards, borradoresCo2, L, toast, T
      });
    } finally {
      if (gen === generation) {
        automatico.disabled = degrade.disabled = guardandoFases = false;
        pintarPendiente();
      }
    }
  };
  const agregar = h("button", {class: "ghost", onclick: () => {
    if (!val(newName).trim()) { toast(L("Falta el nombre de la nueva fase", "The name of the new phase is missing")); newName.focus(); return; }
    // La fase nueva va sólo al pedido: si el master la rechaza, data.phases sigue como estaba.
    if (!LIM) { toast(L("No se puede agregar la fase: ", "The phase cannot be added: ") + SIN_LIMITES + "."); return; }
    const pedido = tabla(), fn = LIM.fase_nueva;
    const hora = (m) => String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0");
    pedido.phases.push({name: newName.value, lights_on: hora(fn.lights_on_minute), light_minutes: fn.light_minutes, day: {temp: fn.day.temp_c, rh: fn.day.rh_pct}, night: {temp: fn.night.temp_c, rh: fn.night.rh_pct}});
    const nombre = nombreFase(newName.value);
    save("phases", pedido, () => { recien = nombre; go(); });
  }}, L("Agregar fase", "Add phase"));
  agregarBtn = agregar;
  selCo2 = co2s.length > 1 ? select(Object.fromEntries(co2s.map((c) => [c.id, c.name || c.id])), co2Id) : null;
  if (selCo2) {
    selCo2.setAttribute("data-ambiente-co2", "");
    selCo2.addEventListener("change", () => {
      const vista = new Map();
      for (const [fase, input] of co2Inputs) vista.set(fase, input.value);
      borradoresCo2.set(co2Id, vista);
      co2Id = selCo2.value;
      for (const [fase, input] of co2Inputs) input.value = valorGuardado(co2Id, fase);
      cards.forEach((c) => c._info.pintarCo2());
      pintarOpciones();
    });
  }
  const filaCo2 = selCo2 ? h("div", {class: "plan-alta"}, field(L("Ambiente de CO₂", "CO₂ climate"), selCo2)) : null;
  const alta = h("div", {class: "plan-alta", "data-nueva-fase": "", id: "fase-nueva", hidden: true},
    agregarNota, h("div", {class: "plan-alta-campos"}, field(L("Nombre de la fase", "Phase name"), newName), v.guard(agregar)));
  const abrirAlta = h("button", {class: "ghost", type: "button", "data-abrir-alta-fase": "",
    "aria-label": L("Agregar fase", "Add phase"), "aria-controls": alta.id, "aria-expanded": "false", onclick: () => {
      alta.hidden = !alta.hidden;
      abrirAlta.setAttribute("aria-expanded", String(!alta.hidden));
      if (!alta.hidden) newName.focus();
    }}, "+");
  const reordenar = data.phases.length > 1 ? h("button", {class: "ghost", type: "button", "data-reordenar-fases": "", onclick: () => pintarReordenar(!ajustes.classList.contains("reordenando"))}) : null;
  const ajustes = h("section", {class: "lista fase-ajustes"},
    h("div", {class: "fase-ajustes-cab"}, h("h2", {}, "Plan"), reordenar, abrirAlta), alta, filaCo2, ...cards);
  const pintarReordenar = (si) => {
    ajustes.classList.toggle("reordenando", si);
    if (!reordenar) return;
    reordenar.setAttribute("aria-pressed", String(si));
    reordenar.textContent = si ? L("Listo", "Done") : L("Reordenar", "Reorder");
  };
  pintarReordenar(reordenandoFases);
  reordenandoFases = false;
  const plantilla = plantillaCiclo();
  plantilla.classList.add("ajustes-seccion");
  renderApp(gen, h("div", {class: "fases-columnas"},
    h("div", {}, tarjetaCiclo, interruptores), ajustes, h("div", {class: "lista"}, historialCiclo, seccionAnteriores, cierreCiclo, plantilla)),
    barraGuardar(vig, saveAll, () => v.refresh(), v, L("Guardar fases", "Save phases"), () => go()));
  v.refresh();
  pintarPendiente();
}

// La vista previa sólo lee y valida. El reemplazo requiere el botón de confirmación.
function plantillaCiclo() {
  const resumen = h("div", {"data-resumen-plantilla": "", hidden: true});
  const error = h("p", {role: "alert", "data-error-plantilla": ""});
  let candidato = null;
  let lectura = 0;
  const confirmar = h("button", {hidden: true, "data-confirmar-plantilla": "", onclick: async () => {
    if (pendiente && pendiente()) { toast(L("Guardar o descartar los cambios antes de importar.", "Save or discard changes before importing.")); return; }
    confirmar.disabled = true;
    try {
      await api("cycle/template", candidato);
      toast(L("Plan importado. Elegir la fecha de inicio del ciclo.", "Plan imported. Choose the cycle start date."));
      go();
    } catch (e) { error.textContent = e.message; }
    finally { confirmar.disabled = false; }
  }}, L("Confirmar reemplazo del plan", "Confirm plan replacement"));
  const archivo = h("input", {type: "file", accept: ".json,application/json", "data-archivo-ciclo": "", onchange: async () => {
    const turno = ++lectura;
    candidato = null; resumen.hidden = confirmar.hidden = true; error.textContent = "";
    const file = archivo.files?.[0];
    if (!file) return;
    try {
      const plan = JSON.parse(await file.text());
      await api("cycle/template/validate", plan);
      if (turno !== lectura) return;
      candidato = plan;
      resumen.replaceChildren(h("p", {}, L("Se reemplazarán las fases del plan guardado. El ciclo queda sin fecha de inicio.", "The saved phase plan will be replaced. The cycle will have no start date.")),
        ...plan.phases.map((p) => h("p", {}, p.name + " · " + (p.duration_days ? diasTexto(p.duration_days) : L("sin duración", "no duration")) + " → " + (p.next || L("fin", "end")))),
        h("p", {}, L("Ambientes CO₂ por orden: ", "CO₂ climates in order: ") + plan.co2.length),
        h("p", {}, plan.irrigation ? L("Incluye riego por fase; conserva la calibración local.", "Includes phase irrigation; keeps local calibration.") : L("Conserva el riego actual.", "Keeps current irrigation.")));
      resumen.hidden = confirmar.hidden = false;
    } catch (e) { if (turno === lectura) error.textContent = L("No se puede importar el ciclo: ", "Cannot import cycle: ") + e.message; }
  }});
  const exportar = h("button", {class: "ghost", "data-exportar-ciclo": "", onclick: async () => {
    try {
      const plan = await api("cycle/template");
      const url = URL.createObjectURL(new Blob([JSON.stringify(plan, null, 2)], {type: "application/json"}));
      h("a", {href: url, download: "canopilot-ciclo.json"}).click();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    } catch (e) { error.textContent = e.message; }
  }}, L("Exportar ciclo", "Export cycle"));
  return h("details", {class: "card", "data-plantilla-ciclo": ""}, sumFlecha(L("Compartir ciclo", "Share cycle")),
    h("p", {class: "mute"}, L("Exporta el plan guardado. Guardar los cambios antes de compartir.", "Exports the saved plan. Save changes before sharing.")),
    exportar, field(L("Importar ciclo", "Import cycle"), archivo), resumen, confirmar, error);
}

