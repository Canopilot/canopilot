// Día y noche: una tabla con una fila por medición (columnas Día y Noche), sólo franjas con datos, la nota de los ratos sin fase y ninguna columna para la franja sin fase.
await test("gráficos día/noche: franjas sólo con datos, nota de sin fase y tabla por medición", async () => {
  const vacia = {n: 0, samples: 0, coverage_s: 0};
  // La luz prende al comienzo del rango y dura 12 h: el día y la noche caen dentro del rango sin depender de la hora en que corre.
  const inicioLuz = (p) => { const d = p.to - p.hours * 3600; return d - (d % 60); };
  const horaLuz = (epoch) => { const m = Math.floor((epoch % 86400) / 60); return String(Math.floor(m / 60)).padStart(2, "0") + ":" + String(m % 60).padStart(2, "0"); };
  const fases = [{name: "vege", day: {temp: 24, rh: 60, vpd: 1.2}, night: {temp: 20, rh: 65, vpd: 0.9}}];
  const hoy = {name: "vege", day: {temp: 25, rh: 60, vpd: 1.2}, night: {temp: 20, rh: 65, vpd: 0.9}};
  await conHistoria((p) => {
    const r = completa(p);
    r.body.cycle_stats = {
      "clima/temp": {
        day: {avg: 25, min: 23, max: 27, n: 8, samples: 8, coverage_s: 480},
        night: {avg: 20, min: 19, max: 21, n: 2, samples: 2, coverage_s: 240},
        unknown: {avg: 22, min: 21, max: 23, n: 3, samples: 3, coverage_s: 120}
      },
      "clima/rh": {day: vacia, night: {avg: 65, min: 60, max: 70, n: 4, samples: 4, coverage_s: 960}, unknown: vacia},
      "clima/vpd": {day: vacia, night: vacia, unknown: vacia},
      "clima/co2": {day: {avg: 800, min: 790, max: 810, n: 3, samples: 3, coverage_s: 360}, night: vacia, unknown: vacia}
    };
    // El CO₂ tiene que existir como serie y como sensor para tener chip y panel: la base no los trae.
    r.body.series["clima/co2"] = Array.from({length: 360}, (_, i) => [p.to - p.hours * 3600 + i * p.hours * 10, 800 + (i % 20)]);
    // El objetivo de cada franja sale de la fase de la historia (como en 116): sin contexto no hay objetivo en la tabla.
    r.body.contexts = [{at: p.from - 3600, utc_offset_s: 0, controllers: [],
      phase: {name: "vege", lights_on: horaLuz(inicioLuz(p)), light_minutes: 720, day: fases[0].day, night: fases[0].night}}];
    return r;
  }, async () => {
    await hastaGrafico(2);
    await until(() => $("tr[data-resumen-variable=temp]", $("[data-dia-noche]")), "la tabla de día y noche de temperatura");
    // CO₂ no está en la selección por defecto: se prende su chip para que la tabla tenga su fila.
    const chipCo2 = $('.medida-u[data-medida="co2"]');
    if (chipCo2 && chipCo2.getAttribute("aria-pressed") !== "true") chipCo2.click();
    await until(() => $("tr[data-resumen-variable=co2]", $("[data-dia-noche]")), "la fila de CO₂ en la tabla de día y noche");
    const t = (el) => (el?.textContent ?? "").replace(/\s+/g, " ").trim();
    const tabla = $("[data-dia-noche]");
    const fila = (v) => $(`tr[data-resumen-variable=${v}]`, tabla);
    const celda = (v, franja) => $(`td[data-franja=${franja}]`, fila(v));

    // temp: día y noche con promedio y rango min. a máx.; la franja sin fase no tiene columna.
    assert(fila("temp") && $$("td[data-franja]", fila("temp")).length === 2, "temp: tiene que tener columnas de día y de noche: " + t(fila("temp")));
    assert(/^25(,0)?$/.test(t($("b", celda("temp", "day")))) && /^23(,0)? a 27(,0)?$/.test(t($("small", celda("temp", "day")))),
      "temp de día: " + t(celda("temp", "day")));
    assert(/^20(,0)?$/.test(t($("b", celda("temp", "night")))) && /^19(,0)? a 21(,0)?$/.test(t($("small", celda("temp", "night")))),
      "temp de noche: " + t(celda("temp", "night")));
    assert($$("td[data-franja]", tabla).length === 6, "la tabla tiene que tener 6 celdas (3 mediciones × día y noche), no una columna para la franja sin fase: " + $$("td[data-franja]", tabla).length);
    assert(/quedan afuera/.test(t($("[data-sin-fase]", tabla))) && !/Desconocido|Sin fase registrada/.test(tabla.innerText),
      "la nota de sin fase: " + t($("[data-sin-fase]", tabla)));

    // rh: sólo hay noche, así que el día queda en guion y no tiene promedio.
    assert(t(celda("rh", "day")) === "—" && !$("b", celda("rh", "day")), "rh de día tiene que estar vacío: " + t(celda("rh", "day")));
    assert(/^65(,0)?$/.test(t($("b", celda("rh", "night")))) && /^60(,0)? a 70(,0)?$/.test(t($("small", celda("rh", "night")))),
      "rh de noche: " + t(celda("rh", "night")));

    // vpd no tiene datos de día ni de noche: no tiene fila.
    assert(!fila("vpd"), "vpd sin datos no debe tener fila en la tabla");

    // co2: sólo día; la noche queda en guion.
    assert(/^800(,0)?$/.test(t($("b", celda("co2", "day")))) && t(celda("co2", "night")) === "—", "co2: día " + t(celda("co2", "day")) + ", noche " + t(celda("co2", "night")));

    // Objetivo en cada celda: día "objetivo 24" y noche "objetivo 20" (los de la fase de la historia); el CO₂ de noche no tiene objetivo.
    const objDia = t($("[data-objetivo-franja=day]", celda("temp", "day")));
    const objNoche = t($("[data-objetivo-franja=night]", celda("temp", "night")));
    assert(/^objetivo 24(,0)?$/.test(objDia) && /^objetivo 20(,0)?$/.test(objNoche) && !$("[data-objetivo-franja=night]", celda("co2", "night")),
      "objetivo de temp en la tabla: día «" + objDia + "», noche «" + objNoche + "»");
  }, "graficos", {
    phases: () => ({phases: fases, today: hoy}),
    state: (st) => ({...st, phase: "vege", sensors: [...st.sensors, {key: "clima/co2", value: 850, age_s: 2}]})
  });
});
