// Tarjeta Día/Noche: promedio con objetivo, mín./máx., porcentaje en banda (controlador o de fábrica) y cobertura al pie.
await test("gráficos día/noche: promedio con objetivo, extremos, banda del controlador y cobertura", async () => {
  const fases = [{name: "vege", day: {temp: 27, rh: 60, vpd: 1.2}, night: {temp: 21, rh: 65, vpd: 0.9}}];
  // temp tiene controlador de banda 1 (±0,5); rh no tiene controlador, así que usa la banda de fábrica 10 (±5).
  const PATRON = {temp: [27.0, 26.5, 28.0, 30.0, 27.4, 25.0, 27.5, 26.8], rh: [60, 58, 66, 62, 56, 61]};
  const medidas = {};
  // Serie sólo de día: la luz prende al comienzo del rango (minuto UTC) y dura 12 h, así el test no depende de la
  // hora en que corre. La noche no tiene puntos, así que su tarjeta no tiene línea de banda.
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

  const bandaVisible = (row, porcentaje) => txt(row?.querySelector("span")) === "En banda" &&
    txt(row?.querySelector("b")) === porcentaje + " %";

  await conHistoria((p) => {
    const r = completa(p);
    medidas.temp = serieDia(p, PATRON.temp);
    medidas.rh = serieDia(p, PATRON.rh);
    r.body.series = {"clima/temp": medidas.temp, "clima/rh": medidas.rh};
    r.body.contexts = [{at: p.from - 3600, utc_offset_s: 0, controllers: [],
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
    const seccion = (v) => $(`[data-resumen-variable=${v}]`);
    seccion("temp").closest("details").open = true;
    const [dia, noche] = $$(".resumen-ciclo article", seccion("temp"));
    assert(dia?.className === "dia" && noche?.className === "noche", "temp: franjas " + [dia, noche].map((a) => a?.className).join(","));

    // Fila principal: promedio grande y objetivo al lado, más chico.
    const promedio = dia.querySelector(".resumen-promedio"), objetivo = dia.querySelector(".resumen-objetivo");
    assert(txt(promedio) === "Promedio 27,9 °C", "fila principal: promedio: " + txt(promedio));
    assert(txt(objetivo) === "Objetivo 27 °C" &&objetivo.parentElement === promedio.parentElement && promedio.parentElement.classList.contains("resumen-principal"),
      "fila principal: objetivo al lado del promedio: " + txt(objetivo));
    assert(parseFloat(getComputedStyle(objetivo).fontSize) < parseFloat(getComputedStyle(promedio).fontSize), "el objetivo va más chico que el promedio");

    // Extremos debajo de la fila principal.
    const extremos = dia.querySelector(".resumen-extremos");
    assert(txt(extremos) === "mín. 21,8 °C · máx. 30,1 °C", "extremos: " + txt(extremos));
    assert(promedio.parentElement.compareDocumentPosition(extremos) & Node.DOCUMENT_POSITION_FOLLOWING, "los extremos van después de la fila principal");

    // Banda: controlador de banda 1 (no la de fábrica 2), con la barra del mismo porcentaje.
    const esperadoTemp = pct(medidas.temp, 27, 1);
    const banda = dia.querySelector(".resumen-banda"), barra = banda?.querySelector("[role=progressbar]");
    assert(bandaVisible(banda, esperadoTemp), "banda de temp: " + txt(banda) + " (esperado " + esperadoTemp + " %)");
    assert(barra && barra.getAttribute("aria-valuenow") === String(esperadoTemp), "la barra expone el mismo porcentaje");
    const llenado = barra.querySelector("i").getBoundingClientRect().width / barra.getBoundingClientRect().width;
    assert(Math.abs(llenado - esperadoTemp / 100) < 0.02, "la barra llena " + esperadoTemp + " %: " + llenado.toFixed(3));
    assert(banda.compareDocumentPosition(dia.lastElementChild) & Node.DOCUMENT_POSITION_FOLLOWING, "la banda va antes de la cobertura");

    // El pie informa cobertura sin contar los promedios calculados.
    assert(dia.lastElementChild.classList.contains("cobertura-ciclo") && txt(dia.lastElementChild) === "con datos 58 min",
      "cobertura al pie: " + txt(dia.lastElementChild));

    // Noche sin puntos: promedio y objetivo sí, línea de banda no.
    assert(txt(noche.querySelector(".resumen-promedio")) === "Promedio 21,4 °C" && txt(noche.querySelector(".resumen-objetivo")) === "Objetivo 21 °C",
      "noche: promedio y objetivo: " + txt(noche));
    assert(!noche.querySelector(".resumen-banda"), "noche sin puntos: no debe mostrar línea de banda");

    // rh sin controlador: banda de fábrica (10), así que ±5 alrededor de 60.
    const rhDia = seccion("rh") && $$(".resumen-ciclo article", seccion("rh"))[0];
    assert(rhDia?.className === "dia", "rh: franja de día");
    const esperadoRh = pct(medidas.rh, 60, 10);
    assert(bandaVisible(rhDia.querySelector(".resumen-banda"), esperadoRh),
      "banda de rh con fábrica 10: " + txt(rhDia.querySelector(".resumen-banda")) + " (esperado " + esperadoRh + " %)");

    // A 390 px (el harness emula ese ancho) las dos franjas van apiladas y nada se sale de la pantalla.
    assert(window.innerWidth <= 420, "el harness corre a 390 px: " + window.innerWidth);
    const a = dia.getBoundingClientRect(), b = noche.getBoundingClientRect();
    assert(b.top >= a.bottom - 1 && Math.abs(a.left - b.left) < 1, "día y noche apiladas: día " + a.top + "-" + a.bottom + ", noche " + b.top);
    assert(a.right <= window.innerWidth && b.right <= window.innerWidth, "franjas dentro de la pantalla");
    assert(document.documentElement.scrollWidth <= window.innerWidth, "sin desborde horizontal: " + document.documentElement.scrollWidth);
  }, "graficos", {
    phases: () => ({phases: fases, today: fases[0]}),
    controllers: () => ({controllers: [CTRL("temp-1", "temp", {band: 1})]}),
    state: (st) => ({...st, phase: "vege"})
  });
});
