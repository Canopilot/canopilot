await test("Avisos enlaza la reasignación y lista reglas y ambientes afectados", async () => {
  const d = {id: "clima-perdida", name: "Clima principal", status: "confirmed", driver: "esphome", kind: "clima",
    host: "192.0.2.40", port: 80, last_seen_age_s: 1, silent: false, settings: [],
    seen: ["sensor/Temperatura"],
    links: [{entity: "sensor/CO2", key: "perdida/co2", present: false},
      {entity: "sensor/Temperatura", key: "perdida/temp", present: true}],
    inventory: {known: true, missing: ["sensor/CO2"]}};
  const key = "inventario-sensor:perdida/co2";
  const alert = {key, text: "Clima principal perdió el sensor configurado: CO2", age_s: 3, ref: ["reasignar", d.id]};
  const co2 = {id: "co2-perdida", name: "CO₂ del cuarto", variable: "co2", source: {op: "single", points: ["perdida"]}};
  const temperature = {id: "temp-vigente", variable: "temp", source: co2.source};
  const rule = {id: "regla-co2", name: "Aviso de CO₂", when: {kind: "sensor", key: "perdida/co2"}};
  const fetchOriginal = window.fetch;
  const respuestas = {alerts: {active: [alert], history: []}, rules: {rules: [rule]}};
  window.fetch = (u, o) => {
    const respuesta = respuestas[String(u).split("/cp/api/")[1]];
    return respuesta && !o?.method ? Promise.resolve(new Response(JSON.stringify(respuesta))) : fetchOriginal(u, o);
  };
  try {
    await conEstado(() => {}, async () => {
      const aviso = await until(() => $('[data-aviso="' + key + '"]'), "aviso de inventario");
      assert(aviso.classList.contains("aviso-reasignar"), "falta aviso rojo");
      const reparar = $("a", aviso);
      assert(reparar?.textContent === "Reasignar", "falta acceso a Reasignar en Avisos");
      await clic(reparar);
      const revision = await until(() => $('[data-revision-impacto="' + d.id + '"]'), "impacto de la reasignación");
      assert($('[data-referencia-control="co2-perdida"] a', revision)?.hash === hashControl("ambiente", co2.id), "falta enlace al ambiente afectado");
      assert($('[data-referencia-regla="regla-co2"] a', revision)?.hash === hashControl("reglas", rule.id), "falta enlace a la regla afectada");
      assert(!$('[data-referencia-control="temp-vigente"]', revision), "incluye una variable que sigue disponible");
    }, "estado", {devices: {devices: [d]}, controllers: {controllers: [co2, temperature]}});
  } finally {
    window.fetch = fetchOriginal;
  }
});
