/* eslint no-unused-vars: "off" -- Fragmento del modulo concatenado: sus funciones se usan en los siguientes archivos de ORDEN.txt. */
/* global bandaDeVariable, enBandaFranja, fechaLocal */
function tarjetaResumenCicloGrafico({L, h, VARS, inicial, objetivoDeFase, conUnidad, insigniaFranja, BANDA_DE_FABRICA, fmt}, claveSenal, series, cycleStats, punto, titulo = "", phases = [], fase = "", ciclo = {segmentos: []}, controladores = []) {
  const stats = cycleStats && typeof cycleStats === "object" ? cycleStats : {};
  const variables = ["temp", "rh", "vpd", "co2"].filter((v) => { const k = claveSenal(punto, v); return k && (Array.isArray(series[k]) || Object.hasOwn(stats, k)); });
  // Un punto sin temp, rh, vpd ni co2 (p. ej. Luz) no tiene resumen día/noche.
  if (!variables.length) return null;
  // La nota de huecos y de momentos sin fase sólo aparece si la franja «Sin fase registrada» tiene algo.
  const hayDesconocido = variables.some((v) => { const k = claveSenal(punto, v), u = k && stats[k] && typeof stats[k] === "object" ? stats[k].unknown : null; return !!u && typeof u === "object" && ((Number.isInteger(u.n) && u.n > 0) || (Number.isInteger(u.samples) && u.samples > 0) || (Number.isFinite(u.coverage_s) && u.coverage_s > 0)); });
  const franjas = [["day", L("Día", "Day")], ["night", L("Noche", "Night")], ["unknown", L("Sin fase registrada", "No recorded phase")]];
  const resumen = variables.map((v) => {
    const k = claveSenal(punto, v), entrada = k && stats[k] && typeof stats[k] === "object" ? stats[k] : {};
    const conDatos = (id) => { const g = entrada[id]; return !!g && typeof g === "object" && ((Number.isInteger(g.n) && g.n > 0) || (Number.isInteger(g.samples) && g.samples > 0)); };
    const franja = ([id, label]) => {
      const g = entrada[id] && typeof entrada[id] === "object" ? entrada[id] : null;
      const n = g && Number.isInteger(g.n) && g.n >= 0 ? g.n : null;
      const samples = g && Number.isInteger(g.samples) && g.samples >= 0 ? g.samples : null;
      const tieneValores = !!g && ((n !== null && n > 0) || (samples !== null && samples > 0));
      const extremosValidos = tieneValores && Number.isFinite(g.min) && Number.isFinite(g.max) && g.min <= g.max;
      // El objetivo es el de la fase activa; CO₂ no tiene objetivo y sin fase no hay nada que mostrar.
      const objetivo = id === "day" || id === "night" ? objetivoDeFase(phases, fase, v, id) : undefined;
      const tieneObjetivo = tieneValores && Number.isFinite(objetivo);
      const principal = [];
      if (tieneValores && Number.isFinite(g.avg)) principal.push(h("span", {class: "resumen-promedio"}, L("Promedio ", "Average ") + conUnidad(g.avg, v)));
      if (tieneObjetivo) principal.push(h("span", {class: "resumen-objetivo"}, L("Objetivo ", "Target ") + conUnidad(objetivo, v)));
      const extremos = [];
      if (extremosValidos) extremos.push(L("mín. ", "min. ") + conUnidad(g.min, v));
      if (extremosValidos) extremos.push(L("máx. ", "max. ") + conUnidad(g.max, v));
      // Banda: objetivo ± banda/2 sobre los promedios de la franja. Sin objetivo, sin banda única o sin puntos, no hay línea.
      const banda = tieneObjetivo ? bandaDeVariable(controladores, v, BANDA_DE_FABRICA) : null;
      const enBanda = banda !== null ? enBandaFranja(series[k], ciclo, id === "day", objetivo, banda) : null;
      const recuento = [];
      if (n !== null && n > 0) recuento.push(n + (n === 1 ? L(" lectura", " reading") : L(" lecturas", " readings")));
      if (g && Number.isFinite(g.coverage_s) && g.coverage_s > 0) recuento.push(L("con datos ", "with data ") + duracionGrafico(g.coverage_s, fmt));
      const sinValores = !principal.length && !extremos.length;
      return h("article", {class: id === "unknown" ? "franja-incierta" : id === "day" ? "dia" : "noche"},
        h("h4", {class: "con-franja"}, id === "unknown" ? null : insigniaFranja(id, false), label),
        principal.length ? h("div", {class: "resumen-principal"}, ...principal) : null,
        sinValores ? h("p", {}, L("Sin datos.", "No data.")) : null,
        extremos.length ? h("p", {class: "resumen-extremos"}, extremos.join(" · ")) : null,
        enBanda !== null ? h("div", {class: "resumen-banda en-banda-fila"}, h("span", {}, L("En banda", "In band")),
          h("div", {class: "barra-banda", role: "progressbar", "aria-label": L("Tiempo en banda", "Time in band"), "aria-valuemin": "0", "aria-valuemax": "100", "aria-valuenow": String(enBanda)},
            h("i", {style: "width:" + enBanda + "%"})), h("b", {}, enBanda + "\u00a0%")) : null,
        recuento.length ? h("p", {class: "cobertura-ciclo"}, recuento.join(" · ")) : null);
    };
    const hayDia = conDatos("day"), hayNoche = conDatos("night");
    const aviso = !hayDia && !hayNoche ? L("El rango elegido no tiene datos de día ni de noche.", "The chosen range has no day or night data.")
      : !hayDia ? L("El rango elegido no tiene horas de luz.", "The chosen range has no daylight hours.")
      : !hayNoche ? L("El rango elegido no tiene horas de oscuridad.", "The chosen range has no darkness hours.") : null;
    return h("section", {"data-resumen-variable": v}, h("h3", {}, inicial(VARS[v].nombre)),
      h("div", {class: "resumen-ciclo"}, ...franjas.filter(([id]) => conDatos(id)).map(franja)),
      aviso ? h("p", {class: "mute"}, aviso) : null);
  });
  return h("details", {class: "card", "data-ciclo-resumen": punto}, h("summary", {}, h("b", {}, L("Estadísticas día/noche", "Day/night statistics") + (titulo ? " · " + titulo : ""))),
    hayDesconocido ? h("p", {class: "cobertura-ciclo"}, L("«Sin fase registrada» incluye huecos en el historial.", "«No recorded phase» includes gaps in history.")) : null,
    h("div", {class: "resumen-variables"}, ...resumen));
}
function duracionGrafico(s, fmt) {
  return s < 60 ? fmt(s, 0) + "\u00a0s" : s >= 3600 ? fmt(s / 3600, 1) + "\u00a0h" : fmt(s / 60, 1) + "\u00a0min";
}
const textoHisteresisGrafico = ({L, conUnidad, nombreClave, nombrePunto}, z, variable) => {
  const partes = [];
  if (variable === "co2") partes.push(L("inicia pulsos desde ", "starts pulses from ") + conUnidad(z.abajo, variable) + L("; tras cada espera repite si sigue bajo el objetivo", "; after each wait repeats if still below target"));
  else {
    if (z.baja) partes.push(L("para bajar, prende en ", "to lower, turns on at ") + conUnidad(z.arriba, variable) + L(" y apaga en ", " and turns off at ") + conUnidad(z.abajo, variable));
    if (z.sube) partes.push(L("para subir, prende en ", "to raise, turns on at ") + conUnidad(z.abajo, variable) + L(" y apaga en ", " and turns off at ") + conUnidad(z.arriba, variable));
  }
  return (z.dia ? L("Banda del ambiente de día", "Day climate band") : L("Banda del ambiente de noche", "Night climate band")) + (z.roles.length ? " (" + z.roles.map(nombreClave).join(L(" y ", " and ")) + ")" : "") +
    (z.fuente.length ? L(", según ", ", according to ") + z.fuente.map((p) => nombrePunto(p, z.fuente)).join(L(" y ", " and ")) : "") + ": " + partes.join("; ") + ".";
};

