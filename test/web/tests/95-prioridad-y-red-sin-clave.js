// la línea de prioridad sólo con salidas y en castellano llano, «equipo Aire» en la nota del equipo, y la red sin clave se confirma en el lugar (nunca window.confirm).
await test("control: sin salidas en el estado, la línea de prioridad no se ve", async () => {
  await conEstado((s) => { s.outputs = []; }, async () => {
    await until(() => /Sin salidas/.test($(".quien-lista")?.textContent || ""), "la lista de quién maneja sin salidas");
    const prioridad = $(".control-prioridad");
    assert(!prioridad || !visible(prioridad), "sin salidas se ve la cadena de prioridad: «" + (prioridad?.textContent ?? "") + "»");
  }, "controladores");
});

await test("equipos: la nota de un equipo Aire dice «equipo Aire», no «nodo Aire»", async () => {
  const nodoAire = (extra = {}) => ({id: "aire9", host: "192.0.2.9", driver: "esphome", status: "new", kind: "", user: "", auth: false,
    seen: ["switch/Aire", "sensor/Salida del aire"], links: [], firmware: {project: "canopilot.aire"},
    settings: [{entity: "number/Consigna", name: "Consigna", value: 24, min: 18, max: 28, step: 1}], ...extra});
  const card = deviceCard(nodoAire(), {prime_s: []}, () => {}, null);
  await clic($("[data-configurar-salidas]", card));
  const nota = $("[data-nota-aire]", card);
  assert(!nota.hidden, "la nota del Aire no se ve");
  assert(nota.textContent.includes("equipo Aire") && !nota.textContent.includes("nodo Aire"), "la nota dice «" + nota.textContent + "»");
});

await test("ajustes: guardar una red sin clave pregunta en el lugar y no usa window.confirm", async () => {
  await conEstado((s) => { s.wifi = true; }, async () => {
    const confirmPrevio = window.confirm;
    let confirmos = 0;
    window.confirm = () => { confirmos++; return false; };
    try {
      await escribir($('#app input[data-campo="ssid"]'), "Red Prueba 95");
      await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
      assert(confirmos === 0, "guardar una red sin clave llamó a window.confirm");
      const panel = $("[data-wifi-sin-clave]");
      assert(panel && !panel.hidden, "no aparece el panel de red sin clave");
      assert(panel.textContent.includes("Red Prueba 95"), "el panel no nombra la red: «" + panel.textContent + "»");
      await escribir($('#app input[data-campo="password"]'), "clave-95-ok");
      assert(panel.hidden, "escribir una clave no esconde el panel");
    } finally { window.confirm = confirmPrevio; }
  }, "ajustes");
});

await test("ajustes: «Guardar sin clave» manda la red abierta; «Cancelar» no manda nada", async () => {
  await conEstado((s) => { s.wifi = true; }, async () => {
    const confirmPrevio = window.confirm, fetchPrevio = window.fetch;
    const posteos = [];
    window.confirm = () => false;
    window.fetch = (u, o) => {
      if (o?.method === "POST" && String(u).endsWith("/cp/api/wifi")) {
        posteos.push(JSON.parse(o.body));
        return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return fetchPrevio(u, o);
    };
    try {
      await escribir($('#app input[data-campo="ssid"]'), "Red Prueba 95");
      await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
      const panel = $("[data-wifi-sin-clave]");
      assert(panel && !panel.hidden, "no aparece el panel de red sin clave");
      await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
      assert(panel.hidden && posteos.length === 0, "Cancelar no esconde el panel o mandó la red");
      await clic($$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios"));
      await clic($$("button", panel).find((b) => b.textContent === "Guardar sin clave"));
      await until(() => posteos.length, "el POST de la red sin clave");
      assert(posteos.length === 1 && posteos[0].ssid === "Red Prueba 95" && posteos[0].open === true, "la red mandada: " + JSON.stringify(posteos));
    } finally { window.confirm = confirmPrevio; window.fetch = fetchPrevio; }
  }, "ajustes");
});
