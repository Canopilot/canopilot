// Arranque escalonado: selector en Ajustes y el aviso de la salida que espera.

await test("ajustes: arranque escalonado, una fila por función con dos o más salidas", async () => {
  const enlace = (key, role) => ({entity: "switch/" + key, key, role});
  const equipo = (id, links) => ({id, status: "confirmed", driver: "esphome", settings: [], seen: links.map((l) => l.entity), links});
  const devices = {devices: [
    equipo("pot1", [enlace("pot1/dh", "deshumidificador"), enlace("pot1/cal", "calefactor"), enlace("pot1/ext", "extractor"), enlace("pot1/luz", "luz")]),
    equipo("pot2", [enlace("pot2/dh", "deshumidificador"), enlace("pot2/cal", "calefactor"), enlace("pot2/luz", "luz")]),
    equipo("riego", [enlace("riego/z1", "zona1"), enlace("riego/z1b", "zona1")])
  ]};
  const posted = [];
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/devices") && o?.method !== "POST")
      return Promise.resolve(new Response(JSON.stringify(devices), {status: 200, headers: {"Content-Type": "application/json"}}));
    if (url.endsWith("/cp/api/settings") && o?.method === "POST") {
      posted.push(JSON.parse(o.body));
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  try {
    await abrir("ajustes");
    const dh = $("[data-arranque='deshumidificador']");
    const cal = $("[data-arranque='calefactor']");
    assert(dh && cal, "faltan las filas de deshumidificador y calefactor");
    assert(!$("[data-arranque='extractor']"), "una sola salida no tiene fila");
    assert(!$("[data-arranque='luz']") && !$("[data-arranque='zona1']"), "luz y riego no se escalonan aquí");
    assert([...dh.options].map((o) => o.textContent).join("|") === "Apagado|30 s|1 min|2 min|5 min", [...dh.options].map((o) => o.textContent).join("|"));
    assert(dh.value === "0" && cal.value === "0", "de fábrica tiene que estar apagado");
    dh.value = "30";
    dh.dispatchEvent(new Event("change", {bubbles: true}));
    await until(() => guardarPantalla() && !guardarPantalla().disabled, "Guardar habilitado");
    await clic(guardarPantalla());
    await until(() => posted.length === 1, "el POST del escalonado");
    assert(posted[0].telegram_token === undefined && posted[0].stagger_on.deshumidificador === 30 && posted[0].stagger_on.calefactor === 0,
      JSON.stringify(posted[0]));
  } finally {
    window.fetch = f0;
  }
});

await test("arranque: la salida que espera dice cuánto falta en Estado y en Control", async () => {
  const devices = {devices: [
    {id: "pot1", status: "confirmed", driver: "esphome", settings: [], seen: ["switch/Dh 1"], links: [{entity: "switch/Dh 1", key: "pot1/dh", role: "deshumidificador"}]},
    {id: "pot2", status: "confirmed", driver: "esphome", settings: [], seen: ["switch/Dh 2"], links: [{entity: "switch/Dh 2", key: "pot2/dh", role: "deshumidificador"}]}
  ]};
  const salida = (key, extra) => ({key, on: false, observed: false, manual: false, owner: "controlador", cause: "controlador:hr", command_pending: false, ...extra});
  await conEstado((fx) => {
    fx.outputs = [salida("pot1/dh", {on: true, observed: true}), salida("pot2/dh", {starts_in_s: 12})];
  }, async () => {
    await until(() => $("[data-arranque-en='pot2/dh']")?.textContent === ", arranca en 12 s", "Estado: " + ($("[data-arranque-en='pot2/dh']")?.textContent || "(sin marca)"));
  }, "estado", {devices});
  await conEstado((fx) => {
    fx.outputs = [salida("pot1/dh", {on: true, observed: true}), salida("pot2/dh", {starts_in_s: 12})];
    fx.controllers = [{id: "hr", name: "Humedad", variable: "rh", why: "demand", value: 70}];
  }, async () => {
    await until(() => /Arranca en 12 s/.test($("[data-arranque-control='hr']")?.textContent || ""),
      "Control: " + ($("[data-arranque-control='hr']")?.textContent || "(sin marca)"));
  }, "control", {devices, controllers: {controllers: [{id: "hr", name: "Humedad", variable: "rh", enabled: true,
    source: {op: "single", points: ["clima/clima"]}, targets: [], band: 5,
    outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120}]}});
});
