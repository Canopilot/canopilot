  // Antes de la primera lectura, Estado deja el plan como referencia plegada.
  // Un cuarto restaurado (o con las fases ya editadas) trae su propio plan: el rótulo no puede decir «de fábrica».
  await test("un cuarto restaurado, sin lecturas todavía, no dice «Plan de fábrica»", async () => {
    const texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();
    const state = JSON.parse(JSON.stringify(await get("state")));
    // Lo que deja un respaldo recién restaurado: el Clima confirmado, todavía sin muestra.
    Object.assign(state, {room: "cuarto", sensors: [], outputs: [], controllers: [], devices: {silent: []}, shortcut: null});
    const clima = {id: "clima-resto", label: "Clima del cuarto", status: "confirmed", room: "cuarto", driver: "esphome", kind: "clima",
      host: "127.0.0.1", port: 9310, units: {"sensor/Temperatura clima_sht3x_44": "°C"}, seen: [], settings: [], silent: false,
      links: [{entity: "sensor/Temperatura clima_sht3x_44", key: "clima-resto/sht3x_44/temp", role: ""}]};
    const datos = {state, devices: {devices: [clima]}, controllers: {controllers: []}, virtuals: {virtuals: []}, shortcuts: {shortcuts: []},
      rules: {rules: []}, alerts: {active: [], history: []}};
    const f0 = window.fetch;
    window.fetch = (url, o) => {
      const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views") return Promise.resolve(new Response(JSON.stringify(o?.method === "POST" ? {} : {views: []}), {status: 200}));
      if (!o?.method && Object.hasOwn(datos, ruta)) return Promise.resolve(new Response(JSON.stringify(datos[ruta]), {status: 200}));
      return f0(url, o);
    };
    try {
      await abrir("estado", true);
      const plan = $("#app [data-plan-inicial]");
      assert(plan && !plan.open, "sin lecturas, el plan no queda como referencia plegada");
      const rotulo = texto($("summary", plan));
      assert(!/fábrica|factory/i.test(rotulo), "un cuarto restaurado dice «de fábrica»: " + rotulo);
      assert(/^Plan · Fase \S/.test(rotulo), "el rótulo no nombra la fase del plan: " + rotulo);
    } finally { window.fetch = f0; }
  });
