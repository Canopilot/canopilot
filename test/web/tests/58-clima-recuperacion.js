// Contrato de Estado sin red: lectura vencida, ausencia inicial y recuperación.
await test("riego: nodo nuevo con firmware Riego tiene enlace para configurar salidas", async () => {
  const id = "riego/nuevo %1";
  const devices = {devices: [{id, label: "Riego nuevo", status: "new", silent: false, last_seen_age_s: 1,
    driver: "esphome", host: "192.0.2.57", port: 6053, firmware: {project: "canopilot.riego"}, links: [], settings: [], seen: ["switch/Zona 1"]}]};
  await conEstado((s) => { s.outputs = []; s.irrigation.running = false; }, async () => {
    const nota = $('[data-riego="ahora"]');
    const enlace = $("a", nota), destino = "#dispositivos/" + encodeURIComponent(id);
    assert(enlace?.getAttribute("href") === destino + "?configurar-salidas=" + encodeURIComponent(id), "la guía pierde el destino del nodo nuevo");
    assert(enlace.textContent.includes("Configurar salidas") && enlace.textContent.includes("Riego nuevo"), "no orienta al editor de la ficha nueva");
    assert(!$("button", nota), "ofrece una orden desde la guía");
    await clic(enlace);
    const tarjeta = await until(() => $$("details.equipo").find((e) => e.dataset.deviceId === id), "la ficha del nodo nuevo");
    await until(() => tarjeta.open && visible($("[data-editor-salidas]", tarjeta)), "el editor abierto del nodo nuevo");
  }, "riego", {devices});
});

await test("estado: clima caído conserva la última lectura y enlaza su ficha", async () => {
  const id = "clima/cuarto %1";
  const equipo = {id, label: "Clima de la sala", kind: "clima", status: "confirmed", silent: true,
    last_seen_age_s: 600, links: [{key: id + "/temp", entity: "sensor/Temperatura"}]};
  const s = {room: "test-clima-caido", devices: {silent: [id]},
    sensors: [{key: id + "/temp", value: null, age_s: 600, last_value: 23, last_value_age_s: 620}]};
  const paso = pasoArranque(s, [equipo], [], () => true, () => {}, () => {});
  const texto = paso[1] + " " + paso[2];
  assert(texto.includes("sin contacto") && texto.includes("Último contacto"), "no explica el corte: " + texto);
  assert(/Última lectura: 23\s*°C/.test(texto), "perdió el valor anterior: " + texto);
  assert(!texto.includes("primera lectura"), "confunde una caída con la primera lectura");
  assert(paso[3].getAttribute("href") === "#dispositivos/" + encodeURIComponent(id), "no enlaza a ese Clima");
});

await test("estado: señal vencida sin corte y lectura cero no cuentan como primera vez", async () => {
  const equipo = {id: "clima-cero", kind: "clima", status: "confirmed", silent: false,
    links: [{key: "clima-cero/temp", entity: "sensor/Temperatura"}]};
  const s = {room: "test-clima-cero", devices: {silent: []},
    sensors: [{key: "clima-cero/temp", value: null, last_value: 0, last_value_age_s: 120}]};
  const paso = pasoArranque(s, [equipo], [], () => false, () => {}, () => {});
  assert(paso[1].includes("sin lectura vigente"), "confunde vencimiento con corte");
  assert(/Última lectura: 0\s*°C/.test(paso[2]), "descartó el cero válido");
  s.sensors[0].value = 24;
  assert(pasoArranque(s, [equipo], [], () => false, () => {}, () => {})[0] === "asignar", "no recupera el paso al volver la lectura");
});

await test("estado: primera lectura queda reservada al Clima que nunca leyó", async () => {
  const equipo = {id: "clima-nuevo", kind: "clima", status: "confirmed", silent: false,
    links: [{key: "clima-nuevo/temp", entity: "sensor/Temperatura"}]};
  const s = {room: "test-clima-nuevo", devices: {silent: []},
    sensors: [{key: "clima-nuevo/temp", value: null, last_value: null, age_s: 600}]};
  const paso = pasoArranque(s, [equipo], [], () => false, () => {}, () => {});
  assert(paso[1] === "Esperar la primera lectura", "inventa una lectura previa por la edad de una señal ausente");
  equipo.silent = true;
  const caido = pasoArranque(s, [equipo], [], () => true, () => {}, () => {});
  assert(caido[1].includes("sin contacto") && caido[2].includes("Todavía no hay lecturas"), "el equipo caído sin lecturas inventa un valor anterior");
});