// Cuánto dato hay de verdad en el rango: resolución, promedios, extremos, cobertura y huecos.
function tarjetaResumenRangoGrafico({L, h, VARS, nombreMedicion, fmt, sumFlecha, conUnidad}, {variableGrafico, nombreChip, puntoDeClave}, datos, seleccion, lugares, equiposRotulos, fijo) {
  const duracion = (s) => duracionGrafico(s, fmt);
  const desde = datos.from, hasta = datos.to, bucketS = datos.bucket_s || 60, estadisticas = datos.selection_stats || {}, s = seleccion;
  const claves = s.keys.filter((k) => VARS[variableGrafico(k)]);
  const nombreVar = (key) => (s.puntos.length > 1 ? nombreChip(puntoDeClave(key), lugares) + " · " : "") + nombreMedicion(key, equiposRotulos, variableGrafico(key));
  const cantidad = Math.max(1, Math.ceil((hasta - desde) / bucketS));
  const indiceBalde = (fila) => fila && Number.isFinite(fila[0]) && Number.isFinite(fila[1]) && fila[0] >= desde && fila[0] <= hasta
    ? Math.min(cantidad - 1, Math.max(0, Math.floor((fila[0] - desde) / bucketS))) : null;
  const conDatos = (key) => {
    const stat = estadisticas[key];
    if (stat && Number.isFinite(stat.coverage_s) && stat.coverage_s > 0) return stat.coverage_s;
    // Un punto virtual no recibe lecturas propias (cobertura 0): cuenta los intervalos que tienen promedio.
    if (stat && stat.derived_samples > 0) return new Set(((datos.series || {})[key] || []).map(indiceBalde).filter((i) => i !== null)).size * bucketS;
    return 0;
  };
  const compacto = h("p", {class: "mute", role: "status", "data-history-compact-summary": ""}, L("Un promedio cada ", "One average every ") + duracion(bucketS) + L(" · tiempo con datos: ", " · time with data: ") +
    (claves.length ? claves.map((key) => nombreVar(key) + " " + (conDatos(key) > 0 ? duracion(conDatos(key)) : L("sin datos", "no data"))).join(" · ") : L("sin señales", "no signals")));
  const resumen = h("div", {"data-selection-summary": "", "data-from": String(desde), "data-to": String(hasta)},
    h("p", {class: "mute"}, fijo ? L("Todo el intervalo elegido:", "The whole chosen interval:") : L("Todo el historial del gráfico (sin la lectura en vivo):", "The chart's whole history (without the live reading)")),
    ...claves.map((key) => {
      const variable = variableGrafico(key), stat = estadisticas[key];
      if (!stat) return h("p", {"data-selection-key": key}, nombreVar(key) + L(": sin datos en este intervalo.", ": no data in this interval."));
      const partes = [["avg", L("promedio", "average")], ["min", L("mín.", "min.")], ["max", L("máx.", "max.")]].filter(([c]) => Number.isFinite(stat[c])).map(([c, e]) => e + " " + conUnidad(stat[c], variable));
      partes.push(conDatos(key) > 0 ? L("con datos ", "with data ") + duracion(conDatos(key)) : L("sin datos", "no data"));
      return h("p", {"data-selection-key": key}, nombreVar(key) + ": " + partes.join(" · "));
    }));
  const huecos = claves.flatMap((key) => {
    const stat = estadisticas[key];
    const lecturas = !stat ? L("sin datos.", "no data.") : stat.n > 0 ? stat.n + (stat.n === 1 ? L(" lectura recibida.", " reading received.") : L(" lecturas recibidas.", " readings received."))
      : stat.derived_samples > 0 ? L("punto calculado.", "derived point.") : L("sin lecturas.", "no readings.");
    const ocupados = new Set(((datos.series || {})[key] || []).map(indiceBalde).filter((i) => i !== null));
    let vacios = 0, mayor = 0, seguidos = 0;
    for (let i = 0; i < cantidad; i++) { if (ocupados.has(i)) seguidos = 0; else { vacios++; mayor = Math.max(mayor, ++seguidos); } }
    return [h("p", {"data-selection-details-key": key}, nombreVar(key) + ": " + lecturas),
      h("p", {class: "mute", "data-selection-gaps": key}, nombreVar(key) + ": " + vacios + L(" de ", " of ") + cantidad + L(" intervalos sin datos", " intervals without data") +
        (mayor > 1 ? L("; el hueco más largo, ", "; the longest gap, ") + duracion(mayor * bucketS) : "") + ".")];
  });
  return h("details", {class: "avanzado", "data-history-inspector": ""}, sumFlecha(L("Resumen del rango", "Range summary")), compacto, resumen,
    h("details", {"data-inspection-details": ""}, h("summary", {}, L("Lecturas y huecos", "Readings and gaps")), ...huecos));
}

