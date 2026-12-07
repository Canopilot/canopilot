// Luces dice la consigna de la fase y la última lectura, sin «Sin dato de nivel» ni «—» como placeholder.
await test("luces: sin lectura del dimmer dice la consigna de la fase y que falta la lectura", async () => {
  await abrirLuces(getsLuces({
    phases: {active: "vege", scheduled: null, phases: [faseVege({light_pct: 100})]},
    devices: [dimmer()],
    light: {state: "on", level_source: "fase"},
    outputs: [salidaDim(true)],
  }), async () => {
    const quien = plano($("[data-quien]").textContent);
    assert(!$("[data-quien]").hidden, "no muestra el estado del dimmer");
    assert(quien.includes("consigna 100 %"), "no dice la consigna de la fase: " + quien);
    assert(quien.includes("Lectura del dimmer: sin dato"), "no dice que falta la lectura: " + quien);
    assert(!/Sin dato de nivel/.test(quien), "sigue diciendo Sin dato de nivel: " + quien);
  });
});

await test("fases: el nivel vacío dice «sin consigna»", async () => {
  await abrirFasesLuz(getsLuces({devices: [dimmer()]}), async () => {
    const nivel = $('[data-fase-editor="vege"] [data-nivel]');
    assert(nivel && visible(nivel), "falta el campo de nivel de la fase");
    assert(nivel.value === "" && nivel.placeholder === "sin consigna", "el campo vacío no dice «sin consigna»");
  });
});

// Gráficos abre en temperatura y humedad aunque el primer punto (alfabético) sólo tenga luz.
await test("graficos: abre en el punto con temperatura y humedad, no en el primero que sólo tiene luz", async () => {
  const previa = graficosApp.sesion.seleccion;
  graficosApp.sesion.seleccion = null;
  // Sin punto «clima» del simulador: el primero en orden alfabético es el de luz, y el de temperatura queda segundo.
  const claves = ["a-luz/lux", "b-clima/temp", "b-clima/rh"];
  const conSensores = (st) => ({...st, sensors: claves.map((key, i) => ({key, value: 20 + i, age_s: 1}))});
  const indice = () => ({keys: claves});
  const series = (p) => {
    const r = {body: {hours: p.hours, from: p.to - p.hours * 3600, to: p.to, bucket_s: p.hours * 10, events: [], series: {}}};
    for (const k of p.keys) if (k) r.body.series[k] = Array.from({length: 360}, (_, i) => [p.to - p.hours * 3600 + i * p.hours * 10, 20 + Math.sin(i / 40)]);
    return r;
  };
  try {
    await conHistoria(series, async () => {
      await until(() => franjas().length > 0, "que dibuje el gráfico");
      assert(graficosApp.sesion.seleccion.puntos.join() === "b-clima", "abrió en el punto " + graficosApp.sesion.seleccion.puntos.join());
      assert(franja("temp") && franja("rh"), "no abrió con temperatura y humedad: " + franjas().map((g) => g.dataset.variable).join());
    }, "graficos", {state: conSensores, data: indice}, {seleccionInicial: true});
  } finally { graficosApp.sesion.seleccion = previa; }
});

// A 390 px, el Cancelar de Quitar equipo queda en una línea (no letra por letra).
await test("equipos: Cancelar de Quitar equipo queda en una línea a 390 px", async () => {
  await abrir("dispositivos");
  $$("#app details").forEach((d) => { d.open = true; });
  const quitar = $$("#app button").find((b) => b.textContent === "Quitar equipo");
  assert(quitar, "no hay ningún Quitar equipo");
  assert(window.innerWidth <= 400, "la prueba no corre a 390 px: " + window.innerWidth);
  await clic(quitar);
  const panel = $("[data-quitar-panel]", quitar.closest("details.equipo"));
  const cancelar = $$("button", panel).find((b) => b.textContent === "Cancelar");
  assert(cancelar && cancelar.checkVisibility(), "no hay Cancelar a la vista del impacto");
  const alto = cancelar.getBoundingClientRect().height;
  assert(alto <= 56, "Cancelar ocupa " + Math.round(alto) + " px de alto: el texto se corta letra por letra");
});
