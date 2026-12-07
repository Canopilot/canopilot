// Un aire confirmado que perdió su protocolo (corte antes de que el nodo lo grabe) no obedece. Estado lo dice
// como aviso con el camino al asistente, y la tarjeta del aire no muestra consigna mientras el master no le manda nada.
await test("aire sin protocolo: aviso en Estado y sin consigna mientras no le manda", async () => {
  const f0 = window.fetch;
  const aviso = {key: "aire:no_obedece", text: "El aire no obedece: el equipo perdió el protocolo «BGH» (pasa si se corta la luz poco después de configurarlo). Abrí Aire, tocá «Cambiar protocolo» y repetí la prueba.",
    epoch: 1795616063, active: true, ref: ["aire", "control"], device: "aire"};
  window.fetch = (u, o) => String(u).endsWith("/cp/api/alerts")
    ? Promise.resolve(new Response(JSON.stringify({active: [aviso], history: [], capacity: 128}))) : f0(u, o);
  const aire = (idle) => (s) => {
    s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle, output: "aire/aire", device: "aire", setpoint: 24, target: 25, temp: 30,
      emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: idle === ""}};
  };
  const cifra = (card, rotulo) => $$(".aire-cifra", card).find((c) => $(".metric-label", c).textContent.trim() === rotulo)?.querySelector(".big").textContent;
  try {
    await conEstado(aire("sin_configurar"), async () => {
      const card = await until(() => $(".aire-card[data-aire]"), "la tarjeta del aire");
      assert(cifra(card, "Consigna") === "—", "parado dice la consigna como si enfriara: " + card.textContent);
      assert(/^25\s°C$/.test(cifra(card, "Objetivo")) && !/Canopy/.test(card.textContent), "la tarjeta perdió el objetivo o volvió el canopy: " + card.textContent);
      assert($("[data-aire-estado]", card).textContent === "Parado" && /Falta confirmar el protocolo/.test($(".aire-texto", card)?.textContent), "falta el estado o el motivo: " + card.textContent);
      const item = await until(() => [...$$(".avisos li, .avisos .notice, .avisos > *")].find((e) => e.textContent.includes("El aire no obedece")), "el aviso del aire en Estado");
      const causa = $("a.causa-aviso", item);
      assert(causa && causa.getAttribute("href") === "#aire/control", "el aviso no lleva a Aire: " + (causa ? causa.getAttribute("href") : "sin enlace"));
    });
    await conEstado(aire(""), async () => {
      const card = await until(() => $(".aire-card[data-aire]"), "la tarjeta del aire");
      assert(/^24\s°C$/.test(cifra(card, "Consigna")), "manejándolo no dice la consigna: " + card.textContent);
    });
  } finally { window.fetch = f0; }
});