function crearExportacionCSV({L, h, field, T, toast}) {
  const diaCSV = h("input", {type: "date", name: "date", value: fechaLocal(), "aria-label": L("Día para exportar CSV", "Day to export as CSV"), required: true});
  // CSV por fetch: el master contesta JSON con error; 404 y 507 tienen mensaje propio, sin navegar a una página de error.
  const formCSV = h("form", {class: "row", action: "/cp/api/export", method: "get", "data-csv-export": ""}, field(L("Día", "Day"), diaCSV), h("button", {type: "submit", class: "ghost"}, T.descargar));
  const mensajesCSV = {404: L("No hay datos de ese día", "There is no data for that day"), 507: L("El archivo es demasiado grande para exportarlo", "The file is too big to export")};
  formCSV.addEventListener("submit", async (ev) => {
    ev.preventDefault();
    try {
      const r = await fetch(formCSV.action + "?" + new URLSearchParams(new FormData(formCSV)));
      if (!r.ok) {
        const j = await r.json().catch(() => ({}));
        toast(mensajesCSV[r.status] || j.error || T.error + " " + r.status);
        return;
      }
      const url = URL.createObjectURL(await r.blob()), link = h("a", {href: url, download: "canopilot-" + diaCSV.value + ".csv"});
      link.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
    } catch { toast(L("Sin respuesta: no sé si se descargó", "No response: it is unknown whether it was downloaded")); }
  });
  return formCSV;
}
