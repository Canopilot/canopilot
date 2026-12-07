// La barra y el Guardar de la zona comparten el candado: el segundo no manda otro POST ni dice guardado.
await test("riego: no se guardan dos programas a la vez", async () => {
  const posts = [];
  let soltar = null;
  await conEstado((fx) => {
    fx.devices = {silent: []};
    fx.outputs = [{key: "riego/zona1", on: false, observed: false, manual: false}];
    fx.irrigation = {...fx.irrigation, running: false, queue: []};
  }, async () => {
    const zona = await until(() => $('[data-zona="1"]'), "la zona 1");
    const cant = campo(zona, "Cantidad (s o ml por riego)");
    assert(cant, "falta la cantidad del bloque");
    await escribir(cant, String(Number(cant.value) + 1));
    await sleep(30);
    const deLaZona = $$("button", zona).find((b) => b.textContent === "Guardar");
    const deLaBarra = await until(() => $(".barra-guardar button"), "la barra");
    assert(deLaZona && !deLaZona.disabled, "el Guardar de la zona esta deshabilitado");
    const f1 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/irrigation/programs") && o?.method === "POST"
      ? (posts.push(JSON.parse(o.body)), new Promise((r) => { soltar = () => r(new Response('{"zones":[]}', {status: 200, headers: {"Content-Type": "application/json"}})); }))
      : f1(u, o);
    try {
      deLaZona.click();
      await until(() => posts.length === 1, "el primer POST");
      deLaBarra.click();
      const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("en curso")), "el aviso de guardado en curso");
      await sleep(80);
      assert(posts.length === 1, "salio un segundo guardado: " + posts.length);
      assert(!$$(".toast").some((t) => /programa guardado|Programas guardados/.test(t.textContent)), "dijo guardado igual");
      assert(aviso, "falta el aviso");
    } finally {
      if (soltar) soltar();
      window.fetch = f1;
    }
  }, "riego-config", {devices: {devices: [{id: "riego", driver: "esphome", status: "ok", settings: [], last_seen_age_s: 2,
    links: [{key: "riego/zona1", role: "zona1", entity: "switch/Zona 1"}]}]},
    programs: {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 1, amount: 10, start_min: 60, every_min: 60}]}]}});
});
