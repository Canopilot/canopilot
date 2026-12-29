/* global actualizarBadgeRangoGrafico, carrilesDeGrafico, cicloDeContextos, claveFoco, claveSenalGrafico, conMarcaRetiradaGrafico, contextoHistoricoEn, contextosHistoricos, crearExportacionCSV, deltaHistoryExactoGrafico, desfaseLocal, dibujarDeltaExactoGrafico, dibujarGraficoUnificado, duracionGrafico, enObjetivoFranja, epochInputMaster, equiposRotulos, etiquetaHusoGrafico, etiquetaOffsetGrafico, fechaInputMasterGrafico, fechaLocal, generation, horaDeGrafico, horaRangoGrafico, horasYMinutos, momentoDeGrafico, muestraEn, objetivosDeFranja, objetivosDeRango, offsetContextoEnGrafico, payloadHistoriaAgrupadoGrafico, puntoDeClaveGrafico, restaurarFoco, seleccionDeVistaGrafico, seleccionValidaGrafico, serieConLectura, svgEl, tablaDiaNocheGrafico, tarjetaResumenRangoGrafico, textoHisteresisGrafico, tramosHisteresis, trazosPuntosGrafico, variableDeClaveGrafico */
export function crearGraficos(servicios) {
  const {
    $, BANDA_DE_FABRICA, IDIOMA, L, T, VARS, api, causa, conUnidad, enlacesDeSalidas,
    escribirPreferencias, field, fmt, go, h, inicial, insigniaFranja, leerPreferencias, lugarDe, nombreClave,
    nombreFase, nombreMedicion, nombrePunto, nombreSalidaVisible, nombresSalidas, nombresSensores,
    location, objetivoDeFase, p2, prendidoApagado, renderApp, salidaDisponible, esSalidaDeIluminacion, segs, sumFlecha, text, toast,
    topeSenales, topeVistas, STATE_MS, variableDe, hashAncla, textoHistorial, puntosComparables, puntoGeneral, icono
  } = servicios;
  // Dependencias de formato capturadas una vez; el estado de sesión sigue en este cierre.
  const formatoGrafico = {BANDA_DE_FABRICA, IDIOMA, L, VARS, causa, conUnidad, enlacesDeSalidas, fmt, h, inicial,
    insigniaFranja, nombreClave, nombreFase, nombrePunto, nombreSalidaVisible, nombresSalidas, objetivoDeFase, p2,
    prendidoApagado, segs, variableDe, nombreMedicion, sumFlecha};
  const etiquetaHuso = (time) => etiquetaHusoGrafico(time, p2);
  const etiquetaOffset = (off) => etiquetaOffsetGrafico(off, p2);
  const fechaInputMaster = (epoch, off) => fechaInputMasterGrafico(epoch, off, p2);
  const horaDe = (t, off) => horaDeGrafico(t, off, p2);
  const horaRango = (t, off, d) => horaRangoGrafico(t, off, d, p2);
  const momentoDe = (t, off) => momentoDeGrafico(t, off, p2);
  const offsetContextoEn = (contexts, epoch, fallback) => offsetContextoEnGrafico(contexts, epoch, fallback, L);
  const conMarcaRetirada = (key, nombre) => conMarcaRetiradaGrafico(key, nombre, salidasRetiradas, L);
  const carrilesDe = (...args) => carrilesDeGrafico(formatoGrafico, salidasRetiradas, ...args);
  const duracion = (s) => duracionGrafico(s, fmt);
  const textoHisteresis = (z, variable) => textoHisteresisGrafico(formatoGrafico, z, variable);
  const deltaHistoryExacto = (...args) => deltaHistoryExactoGrafico(formatoGrafico, ...args);
  const dibujarDeltaExacto = (...args) => dibujarDeltaExactoGrafico(formatoGrafico, fijarCursorCompartido, ...args);
  const payloadHistoriaAgrupado = (...args) => payloadHistoriaAgrupadoGrafico(formatoGrafico, ...args);

  // ---- Gráficos: las señales elegidas de uno o más puntos, en franjas por variable, y debajo los eventos de salidas ----
  // SVG propio, sin librería. GET /history devuelve promedios por balde (vacíos omitidos) y eventos sin orden garantizado.
  const RANGOS = [[6, "6\u00a0h"], [24, "24\u00a0h"], [168, "7 d"]];
  const HORAS_INICIALES = 24;  // sin preferencia guardada, Gráficos abre en un día entero: el día y la noche
  const VARIABLES_INICIALES = ["temp", "rh", "vpd"];  // las del clima: las que se miran del punto elegido arriba
  const AMPLITUD_MINIMA = {temp: 2, rh: 10, vpd: 0.4, co2: 100, lux: 200};  // un rango más chico que esto exagera el ruido del sensor
  let timerGrafico = null;
  let graficoHoras = HORAS_INICIALES, redibujarGrafico = null, actualizarCursorGrafico = null, graficoIntervaloFijo = null, graficoCursorEpoch = null;
  const fijarCursorCompartido = (epoch) => {
    if (!Number.isFinite(epoch)) return;
    graficoCursorEpoch = epoch;
    if (actualizarCursorGrafico) actualizarCursorGrafico();
  };
  // Salidas retiradas («No la uso», o que ya no están en el equipo): Gráficos las marca «retirada». Lo llena graficos().
  let salidasRetiradas = new Set();
  let cicloPatternN = 0;
  function dibujarFondoCiclo(svg, ciclo, x, y, width, height) {
    const patternId = "ciclo-incierto-" + (++cicloPatternN);
    svg.append(svgEl("defs", {}, svgEl("pattern", {id: patternId, width: 9, height: 9, patternUnits: "userSpaceOnUse"},
      svgEl("rect", {width: 9, height: 9, fill: "var(--surface-soft)"}), svgEl("path", {class: "patron-ciclo", d: "M-2 2 L2 -2 M0 9 L9 0 M7 11 L11 7"}))));
    for (const s of ciclo.segmentos) {
      const estado = s.dia === null ? "incierto" : s.dia ? "dia" : "noche";
      // Unir bordes en la misma columna evita líneas entre snapshots del mismo fotoperíodo.
      const desde = Math.round(x(s.desde)), hasta = Math.round(x(s.hasta));
      if (hasta <= desde) continue;
      svg.append(svgEl("rect", {class: "fondo-ciclo-" + estado, style: estado === "incierto" ? "fill:url(#" + patternId + ")" : null,
        x: desde, y, width: hasta - desde, height},
        svgEl("title", {}, estado === "incierto" ? L("Sin contexto histórico de fase aplicable", "No applicable historical phase context") : L("Fotoperíodo de la fase guardada · ", "Photoperiod of the saved phase · ") + (s.dia ? L("día", "day") : L("noche", "night")))));
    }
    for (const c of ciclo.cambios) svg.append(svgEl("line", {class: "cambio-ciclo", x1: x(c.epoch).toFixed(1), x2: x(c.epoch).toFixed(1), y1: y, y2: y + height},
      svgEl("title", {}, L("Cambio del fotoperíodo histórico · ", "Historical photoperiod change · ") + (c.dia ? L("día", "day") : L("noche", "night")))));
  }
  const VARIABLES_UNIFICADO = ["temp", "rh", "vpd", "co2", "lux"];
  const MAX_PUNTOS_GRAFICO = 4, COLORES_EVENTO = 4;

  let graficoCatalogo = null;
  // Metadata del catálogo físico ({key, point, variable, label, unit}). Vacío si la respuesta no lo trae: ahí sigue valiendo el sufijo.
  let graficoCatalogoMeta = [];
  const puntoDeClave = (key) => puntoDeClaveGrafico(key, graficoCatalogoMeta, lugarDe);
  const variableGrafico = (key) => variableDeClaveGrafico(key, graficoCatalogoMeta, VARIABLES_UNIFICADO, variableDe);
  const claveSenal = (p, v, claves) => claveSenalGrafico(p, v, claves, graficoCatalogoMeta);
  function nombreChip(p, lugares) {
    if (servicios.nombresPuntosVisibles[p]) return nombrePunto(p, lugares);
    const meta = (Array.isArray(graficoCatalogoMeta) ? graficoCatalogoMeta : []).find((e) => e && e.point === p && typeof e.label === "string" && e.label.trim());
    const limpio = meta ? meta.label.trim() : "";
    const base = nombrePunto(p, lugares);
    if (!limpio) return base;
    const repetida = graficoCatalogoMeta.some((e) => e && e.point !== p && typeof e.label === "string" && e.label.trim() === limpio);
    return repetida ? limpio + " · " + base : limpio;
  }
  // Lo elegido en Gráficos: {puntos, keys, eventos, proyectada}. Dura mientras la app esté abierta y queda como la última de la sala
  // en este navegador, así Gráficos abre donde se dejó.
  let graficoSeleccion = null, graficoCuarto = null;
  const CLAVE_PLEGADAS = "cp.graficos.plegadas";
  const plegadas = () => { try { const v = JSON.parse(localStorage.getItem(CLAVE_PLEGADAS) || "[]"); return Array.isArray(v) ? v : []; } catch { return []; } };
  const guardarPlegadas = (id, plegada) => {
    try { localStorage.setItem(CLAVE_PLEGADAS, JSON.stringify([...plegadas().filter((x) => x !== id), ...(plegada ? [id] : [])])); } catch { /* sin almacenamiento: queda abierto */ }
  };
  // Con qué se compara un punto: los de clima entre sí, los de CO₂ entre sí, los de luz entre sí. El tope de sensores va por familia.
  const familiaPunto = (p, claves) => { const v = VARIABLES_UNIFICADO.find((x) => claveSenal(p, x, claves)); return VARIABLES_INICIALES.includes(v) ? "clima" : v; };
  const seleccionValida = (...args) => seleccionValidaGrafico(...args, {puntoDeClave, variableGrafico, topeSenales, familiaPunto}, MAX_PUNTOS_GRAFICO, VARIABLES_UNIFICADO);
  const seleccionDeVista = (v, eventosActuales) => seleccionDeVistaGrafico(v, eventosActuales, puntoDeClave);
  async function graficos(gen = generation) {
    const [catalogoEquipos, catalogoDatos, estado, vistasMaster, virtualesMaster, ctrlMaster] = await Promise.all([
      api("devices").catch(() => null), api("data").catch(() => null), api("state"),
      api("views").then((j) => Array.isArray(j.views) ? j.views : []).catch(() => null), api("virtuals").catch(() => null), api("controllers").catch(() => ({controllers: []}))]);
    if (gen !== generation) return;
    const equipos = catalogoEquipos?.devices || [], indiceDatos = catalogoDatos || {};
    const falloCatalogo = !catalogoEquipos || !catalogoDatos;
    let st = estado;
    salidasRetiradas = new Set(equipos.flatMap((d) => (d.links || []).filter((l) => !salidaDisponible(l, d)).map((l) => l.key)));
    const virtuales = Array.isArray(virtualesMaster?.virtuals) ? virtualesMaster.virtuals : [];
    const controladores = Array.isArray(ctrlMaster?.controllers) ? ctrlMaster.controllers : [];
    graficoCatalogoMeta = Array.isArray(indiceDatos.catalog) ? indiceDatos.catalog.filter((e) => e && typeof e.key === "string") : [];
    const salidas = st.outputs || [];
    const claves = [...new Set([...st.sensors.map((x) => x.key), ...(graficoCatalogo || [])])];
    const clavesGrafico = [...new Set([...claves, ...(indiceDatos.keys || []), ...graficoCatalogoMeta.map((e) => e.key)])].filter((k) => !k.endsWith("_duty")).sort();
    const lugares = [...new Set(clavesGrafico.filter((k) => VARIABLES_UNIFICADO.includes(variableGrafico(k))).map(puntoDeClave))].sort();
    const variablesDePunto = (p) => VARIABLES_UNIFICADO.filter((v) => claveSenal(p, v, clavesGrafico));
    const familiaDe = (p) => familiaPunto(p, clavesGrafico), esClima = (p) => familiaDe(p) === "clima";
    const conTempRh = lugares.filter((p) => ["temp", "rh"].every((v) => claveSenal(p, v, clavesGrafico)));
    const general = puntoGeneral(conTempRh.length ? conTempRh : lugares.filter(esClima), virtuales) || lugares[0];
    const variablesIniciales = (p) => { const v = variablesDePunto(p), base = v.filter((x) => VARIABLES_INICIALES.includes(x)); return base.length ? base : v; };
    const nombresGrafico = nombresSensores(clavesGrafico), prefRoom = st.room || "cuarto";
    // Las vistas viven en el master y se ven desde cualquier dispositivo. Las que este navegador guardaba antes se suben una vez.
    let vistas = vistasMaster || [], avisoVistas = "";
    const vistasLocales = leerPreferencias(prefRoom).vistas;
    if (vistasMaster && vistasLocales.length) {
      const ids = new Set(vistas.map((v) => v.id)), nombres = new Set(vistas.map((v) => String(v.nombre).toLocaleLowerCase()));
      const nuevas = vistasLocales.filter((v) => !ids.has(v.id) && !nombres.has(v.nombre.toLocaleLowerCase()));
      try {
        if (nuevas.length) vistas = (await api("views", {views: [...vistas, ...nuevas].slice(0, topeVistas())})).views;
        const pref = leerPreferencias(prefRoom); pref.vistas = []; escribirPreferencias(prefRoom, pref);
      } catch (e) { avisoVistas = L("No se pudieron pasar al master las vistas de este navegador: ", "This browser's views could not be passed to the master: ") + e.message; }
      if (gen !== generation) return;
    }
    if (!vistasMaster) avisoVistas = L("No se pudieron leer las vistas del master.", "The master's views could not be read.");
    const nombresEv = nombresSalidas(salidas);
    const powerKey = st.light?.power?.key;
    const enlaces = new Map(equipos.flatMap((d) => (d.links || []).map((l) => [l.key, {
      rol: l.role || "", equipo: d.name || d.id, luz: esSalidaDeIluminacion(l, d.driver, powerKey)
    }])));
    const esEventoDeLuz = (id) => enlaces.get(id)?.luz ?? esSalidaDeIluminacion({key: id}, null, powerKey);
    const salidasGraficables = salidas.filter((o) => !esEventoDeLuz(o.key));
    const valvulaDeCo2 = (id) => enlaces.get(id)?.rol === "co2_valvula" || salidas.some((o) => o.key === id && o.co2 === true)
      || ["co2", "co2_valvula"].includes(variableDe(id).toLowerCase());
    const nombreValvula = L("Válvula de CO₂", "CO₂ valve");
    const nombreSalidaHistorica = (id) => {
      const nombre = nombreSalidaVisible(id);
      if (!valvulaDeCo2(id) || nombre.endsWith(" · " + id)) return nombre;
      return (nombre.startsWith(nombreValvula) ? nombre : nombreValvula) + " · " + id;
    };
    const valvulasVivas = salidasGraficables.filter((o) => !salidasRetiradas.has(o.key) && valvulaDeCo2(o.key));
    let eventosDisponibles = salidasGraficables.map(({key}) => {
      let nombre = nombresEv.get(key) || nombreClave(variableDe(key));
      if (valvulaDeCo2(key) && !salidasRetiradas.has(key)) {
        nombre = valvulasVivas.length === 1 ? nombreValvula
          : nombre.startsWith(nombreValvula) && nombre !== nombreValvula ? nombre : nombreValvula + " · " + key;
      }
      return [key, conMarcaRetirada(key, nombre)];
    });
    let eventosIds = eventosDisponibles.map(([id]) => id);
    const nombreEvento = (id) => (eventosDisponibles.find(([x]) => x === id) || [id, nombreSalidaVisible(id)])[1];
    // Ocultar las luces no cambia el color de las demás salidas.
    const colorEventoIds = salidas.map((o) => o.key);
    const claseEvento = (id) => "e" + (Math.max(0, colorEventoIds.indexOf(id)) % COLORES_EVENTO);
    const GRUPOS_EVENTO = [["co2", L("Inyección de CO₂", "CO₂ injection"), (r) => r === "co2_valvula"],
      ["clima", L("Clima", "Climate"), (r) => ["deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador"].includes(r)],
      ["riego", L("Riego", "Irrigation"), (r) => r === "bomba" || r === "flujo" || /^zona\d$/.test(r)], ["otros", L("Otros", "Other"), () => true]];
    const grupoDe = (id) => valvulaDeCo2(id) ? "co2" : GRUPOS_EVENTO.find(([, , es]) => es(enlaces.get(id)?.rol || ""))[0];
    // Los carriles van en el orden de los chips: por grupo y, dentro del grupo, como vienen; lo retirado al final.
    const ordenCarril = (id) => salidasRetiradas.has(id) ? GRUPOS_EVENTO.length : GRUPOS_EVENTO.findIndex(([g]) => g === grupoDe(id));
    // «prendido» concordado con la franja: género por el rol (estado.js), plural si el nombre termina en s (Luces, Lámparas).
    const prendidoDeFranja = (id, nombre) => {
      const p = prendidoApagado(variableDe(id).toLowerCase(), true).toLowerCase();
      return " " + (/s$/i.test(nombre) ? p.replace(/o$/, "os").replace(/a$/, "as") : p);
    };
    if (graficoIntervaloFijo && graficoIntervaloFijo.room !== prefRoom) { graficoIntervaloFijo = null; graficoCursorEpoch = null; }
    if (graficoCuarto !== prefRoom) { graficoSeleccion = null; graficoCuarto = prefRoom; }  // otra sala abre en su última selección
    const porDefecto = () => {
      const keys = general ? variablesIniciales(general).map((v) => claveSenal(general, v, clavesGrafico)).filter(Boolean) : [];
      // Los equipos que explican esas curvas: el primero que mueve la humedad y la válvula de CO₂; si no hay, la primera salida.
      const libres = salidasGraficables.filter((o) => !o.climate && !salidasRetiradas.has(o.key));
      const deHumedad = libres.find((o) => ["deshumidificador", "humidificador"].includes(enlaces.get(o.key)?.rol)), deCo2 = libres.find((o) => valvulaDeCo2(o.key));
      const eventos = [deHumedad, deCo2].filter(Boolean);
      return {puntos: general ? [general] : [], keys, eventos: (eventos.length ? eventos : libres.slice(0, 1)).map((o) => o.key), proyectada: null};
    };
    const ultima = graficoSeleccion ? null : leerPreferencias(prefRoom).ultima;
    if (ultima && RANGOS.some(([x]) => x === ultima.hours)) graficoHoras = ultima.hours;
    graficoSeleccion = seleccionValida(graficoSeleccion || ultima || porDefecto(), lugares, clavesGrafico, eventosIds);
    // Los enlaces desde Estado pueden pedir una curva o proyectar una salida.
    const consulta = new URLSearchParams(location.hash.split("?")[1] || "");
    const salida = consulta.get("salida"), senal = consulta.get("senal");
    let temporal = clavesGrafico.includes(senal);
    let seleccion = temporal ? {...graficoSeleccion, puntos: [puntoDeClave(senal)], keys: [senal]} : graficoSeleccion;
    // Comparar pone juntos el punto general y los que promedia; sin punto general, cada equipo que mide temperatura y humedad.
    const promediados = (virtuales.find((v) => v.id === general && v.op === "average")?.points || []).filter((p) => conTempRh.includes(p));
    const paraComparar = promediados.length ? [general, ...promediados] : puntosComparables(clavesGrafico, equipos).filter((p) => conTempRh.includes(p));
    // El que representa a su familia va primero y sólido: el punto general en clima; en las otras, el calculado que junta varios.
    const generalDe = (f) => { const ps = lugares.filter((p) => familiaDe(p) === f); return f === "clima" ? general : virtuales.find((v) => ps.includes(v.id) && (v.points || []).length > 1)?.id || ps[0]; };
    // Primero el general, después los que junta y al final el resto.
    const sensoresDe = (f) => {
      const g = generalDe(f), primeros = [g, ...(virtuales.find((v) => v.id === g)?.points || [])], puesto = (p) => primeros.includes(p) ? primeros.indexOf(p) : primeros.length;
      return lugares.filter((p) => familiaDe(p) === f).sort((a, b) => puesto(a) - puesto(b));
    };
    // «#graficos?comparar» abre temperatura y humedad de cada uno, un trazo por fuente. Es una vista de paso: no pisa la selección guardada.
    // Pasa por seleccionValida como cualquier otra: con más fuentes que el tope quedan las primeras y se dice.
    const avisoComparar = h("p", {class: "mute", role: "status", "data-comparar-tope": "", hidden: true});
    const avisarTopeComparar = () => {
      avisoComparar.hidden = paraComparar.length <= MAX_PUNTOS_GRAFICO;
      avisoComparar.textContent = avisoComparar.hidden ? "" : L("Se comparan ", "Comparing ") + MAX_PUNTOS_GRAFICO + L(" de ", " of ") + paraComparar.length
        + L(" fuentes (hasta ", " sources (up to ") + MAX_PUNTOS_GRAFICO + L(" a la vez): elegir cuáles en «Elegir equipos y sensores».", " at a time): choose which in «Choose devices and sensors».");
    };
    if (consulta.has("comparar") && paraComparar.length >= 2) {
      temporal = true;
      seleccion = seleccionValida({puntos: paraComparar, keys: paraComparar.flatMap((p) => ["temp", "rh"].map((v) => claveSenal(p, v, clavesGrafico))), eventos: [], proyectada: null},
        lugares, clavesGrafico, eventosIds);
      avisarTopeComparar();
    }
    if (salida && eventosIds.includes(salida)) {
      seleccion = {...seleccion, eventos: [...new Set([...seleccion.eventos, salida])], proyectada: salida};
      if (!temporal) graficoSeleccion = seleccion;
    }
    let off = desfaseLocal(st.time);
    const cont = h("div", {class: "grafico"});
    const contSelector = h("div", {class: "selector-u"});
    const resumenSelector = h("span", {class: "mute", "data-selection-label": ""});
    const seleccionPlegada = h("details", {class: "grafico-selector", "data-history-selector": ""}, sumFlecha(h("b", {}, L("Elegir equipos y sensores", "Choose devices and sensors")), resumenSelector), contSelector);
    const estadoSelector = h("p", {class: "mute", role: "status", "data-selector-status": ""});
    const contExtra = h("div", {});
    const detalle = h("p", {id: "grafico-detalle", class: "mute", role: "status"});
    const offsetEntrada = st.time && st.time.valid ? desfaseLocal(st.time) : 0;
    const fijoActual = () => graficoIntervaloFijo && graficoIntervaloFijo.room === prefRoom ? graficoIntervaloFijo : null;
    const offsetCampos = fijoActual() ? fijoActual().offset_s : offsetEntrada;
    const rotuloHistoricos = graficoCatalogo === null ? L("Consultar sensores históricos", "Query historical sensors") : L("Actualizar sensores históricos", "Refresh historical sensors");
    const historicos = h("button", {type: "button", class: "ghost", onclick: async () => {
      historicos.disabled = true; historicos.textContent = L("Consultando…", "Querying…");
      try {
        const fijo = fijoActual() ? {...fijoActual()} : null;
        const catalogo = await api(fijo ? "data?from=" + fijo.from + "&to=" + fijo.to : "data?hours=168");
        if (gen !== generation) return;
        const actual = fijoActual();
        if (fijo ? !actual || actual.from !== fijo.from || actual.to !== fijo.to : actual !== null) return;
        if (fijo && (catalogo.range_mode !== "explicit-v1" || catalogo.from !== fijo.from || catalogo.to !== fijo.to)) throw Object.assign(new Error(L("El master no confirmó este intervalo para el catálogo histórico.", "The master did not confirm this interval for the historical catalog.")), {rangeMismatch: true});
        graficoCatalogo = catalogo.keys || [];
        if (Array.isArray(catalogo.catalog)) graficoCatalogoMeta = catalogo.catalog.filter((e) => e && typeof e.key === "string");
        go();  // invalida respuestas previas y conserva lo elegido y el rango al rehacer el selector
      } catch (e) {
        if (gen === generation) toast(e.rangeMismatch ? e.message : e.status === 409 ? L("El master todavía no tiene la hora para consultar sensores históricos.", "The master does not have the time yet to query historical sensors.") : L("No se pudo consultar la lista de sensores históricos: ", "The list of historical sensors could not be queried: ") + e.message);
      } finally { historicos.disabled = false; historicos.textContent = rotuloHistoricos; }
    }}, rotuloHistoricos);

    // ---- Rango: relativo (6 h, 24 h, 7 d) o un intervalo fijo confirmado por el master ----
    const desdeInput = text(""); desdeInput.type = "datetime-local"; desdeInput.step = "60"; desdeInput.dataset.historyFrom = "";
    const hastaInput = text(""); hastaInput.type = "datetime-local"; hastaInput.step = "60"; hastaInput.dataset.historyTo = "";
    const estadoExploracion = h("p", {class: "mute", role: "status", "data-range-status": ""});
    const aplicarIntervalo = () => {
      if (!st.time || !st.time.valid || !Number.isFinite(st.time.epoch)) { estadoExploracion.textContent = L("El master no tiene hora válida para fijar el intervalo.", "The master has no valid time to fix the interval."); return; }
      const from = epochInputMaster(desdeInput.value, offsetCampos), to = epochInputMaster(hastaInput.value, offsetCampos);
      if (!Number.isFinite(from) || !Number.isFinite(to)) { estadoExploracion.textContent = L("Completar desde y hasta con fecha y hora.", "Fill in From and To with date and time."); return; }
      if (to <= from) { estadoExploracion.textContent = L("El fin debe ser posterior al inicio.", "The end must be after the start."); return; }
      if (to > st.time.epoch) { estadoExploracion.textContent = L("Hasta no puede ser posterior a la hora actual de la sala.", "To cannot be later than the room's current time."); return; }
      if (to - from > 604800) { estadoExploracion.textContent = L("El intervalo no puede superar siete días.", "The interval cannot be longer than seven days."); return; }
      graficoIntervaloFijo = {room: prefRoom, from, to, offset_s: offsetCampos}; graficoCursorEpoch = null; marcarRango(); cargar(true);
    };
    const aplicarBoton = h("button", {type: "submit", "data-apply-history-range": ""}, L("Aplicar", "Apply"));
    const volverRelativo = h("button", {type: "button", class: "ghost", "data-live-history-range": "", onclick: () => {
      graficoIntervaloFijo = null; graficoCursorEpoch = null; marcarRango();
      if (st.time && st.time.valid) {
        desdeInput.value = fechaInputMaster(st.time.epoch - graficoHoras * 3600, offsetCampos);
        hastaInput.value = fechaInputMaster(st.time.epoch, offsetCampos);
      }
      cargar(true);
    }}, L("Volver a vivo", "Back to live"));
    const explorarForm = h("form", {class: "grid2", "data-fixed-range-form": ""}, field(L("Desde", "From"), desdeInput), field(L("Hasta", "To"), hastaInput), h("div", {class: "row"}, aplicarBoton, volverRelativo));
    explorarForm.addEventListener("submit", (e) => { e.preventDefault(); aplicarIntervalo(); });
    for (const input of [desdeInput, hastaInput]) input.addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); aplicarIntervalo(); } });
    // Lo abre el botón Fechas del rango: el título del plegable no se dibuja.
    const explorar = h("details", {class: "grafico-exploracion", "data-exploration": "", ontoggle: () => botonFechas.setAttribute("aria-expanded", String(explorar.open))}, h("summary", {hidden: true}, L("Fechas", "Dates")),
      h("p", {class: "mute"}, L("Fechas en hora de la sala (", "Dates in room time (") + etiquetaOffset(offsetCampos) + L("), hasta 7 días.", "), up to 7 days.")), explorarForm, estadoExploracion);
    if (st.time && st.time.valid) {
      const fijo = fijoActual();
      desdeInput.value = fechaInputMaster(fijo ? fijo.from : st.time.epoch - graficoHoras * 3600, offsetCampos);
      hastaInput.value = fechaInputMaster(fijo ? fijo.to : st.time.epoch, offsetCampos);
    }
    const botones = RANGOS.map(([horas, texto]) => h("button", {type: "button", onclick: () => { graficoIntervaloFijo = null; graficoCursorEpoch = null; graficoHoras = horas; marcarRango(); guardarUltima(); cargar(true); }}, texto));
    const botonFechas = h("button", {type: "button", "data-fechas": "", "aria-expanded": "false", onclick: () => { explorar.open = !explorar.open; }}, L("Fechas", "Dates"));
    const marcarRango = () => {
      RANGOS.forEach(([horas], i) => botones[i].setAttribute("aria-pressed", String(!fijoActual() && horas === graficoHoras)));
      botonFechas.setAttribute("aria-pressed", String(!!fijoActual()));
      if (fijoActual()) explorar.open = true;
    };

    // ---- Qué se ve: arriba, el punto, las mediciones y los equipos; en «Elegir equipos y sensores», cada señal por separado ----
    const guardarUltima = () => {
      if (temporal) return;
      graficoSeleccion = seleccion;
      const pref = leerPreferencias(prefRoom);
      pref.ultima = {...seleccion, hours: graficoHoras};
      escribirPreferencias(prefRoom, pref);
    };
    let datos = null, keysDatos = [], pedido = 0, polling = false, historialEn = 0, historialPendiente = false, render = null, firmaSvg = null, firmaAnalisis = null, analisisEl = null;
    const cambiar = (aviso = "") => {
      seleccion = seleccionValida(seleccion, lugares, clavesGrafico, eventosIds);
      estadoSelector.textContent = aviso;
      temporal = false;
      avisoComparar.hidden = true;  // la vista de paso se dejó: el tope de Comparar ya no aplica
      guardarUltima(); pintarSelector();
      // Sacar una señal o un evento sólo redibuja; una señal que no vino en la última respuesta se pide, sin borrar lo que ya se ve.
      if (!datos) { if (!historialPendiente) cargar(true); }
      else if (seleccion.keys.some((k) => !keysDatos.includes(k))) cargar(false);
      else dibujar();
    };
    const conTope = (keys) => keys.length > topeSenales()
      ? [keys.slice(0, topeSenales()), L("El master entrega hasta ", "The master returns up to ") + topeSenales() + L(" señales por consulta: quedaron las primeras.", " signals per query: the first ones were kept.")] : [keys, ""];
    const alternarCurva = (p, k) => {
      const s = seleccion;
      if (s.keys.includes(k)) {
        s.keys = s.keys.filter((x) => x !== k);
        if (!s.keys.some((x) => puntoDeClave(x) === p)) s.puntos = s.puntos.filter((x) => x !== p);
        cambiar(); return;
      }
      if (!s.puntos.includes(p) && s.puntos.filter((x) => familiaDe(x) === familiaDe(p)).length >= MAX_PUNTOS_GRAFICO) { avisarTopePuntos(); return; }
      const [keys, aviso] = conTope([...s.keys, k]);
      if (!s.puntos.includes(p)) s.puntos = [...s.puntos, p];
      s.keys = keys; cambiar(aviso);
    };
    const avisarTopePuntos = () => { estadoSelector.textContent = L("Hasta ", "Up to ") + MAX_PUNTOS_GRAFICO + L(" sensores a la vez: quitar uno para agregar otro.", " sensors at a time: remove one to add another."); };
    // Los sensores de una familia: las mismas mediciones que ya se ven, de ese punto o de varios. Las otras familias quedan como están.
    const conSensores = (s, nuevos, f) => {
      const puntos = [...new Set([...nuevos, ...s.puntos.filter((p) => familiaDe(p) !== f)])];
      const propias = f === "clima" ? VARIABLES_INICIALES : [f], vistas = propias.filter((v) => s.keys.some((k) => variableGrafico(k) === v));
      const deFamilia = nuevos.flatMap((p) => { const v = variablesDePunto(p).filter((x) => propias.includes(x)), ve = v.filter((x) => vistas.includes(x)); return (ve.length ? ve : v).map((x) => claveSenal(p, x, clavesGrafico)); });
      return {...s, puntos, keys: [...deFamilia, ...s.keys.filter((k) => puntos.includes(puntoDeClave(k)) && !propias.includes(variableGrafico(k)))]};
    };
    const elegirSensores = (nueva) => { const [keys, aviso] = conTope(nueva.keys); seleccion = {...nueva, keys}; cambiar(aviso); };
    const elegirPuntos = (nuevos, f = "clima") => elegirSensores(conSensores(seleccion, nuevos, f));
    // Una medición se prende en los puntos elegidos que la miden; si ninguno la mide, en el que mejor la da.
    const alternarMedida = (v) => {
      const s = seleccion, prendidas = s.keys.filter((k) => variableGrafico(k) === v);
      if (prendidas.length) {
        s.keys = s.keys.filter((k) => !prendidas.includes(k));
        s.puntos = s.puntos.filter((p) => s.keys.some((k) => puntoDeClave(k) === p));
        cambiar(); return;
      }
      const miden = lugares.filter((p) => variablesDePunto(p).includes(v)), elegidos = s.puntos.filter((p) => miden.includes(p));
      const mejor = miden.includes(general) ? general : miden.find((p) => virtuales.some((x) => x.id === p)) || miden[0];
      const [keys, aviso] = conTope([...s.keys, ...(elegidos.length ? elegidos : [mejor]).map((p) => claveSenal(p, v, clavesGrafico))]);
      if (!elegidos.length && !s.puntos.includes(mejor)) s.puntos = [...s.puntos, mejor];
      s.keys = keys; cambiar(aviso);
    };
    const alternarEvento = (id) => {
      const s = seleccion;
      s.eventos = s.eventos.includes(id) ? s.eventos.filter((x) => x !== id) : [...s.eventos, id];
      if (s.proyectada === id && !s.eventos.includes(id)) s.proyectada = null;
      cambiar();
    };
    const eventosVivos = () => eventosDisponibles.filter(([id]) => !salidasRetiradas.has(id) && salidas.some((o) => o.key === id));
    const elegirPunto = h("select", {class: "elige-punto", "aria-label": L("Sensor", "Sensor"), "data-punto-grafico": "", onchange: () => { if (lugares.includes(elegirPunto.value)) { comparando = false; elegirPuntos([elegirPunto.value]); } }});
    const chipsMedidas = h("div", {class: "medidas-u", role: "group", "aria-label": L("Mediciones", "Measurements")});
    const chipsEquipos = h("div", {class: "medidas-u equipos-u", role: "group", "aria-label": L("Equipos", "Devices")});
    // Comparar es una opción más, al final de las mediciones. Prendida, debajo van los sensores para sumar o sacar: los de cada
    // medición que se ve. Apagada, cada familia vuelve a su sensor general.
    let comparando = false;
    const elegidosDe = (f) => seleccion.puntos.filter((p) => familiaDe(p) === f);
    const comparables = () => ["clima", "co2", "lux"].filter((f) => elegidosDe(f).length && sensoresDe(f).length > 1);
    const enComparacion = () => comparando || comparables().some((f) => elegidosDe(f).length > 1);
    const chipsSensores = h("div", {class: "medidas-u sensores-u", role: "group", "aria-label": L("Sensores para comparar", "Sensors to compare"), "data-comparar-sensores": ""});
    const alternarComparar = () => {
      const prender = !enComparacion(), familias = comparables();
      comparando = prender;
      // Uno retirado que sólo tiene historial se puede sumar, pero no ocupa de entrada el lugar de uno que mide.
      const midiendo = new Set(st.sensors.map((x) => puntoDeClave(x.key)));
      const deEntrada = (f) => {
        const todos = f === "clima" && paraComparar.length > 1 ? paraComparar : sensoresDe(f), vivos = todos.filter((p) => midiendo.has(p));
        return (vivos.length > 1 ? vivos : todos).slice(0, MAX_PUNTOS_GRAFICO);
      };
      elegirSensores(familias.reduce((s, f) => conSensores(s, prender ? deEntrada(f) : [generalDe(f)], f), seleccion));
      if (prender && familias.includes("clima")) avisarTopeComparar();
    };
    const alternarSensor = (p) => {
      const f = familiaDe(p), actuales = elegidosDe(f);
      if (actuales.includes(p) && actuales.length === 1) { estadoSelector.textContent = L("Tiene que quedar al menos un sensor.", "At least one sensor has to stay."); return; }
      if (!actuales.includes(p) && actuales.length >= MAX_PUNTOS_GRAFICO) { avisarTopePuntos(); return; }
      comparando = true;
      elegirPuntos(sensoresDe(f).filter((x) => actuales.includes(x) !== (x === p)), f);
    };
    const pintarControles = () => {
      const s = seleccion, deClima = s.puntos.filter(esClima), opciones = sensoresDe("clima");
      const rotulo = deClima.length > 1 ? deClima.length + L(" sensores", " sensors") : deClima.length ? null : L("Elegir sensor", "Pick a sensor");
      elegirPunto.replaceChildren(...(rotulo ? [h("option", {value: ""}, rotulo)] : []), ...opciones.map((p) => h("option", {value: p}, nombreChip(p, lugares))));
      elegirPunto.value = rotulo ? "" : deClima[0];
      elegirPunto.hidden = opciones.length < 2;
      const chip = (attrs, nombre, on, accion) => h("button", {type: "button", class: "medida-u", "aria-pressed": String(on), ...attrs, onclick: accion}, h("i", {"aria-hidden": "true"}), nombre);
      const familias = comparables(), abierta = familias.length > 0 && enComparacion(), trazos = trazosDe(s.puntos);
      // Los chips se rehacen: la fila de sensores queda donde estaba y el foco vuelve al que se tocó.
      const corrida = chipsSensores.scrollLeft, marca = (el) => el && ["medida", "equipo", "sensor", "comparar"].filter((x) => x in el.dataset).map((x) => x + el.dataset[x]).join();
      const conFoco = document.activeElement?.closest(".medidas-u") ? marca(document.activeElement) : "";
      chipsMedidas.replaceChildren(...VARIABLES_UNIFICADO.filter((v) => lugares.some((p) => variablesDePunto(p).includes(v)))
        .map((v) => chip({"data-medida": v}, inicial(VARS[v].nombre), s.keys.some((k) => variableGrafico(k) === v), () => alternarMedida(v))),
      ...(familias.length ? [h("button", {type: "button", class: "comparar-u", "data-comparar": "", "aria-pressed": String(abierta), "aria-label": L("Comparar sensores", "Compare sensors"), onclick: alternarComparar},
        icono("comparar", "small"), L("Comparar", "Compare"))] : []));
      chipsSensores.hidden = !abierta;
      chipsSensores.replaceChildren(...(abierta ? familias.flatMap((f) => sensoresDe(f).map((p) => {
        const on = s.puntos.includes(p);
        return h("button", {type: "button", class: "medida-u", "aria-pressed": String(on), "data-sensor": p, onclick: () => alternarSensor(p)},
          h("i", {class: "muestra-u linea" + (on ? " s" + trazos.get(p) : " fuera"), "aria-hidden": "true"}), nombreChip(p, lugares));
      })) : []));
      chipsEquipos.replaceChildren(...eventosVivos().sort(([a], [b]) => ordenCarril(a) - ordenCarril(b)).map(([id, nombre]) => chip({"data-equipo": id}, nombre, s.eventos.includes(id), () => alternarEvento(id))));
      chipsSensores.scrollLeft = corrida;
      if (conFoco) [chipsMedidas, chipsSensores, chipsEquipos].flatMap((c) => [...c.children]).find((el) => marca(el) === conFoco)?.focus({preventScroll: true});
    };
    const pintarSelector = () => {
      const s = seleccion;
      pintarControles();
      resumenSelector.textContent = s.keys.length + (s.keys.length === 1 ? L(" señal", " signal") : L(" señales", " signals"))
        + " · " + (s.eventos.length ? s.eventos.length + (s.eventos.length === 1 ? L(" equipo", " device") : L(" equipos", " devices")) : L("sin equipos", "no devices"));
      const chip = (attrs, clase, nombre, on, accion) => h("button", {type: "button", class: "chip-u " + clase, "aria-pressed": String(on), ...attrs, onclick: accion}, h("i", {"aria-hidden": "true"}), nombre);
      const fila = (titulo, chips, attrs = {}) => h("div", {class: "fila-sel", ...attrs}, h("span", {class: "fila-sel-titulo"}, titulo), h("div", {class: "grilla-sel"}, chips));
      // Curvas y Eventos se pliegan cada uno; lo plegado se recuerda en este navegador.
      const seccion = (id, titulo, contador, cuerpo) => {
        const d = h("details", {class: "seccion-sel", "data-seccion": id},
          h("summary", {}, h("span", {class: "seccion-sel-titulo"}, titulo), h("small", {class: "mute"}, contador)), ...cuerpo);
        d.open = !plegadas().includes(id);  // como propiedad: h() toma todo atributo que empieza con "on" como evento
        d.addEventListener("toggle", () => guardarPlegadas(id, !d.open));
        return d;
      };
      const curvas = VARIABLES_UNIFICADO.map((v) => {
        const pts = lugares.filter((p) => variablesDePunto(p).includes(v));
        if (!pts.length) return null;
        return fila(inicial(VARS[v].nombre), pts.map((p) => {
          const k = claveSenal(p, v, clavesGrafico), on = s.keys.includes(k);
          return chip({"data-senal": k, "data-punto": p}, "s0", nombreChip(p, lugares), on, () => alternarCurva(p, k));
        }), {"data-variable": v});
      }).filter(Boolean);
      const repetidos = new Set(eventosDisponibles.map(([, n]) => n).filter((n, i, todos) => todos.indexOf(n) !== i));
      const chipEvento = ([id, nombre]) => chip({"data-evento": id}, claseEvento(id),
        repetidos.has(nombre) ? nombre + " · " + ((enlaces.get(id) || {}).equipo || id.split("/")[0]) : nombre, s.eventos.includes(id), () => alternarEvento(id));
      const vivos = eventosVivos(), idsVivos = vivos.map(([id]) => id);
      const pasados = eventosDisponibles.filter(([id]) => !idsVivos.includes(id));
      const grupos = GRUPOS_EVENTO.map(([g, titulo]) => {
        const del = vivos.filter(([id]) => grupoDe(id) === g);
        return del.length ? fila(titulo, del.map(chipEvento), {"data-grupo": g}) : null;
      }).filter(Boolean);
      const cuenta = (n, uno, varios) => n + " " + (n === 1 ? uno : varios);
      contSelector.replaceChildren(
        seccion("curvas", L("Mediciones", "Measurements"), cuenta(s.keys.length, L("elegida", "selected"), L("elegidas", "selected")),
          curvas.length || falloCatalogo ? curvas : [h("p", {class: "mute"}, L("Esta sala no publica señales de clima. Los sensores históricos se pueden consultar aquí abajo.", "This room publishes no climate signals. You can query the historical sensors below."))]),
        seccion("eventos", L("Equipos", "Devices"), cuenta(s.eventos.length, L("elegido", "selected"), L("elegidos", "selected")), [
          ...grupos,
          ...(pasados.length ? [h("details", {class: "historicas-sel"}, h("summary", {}, L("Históricas", "Past") + " (" + pasados.length + ")"), h("div", {class: "grilla-sel"}, pasados.map(chipEvento)))] : [])]),
        historicos);
    };

    // ---- Vistas guardadas: lo elegido con un nombre, y el rango (relativo, o el intervalo fijo confirmado) ----
    let guardarVistaAlConfirmar = false;
    const {guardarVista, estadoPreferencias, tarjetaVistas} = crearControlesVistas();

    // ---- Exportar ----
    const {actualizarExportacion, controlesExportacion} = crearControlesExportacion();
    const badgeRangoFijo = h("p", {class: "chip etiqueta", hidden: true, "data-fixed-range-badge": ""});
    const actualizarBadgeRangoFijo = () => actualizarBadgeRangoGrafico(badgeRangoFijo, datos, fijoActual(), L, p2);
    // un gráfico vacío dice por qué (data-history-empty): sin sensores, juntando muestras, rango vacío,
    // historial sin destino o error al leerlo.
    const avisoDatos = h("p", {class: "mute", role: "status", "data-history-empty": "", hidden: true});
    const pintarAvisoDatos = (causa, ...texto) => {
      avisoDatos.hidden = !causa;
      avisoDatos.dataset.historyEmpty = causa || "";
      avisoDatos.replaceChildren(...(causa ? texto : []));
    };
    const mensaje = (texto, esperando = false, causa = null, accion = null) => {
      render = null;
      pintarAvisoDatos(null);
      cont.replaceChildren(h("p", {class: "mute", ...(esperando ? {"data-history-pending": ""} : {}), ...(causa ? {"data-history-empty": causa} : {})}, texto, accion ? " " : null, accion));
    };

    // ---- Dibujo ----
    const rangoActual = () => {
      const fijo = fijoActual();
      return fijo ? {...datos, from: fijo.from, to: fijo.to, hours: (fijo.to - fijo.from) / 3600}
        : {...datos, to: st.time.valid && Number.isFinite(st.time.epoch) ? Math.max(datos.to, st.time.epoch) : datos.to};
    };
    // Un evento es un carril: lo que confirmó el equipo si lo hay; si no, lo que pidió el master (y lo dice). Las marcas (dim, IR) van igual.
    const carrilEvento = (id, rango) => {
      const ls = carrilesDe((datos.events || []).filter((e) => e[1] === id), salidas, [], rango, off, datos.contexts);
      const observado = ls.find(([n]) => n.endsWith(" (estado observado)")), orden = ls.find(([n]) => n.endsWith(" (orden enviada)"));
      const otro = ls.find(([n]) => !n.endsWith(" (estado observado)") && !n.endsWith(" (orden enviada)"));
      const elegido = observado && observado[1].tramos.length ? observado : orden || observado || otro;
      return {id, nombre: nombreEvento(id), clase: claseEvento(id), agruparPulsos: valvulaDeCo2(id), orden: !!elegido && elegido === orden, tramos: elegido ? elegido[1].tramos : [],
        marcas: ls.flatMap(([, c]) => c.marcas), sinCambios: !ls.some(([, c]) => c.tramos.length)};
    };
    // Cuánto estuvo en objetivo de día y de noche, sólo sobre la curva del punto que mira el ambiente: el mismo criterio que Estado.
    const textoEnObjetivo = (v, series, ciclo) => {
      // Con varios sensores, la curva es la del punto calculado que promedia los mismos.
      const fuente = controladores.find((c) => c && c.enabled === true && c.variable === v)?.source, fuentes = fuente?.points || [];
      const mira = fuentes.length === 1 ? fuentes[0] : virtuales.find((x) => x.op === fuente?.op && x.points?.length === fuentes.length && fuentes.every((p) => x.points.includes(p)))?.id;
      const serie = mira ? series.find((x) => puntoDeClave(x.key) === mira) : null;
      if (!serie) return "";
      const guardada = serie.samples.filter((p) => p[2] !== "vivo");
      const partes = [[true, L(" de día", " by day")], [false, L(" de noche", " by night")]].map(([dia, cuando]) => [enObjetivoFranja(guardada, ciclo, dia, v), cuando])
        .filter(([x]) => x !== null).map(([x, cuando]) => x + "\u00a0%" + cuando);
      return partes.length ? L("En objetivo ", "On target ") + partes.join(", ") : "";
    };
    const trazosDe = (puntos) => new Map([...new Set(puntos.map(familiaDe))].flatMap((f) => [...trazosPuntosGrafico(puntos.filter((p) => familiaDe(p) === f), lugares, generalDe(f))]));
    const actualizarCursorEnSitio = () => render?.fijarCursor(graficoCursorEpoch);
    actualizarCursorGrafico = actualizarCursorEnSitio;
    const tarjetaResumenRango = (fijo) => tarjetaResumenRangoGrafico(formatoGrafico, {variableGrafico, nombreChip, puntoDeClave}, datos, seleccion, lugares, equiposRotulos, fijo);
    const dibujar = () => {
      if (!datos) return;
      const foco = cont.contains(document.activeElement) ? claveFoco(document.activeElement) : null;
      const fijo = fijoActual(), s = seleccion;
      off = fijo ? offsetContextoEn(datos.contexts, fijo.from, fijo.offset_s).offset : desfaseLocal(st.time);
      const rango = rangoActual(), ciclo = cicloDeContextos(datos.contexts, rango);
      const W = Math.max(280, Math.floor(cont.clientWidth) || 340), trazos = trazosDe(s.puntos.filter((p) => s.keys.some((k) => puntoDeClave(k) === p)));
      const puntos = [...trazos.keys()], enCompania = puntos.filter((p) => puntos.some((x) => x !== p && familiaDe(x) === familiaDe(p)));
      const paneles = VARIABLES_UNIFICADO.map((v) => {
        const series = puntos.filter((p) => { const k = claveSenal(p, v, s.keys); return k && s.keys.includes(k); }).map((p) => {
          const key = claveSenal(p, v, s.keys), serie = (datos.series || {})[key] || [];
          const visible = fijo ? serie : serieConLectura(serie, st.sensors.find((x) => x.key === key), st.time);
          return {key, nombre: nombreChip(p, lugares), color: trazos.get(p), samples: visible.filter((q) => q[0] >= rango.from && q[0] <= rango.to)};
        });
        // La banda es del punto que mira el control: sobre la línea de otro punto diría que lo controla, y un promedio no es ningún punto.
        if (!series.length) return null;
        // En una semana los objetivos y las bandas de cada día y cada noche tapan la curva: van hasta dos días.
        const corto = rango.to - rango.from <= 172800;
        return {variable: v, series, zonas: (corto ? tramosHisteresis(v, ciclo) : []).filter((z) => z.fuente.length === 1 && series.some((x) => puntoDeClave(x.key) === z.fuente[0])),
          objetivos: corto ? objetivosDeRango(v, ciclo) : [], enObjetivo: textoEnObjetivo(v, series, ciclo)};
      }).filter(Boolean);
      const carriles = eventosIds.filter((id) => s.eventos.includes(id)).sort((a, b) => ordenCarril(a) - ordenCarril(b)).map((id) => carrilEvento(id, rango));
      const proyectada = s.eventos.includes(s.proyectada) ? s.proyectada : null;
      if (!paneles.length && !carriles.length) { firmaSvg = firmaAnalisis = null; !lugares.length && !eventosIds.length
        ? mensaje(L("Todavía no hay sensores ni salidas.", "There are no sensors or outputs yet."), false, "sin-sensores", h("a", {class: "btn ghost chico", href: "#dispositivos?alta=clima"}, L("Conectar un Clima", "Connect a Climate node")))
        : mensaje(L("Elegir al menos un sensor o un evento.", "Pick at least one sensor or one event.")); contExtra.replaceChildren(); analisisEl = null; return; }
      const enRango = (q) => q[0] >= rango.from && q[0] <= rango.to;
      const series = paneles.flatMap((p) => p.series), conHistorial = (x) => ((datos.series || {})[x.key] || []).some(enRango);
      const guardadas = series.some(conHistorial) || carriles.some((c) => c.tramos.length || c.marcas.length);
      // Las que ya leen pero todavía no tienen nada guardado en el rango: una fuente nueva junto a otras con historial también se dice.
      const juntando = fijo ? [] : series.filter((x) => x.samples.length && !conHistorial(x));
      const nombresJuntando = [...new Set(juntando.map((x) => x.nombre))].join(", ");
      // La cadencia de guardado la publica el master (sample_s); bucket_s es el balde de dibujo y no se presenta como tal.
      const cadencia = Number(datos.sample_s) > 0 ? L(" El historial guarda un promedio cada ", " The history saves an average every ") + Math.max(1, Math.round(Number(datos.sample_s) / 60)) + " min." : "";
      if (guardadas && juntando.length) pintarAvisoDatos("juntando", L("Juntando muestras de ", "Collecting samples from ") + nombresJuntando + L(": todavía no hay historial guardado en este rango.", ": no history saved in this range yet.") + cadencia);
      else if (guardadas) pintarAvisoDatos(null);
      // Sin destino no es una falla (textoHistorial): el gráfico corto sigue y vale lo de abajo.
      else if (["disk", "sd"].includes(st.storage?.kind) && st.storage.ok === false) pintarAvisoDatos("destino", textoHistorial(st.storage), " ", h("a", {class: "enlace", href: hashAncla("ajustes", "historial")}, L("Ver el historial", "See the history")));
      else if (juntando.length) pintarAvisoDatos("juntando", L("Juntando muestras: todavía no hay historial guardado en este rango.", "Collecting samples: no history saved in this range yet.") + cadencia);
      else pintarAvisoDatos("rango", fijo ? L("Sin datos del ", "No data from ") + momentoDe(fijo.from, fijo.offset_s) + L(" al ", " to ") + momentoDe(fijo.to, fijo.offset_s) + "."
        : L("Sin datos en este rango.", "No data in this range."));
      const svgActual = cont.querySelector("svg.grafico-u");
      if (svgActual?.dataset.puntero === "1") return;
      const firmaDibujo = JSON.stringify([W, s.puntos, s.keys, s.eventos, s.proyectada, rango.from, rango.to, !!fijo, paneles, carriles, ciclo.segmentos, ciclo.cambios]);
      const firmaLectura = JSON.stringify([s.puntos, s.keys, s.eventos, fijo ? [rango.from, rango.to] : graficoHoras, datos.from, datos.to, datos.cycle_stats, datos.selection_stats]);
      const redibujaSvg = firmaDibujo !== firmaSvg || !svgActual;
      const redibujaAnalisis = firmaLectura !== firmaAnalisis || !contExtra.querySelector("[data-history-analysis]");
      if (!redibujaSvg && !redibujaAnalisis) { actualizarCursorEnSitio(); return; }
      if (Number.isFinite(graficoCursorEpoch) && (graficoCursorEpoch < rango.from || graficoCursorEpoch > rango.to)) graficoCursorEpoch = null;
      if (redibujaSvg) {
        firmaSvg = firmaDibujo;
        render = dibujarGraficoUnificado(formatoGrafico, {paneles, carriles, rango, W, off, ciclo, cursor: graficoCursorEpoch, proyectada,
            AMPLITUD_MINIMA, dibujarFondoCiclo, leerCursor: () => graficoCursorEpoch, alSoltarPuntero: () => dibujar(),
          onCursor: (t) => { graficoCursorEpoch = t; actualizarCursorEnSitio(); },
          onTramo: (t, c) => {
            seleccion.proyectada = t || proyectada !== c.id ? c.id : null;
            if (t) { detalle.textContent = t.texto; if (!t.desconocido && Number.isFinite(t.desde)) graficoCursorEpoch = Math.max(rango.from, t.desde); }
            guardarUltima(); dibujar();
            cont.querySelector('.carril-u[data-evento="' + CSS.escape(c.id) + '"] .tramo[data-desde="' + (t && t.desde) + '"]')?.classList.add("elegida");
          }});
        const muestra = (clase, texto) => h("span", {}, h("i", {class: "muestra-u " + clase}), texto);
        const trazo = (clase) => h("i", {class: "muestra-u " + clase});
        const hayZonas = paneles.some((p) => p.zonas.length), // Un hueco de fase que no llega a verse no se explica en la leyenda.
          hayIncierto = ciclo.segmentos.some((x) => x.dia === null && x.hasta - x.desde > (rango.to - rango.from) / 100);
        const offsetNavegador = (segundos) => -new Date(segundos * 1000).getTimezoneOffset() * 60;
        let mismoHuso = offsetNavegador(rango.to) === off;
        for (let t = rango.from; mismoHuso && t < rango.to; t += 86400) mismoHuso = offsetNavegador(t) === off;
        cont.replaceChildren(
          render.svg, h("p", {class: "leyenda-u"},
          // Con varios sensores, primero quién es cada trazo: es lo que se busca al compararlos.
          ...enCompania.map((p) => h("span", {"data-trazo": p}, trazo("linea s" + trazos.get(p)), nombreChip(p, lugares))),
          ciclo.segmentos.some((x) => x.dia) ? muestra("dia", L("Luces prendidas", "Lights on")) : null,
          hayIncierto ? muestra("incierto", L("Sin fase registrada", "No recorded phase")) : null,
          paneles.some((p) => p.objetivos.length) ? muestra("objetivo", L("Objetivo", "Target")) : null,
          render.svg.querySelector(".gu-vaiven") ? muestra("vaiven", L("Mínimo y máximo", "Minimum and maximum")) : null,
          hayZonas ? muestra("banda", L("Banda del ambiente", "Climate band")) : null,
          proyectada && paneles.length ? h("span", {"data-event-projection-legend": proyectada},
            h("i", {class: "muestra-u evento " + claseEvento(proyectada)}), L("Franjas: ", "Bands: ") + nombreEvento(proyectada) + prendidoDeFranja(proyectada, nombreEvento(proyectada)) + (carriles.find((c) => c.id === proyectada)?.orden ? L(" (orden enviada)", " (command sent)") : "")) : null,
          mismoHuso ? null : h("span", {}, L("Horas: ", "Times: ") + (fijo ? etiquetaOffset(off) : etiquetaHuso(st.time)))));
        restaurarFoco(cont, foco);
      }
      if (redibujaAnalisis) {
        firmaAnalisis = firmaLectura;
        const claveDetalle = (d) => [...d.attributes].filter((a) => a.name.startsWith("data-")).map((a) => a.name + "=" + a.value).join();
        const abiertas = new Set([...(analisisEl?.querySelectorAll("details[open]") || [])].map(claveDetalle));
        const filas = paneles.flatMap((panel) => panel.series.map((x) => ({key: x.key, variable: panel.variable, nombre: panel.series.length > 1 ? x.nombre : ""})));
        const diaNoche = tablaDiaNocheGrafico(formatoGrafico, filas, datos.cycle_stats, (v, dia) => objetivosDeFranja(v, ciclo, dia));
        if (!analisisEl || !analisisEl.isConnected) {
          analisisEl = h("div", {class: "card", "data-history-analysis": ""});
          contExtra.replaceChildren(analisisEl);
        }
        analisisEl.replaceChildren(...(diaNoche ? [h("h2", {}, L("Día y noche", "Day and night")), diaNoche] : []), tarjetaResumenRango(fijo));
        for (const d of analisisEl.querySelectorAll("details")) if (abiertas.has(claveDetalle(d))) d.open = true;
      }
      actualizarCursorEnSitio();
    };
    const cargar = async (conAviso) => {
      const mio = ++pedido, fijo = fijoActual(), keys = [...seleccion.keys];
      historialEn = performance.now();
      historialPendiente = !!conAviso;
      actualizarExportacion();
      if (conAviso) {
        datos = null;
        actualizarBadgeRangoFijo();
        contExtra.replaceChildren();
        estadoExploracion.textContent = fijo ? L("Consultando el intervalo; todavía no hay confirmación del Master.", "Querying the interval; no confirmation from the Master yet.") : L("Consultando el historial; todavía no hay respuesta confirmada.", "Querying the history; no confirmed response yet.");
        mensaje(L("Cargando…", "Loading…"), true);
      }
      try {
        const ventana = fijo ? "&from=" + fijo.from + "&to=" + fijo.to : "&hours=" + graficoHoras;
        const nuevo = await api("history?keys=" + keys.map(encodeURIComponent).join(",") + ventana + "&observed=1&stats=1");
        if (gen !== generation || mio !== pedido) return;
        if (fijo && (!Number.isInteger(fijo.from) || !Number.isInteger(fijo.to) || fijo.to <= fijo.from || nuevo.range_mode !== "explicit-v1" ||
            !Number.isInteger(nuevo.from) || !Number.isInteger(nuevo.to) || nuevo.from !== fijo.from || nuevo.to !== fijo.to || !Number.isInteger(nuevo.bucket_s) || nuevo.bucket_s < 60))
          throw Object.assign(new Error(L("El master no confirmó el intervalo fijo; no se muestran datos de otra ventana.", "The master did not confirm the fixed interval; data from another window is not shown.")), {rangeMismatch: true});
        datos = nuevo; keysDatos = keys;
        historialPendiente = false;
        // Un aviso («sin-lectura:clima2/sht3x_44/rh», «discrepan:…») no es una salida: su tipo va antes de la primera «/».
        const historicas = [...new Set((nuevo.events || []).map((e) => e[1]).filter((id) =>
          typeof id === "string" && id.includes("/") && !/^[^/]*:/.test(id) && !eventosIds.includes(id) && !esEventoDeLuz(id)))].sort();
        if (historicas.length) {
          colorEventoIds.push(...historicas);
          eventosDisponibles = [...eventosDisponibles, ...historicas.map((id) => [id, conMarcaRetirada(id, nombreSalidaHistorica(id))])];
          eventosIds = eventosDisponibles.map(([id]) => id);
          pintarSelector();
        }
        actualizarBadgeRangoFijo();
        estadoExploracion.textContent = fijo ? L("Mostrando del ", "Showing from ") + momentoDe(fijo.from, fijo.offset_s) + L(" al ", " to ") + momentoDe(fijo.to, fijo.offset_s) + "." : "";
        dibujar();
        actualizarExportacion();
        if (guardarVistaAlConfirmar) guardarVista.click();
      } catch (e) {
        if (gen !== generation || mio !== pedido) return;
        historialPendiente = false;
        if (!conAviso && datos) {
          actualizarExportacion();
          estadoSelector.textContent = L("Falló la actualización; se conserva la última respuesta aceptada. ", "Update failed; the last accepted response is kept. ") + (e.status === 409 ? L("El master todavía no tiene hora válida.", "The master does not have a valid time yet.") : e.message);
          return;
        }
        datos = null;
        actualizarBadgeRangoFijo(); actualizarExportacion();
        if (fijo) marcarRango();
        const causaFalla = e.rangeMismatch ? e.message : e.status === 409
          ? (fijo ? L("El master todavía no tiene la hora. Volver a probar en unos minutos.", "The master does not have the time yet. Try again in a while.") : L("El master todavía no tiene la hora, y sin hora no puede armar el historial. Volver a probar en unos minutos.", "The master does not have the time yet, and without the time it cannot build the history. Try again in a while."))
          : L("No se pudo leer el historial: ", "The history could not be read: ") + e.message;
        const msg = fijo ? L("Intervalo sin respuesta confirmada; se conservaron los límites. Aplicar para reintentar o volver al rango relativo. ", "Interval without a confirmed response; the limits were kept. Apply to retry or go back to the relative range. ") + causaFalla : causaFalla;
        estadoExploracion.textContent = msg;
        if (guardarVistaAlConfirmar) { guardarVistaAlConfirmar = false; estadoPreferencias.textContent = L("No se guardó la vista porque el historial no recibió una respuesta aceptada.", "The view was not saved because the history did not receive an accepted response."); }
        contExtra.replaceChildren();
        mensaje(msg, false, "error");
      }
    };
    montarGrafico();
    if (st.time.valid) await cargar(true);
    else mensaje(L("El master todavía no tiene la hora, y sin hora no puede armar el historial. Volver a probar en unos minutos.", "The master does not have the time yet, and without the time it cannot build the history. Try again in a while."));
    if (gen !== generation) return;
    timerGrafico = servicios.timer = setInterval(refrescarEstadoGrafico, STATE_MS);

    function crearControlesVistas() {
      let vistaId = "";
      const nombreVista = text(""); nombreVista.placeholder = L("Nombre de la vista", "View name"); nombreVista.maxLength = 40;
      const vistasSelect = h("select", {"aria-label": L("Vistas guardadas", "Saved views")});
      const estadoPreferencias = h("p", {class: "mute", role: "status", "data-view-status": ""},
        avisoVistas || L("Las vistas se guardan en el master y se ven desde cualquier dispositivo.", "Views are saved in the master and can be seen from any device."));
      // Guardar y quitar parten de la lista fresca del master: otro dispositivo pudo cambiarla mientras tanto.
      const cambiarVistas = async (cambio) => {
        const actuales = (await api("views")).views || [], nuevas = cambio(actuales);
        if (nuevas) vistas = (await api("views", {views: nuevas})).views;
        return nuevas;
      };
      const refrescarVistas = () => {
        vistasSelect.replaceChildren(h("option", {value: ""}, vistas.length ? L("Elegir vista guardada", "Pick a saved view") : L("No hay vistas guardadas", "No saved views")), ...vistas.map((v) => h("option", {value: v.id}, v.nombre)));
        if (vistaId && vistas.some((v) => v.id === vistaId)) vistasSelect.value = vistaId; else { vistaId = ""; vistasSelect.value = ""; }
        for (const el of [filaVistas, borrarVista]) el.hidden = !vistas.length;
      };
      const guardarVista = h("button", {type: "button", onclick: async () => {
        if (historialPendiente || !datos) { guardarVistaAlConfirmar = true; estadoPreferencias.textContent = L("Esperando la respuesta aceptada antes de guardar la vista.", "Waiting for the accepted response before saving the view."); return; }
        guardarVistaAlConfirmar = false;
        const nombre = nombreVista.value.trim(), s = seleccion;
        if (!nombre || (!s.keys.length && !s.eventos.length)) { estadoPreferencias.textContent = L("Ingresar un nombre y elegir al menos una señal o un evento para guardar la vista.", "Enter a name and pick at least one signal or event to save the view."); return; }
        const fijo = fijoActual();
        const vista = {id: Date.now().toString(36) + Math.random().toString(36).slice(2, 7),
          nombre, puntos: [...s.puntos], keys: [...s.keys], eventos: [...s.eventos], proyectada: s.proyectada, hours: graficoHoras,
          ...(fijo && Number.isInteger(fijo.from) && Number.isInteger(fijo.to) && fijo.to > fijo.from && datos.range_mode === "explicit-v1" &&
            datos.from === fijo.from && datos.to === fijo.to ? {range: {mode: "fixed", from: fijo.from, to: fijo.to}} : {})};
        let llena = false, reemplazada = false;
        try {
          await cambiarVistas((actuales) => {
            const i = actuales.findIndex((v) => String(v.nombre).toLocaleLowerCase() === nombre.toLocaleLowerCase());
            if (i < 0 && actuales.length >= 10) { llena = true; return null; }
            if (i >= 0) { vista.id = actuales[i].id; reemplazada = true; }  // mismo nombre: se reemplaza
            return i < 0 ? [...actuales, vista] : actuales.map((v, j) => j === i ? vista : v);
          });
        } catch (e) { estadoPreferencias.textContent = L("No se pudo guardar la vista en el master: ", "The view could not be saved in the master: ") + e.message; return; }
        if (llena) { estadoPreferencias.textContent = L("Hay diez vistas guardadas. Quitar una antes de agregar otra.", "There are ten saved views. Remove one before adding another."); return; }
        vistaId = vista.id; refrescarVistas(); estadoPreferencias.textContent = (reemplazada ? L("Vista «", "View «") + nombre + L("» reemplazada", "» replaced") : L("Vista guardada", "View saved")) + L(" en el master: se ve desde cualquier dispositivo.", " in the master: it can be seen from any device.");
      }}, L("Guardar vista", "Save view"));
      const cargarVista = h("button", {type: "button", class: "ghost", onclick: () => {
        const vista = vistas.find((v) => v.id === vistasSelect.value);
        if (!vista) { estadoPreferencias.textContent = L("Elegir una vista guardada.", "Pick a saved view."); return; }
        const rangoFijo = vista.range && vista.range.mode === "fixed";
        if (rangoFijo && (!Number.isInteger(vista.range.from) || !Number.isInteger(vista.range.to) || vista.range.to <= vista.range.from)) {
          estadoPreferencias.textContent = L("Esa vista guardada tiene fechas inválidas; no se cargó.", "That saved view has invalid dates; it was not loaded."); return;
        }
        vistaId = vista.id;
        graficoHoras = RANGOS.some(([x]) => x === vista.hours) ? vista.hours : HORAS_INICIALES;
        graficoIntervaloFijo = rangoFijo ? {room: prefRoom, from: vista.range.from, to: vista.range.to, offset_s: offsetCampos} : null;
        graficoCursorEpoch = null;
        if (rangoFijo) { desdeInput.value = fechaInputMaster(vista.range.from, offsetCampos); hastaInput.value = fechaInputMaster(vista.range.to, offsetCampos); }
        else if (st.time && st.time.valid) { desdeInput.value = fechaInputMaster(st.time.epoch - graficoHoras * 3600, offsetCampos); hastaInput.value = fechaInputMaster(st.time.epoch, offsetCampos); }
        const pedidaVista = seleccionDeVista(vista, seleccion.eventos), guardadas = [...new Set(pedidaVista.keys.filter((k) => typeof k === "string"))];
        seleccion = seleccionValida(pedidaVista, lugares, clavesGrafico, eventosIds);
        const descartadas = guardadas.length - seleccion.keys.length;
        temporal = false;
        marcarRango(); guardarUltima(); pintarSelector(); cargar(true);
        estadoPreferencias.textContent = descartadas > 0 ? L("Vista cargada; ", "View loaded; ") + descartadas + L(" señal(es) guardada(s) ya no se publican en esta sala.", " saved signal(s) are no longer published in this room.") : L("Vista cargada.", "View loaded.");
      }}, L("Cargar vista", "Load view"));
      const borrarVista = h("button", {type: "button", class: "danger", onclick: async () => {
        const id = vistasSelect.value;
        if (!id) { estadoPreferencias.textContent = L("Elegir una vista guardada para quitarla.", "Pick a saved view to remove it."); return; }
        try { await cambiarVistas((actuales) => actuales.filter((v) => v.id !== id)); }
        catch (e) { estadoPreferencias.textContent = L("No se pudo quitar la vista del master: ", "The view could not be removed from the master: ") + e.message; return; }
        vistaId = ""; refrescarVistas(); estadoPreferencias.textContent = L("Vista quitada del master.", "View removed from the master.");
      }}, L("Quitar vista", "Remove view"));
      const filaVistas = h("div", {class: "row grafico-vistas"}, field(L("Vistas guardadas", "Saved views"), vistasSelect), cargarVista);
      refrescarVistas();
      const tarjetaVistas = h("details", {class: "accion-plegada", "data-vistas": ""}, h("summary", {}, icono("guardar"), L("Vistas", "Views")),
        filaVistas, field(L("Nombre de vista", "View name"), nombreVista), h("div", {class: "row"}, guardarVista, borrarVista), estadoPreferencias);
      return {guardarVista, estadoPreferencias, tarjetaVistas};
    }

    function crearControlesExportacion() {
      const estadoExportacion = h("p", {class: "mute", role: "status", "data-history-export-status": ""}, L("Esperando una respuesta de historial confirmada.", "Waiting for a confirmed history response."));
      const exportarBtn = h("button", {type: "button", "data-history-export": "", disabled: true}, L("Descargar JSON del rango", "Download JSON of the range"));
      const exportacionLista = () => {
        const fijo = fijoActual();
        return !historialPendiente && !!datos && Number.isInteger(datos.from) && Number.isInteger(datos.to) && Number.isInteger(datos.bucket_s) && datos.to > datos.from &&
          (!fijo || (Number.isInteger(fijo.from) && Number.isInteger(fijo.to) && fijo.to > fijo.from && datos.range_mode === "explicit-v1" && datos.from === fijo.from && datos.to === fijo.to));
      };
      const actualizarExportacion = () => {
        exportarBtn.disabled = !exportacionLista();
        exportarBtn.dataset.historyExportReady = String(!exportarBtn.disabled);
        estadoExportacion.textContent = exportarBtn.disabled ? L("Esperando los datos del intervalo para poder descargarlos.", "Waiting for the interval data to be able to download it.") : L("Descarga lo que muestra el gráfico (sin la lectura en vivo).", "Downloads what the chart shows (without the live reading).");
      };
      exportarBtn.addEventListener("click", () => {
        if (!exportacionLista()) return;
        const fijo = fijoActual(), from = fijo ? fijo.from : datos.from, to = fijo ? fijo.to : datos.to;
        const payload = payloadHistoriaAgrupado(datos, {mode: fijo ? "fixed" : "relative", from, to}, prefRoom, nombresGrafico);
        if (!payload) { estadoExportacion.textContent = L("Estos datos no se pueden descargar.", "This data cannot be downloaded."); return; }
        const blob = new Blob([JSON.stringify(payload, null, 2)], {type: "application/json"});
        const url = URL.createObjectURL(blob), link = h("a", {href: url, download: "canopilot-historial-" + from + "-" + to + ".json"});
        link.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
        estadoExportacion.textContent = L("Historial descargado.", "History downloaded.");
      });
      const formCSV = crearExportacionCSV({L, h, field, T, toast});
      const controlesExportacion = h("details", {class: "accion-plegada", "data-history-export-card": ""}, h("summary", {}, icono("bajar"), L("Exportar", "Export")),
        h("section", {}, h("h3", {}, L("CSV del día", "CSV of the day")),
          formCSV),
        h("section", {}, h("h3", {}, L("JSON del rango", "JSON of the range")), exportarBtn, estadoExportacion));
      return {actualizarExportacion, controlesExportacion};
    }

    function montarGrafico() {
      marcarRango(); pintarSelector();
      redibujarGrafico = dibujar;
      renderApp(gen, h("div", {class: "pantalla-graficos"},
        h("div", {class: "grafico-controles", "data-graph-controls": ""}, elegirPunto,
          h("div", {class: "rangos pestanas-vista", role: "group", "aria-label": L("Rango", "Range")}, botones, botonFechas), chipsMedidas, chipsSensores, chipsEquipos),
        h("div", {class: "grafico-cuerpo"}, h("div", {id: "grafico-card", class: "card grafico-card"},
          falloCatalogo ? h("div", {class: "notice warning", "data-error-catalogo-grafico": ""},
            h("span", {role: "status"}, L("No se pudo cargar el catálogo de Gráficos.", "Could not load the Charts catalog.")),
            h("button", {type: "button", class: "ghost", onclick: () => go()}, L("Reintentar", "Retry"))) : null,
          explorar, badgeRangoFijo, avisoComparar, avisoDatos, estadoSelector, cont, detalle, seleccionPlegada),
        contExtra, h("div", {class: "grafico-acciones"}, tarjetaVistas, controlesExportacion))));
    }

    async function refrescarEstadoGrafico() {
      if (polling || gen !== generation) return;
      polling = true;
      try {
        const vivo = await api("state").catch(() => null);
        if (gen !== generation) return;
        if (vivo) {
          const room = vivo.room || "cuarto";
          // «cuarto» es sólo la clave de una sala sin nombre: el título muestra el nombre, como Estado.
          if (room !== prefRoom) { $("#titulo").textContent = vivo.room; go(); return; }  // rehace sensores, selector y preferencias con la sala vigente
          st = vivo;
        }
        // El intervalo fijo congela el payload: no refresca historial ni mezcla estado/series vivos.
        if (fijoActual()) dibujar();
        else if (historialEn === 0 ? st.time.valid : performance.now() - historialEn >= 60000) await cargar(false); else dibujar();
      } finally { polling = false; }
    }
  }

  const salir = () => {
    if (timerGrafico !== null) clearInterval(timerGrafico);
    if (servicios.timer === timerGrafico) servicios.timer = null;
    timerGrafico = null;
    redibujarGrafico = null; actualizarCursorGrafico = null;
  };
  // Acceso para los tests (test/web): el estado de sesión por nombre, sin volver a globales los nombres locales.
  const sesion = {
    get horas() { return graficoHoras; }, set horas(v) { graficoHoras = v; },
    get seleccion() { return graficoSeleccion; }, set seleccion(v) { graficoSeleccion = v; },
    get catalogo() { return graficoCatalogo; }, set catalogo(v) { graficoCatalogo = v; },
    get meta() { return graficoCatalogoMeta; }, set meta(v) { graficoCatalogoMeta = v; },
    get cuarto() { return graficoCuarto; }, set cuarto(v) { graficoCuarto = v; },
    get intervalo() { return graficoIntervaloFijo; }, set intervalo(v) { graficoIntervaloFijo = v; },
    get cursor() { return graficoCursorEpoch; }, set cursor(v) { graficoCursorEpoch = v; },
  };
  const utilidades = {
    carrilesDe, tramosHisteresis, textoHisteresis, deltaHistoryExacto, dibujarDeltaExacto, payloadHistoriaAgrupado,
    dibujarFondoCiclo, cicloDeContextos, contextoHistoricoEn, contextosHistoricos, RANGOS, serieConLectura, horaDe,
    desfaseLocal, horaRango, momentoDe, fechaLocal, duracion, horasYMinutos, muestraEn, nombreChip,
    HORAS_INICIALES, AMPLITUD_MINIMA, VARIABLES_INICIALES,
  };
  return {pintar: graficos, redibujar: () => { if (redibujarGrafico) redibujarGrafico(); }, salir, VARIABLES_UNIFICADO, sesion, utilidades};
}
