await test("master corte: hora de sala, métricas grises y recuperación conserva historial", async () => {
  const f0 = window.fetch, sondeo = STATE_MS;
  let caido = false, recuperado = false;
  const viejo = {key: "temp-alta", text: "Aviso previo al corte", epoch: 1800000000, active: false};
  const nuevo = {key: "master-arranque", text: "El master arrancó a las 11:15", epoch: 1800000060, active: false};
  window.fetch = (url, opts) => String(url).endsWith("/cp/api/alerts")
    ? Promise.resolve(new Response(JSON.stringify({active: [], history: recuperado ? [nuevo] : [viejo], capacity: 128}))) : f0(url, opts);
  STATE_MS = 80;
  try {
    await conEstado((s) => { s.time = {valid: true, local: "2026-11-25 11:14:23", epoch: 1795616063}; }, async () => {
      const base = window.fetch;
      window.fetch = (url, opts) => caido && String(url).endsWith("/cp/api/state") ? Promise.reject(new TypeError("Failed to fetch")) : base(url, opts);
      try {
        assert($("#conexion").textContent.includes("Actualizado 11:14:23"), "la actualización usa otra hora: " + $("#conexion").textContent);
        const valor = $(".metric.temp .big").textContent;
        caido = true;
        await until(() => $("#conexion").classList.contains("bad"), "corte del master");
        assert(/Sin conexión con el master desde 11:14/.test($("#conexion").textContent), "falta hora del corte: " + $("#conexion").textContent);
        assert(!$("#conexion").textContent.includes("Failed to fetch"), "se filtra el error técnico");
        const metrica = $(".metric.temp");
        assert($("#app").dataset.masterOffline === "true", "no marca métricas vencidas");
        assert(getComputedStyle($(".valor", metrica)).color === getComputedStyle($(".metric-label", metrica)).color, "el valor congelado conserva su color de lectura");
        assert($(".metric.temp .big").textContent === valor, "perdió el último valor");
        recuperado = true; caido = false;
        await until(() => !$("#conexion").classList.contains("bad") && $(".avisos").textContent.includes(nuevo.text), "recuperación");
        assert($(".avisos").textContent.includes(viejo.text), "se perdió el historial anterior al reinicio");
        assert($("#app").dataset.masterOffline !== "true", "las métricas no recuperan su estado");
        assert($("#conexion").textContent.includes("Último corte de conexión: 11:14"), "se perdió la hora del corte al volver");
      } finally { window.fetch = base; caido = false; }
    });
  } finally { window.fetch = f0; STATE_MS = sondeo; }
});
