/* eslint no-unused-vars: "off" -- Fragmento del modulo concatenado: sus funciones se usan en los siguientes archivos de ORDEN.txt. */
/* global diaDeGrafico, horaDeGrafico, horaRangoGrafico, horasYMinutos, marcasEje, marcasTiempo, momentoDeGrafico, muestraEn, prendidoEn, textoHisteresisGrafico */
// ---- Gráfico unificado: franjas por variable y carriles de eventos, con el tiempo y el cursor compartidos -------------
// Arriba, la barra de las luces. Cada variable con alguna serie elegida es una franja con su unidad, su escala y su color: el mismo
// de esa medición en toda la app. Con varios puntos en la misma franja, el color se repite y los separa el trazo (y un tono).
// Atrás de cada franja: la noche del snapshot histórico, la banda del ambiente que regía y, tenue, los tramos prendidos del evento
// proyectado; con un solo punto, también el mínimo y el máximo de cada balde. Debajo, un carril por evento con sus tramos prendidos
// y, a la derecha, cuánto estuvo prendido en el rango.
const svgEl = (name, attrs = {}, ...kids) => {
  const e = document.createElementNS("http://www.w3.org/2000/svg", name);
  for (const [k, v] of Object.entries(attrs)) if (v !== null && v !== undefined) e.setAttribute(k, v);
  e.append(...kids.filter((x) => x !== null && x !== undefined));
  return e;
};
// Con más baldes que píxeles la línea vibra: se junta cada tantos (por la hora, para que no bailen al correr la ventana). La lectura
// viva queda sola, así la línea termina en el último valor.
function agruparMuestras(trazo, bucket, porGrupo) {
  if (porGrupo <= 1) return trazo;
  const grupos = new Map();
  for (const p of trazo) {
    const id = p[2] === "vivo" ? "vivo" : Math.floor(p[0] / (bucket * porGrupo));
    if (!grupos.has(id)) grupos.set(id, []);
    grupos.get(id).push(p);
  }
  const media = (ps, i) => ps.reduce((n, p) => n + p[i], 0) / ps.length;
  return [...grupos.values()].map((ps) => ps.length === 1 ? ps[0]
    : [media(ps, 0), media(ps, 1), ...(ps.every((p) => Number.isFinite(p[2]) && Number.isFinite(p[3])) ? [Math.min(...ps.map((p) => p[2])), Math.max(...ps.map((p) => p[3]))] : [])]);
}
// paneles: [{variable, series: [{key, nombre, color, samples}], zonas, objetivos: [{desde, hasta, valor}], enObjetivo}];
// carriles: [{id, nombre, clase, orden, tramos, marcas}]. Devuelve el SVG y fijarCursor(epoch) para mover el cursor sin rehacerlo.
function dibujarGraficoUnificado({L, VARS, inicial, conUnidad, prendidoApagado, variableDe, p2, nombreClave, nombrePunto, segs}, {paneles, carriles, rango, W, off, ciclo, cursor, proyectada, onCursor, onTramo, alSoltarPuntero, AMPLITUD_MINIMA, dibujarFondoCiclo, leerCursor}) {
  const amplio = W >= 560, n = paneles.length;
  const ML = paneles.some((p) => p.variable === "lux") ? 46 : 36, MR = 6, LUZ = 10, CAB = 28, RENGLON = 19, GAP = 16, CABL = 22, LANE = 14, GAPL = 12, EJE = 24, pw = W - ML - MR;
  const PH = amplio ? (n <= 2 ? 210 : n === 3 ? 160 : 130) : n <= 1 ? 210 : n === 2 ? 128 : 104;
  const x = (t) => ML + pw * (t - rango.from) / Math.max(1, rango.to - rango.from);
  // La barra de luz es la misma de Estado y Luces: los cortes llevan su hora mientras entren (en varios días no entran) y la marca clara es ahora.
  const hayLuces = ciclo.segmentos.some((s) => s.dia !== null), YLUZ = 5, cortes = [];
  if (rango.to - rango.from <= 3 * 86400) ciclo.segmentos.forEach((s, i, todos) => {
    const antes = todos[i - 1], cx = Math.min(W - MR - 17, Math.max(ML + 17, x(s.desde)));
    if (antes && s.dia !== null && antes.dia !== null && s.dia !== antes.dia && !(cx - cortes.at(-1)?.x < 44)) cortes.push({x: cx, t: s.desde});
  });
  const ARRIBA = hayLuces ? YLUZ + LUZ + (cortes.length ? 21 : 0) + 12 : 4;
  const valoresAbajo = (p) => p.series.length > 2 && !amplio;
  const cabeza = (p) => CAB + (valoresAbajo(p) ? RENGLON + 3 : 0) + (p.enObjetivo ? RENGLON : 0);
  const H = ARRIBA + paneles.reduce((s, p) => s + cabeza(p) + PH + GAP, 0) + carriles.length * (CABL + LANE + GAPL) - (carriles.length ? GAPL : GAP) + EJE;
  const bucket = Math.max(60, rango.bucket_s || 60);
  const porBalde = pw * bucket / Math.max(1, rango.to - rango.from), porGrupo = porBalde < 2 ? Math.ceil(2 / porBalde) : 1;
  const svg = svgEl("svg", {class: "grafico-u", width: W, height: H, viewBox: "0 0 " + W + " " + H, tabindex: 0, role: "img",
    "aria-label": L("Gráfico de la sala: ", "Room chart: ") + paneles.map((p) => VARS[p.variable].nombre).concat(carriles.map((c) => c.nombre)).join(", ") +
      L(". Tocar o arrastrar para mover el cursor; con el teclado, flechas.", ". Tap or drag to move the cursor; with the keyboard, the arrows.")});
  const proy = carriles.find((c) => c.id === proyectada);
  const horas = marcasTiempo(rango, off).filter((t) => x(t) >= ML + 12 && x(t) <= W - MR - 12);
  const refs = [], tramosCursor = [];  // el cursor cruza las áreas de dibujo, no los títulos
  if (hayLuces) {
    const g = svgEl("g", {class: "gu-luces"}, svgEl("rect", {class: "gu-pista", x: ML, y: YLUZ, width: pw, height: LUZ, rx: 5}));
    // Un cambio de contexto o un reinicio parten el día en tramos: si entre uno y otro no hay nada que ver, es una sola barra.
    const luces = [];
    for (const s of ciclo.segmentos) if (s.dia) {
      const u = luces.at(-1);
      if (u && x(s.desde) - x(u.hasta) < 3) u.hasta = s.hasta; else luces.push({desde: s.desde, hasta: s.hasta});
    }
    for (const s of luces) g.append(svgEl("rect", {class: "gu-luz", x: x(s.desde).toFixed(1), y: YLUZ, width: Math.max(0, x(s.hasta) - x(s.desde)).toFixed(1), height: LUZ, rx: 5,
      "data-desde": s.desde, "data-hasta": s.hasta}, svgEl("title", {}, L("Luces prendidas, ", "Lights on, ") + horaDeGrafico(s.desde, off, p2) + L(" a ", " to ") + horaDeGrafico(s.hasta, off, p2))));
    if (paneles.some((p) => p.series.some((s) => s.samples.at(-1)?.[2] === "vivo"))) g.append(svgEl("rect", {class: "gu-ahora", x: ML + pw - 2, y: YLUZ - 5, width: 3, height: 20, rx: 1.5}));
    for (const c of cortes) g.append(svgEl("text", {class: "gu-corte", x: c.x.toFixed(1), y: YLUZ + LUZ + 18, "text-anchor": "middle"}, horaDeGrafico(c.t, off, p2)));
    svg.append(g);
  }
  let y0 = ARRIBA;
  for (const panel of paneles) {
    const {variable, series, zonas, objetivos = [], enObjetivo = ""} = panel, yp = y0 + cabeza(panel), unica = series.length === 1;
    const conBanda = (p) => unica && p[2] !== "vivo" && Number.isFinite(p[2]) && Number.isFinite(p[3]) && p[2] <= p[3];
    const valores = series.flatMap((s) => s.samples.flatMap((p) => conBanda(p) ? [p[1], p[2], p[3]] : [p[1]])).filter(Number.isFinite)
      .concat(zonas.flatMap((z) => [z.abajo, z.arriba]), objetivos.map((o) => o.valor));
    let lo = valores.length ? Math.min(...valores) : 0, hi = valores.length ? Math.max(...valores) : 1;
    const minima = AMPLITUD_MINIMA[variable] || 1;
    if (hi - lo < minima) { const c = (hi + lo) / 2; lo = c - minima / 2; hi = c + minima / 2; }
    const margen = (hi - lo) * 0.08; lo -= margen; hi += margen;
    const y = (v) => yp + PH * (1 - (v - lo) / (hi - lo));
    const g = svgEl("g", {class: "franja" + (unica ? " unica" : ""), "data-variable": variable});
    dibujarFondoCiclo(g, ciclo, x, yp, pw, PH);
    if (proy) for (const t of proy.tramos) if (!t.desconocido) {
      const ancho = x(t.hasta) - x(t.desde);
      g.append(svgEl("rect", {class: "gu-proyectada " + proy.clase, x: x(t.desde).toFixed(2), y: yp,
        width: (proy.agruparPulsos && W <= 390 ? ancho : Math.max(1, ancho)).toFixed(2), height: PH}));
    }
    // Con una sola marca no hay escala: si las de los bordes quedan afuera, se afina el paso.
    const adentro = (v) => y(v) >= yp + 6 && y(v) <= yp + PH - 4;
    let marcas = marcasEje(lo, hi, PH >= 120 ? 4 : 3);
    if (marcas.filter(adentro).length < 2) marcas = marcasEje(lo, hi, 6);
    const paso = marcas.length > 1 ? marcas[1] - marcas[0] : 1;
    const decimales = paso >= 1 ? 0 : Math.ceil(-Math.log10(paso) - 1e-9);
    for (const v of marcas) {
      if (!adentro(v)) continue;
      g.append(svgEl("line", {class: "gu-grilla", x1: ML, x2: W - MR, y1: y(v).toFixed(1), y2: y(v).toFixed(1)}),
        svgEl("text", {class: "eje-y", x: ML - 7, y: (y(v) + 4).toFixed(1), "text-anchor": "end"}, v.toFixed(decimales).replace(".", ",").replace(/^-/, "−")));
    }
    for (const z of zonas) {
      const x0 = x(z.desde), x1 = x(z.hasta), texto = textoHisteresisGrafico({L, conUnidad, nombreClave, nombrePunto}, z, variable);
      g.append(svgEl("rect", {class: "gu-histeresis", x: x0.toFixed(1), y: y(z.arriba).toFixed(1), width: Math.max(0, x1 - x0).toFixed(1), height: Math.max(0, y(z.abajo) - y(z.arriba)).toFixed(1),
        "data-abajo": z.abajo, "data-arriba": z.arriba}, svgEl("title", {}, texto)));
      for (const v of [z.abajo, z.arriba]) g.append(svgEl("line", {class: "gu-histeresis-borde", x1: x0.toFixed(1), x2: x1.toFixed(1), y1: y(v).toFixed(1), y2: y(v).toFixed(1)}));
    }
    if (!series.some((s) => s.samples.some((p) => Number.isFinite(p[1]))))
      g.append(svgEl("text", {class: "gu-vacio", x: ML + pw / 2, y: yp + PH / 2 + 4, "text-anchor": "middle"}, L("Sin datos en este rango", "No data in this range")));
    tramosCursor.push([yp, yp + PH]);
    const lineas = [];
    let punta = null;
    // Un balde vacío corta la línea; un punto solo entre dos huecos es un punto.
    for (const s of [...series].reverse()) {
      const trazos = [], ordenadas = [...s.samples].filter((p) => Number.isFinite(p[1])).sort((a, b) => a[0] - b[0]);
      for (const p of ordenadas) {
        const u = trazos[trazos.length - 1];
        if (u && p[0] - u[u.length - 1][0] <= bucket) u.push(p); else trazos.push([p]);
      }
      const coord = (p, i = 1) => x(p[0]).toFixed(1) + " " + y(p[i]).toFixed(1);
      const largos = trazos.filter((t) => t.length > 1).map((t) => agruparMuestras(t, bucket, porGrupo));
      const vaiven = largos.map((t) => t.filter(conBanda)).filter((t) => t.length > 1)
        .map((t) => "M" + t.map((p) => coord(p, 3)).join(" L") + " L" + [...t].reverse().map((p) => coord(p, 2)).join(" L") + " Z").join(" ");
      if (vaiven) g.append(svgEl("path", {class: "gu-vaiven s" + s.color, d: vaiven}));
      const d = largos.map((t) => "M" + t.map((p) => coord(p)).join(" L")).join(" ");
      if (d) lineas.push(svgEl("path", {class: "gu-linea s" + s.color, d, "data-serie": s.key}));
      for (const t of trazos.filter((t) => t.length === 1)) lineas.push(svgEl("circle", {class: "gu-suelto s" + s.color, cx: x(t[0][0]).toFixed(1), cy: y(t[0][1]).toFixed(1), r: 2.5},
        svgEl("title", {}, s.nombre + " · " + (t[0][2] === "vivo" ? L("última lectura, ", "last reading, ") : "") + horaDeGrafico(t[0][0], off, p2) + " · " + conUnidad(t[0][1], variable))));
      // El punto grande marca la lectura viva: donde el dato quedó viejo, o el intervalo es fijo, no hay «ahora» que marcar.
      const ultima = ordenadas.at(-1);
      if (unica && ultima?.[2] === "vivo") punta = svgEl("circle", {class: "gu-punta s" + s.color, cx: x(ultima[0]).toFixed(1), cy: y(ultima[1]).toFixed(1), r: 4.5});
    }
    for (const o of objetivos) g.append(svgEl("line", {class: "gu-objetivo", x1: x(o.desde).toFixed(1), x2: x(o.hasta).toFixed(1), y1: y(o.valor).toFixed(1), y2: y(o.valor).toFixed(1), "data-objetivo": o.valor},
      svgEl("title", {}, L("Objetivo ", "Target ") + conUnidad(o.valor, variable))));
    g.append(...lineas);
    if (punta) g.append(punta);
    const base = y0 + 19, unidad = VARS[variable].unidad;
    const titulo = svgEl("text", {class: "gu-titulo", x: 17, y: base}, inicial(VARS[variable].nombre), unica ? null : svgEl("tspan", {class: "gu-unidad"}, " " + unidad));
    const yValores = valoresAbajo(panel) ? base + RENGLON + 3 : base;
    const valoresTxt = svgEl("text", {class: "gu-valores" + (unica ? " uno" : ""), x: W - MR, y: yValores, "text-anchor": "end", "data-valores": variable});
    // Con varios puntos cada valor tiene su columna fija, pegado a la muestra de su trazo: no se corren al mover el cursor.
    const abajo = valoresAbajo(panel), numero = variable === "lux" ? 44 : variable === "co2" ? 36 : 31;
    const columna = abajo ? Math.min(numero + 42, Math.floor((W - 17 - MR) / series.length)) : numero + 36;
    const derecha = (i) => abajo ? 17 + 19 + numero + i * columna : W - MR - (series.length - 1 - i) * columna;
    const muestras = unica ? [] : series.map((s, i) => svgEl("line", {class: "gu-muestra s" + s.color, x1: derecha(i) - numero - 19, x2: derecha(i) - numero - 4, y1: yValores - 5, y2: yValores - 5}));
    const cuandoEn = unica ? {} : abajo ? {x: W - MR, y: base} : {x: derecha(0) - numero - 27};
    const puntos = series.map((s) => svgEl("circle", {class: "gu-punto-cursor s" + s.color, r: 4.5, visibility: "hidden"}));
    g.append(svgEl("rect", {class: "gu-rayita", x: 0, y: base - 6, width: 10, height: 3, rx: 1.5}), titulo, ...muestras, valoresTxt,
      ...(enObjetivo ? [svgEl("text", {class: "gu-en-objetivo", x: 17, y: yp - 9, "data-en-objetivo": variable}, enObjetivo)] : []), ...puntos);
    svg.append(g);
    refs.push({variable, series, y, valoresTxt, puntos, punta, unica, derecha, cuandoEn, yValores, unidad});
    y0 = yp + PH + GAP;
  }
  const activar = (e, t, c) => {
    const elegir = () => { svg.querySelectorAll(".elegida").forEach((el) => el.classList.remove("elegida")); e.classList.add("elegida"); if (onTramo) onTramo(t, c); };
    e.addEventListener("click", elegir);
    e.addEventListener("keydown", (ev) => { if (ev.key === "Enter" || ev.key === " ") { ev.preventDefault(); elegir(); } });
    return e;
  };
  for (const c of carriles) {
    const yt = y0 + CABL, yb = yt + LANE;
    const g = svgEl("g", {class: "carril-u " + c.clase + (c.id === proyectada ? " proyectada" : ""), "data-evento": c.id});
    const prendido = prendidoApagado(variableDe(c.id), true).toLowerCase(), segundos = prendidoEn(c.tramos, rango);
    const total = c.sinCambios
      ? [c.marcas.length ? c.marcas.length + (c.marcas.length === 1 ? L(" orden", " command") : L(" órdenes", " commands")) : L("sin cambios en el rango", "no changes in the range")]
      : c.tramos.some((t) => t.desconocido) ? [L("Registro parcial", "Partial record")]
        : segundos >= rango.to - rango.from - 60 ? [prendido + L(" todo el rango", " the whole range")]
          : [svgEl("tspan", {class: "gu-total-valor"}, horasYMinutos(segundos)), " " + prendido];
    // Tocar el carril fuera de un tramo lo proyecta sobre las franjas.
    g.addEventListener("click", (ev) => { if (onTramo && !(ev.target instanceof Element && ev.target.closest(".tramo, .marca"))) onTramo(null, c); });
    g.append(svgEl("rect", {class: "toque-carril", x: 0, y: y0, width: W, height: CABL + LANE + 4}),
      svgEl("text", {class: "gu-titulo", x: 0, y: y0 + 15}, c.nombre, c.orden ? svgEl("tspan", {class: "gu-unidad"}, L(" · orden enviada", " · command sent")) : null),
      svgEl("text", {class: "gu-total", x: W - MR, y: y0 + 15, "text-anchor": "end"}, ...total),
      svgEl("rect", {class: "gu-pista", x: ML, y: yt, width: pw, height: LANE, rx: 4}));
    const compacto = c.agruparPulsos && W <= 390;
    const pulsosPorPixel = new Map();
    for (const t of [...c.tramos].sort((a, b) => a.desde - b.desde)) {
      const x0 = Math.max(ML, x(t.desde)), ancho = x(t.hasta) - x0;
      if (compacto && !t.desconocido && !t.sinFin && ancho > 0 && ancho < 1) {
        const pixel = Math.floor(x0);
        if (!pulsosPorPixel.has(pixel)) pulsosPorPixel.set(pixel, []);
        pulsosPorPixel.get(pixel).push(t);
        continue;
      }
      const x1 = Math.min(W - MR, Math.max(x0 + (compacto ? 1 : 1.5), x(t.hasta)));
      const tramo = svgEl("g", {class: "tramo" + (t.desconocido ? " desconocido" : t.sinFin ? " abierto" : ""), tabindex: 0, role: "img", "aria-label": t.texto,
        "data-desde": t.desde, "data-hasta": t.hasta, "data-desconocido": t.desconocido ? "1" : null, "data-sin-fin": t.sinFin ? "1" : null},
        svgEl("title", {}, t.texto), svgEl("rect", {class: "toque", x: (x0 - 4).toFixed(1), y: yt - 4, width: (x1 - x0 + 8).toFixed(1), height: LANE + 8}),
        svgEl("rect", {class: t.desconocido ? "gu-desconocido" : "gu-relleno", x: x0.toFixed(1), y: t.desconocido ? yt + 0.5 : yt, width: (x1 - x0).toFixed(1), height: t.desconocido ? LANE - 1 : LANE, rx: t.desconocido ? 3 : 1.5}));
      g.append(activar(tramo, t, c));
    }
    for (const [pixel, pulsos] of pulsosPorPixel) {
      const desde = pulsos[0].desde, hasta = pulsos.at(-1).hasta;
      const abiertos = pulsos.reduce((s, t) => s + t.hasta - t.desde, 0);
      const texto = pulsos.length === 1 ? pulsos[0].texto
        : c.nombre + " · " + horaRangoGrafico(desde, off, rango, p2) + " · " + pulsos.length + L(" pulsos · ", " pulses · ") + segs(abiertos) + L(" de apertura total", " open in total");
      const tramo = svgEl("g", {class: "tramo pulso-agrupado", tabindex: 0, role: "img", "aria-label": texto,
        "data-desde": desde, "data-hasta": hasta, "data-pulsos": pulsos.length, "data-encendido-s": abiertos},
        svgEl("title", {}, texto), svgEl("rect", {class: "toque", x: pixel - 2, y: yt, width: 5, height: LANE}),
        svgEl("rect", {class: "gu-pulso", x: pixel, y: yt, width: 1, height: LANE}));
      g.append(activar(tramo, {desde, hasta, texto}, c));
    }
    for (const m of c.marcas) g.append(activar(svgEl("g", {class: "marca " + m.clase, tabindex: 0, role: "img", "aria-label": m.texto + " · " + m.cuando, "data-epoch": m.epoch},
      svgEl("title", {}, m.cuando + " · " + m.texto), svgEl("rect", {x: (x(m.epoch) - 7).toFixed(1), y: yt - 4, width: 14, height: LANE + 8}),
      svgEl("line", {x1: x(m.epoch).toFixed(1), x2: x(m.epoch).toFixed(1), y1: yt, y2: yb})), {texto: m.cuando + " · " + m.texto}, c));
    svg.append(g);
    tramosCursor.push([yt - 2, yb + 2]);
    y0 += CABL + LANE + GAPL;
  }
  const ejeY = y0 - (carriles.length ? GAPL : GAP) + 19;
  const etiquetas = horas.map((t) => { const e = svgEl("text", {class: "eje-x", x: x(t).toFixed(1), y: ejeY, "text-anchor": "middle"}, rango.hours > 24 ? diaDeGrafico(t, off, p2) : horaDeGrafico(t, off, p2)); svg.append(e); return [t, e]; });
  const linea = svgEl("path", {class: "gu-cursor", visibility: "hidden"});
  const chip = svgEl("rect", {class: "gu-chip", y: ejeY - 15, width: 52, height: 21, rx: 6, visibility: "hidden"});
  const chipTxt = svgEl("text", {class: "gu-chip-texto", y: ejeY, "text-anchor": "middle", visibility: "hidden"});
  svg.append(linea, chip, chipTxt);
  const fijarCursor = (epoch) => {
    const ok = Number.isFinite(epoch) && epoch >= rango.from && epoch <= rango.to, cx = ok ? x(epoch) : 0, vis = ok ? "visible" : "hidden";
    const largo = rango.hours > 24, horaCursor = ok ? (largo ? diaDeGrafico(epoch, off, p2) + " " : "") + horaRangoGrafico(epoch, off, rango, p2) : "";
    const ancho = largo ? 88 : horaCursor.length > 5 ? 66 : 52;
    for (const el of [linea, chip, chipTxt]) el.setAttribute("visibility", vis);
    if (ok) {
      linea.setAttribute("d", tramosCursor.map(([a, b]) => "M" + cx.toFixed(1) + " " + a + " L" + cx.toFixed(1) + " " + b).join(" "));
      chipTxt.textContent = horaCursor;
      const cc = Math.max(ML + ancho / 2, Math.min(W - MR - ancho / 2, cx));
      chip.setAttribute("width", ancho); chip.setAttribute("x", (cc - ancho / 2).toFixed(1)); chipTxt.setAttribute("x", cc.toFixed(1));
    }
    for (const [t, e] of etiquetas) e.setAttribute("visibility", ok && Math.abs(x(t) - cx) < ancho / 2 + 20 ? "hidden" : "visible");
    // Sin cursor, cada franja dice su último valor; si no es la lectura viva, delante va de cuándo es. Con cursor, el de ese momento.
    for (const r of refs) {
      r.valoresTxt.replaceChildren();
      const elegidas = r.series.map((s) => {
        const pts = s.samples.filter((p) => Number.isFinite(p[1]));
        return ok ? muestraEn(pts, epoch, bucket) : pts.reduce((a, b) => !a || b[0] > a[0] ? b : a, null);
      });
      const conDato = elegidas.filter(Boolean);
      if (!ok && conDato.length && !conDato.every((p) => p[2] === "vivo")) {
        const vieja = Math.min(...conDato.map((p) => p[0]));
        r.valoresTxt.append(svgEl("tspan", {class: "gu-cuando", "data-cuando": "", ...r.cuandoEn},
          (largo ? diaDeGrafico(vieja, off, p2) + " " : "") + horaDeGrafico(vieja, off, p2)), ...(r.unica ? ["  "] : []));
      } else if (ok && r.unica) r.valoresTxt.append(svgEl("tspan", {class: "gu-cuando", "data-hora-cursor": ""}, horaCursor), "  ");
      r.series.forEach((s, i) => {
        const p = elegidas[i];
        r.valoresTxt.append(svgEl("tspan", {"data-valor-serie": s.key, x: r.unica ? null : r.derecha(i), y: r.unica ? null : r.yValores}, p ? p[1].toFixed(VARS[r.variable].dec).replace(".", ",").replace(/^-/, "−") : "—"));
        const punto = r.puntos[i];
        if (ok && p) { punto.setAttribute("cx", x(p[0]).toFixed(1)); punto.setAttribute("cy", r.y(p[1]).toFixed(1)); punto.setAttribute("visibility", "visible"); }
        else punto.setAttribute("visibility", "hidden");
      });
      if (r.unica) r.valoresTxt.append(svgEl("tspan", {class: "gu-unidad"}, "\u00a0" + r.unidad));
      r.punta?.setAttribute("visibility", ok ? "hidden" : "visible");
    }
  };
  // Tocar o arrastrar sobre las franjas mueve el cursor; con el mouse alcanza con pasar por arriba. Los tramos y marcas de los
  // carriles se tocan aparte.
  let arrastrando = false;
  const epochDe = (ev) => {
    const r = svg.getBoundingClientRect();
    if (r.width <= 0) return null;
    const t = rango.from + ((ev.clientX - r.left) * W / r.width - ML) * (rango.to - rango.from) / pw;
    return Math.max(rango.from, Math.min(rango.to, Math.round(t)));
  };
  const mover = (ev) => { const t = epochDe(ev); if (t !== null && onCursor) onCursor(t); };
  svg.addEventListener("pointerdown", (ev) => {
    const enMarca = ev.target instanceof Element && ev.target.closest(".tramo, .marca");
    if (!enMarca) svg.dataset.puntero = "1";
    if (enMarca) return;
    arrastrando = true; try { svg.setPointerCapture(ev.pointerId); } catch { /* el puntero ya no existe */ }
    mover(ev);
  });
  svg.addEventListener("pointermove", (ev) => { if (arrastrando || ev.pointerType === "mouse") mover(ev); });
  svg.addEventListener("pointerleave", (ev) => { if (!arrastrando && ev.pointerType === "mouse" && onCursor) onCursor(null); });
  const soltarPuntero = () => {
    arrastrando = false;
    if (svg.dataset.puntero !== "1") return;
    delete svg.dataset.puntero;
    if (alSoltarPuntero) alSoltarPuntero();
  };
  for (const tipo of ["pointerup", "pointercancel", "lostpointercapture"]) svg.addEventListener(tipo, soltarPuntero);
  svg.addEventListener("keydown", (ev) => {
    if (ev.target !== svg) return;
    if (ev.key === "Escape" && onCursor) { ev.preventDefault(); onCursor(null); return; }
    if (ev.key !== "ArrowLeft" && ev.key !== "ArrowRight") return;
    ev.preventDefault();
    const cursorActual = leerCursor();
      const actual = Number.isFinite(cursorActual) ? cursorActual : rango.to;
    if (onCursor) onCursor(Math.max(rango.from, Math.min(rango.to, actual + (ev.key === "ArrowRight" ? bucket : -bucket))));
  });
  fijarCursor(cursor);
  return {svg, fijarCursor};
}
// Cada refresco rehace el SVG entero: el foco de teclado sobre un tramo o marca vuelve al elemento con la misma etiqueta e inicio.
// El tramo desconocido empieza en el inicio de la ventana, que se corre cada 60 s al volver a pedir la historia: su etiqueta basta.
const claveFoco = (el) => el && el.matches && el.matches(".tramo, .marca") ? [el.getAttribute("aria-label"), el.dataset.desconocido ? "" : el.dataset.desde, el.dataset.epoch].join("|") : null;
const restaurarFoco = (cont, clave) => { if (clave) [...cont.querySelectorAll(".tramo, .marca")].find((e) => claveFoco(e) === clave)?.focus({preventScroll: true}); };

