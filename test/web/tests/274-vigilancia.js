  // watch distingue apagado de «no se puede evaluar» (con el motivo que da el master), nombra todos
  // los avisos que evalúa el master, y «Salen por Telegram» nombra lo que queda sólo en el registro (notify.local_only).
  // Ajustes pide /alerts sin historial.
  const f274Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  await test("lo configurado que no se evalúa dice por qué, y no figura como apagado", async () => {
    const alertas = {active: [], history: [], watch: [{id: "temp_high", state: "on"}, {id: "light_night", state: "unavailable", reason: "light_mode"},
      {id: "no_reading", state: "on"}, {id: "failures", state: "on"}], notify: {telegram: true, failed: false, local_only: ["door_cut"]}};
    await conEstado(() => {}, async () => {
      await abrir("estado", true);
      const card = await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]')?.closest('[data-portada="avisos"]'), "la cobertura");
      const vigila = f274Texto($("[data-avisos-cobertura]", card));
      assert(vigila === "Vigila: Temperatura alta, Sensor sin lectura, Fallas de riego, aire y órdenes.", "vigila: " + vigila);
      const sin = f274Texto($("[data-avisos-sin-evaluar]", card));
      assert(sin === "No se evalúa: Luz en la noche (las luces no van por horario).", "no evaluado: " + sin);
      const destino = f274Texto($("[data-avisos-destino]", card));
      assert(destino === "Salen por Telegram, salvo Corte por puerta.", "destino: " + destino);
    }, "estado", {alerts: alertas});
  });

  await test("Ajustes pide los avisos sin historial", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      const url = String(u);
      if (url.split("?")[0].endsWith("/cp/api/alerts") && !o?.method) {
        pedidos.push(url);
        return Promise.resolve(new Response(JSON.stringify({active: [], watch: [{id: "light_night", state: "unavailable", reason: "no_clock"}],
          notify: {telegram: true, failed: false, local_only: []}}), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("ajustes", true);
      const sin = await until(() => $("[data-ajustes-vigilancia] [data-avisos-sin-evaluar]"), "lo no evaluado en Ajustes");
      assert(f274Texto(sin) === "No se evalúa: Luz en la noche (sin hora).", "Ajustes: " + f274Texto(sin));
      assert(pedidos.length && pedidos.every((u) => /[?&]history=0(&|$)/.test(u)), "Ajustes pide el historial: " + JSON.stringify(pedidos));
    } finally { window.fetch = f0; }
  });
