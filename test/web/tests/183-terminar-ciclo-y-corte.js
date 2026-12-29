await test("Terminar ciclo sólo con un ciclo empezado", async () => {
  await conEstado((fx) => { fx.cycle = {started_on: null, entries: []}; }, async () => {
    const b = $("[data-ciclo-terminar]");
    assert(b && b.hidden, "Terminar ciclo se muestra sin ciclo empezado");
  }, "fases");
  await conEstado((fx) => {
    fx.cycle = {started_on: "2026-12-01", entries: [{phase: fx.phase || "vege", started_on: "2026-12-01"}]};
  }, async () => {
    const b = $("[data-ciclo-terminar]");
    // «Ciclo nuevo o terminar» viene plegado: para ver Terminar hay que abrirlo.
    const cierre = $("[data-ciclo-cierre]");
    if (cierre) cierre.open = true;
    assert(b && !b.hidden && visible(b), "falta Terminar ciclo con el ciclo empezado");
  }, "fases");
});

await test("Cortar alimentación sólo con una alimentación elegida", async () => {
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/room") && !(o && o.method && o.method !== "GET")) {
      return f0(u, o).then(async (r) => {
        const j = await r.json();
        j.light_power_key = "";
        return new Response(JSON.stringify(j), {status: 200, headers: {"Content-Type": "application/json"}});
      });
    }
    return f0(u, o);
  };
  try {
    await conEstado((fx) => {
      fx.light = {state: "off", mode: "schedule", power: {key: ""}};
    }, async () => {
      const b = $("[data-cortar]");
      assert(b && b.hidden, "Cortar alimentación se muestra sin alimentación elegida");
    }, "luces");
  } finally { window.fetch = f0; }
});
