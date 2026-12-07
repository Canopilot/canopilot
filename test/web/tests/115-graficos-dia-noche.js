// Resumen día/noche: sólo franjas con datos, un aviso por variable, «Sin fase registrada» y el objetivo de la fase activa (con today, como control.js).
await test("gráficos día/noche: franjas sólo con datos, avisos y objetivo de la fase activa", async () => {
  const vacia = {n: 0, samples: 0, coverage_s: 0};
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
    return r;
  }, async () => {
    await hastaGrafico(2);
    const seccion = (v) => $(`[data-resumen-variable=${v}]`);
    const franjasDe = (v) => $$(".resumen-ciclo article", seccion(v));
    const aviso = (v) => seccion(v).querySelector("p.mute")?.textContent ?? "";
    seccion("temp").closest("details").open = true;

    const temp = franjasDe("temp");
    assert(temp.length === 3 && temp[0].className === "dia" && temp[1].className === "noche" && temp[2].className === "franja-incierta",
      "temp: franjas " + temp.map((a) => a.className).join(","));
    assert(/Sin fase registrada/.test(temp[2].innerText) && !/Desconocido/.test(seccion("temp").innerText),
      "temp: la franja sin fase no usa el nombre nuevo: " + temp[2].innerText);
    assert(/Objetivo 25/.test(temp[0].innerText) && /Objetivo 20/.test(temp[1].innerText) && !/Objetivo/.test(temp[2].innerText),
      "temp: objetivos día/noche: " + temp.map((a) => a.innerText).join(" | "));

    const rh = franjasDe("rh");
    assert(rh.length === 1 && rh[0].className === "noche", "rh: sólo debe quedar la noche: " + rh.map((a) => a.className).join(","));
    assert(/Objetivo 65/.test(rh[0].innerText) && !/Objetivo 60/.test(seccion("rh").innerText), "rh: objetivo de la noche y ningún objetivo del día sin datos");
    assert(aviso("rh").includes("El rango elegido no tiene horas de luz."), "rh: aviso: " + aviso("rh"));

    assert(franjasDe("vpd").length === 0 && aviso("vpd").includes("El rango elegido no tiene datos de día ni de noche."),
      "vpd: sin franjas y con aviso: " + aviso("vpd"));

    const co2 = franjasDe("co2");
    assert(co2.length === 1 && co2[0].className === "dia" && !/Objetivo/.test(seccion("co2").innerText), "co2: sólo día y sin objetivo");
    assert(aviso("co2").includes("El rango elegido no tiene horas de oscuridad."), "co2: aviso: " + aviso("co2"));
  }, "graficos", {
    phases: () => ({phases: fases, today: hoy}),
    state: (st) => ({...st, phase: "vege"})
  });
});
