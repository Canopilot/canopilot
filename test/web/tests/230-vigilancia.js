  // Qué vigila cada aviso y adónde sale lo dice el master (GET /alerts, watch y notify).
  // La web no deduce la cobertura de los sensores: sin esos campos no afirma nada.
  const c230Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("sin watch del master, Estado no deduce la cobertura de los sensores", async () => {
    await conEstado((s) => { const t = s.sensors.find((x) => variableDe(x.key) === "temp"); if (t) t.value = 24; }, async () => {
      await abrir("estado", true);
      await until(() => $('[data-portada="avisos"]'), "la tarjeta de avisos");
      assert(!$('[data-portada="avisos"] [data-avisos-cobertura]'), "la web deduce la cobertura: " + c230Texto($('[data-portada="avisos"] [data-avisos-cobertura]')));
    }, "estado", {alerts: {active: [], history: []}});
  });
  await test("Estado dice qué vigila, qué no tiene lectura y que sin Telegram los avisos quedan aquí", async () => {
    const alertas = {active: [], history: [], watch: [{id: "temp_high", state: "on"}, {id: "temp_low", state: "off"}, {id: "rh_high", state: "on"},
      {id: "door", state: "no_source"}], notify: {telegram: false, failed: false}};
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const card = await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]')?.closest('[data-portada="avisos"]'), "la cobertura");
      assert(c230Texto($("[data-avisos-cobertura]", card)) === "Vigila: Temperatura alta, Humedad alta.", "vigila: " + c230Texto($("[data-avisos-cobertura]", card)));
      assert(c230Texto($("[data-avisos-sin-fuente]", card)) === "Sin lectura: Puerta abierta.", "sin lectura: " + c230Texto($("[data-avisos-sin-fuente]", card)));
      assert(!$("[data-avisos-apagados]", card), "Estado lista los apagados");
      const destino = $("[data-avisos-destino]", card);
      assert(destino?.dataset.avisosDestino === "sin" && $('a[href="#ajustes"]', destino), "destino: " + c230Texto(destino));
    }, "estado", {alerts: alertas});
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const destino = await until(() => $('[data-portada="avisos"] [data-avisos-destino]'), "el destino");
      assert(destino.dataset.avisosDestino === "fallo", "con el último envío fallido: " + c230Texto(destino));
    }, "estado", {alerts: {...alertas, notify: {telegram: true, failed: true}}});
  });
  await test("Ajustes › Avisos lista también los apagados", async () => {
    // Ajustes pide /alerts?history=0; el fixture compara la ruta sin la query.
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).split("?")[0].endsWith("/cp/api/alerts") && !o?.method
      ? Promise.resolve(new Response(JSON.stringify({active: [], history: [], watch: [{id: "temp_high", state: "off"}, {id: "light_night", state: "on"}],
        notify: {telegram: true, failed: false}}), {status: 200, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      await abrir("ajustes", true);
      const caja = await until(() => $("[data-ajustes-vigilancia] [data-avisos-apagados]")?.parentElement, "la vigilancia en Ajustes");
      assert(c230Texto($("[data-avisos-apagados]", caja)) === "Apagados: Temperatura alta.", "apagados: " + c230Texto(caja));
      assert(c230Texto($("[data-avisos-cobertura]", caja)) === "Vigila: Luz en la noche.", "vigila: " + c230Texto(caja));
      assert(!$("[data-avisos-destino]", caja), "Ajustes repite el destino, que ya dice Telegram");
    } finally { window.fetch = f0; }
  });
