  // Los controles que intervienen (guardia de CO₂ y corte por puerta) los publica el master
  // en GET /alerts (controls): si están armados, sobre qué salidas actúan y su última acción desde el arranque.
  const c234Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  const c234Alertas = {active: [], history: [], watch: [{id: "temp_high", state: "on"}], notify: {telegram: true, failed: false},
    controls: [{id: "co2_guard", armed: true, outputs: ["gas1/valvula"], last: {action: "block", cause: "alto", age_s: 300}},
      {id: "door_cut", armed: false, outputs: ["gas1/valvula"], last: null}]};
  await test("Estado dice si la guardia de CO₂ y el corte por puerta están armados y qué hicieron", async () => {
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const guardia = await until(() => $('[data-portada="avisos"] [data-avisos-control="co2_guard"]'), "la guardia de CO₂ en Avisos");
      const t = c234Texto(guardia);
      assert(t.startsWith("Guardia de CO₂ · armado · "), "guardia: " + t);
      assert(t.endsWith(" · cortó el gas (CO₂ en el tope) hace 5 min 00 s."), "última acción: " + t);
      const puerta = $('[data-portada="avisos"] [data-avisos-control="door_cut"]');
      assert(puerta && c234Texto(puerta).startsWith("Corte por puerta · sin armar · ") && !c234Texto(puerta).includes("gas ("), "corte por puerta: " + c234Texto(puerta));
    }, "estado", {alerts: c234Alertas});
  });
  await test("Ajustes › Avisos muestra los mismos controles", async () => {
    // Ajustes pide /alerts?history=0; el fixture compara la ruta sin la query.
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).split("?")[0].endsWith("/cp/api/alerts") && !o?.method
      ? Promise.resolve(new Response(JSON.stringify(c234Alertas), {status: 200, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      await abrir("ajustes", true);
      const guardia = await until(() => $('[data-ajustes-vigilancia] [data-avisos-control="co2_guard"]'), "la guardia en Ajustes");
      assert(c234Texto(guardia).startsWith("Guardia de CO₂ · armado"), "guardia: " + c234Texto(guardia));
      assert($('[data-ajustes-vigilancia] [data-avisos-control="door_cut"]'), "falta el corte por puerta en Ajustes");
    } finally { window.fetch = f0; }
  });
  await test("sin el campo controls (master anterior) no se afirma nada", async () => {
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]'), "la cobertura");
      assert(!$("[data-avisos-control]"), "la web inventa controles");
    }, "estado", {alerts: {...c234Alertas, controls: undefined}});
  });
