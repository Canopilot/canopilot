/* eslint no-unused-vars: "off" -- Fragmento del modulo concatenado: sus funciones se usan en los siguientes archivos de ORDEN.txt. */
/* global fechaLocal */
// Día y noche en una tabla: una fila por medición con el promedio y, chico, de cuánto a cuánto fue; con varios sensores, un grupo
// por medición y una fila por sensor.
function tablaDiaNocheGrafico({L, h, VARS, inicial}, filas, cycleStats, objetivos) {
  const stats = cycleStats && typeof cycleStats === "object" ? cycleStats : {};
  const franja = (key, id) => {
    const g = stats[key] && typeof stats[key] === "object" ? stats[key][id] : null;
    return g && typeof g === "object" && ((Number.isInteger(g.n) && g.n > 0) || (Number.isInteger(g.samples) && g.samples > 0)) ? g : null;
  };
  const conStats = filas.filter(({key, variable}) => variable !== "lux" && ["day", "night", "unknown"].some((id) => franja(key, id)));
  if (!conStats.length) return null;
  const numero = (x, v) => x.toFixed(VARS[v].dec).replace(".", L(",", ".")).replace(/^-/, "−");
  // El objetivo que rigió en la franja; si cambió dentro del rango, de cuánto a cuánto.
  const objetivo = (id, v) => {
    const xs = objetivos(v, id === "day");
    return xs.length ? h("small", {"data-objetivo-franja": id}, L("objetivo ", "target ") + [...new Set([xs[0], xs[xs.length - 1]].map((x) => numero(x, v)))].join(L(" a ", " to "))) : null;
  };
  const celda = (key, id, v, conObjetivo) => {
    const g = franja(key, id);
    return h("td", {"data-franja": id}, g && Number.isFinite(g.avg) ? h("b", {}, numero(g.avg, v)) : "—",
      g && Number.isFinite(g.min) && Number.isFinite(g.max) && g.min <= g.max ? h("small", {}, numero(g.min, v) + L(" a ", " to ") + numero(g.max, v)) : null,
      conObjetivo && g ? objetivo(id, v) : null);
  };
  const hay = (id) => conStats.some(({key}) => franja(key, id));
  const aviso = !hay("day") && !hay("night") ? L("El rango elegido no tiene datos de día ni de noche.", "The chosen range has no day or night data.")
    : !hay("day") ? L("El rango elegido no tiene horas de luz.", "The chosen range has no daylight hours.")
    : !hay("night") ? L("El rango elegido no tiene horas de oscuridad.", "The chosen range has no darkness hours.") : null;
  return h("div", {"data-dia-noche": ""},
    h("table", {class: "tabla-dia-noche"}, h("thead", {}, h("tr", {}, h("th", {scope: "col"}, L("Promedio", "Average")), h("th", {scope: "col"}, L("Día", "Day")), h("th", {scope: "col"}, L("Noche", "Night")))),
      [...new Set(conStats.map((f) => f.variable))].map((variable) => {
        const suyas = conStats.filter((f) => f.variable === variable), unidad = VARS[variable].unidad, titulo = inicial(VARS[variable].nombre);
        return h("tbody", {}, suyas.length > 1 ? h("tr", {class: "de-varios"}, h("th", {scope: "rowgroup"}, titulo + ", " + unidad), h("td", {}, objetivo("day", variable)), h("td", {}, objetivo("night", variable))) : null,
          suyas.map(({key, nombre}) => h("tr", {"data-resumen-variable": variable, "data-resumen-clave": key},
            h("th", {scope: "row"}, suyas.length > 1 ? nombre : titulo, suyas.length > 1 ? null : h("small", {}, unidad)), celda(key, "day", variable, suyas.length === 1), celda(key, "night", variable, suyas.length === 1))));
      })),
    aviso ? h("p", {class: "mute"}, aviso) : null,
    hay("unknown") ? h("p", {class: "mute", "data-sin-fase": ""}, L("Los ratos sin fase registrada quedan afuera.", "Moments with no recorded phase are left out.")) : null);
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
    } catch { toast(L("Sin respuesta: no se sabe si se descargó", "No response: it is unknown whether it was downloaded")); }
  });
  return formCSV;
}
