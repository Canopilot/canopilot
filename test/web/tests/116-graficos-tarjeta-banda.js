// Tabla Día/Noche: promedio y rango por franja, y el porcentaje en objetivo del controlador sobre la curva («En objetivo N % de día»).
const fases = [{name: "vege", day: {temp: 27, rh: 60, vpd: 1.2}, night: {temp: 21, rh: 65, vpd: 0.9}}];
// temp tiene controlador de banda 1 (±0,5): el porcentaje en objetivo sale sólo de un controlador habilitado.
const PATRON = {temp: [27.0, 26.5, 28.0, 30.0, 27.4, 25.0, 27.5, 26.8], rh: [60, 58, 66, 62, 56, 61]};
// Serie sólo de día: la luz prende al comienzo del rango (minuto UTC) y dura 12 h, así el test no depende de la
// hora en que corre. La noche no tiene puntos, así que no aparece su porcentaje en objetivo.
const luzDesde = (p) => { const d = p.to - p.hours * 3600; return d - (d % 60); };
const hhmm = (epoch) => { const m = Math.floor((epoch % 86400) / 60); return String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0"); };
const serieDia = (p, patron) => {
  const desde = p.to - p.hours * 3600, inicio = luzDesde(p), out = [];
  for (let i = 0, k = 0; i < 360; i++) {
    const e = desde + i * p.hours * 10;
    if ((e - inicio) % 86400 >= 43200) continue;
    const v = patron[k++ % patron.length];
    out.push([e, v, v - 0.2, v + 0.2, 1]);
  }
  return out;
};
const enBanda = (serie, objetivo, banda) => serie.filter(([, v]) => Math.abs(v - objetivo) <= banda / 2 + 1e-9).length;
const pct = (serie, objetivo, banda) => Math.round(100 * enBanda(serie, objetivo, banda) / serie.length);
const txt = (el) => (el?.textContent ?? "").replace(/\s+/g, " ").trim();

await test("gráficos día/noche: promedio y rango en la tabla, y el porcentaje en objetivo del controlador", async () => {
  const medidas = {};

  await conHistoria((p) => {
    const r = completa(p);
    medidas.temp = serieDia(p, PATRON.temp);
    medidas.rh = serieDia(p, PATRON.rh);
    r.body.series = {"clima/temp": medidas.temp, "clima/rh": medidas.rh};
    // El snapshot que rige lleva el controlador: la banda por tramo sale de ahí (graficos-calculo.mjs:74).
    r.body.contexts = [{at: p.from - 3600, utc_offset_s: 0, controllers: [CTRL("temp-1", "temp", {band: 1})],
      phase: {name: "vege", lights_on: hhmm(luzDesde(p)), light_minutes: 720, day: fases[0].day, night: fases[0].night}}];
    r.body.cycle_stats = {
      "clima/temp": {
        day: {avg: 27.9, min: 21.8, max: 30.1, n: 0, samples: 348, coverage_s: 3480},
        night: {avg: 21.4, min: 20.1, max: 22.3, n: 0, samples: 120, coverage_s: 1200}
      },
      "clima/rh": {day: {avg: 59.5, min: 52, max: 66, n: 0, samples: 60, coverage_s: 600}}
    };
    return r;
  }, async () => {
    await hastaGrafico(2);
    await until(() => $("tr[data-resumen-variable=temp]", $("[data-dia-noche]")), "la tabla de día y noche de temperatura");
    const tabla = $("[data-dia-noche]");
    const celda = (franja) => $(`tr[data-resumen-variable=temp] td[data-franja=${franja}]`, tabla);
    const dia = celda("day"), noche = celda("night");

    // Promedio grande y rango min. a máx. debajo; la tabla no muestra objetivo ni banda como texto aparte.
    assert(txt($("b", dia)) === "27,9", "promedio de día: " + txt($("b", dia)));
    assert(txt($("small", dia)) === "21,8 a 30,1", "rango de día: " + txt($("small", dia)));
    assert(txt($("b", noche)) === "21,4" && txt($("small", noche)) === "20,1 a 22,3", "noche: " + txt(noche));

    // Porcentaje en objetivo de día sobre la curva de temp (controlador de banda 1, no otra banda).
    const esperadoTemp = pct(medidas.temp, 27, 1);
    const enObjetivo = $("[data-en-objetivo=temp]");
    assert(txt(enObjetivo) === "En objetivo " + esperadoTemp + " % de día", "en objetivo de temp: " + txt(enObjetivo) + " (esperado " + esperadoTemp + " %)");
    assert(!/de noche/.test(txt(enObjetivo)), "sin puntos de noche no debe decir «de noche»: " + txt(enObjetivo));

    // A 390 px (el harness emula ese ancho) la tabla entra en la pantalla y no hay desborde horizontal.
    assert(window.innerWidth <= 420, "el harness corre a 390 px: " + window.innerWidth);
    assert(tabla.getBoundingClientRect().right <= window.innerWidth, "la tabla se sale de la pantalla: " + tabla.getBoundingClientRect().right);
    assert(document.documentElement.scrollWidth <= window.innerWidth, "sin desborde horizontal: " + document.documentElement.scrollWidth);
  }, "graficos", {
    phases: () => ({phases: fases, today: fases[0]}),
    controllers: () => ({controllers: [CTRL("temp-1", "temp", {band: 1})]}),
    state: (st) => ({...st, phase: "vege"})
  });
});

// Ambiente que promedia dos sensores: el porcentaje sale de la curva del punto calculado con los mismos (promedio-diseno), no de un sensor.
await test("gráficos día/noche: con dos sensores promediados, el porcentaje en objetivo sale del punto calculado", async () => {
  const medidas = {};
  const fuente = {op: "average", points: ["clima1", "clima2"]};
  // El punto calculado sólo entra en la vista si su clave está en el índice de datos; se abre su medición sola.
  const indice = await (await fetch("/cp/api/data")).json();

  await conHistoria((p) => {
    const r = completa(p);
    medidas.temp = serieDia(p, PATRON.temp);
    // El punto calculado con los mismos sensores lleva la curva; los dos sensores la muestran igual.
    r.body.series = {"promedio-diseno/temp": medidas.temp, "clima1/temp": medidas.temp, "clima2/temp": medidas.temp};
    r.body.contexts = [{at: p.from - 3600, utc_offset_s: 0, controllers: [CTRL("temp-diseno", "temp", {source: fuente, band: 1})],
      phase: {name: "vege", lights_on: hhmm(luzDesde(p)), light_minutes: 720, day: fases[0].day, night: fases[0].night}}];
    return r;
  }, async () => {
    await hastaGrafico(1);
    await until(() => $("[data-en-objetivo=temp]"), "el porcentaje en objetivo de temperatura con dos sensores");
    const esperado = pct(medidas.temp, 27, 1);
    const enObjetivo = $("[data-en-objetivo=temp]");
    assert(txt(enObjetivo) === "En objetivo " + esperado + " % de día", "con dos sensores, en objetivo de temp: " + txt(enObjetivo) + " (esperado " + esperado + " %)");
  }, "graficos?senal=promedio-diseno/temp", {
    data: () => ({...indice, keys: [...new Set([...(indice.keys || []), "promedio-diseno/temp"])]}),
    // El texto en objetivo busca el punto calculado en /virtuals: se declara acá para no depender de lo que tenga el master.
    virtuals: () => ({virtuals: [{id: "promedio-diseno", op: "average", points: ["clima1", "clima2"]}]}),
    phases: () => ({phases: fases, today: fases[0]}),
    controllers: () => ({controllers: [CTRL("temp-diseno", "temp", {source: fuente, band: 1})]}),
    state: (st) => ({...st, phase: "vege"})
  });
});