function dibujarDeltaExactoGrafico({L, h, fmt, p2}, fijarCursorCompartido, delta, rango, cursorEpoch, nombreA, nombreB, unidad, off = 0, ancho = 440) {
  if (!delta.ok) return h("p", {class: "mute", "data-delta-unavailable": ""},
    L("No se puede calcular una diferencia: ", "A difference cannot be worked out: ") + delta.reason + ".");
  const pares = delta.pairs.filter((p) => Number.isInteger(p.epoch) && p.epoch >= rango.from &&
    p.epoch <= rango.to && Number.isFinite(p.delta));
  if (!pares.length) return h("p", {class: "mute", "data-delta-empty": ""},
    L("No hay momentos en que los dos puntos hayan medido a la vez dentro del intervalo.", "There is no moment when both points measured at the same time within the interval."));
  // Mismo criterio que los otros gráficos: el viewBox mide lo que el SVG en pantalla, así la letra no escala.
  const W = Math.max(280, Math.floor(ancho)), H = 200, ML = 48, MR = 12, MT = 12, MB = 38;
  const valores = pares.map((p) => p.delta), min = Math.min(...valores), max = Math.max(...valores);
  const margen = max === min ? Math.max(Math.abs(min) * 0.05, 1) : (max - min) * 0.08;
  const lo = min - margen, hi = max + margen;
  const x = (epoch) => ML + (W - ML - MR) * (epoch - rango.from) / Math.max(1, rango.to - rango.from);
  const y = (value) => MT + (H - MT - MB) * (1 - (value - lo) / (hi - lo));
  const svg = svgEl("svg", {width: W, height: H, viewBox: "0 0 " + W + " " + H, role: "group", fill: "currentColor",
    style: "display:block",
    "aria-label": L("Diferencia ", "Difference ") + nombreA + L(" menos ", " minus ") + nombreB + L(" en ", " in ") + unidad,
    "data-history-delta-chart": ""});
  const yTicks = marcasEje(lo, hi);
  for (const value of yTicks) svg.append(svgEl("line", {class: "delta-grid", x1: ML, x2: W - MR,
    y1: y(value).toFixed(1), y2: y(value).toFixed(1), stroke: "currentColor", "stroke-opacity": 0.2}),
    svgEl("text", {class: "delta-y-label eje-y", x: ML - 6, y: (y(value) + 4).toFixed(1),
      "text-anchor": "end"}, fmt(value, 2)));
  // El cero es la referencia: arriba A está por encima de B, abajo por debajo.
  if (lo < 0 && hi > 0) svg.append(svgEl("line", {class: "delta-cero", x1: ML, x2: W - MR, y1: y(0).toFixed(1),
    y2: y(0).toFixed(1), stroke: "currentColor", "stroke-opacity": 0.6, "stroke-width": 1.5}));
  svg.append(svgEl("line", {x1: ML, x2: W - MR, y1: H - MB, y2: H - MB, stroke: "currentColor"}),
    svgEl("line", {x1: ML, x2: ML, y1: MT, y2: H - MB, stroke: "currentColor"}),
    svgEl("text", {class: "titulo-eje", x: (ML + W - MR) / 2, y: H - 4, "text-anchor": "middle"}, L("Hora de la sala", "Room time")),
    svgEl("text", {class: "titulo-eje", x: 12, y: H / 2, transform: "rotate(-90 12 " + H / 2 + ")", "text-anchor": "middle"},
      L("Diferencia (", "Difference (") + unidad + ")"));
  const cursorX = x(cursorEpoch);
  const momento = (epoch) => momentoDeGrafico(epoch, off, p2);
  // Las mismas horas redondas que los otros gráficos; si el rango es tan corto que no entran dos, inicio, medio y fin.
  const horas = (rango.to - rango.from) / 3600;
  const redondas = marcasTiempo({...rango, hours: horas}, off).filter((t) => x(t) >= ML + 12 && x(t) <= W - MR - 12);
  const marcasX = redondas.length >= 2 ? redondas.map((t) => [t, "middle", horas > 24 ? diaDeGrafico(t, off, p2) : horaDeGrafico(t, off, p2)])
    : [[rango.from, "start"], [Math.floor((rango.from + rango.to) / 2), "middle"], [rango.to, "end"]].map(([t, anchor]) =>
      [t, anchor, horas > 24 || diaDeGrafico(t, off, p2) !== diaDeGrafico(rango.from, off, p2) ? momento(t) : horaDeGrafico(t, off, p2)]);
  for (const [epoch, anchor, texto] of marcasX)
    svg.append(svgEl("line", {class: "delta-x-tick", x1: x(epoch).toFixed(1), x2: x(epoch).toFixed(1),
      y1: H - MB, y2: H - MB + 4, stroke: "currentColor"}),
      svgEl("text", {class: "delta-x-label eje-x", x: x(epoch).toFixed(1), y: H - MB + 15, "text-anchor": anchor}, texto));
  if (Number.isFinite(cursorEpoch) && cursorEpoch >= rango.from && cursorEpoch <= rango.to)
    svg.append(svgEl("line", {class: "cursor-seleccion", x1: cursorX.toFixed(1), x2: cursorX.toFixed(1),
      y1: MT, y2: H - MB, stroke: "currentColor", "stroke-dasharray": "3 3",
      "data-cursor-from": rango.from, "data-cursor-to": rango.to, "data-cursor-width": W,
      "data-cursor-left": ML, "data-cursor-right": MR}));
  const grupos = [];
  for (const p of [...pares].sort((a,b) => a.epoch - b.epoch)) {
    const last = grupos[grupos.length - 1];
    if (last && p.epoch - last[last.length - 1].epoch <= rango.bucket_s) last.push(p);
    else grupos.push([p]);
  }
  for (const grupo of grupos) if (grupo.length > 1)
    svg.append(svgEl("path", {class: "delta-line", d: "M" + grupo.map((p) =>
      x(p.epoch).toFixed(1) + " " + y(p.delta).toFixed(1)).join(" L"), fill: "none",
      stroke: "currentColor", "stroke-width": 2}));
  let seleccionado = null;
  for (const p of pares) {
    const point = svgEl("circle", {class: "delta-point", cx: x(p.epoch).toFixed(1), cy: y(p.delta).toFixed(1),
      r: p.epoch === cursorEpoch ? 5 : 2, fill: "currentColor",
      stroke: p.epoch === cursorEpoch ? "var(--accent, #5b8)" : "none",
      "stroke-width": p.epoch === cursorEpoch ? 2 : 0,
      tabindex: 0, role: "button", "aria-pressed": String(p.epoch === cursorEpoch),
      "data-delta-epoch": p.epoch, "data-delta-value": p.delta,
      "aria-label": momento(p.epoch) + " · " + fmt(p.delta, 2) + "\u00a0" + unidad});
    const select = () => {
      fijarCursorCompartido(p.epoch);
      if (seleccionado) seleccionado.textContent = momento(p.epoch) + " · " +
        nombreA + " − " + nombreB + " = " + fmt(p.delta, 2) + "\u00a0" + unidad;
    };
    point.addEventListener("click", select);
    point.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") { event.preventDefault(); select(); }
    });
    svg.append(point);
  }
  const elegido = pares.find((p) => p.epoch === cursorEpoch);
  seleccionado = h("p", {class: "mute", role: "status", "data-delta-selected": ""},
    elegido ? momento(elegido.epoch) + " · " + nombreA + " − " + nombreB + " = " +
      fmt(elegido.delta, 2) + "\u00a0" + unidad : L("El momento elegido no tiene medición de los dos a la vez.", "The chosen moment has no reading from both at the same time."));
  return h("div", {class: "delta-historial"}, h("h3", {}, L("Diferencia entre los dos puntos", "Difference between the two points")),
    h("p", {class: "mute"}, nombreA + " − " + nombreB + " (" + unidad + L("): arriba de 0, ", "): above 0, ") + nombreA +
      L(" está más alto. Sólo donde midieron los dos a la vez; donde falta un dato la línea se corta.", " is higher. Only where both measured at the same time; where a reading is missing, the line breaks.")), svg, seleccionado);
}

function actualizarBadgeRangoGrafico(badgeRangoFijo, datos, fijo, L, p2) {
  const confirmado = !!(datos && fijo && Number.isInteger(fijo.from) && Number.isInteger(fijo.to) && fijo.to > fijo.from && datos.range_mode === "explicit-v1" &&
    Number.isInteger(datos.from) && Number.isInteger(datos.to) && datos.from === fijo.from && datos.to === fijo.to);
  badgeRangoFijo.hidden = !confirmado;
  if (confirmado) {
    badgeRangoFijo.dataset.from = String(datos.from); badgeRangoFijo.dataset.to = String(datos.to);
    badgeRangoFijo.textContent = L("Intervalo fijo · ", "Fixed interval · ") + momentoDeGrafico(datos.from, fijo.offset_s, p2) + L(" a ", " to ") + momentoDeGrafico(datos.to, fijo.offset_s, p2);
  } else { delete badgeRangoFijo.dataset.from; delete badgeRangoFijo.dataset.to; badgeRangoFijo.textContent = ""; }
}
