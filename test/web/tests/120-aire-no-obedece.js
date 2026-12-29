// Un aire confirmado que perdió su protocolo (corte antes de que el nodo lo grabe) no obedece. Estado lo dice
// como aviso con el camino al asistente, y Aire muestra la consigna como «Le pediría · sin enviar» mientras el master no le manda nada.
await test("aire sin protocolo: aviso en Estado y sin consigna mientras no le manda", async () => {
  const f0 = window.fetch;
  const aviso = {key: "aire:no_obedece", text: "El aire no obedece: el equipo perdió el protocolo «BGH» (pasa si se corta la luz poco después de configurarlo). Abrir Aire, tocar «Cambiar protocolo» y repetí la prueba.",
    epoch: 1795616063, active: true, ref: ["aire", "control"], device: "aire"};
  window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts")
    ? Promise.resolve(new Response(JSON.stringify({active: [aviso], history: [], capacity: 128}))) : f0(u, o);
  const aire = (idle) => (s) => {
    s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle, output: "aire/aire", device: "aire", setpoint: 24, target: 25, temp: 30,
      emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: idle === ""}};
  };
  try {
    await conEstado(aire("sin_configurar"), async () => {
      const fila = await until(() => $("a.fila-salida[data-aire]"), "la fila del aire en Estado");
      assert($("[data-aire-estado]", fila).textContent === "Parado" && /Falta confirmar el protocolo/.test($(".salida-sub", fila)?.textContent), "falta el estado o el motivo: " + fila.textContent);
      assert(!/Le pide/.test(fila.textContent), "Estado afirma una consigna enviada: " + fila.textContent);
      const item = await until(() => [...$$(".avisos li, .avisos .notice, .avisos > *")].find((e) => e.textContent.includes("El aire no obedece")), "el aviso del aire en Estado");
      const causa = $("a.causa-aviso", item);
      assert(causa && causa.getAttribute("href") === "#aire/control", "el aviso no lleva a Aire: " + (causa ? causa.getAttribute("href") : "sin enlace"));
    });
    await conEstado(aire("sin_configurar"), async () => {
      await until(() => $("[data-aire-consigna-rotulo]")?.textContent === "temperatura calculada", "la consigna de Aire como «Le pediría»");
      assert($("[data-aire-consigna-nota]")?.textContent === "sin enviar", "parado no dice que la consigna no se envió: " + ($("[data-aire-consigna-nota]")?.textContent || "sin nota"));
      assert(/objetivo 25([.,]0)?\s°C/.test($("[data-aire-canopy]")?.textContent || ""), "la pantalla perdió el objetivo: " + ($("[data-aire-canopy]")?.textContent || "sin canopy"));
    }, "aire");
    await conEstado(aire(""), async () => {
      await until(() => $("[data-aire-consigna-rotulo]")?.textContent === "temperatura pedida", "la consigna de Aire como «Le pide»");
      assert(/^24([.,]0)?\s°C$/.test($("[data-aire-consigna]")?.textContent || ""), "manejándolo no dice la consigna: " + ($("[data-aire-consigna]")?.textContent || "sin consigna"));
    }, "aire");
  } finally { window.fetch = f0; }
});
