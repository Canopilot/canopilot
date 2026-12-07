  // Avisos dice de qué variables hay lectura.
  // La cobertura la publica el master por aviso (GET /alerts, watch). El fixture la trae;
  // la aserción dice lo vigilado y no lo que no tiene fuente.
  await test("avisos: sin avisos, dice qué variables tienen lectura vigente", async () => {
    await conEstado((c10s) => {
      const c10Con = c10s.sensors.find((x) => variableDe(x.key) === "temp");
      c10s.sensors = c10s.sensors.filter((x) => variableDe(x.key) !== "co2");
      if (c10Con) c10Con.value = 24;
    }, async () => {
      await abrir("estado", true);
      const c10Linea = await until(() => $('[data-portada="avisos"] [data-avisos-cobertura]'), "la cobertura de avisos");
      assert(/^Vigila: Temperatura alta/.test(c10Linea.textContent) && !/CO₂|Humedad/.test(c10Linea.textContent), "cobertura: " + c10Linea.textContent);
    }, "estado", {alerts: {active: [], history: [], watch: [{id: "temp_high", state: "on"}, {id: "rh_high", state: "no_source"}]}});
  });
