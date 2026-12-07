// Mover el nivel de una luz apagada por el horario no manda ON.
await test("estado: el nivel no prende una luz apagada por horario", async () => {
  const posts = [];
  await conEstado((fx) => {
    fx.light = {...(fx.light || {}), power: {key: "diseno/alimentacion", maintenance: false}, state: "off"};
    fx.outputs = [{key: "diseno/luz", on: false, manual: false, cause: "luz:horario", dimmable: true, observed: false}];
  }, async () => {
    const fila = salida("diseno/luz");
    const slider = fila && $("[data-nivel-salida]", fila);
    assert(slider, "falta el nivel de la luz");
    const f1 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/manual") && o?.method === "POST"
      ? (posts.push(JSON.parse(o.body)), Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})))
      : f1(u, o);
    try {
      slider.value = "40";
      slider.dispatchEvent(new Event("change", {bubbles: true}));
      const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("no prende")), "el aviso de horario");
      assert(aviso, "no dijo que el nivel no prende");
      await sleep(150);
      assert(posts.length === 0, "mando ON: " + JSON.stringify(posts));
      assert(slider.value === "100", "dejo el nivel en " + slider.value);
    } finally { window.fetch = f1; }
  }, "estado", {devices: {devices: [{id: "diseno", driver: "esphome", links: [{key: "diseno/luz", role: "luz", entity: "light/luz"}]}]}});
});

await test("estado: el nivel de una luz prendida por horario si manda ON", async () => {
  const posts = [];
  await conEstado((fx) => {
    fx.light = {...(fx.light || {}), power: {key: "diseno/alimentacion", maintenance: false}, state: "on"};
    fx.outputs = [{key: "diseno/luz", on: true, manual: false, cause: "luz:horario", dimmable: true, observed: true}];
  }, async () => {
    const slider = $("[data-nivel-salida]", salida("diseno/luz"));
    assert(slider, "falta el nivel");
    const f1 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/manual") && o?.method === "POST"
      ? (posts.push(JSON.parse(o.body)), Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})))
      : f1(u, o);
    try {
      slider.value = "40";
      slider.dispatchEvent(new Event("change", {bubbles: true}));
      await until(() => posts.length, "el POST del nivel");
      assert(posts[0].on === true && posts[0].level === 40, "no mando el nivel: " + JSON.stringify(posts[0]));
    } finally { window.fetch = f1; }
  }, "estado", {devices: {devices: [{id: "diseno", driver: "esphome", links: [{key: "diseno/luz", role: "luz", entity: "light/luz"}]}]}});
});
