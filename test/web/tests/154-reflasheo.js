// Un equipo reflasheado con OTRO tipo de firmware en la misma IP (clima2 pasa a reportar el de Potencia) avisa en
// rojo en Estado y en su ficha: «<nombre> ahora es <tipo>», con Reasignar como botón (no como enlace), y la ficha lista los
// ambientes y reglas que dependían de sus puntos. El master manda firmware.project (lo vivo) y firmware.known_project (con
// el que lo conoció); si difieren, es otro tipo.
const reflasheoClima2 = () => ({id: "clima2", label: "Clima 2", status: "confirmed", driver: "esphome", kind: "", cp_node: true,
  host: "192.0.2.50", port: 80, last_seen_age_s: 1, silent: false, settings: [], seen: ["switch/Salida 1"],
  links: [{entity: "sensor/Temperatura", key: "clima2/temp", role: "", present: false}],
  firmware: {project: "canopilot.potencia", known_project: "canopilot.clima", version: "1.0.0", esphome: "2026.8.2", built: null},
  inventory: {known: true, missing: ["sensor/Temperatura"], new_outputs: ["switch/Salida 1"]}});
const equipoSinReflasheo = (id, firmware) => ({id, label: id, status: "confirmed", driver: "esphome", kind: "clima", cp_node: true,
  host: "192.0.2.6" + id.slice(-1), port: 80, last_seen_age_s: 1, silent: false, settings: [], seen: [], links: [], firmware});

await test("Estado avisa en rojo «<nombre> ahora es <tipo>» con Reasignar como botón, sólo del equipo reflasheado", async () => {
  const equipos = [reflasheoClima2(),
    equipoSinReflasheo("clima3", {project: "canopilot.clima", known_project: "canopilot.clima", version: "1.0.0"}),
    equipoSinReflasheo("clima4", {project: "canopilot.clima", known_project: "", version: "1.0.0"})];
  await conEstado(() => {}, async () => {
    const aviso = await until(() => $('[data-reflasheo="clima2"]'), "aviso de reflasheo en Estado");
    assert(aviso.classList.contains("error"), "el aviso de Estado no quedó marcado en rojo");
    assert(aviso.textContent.includes("Clima 2 ahora es Potencia"), "el aviso no dice «Clima 2 ahora es Potencia»: " + aviso.textContent);
    assert(aviso.textContent.includes("antes era Clima"), "no dice qué era antes: " + aviso.textContent);
    const boton = $("button", aviso);
    assert(boton && boton.textContent === "Reasignar" && boton.classList.contains("ghost"), "falta el botón Reasignar (ghost) en el aviso");
    assert(!$("a", aviso), "el aviso tiene un enlace de texto: la acción tiene que ser un botón");
    assert(!$('[data-reflasheo="clima3"]') && !$('[data-reflasheo="clima4"]'), "avisó de un equipo que no cambió de tipo (o que no tiene tipo conocido)");
    assert(!$('[data-firmware-outputs]'), "el aviso viejo de salidas no debía aparecer: aquí sólo faltan sensores");
  }, "estado", {devices: {devices: equipos}});
});

await test("Reasignar abre la ficha, que repite el aviso rojo y lista los ambientes y reglas que dependían de sus puntos", async () => {
  const controles = [
    {id: "clima-cuarto", name: "Clima de la sala", variable: "temp", enabled: true, source: {op: "average", points: ["clima2"]}, targets: [], band: 1, outputs: [{role: "aire", direction: "lowers"}], pulse_s: 5, wait_s: 120},
    {id: "otro-cuarto", name: "Otro ambiente", variable: "temp", enabled: true, source: {op: "average", points: ["otro"]}, targets: [], band: 1, outputs: [{role: "aire", direction: "lowers"}], pulse_s: 5, wait_s: 120},
  ];
  const reglas = [
    {id: "calor-clima2", name: "Aviso de calor", enabled: true, when: {kind: "time", at: "07:00"}, if: [{kind: "sensor", key: "clima2/temp", compare: "above", value: 28}], do: [{kind: "notify", text: ""}]},
    {id: "otra-regla", name: "Otra regla", enabled: true, when: {kind: "time", at: "22:00"}, if: [{kind: "sensor", key: "otro/temp", compare: "above", value: 28}], do: [{kind: "notify", text: ""}]},
  ];
  await conGets({rules: {rules: reglas}}, () => conEstado(() => {}, async () => {
    const enEstado = await until(() => $('[data-reflasheo="clima2"]'), "aviso de reflasheo en Estado");
    await clic($("button", enEstado));
    const card = await until(() => $('[data-device-id="clima2"]'), "ficha del equipo");
    const aviso = await until(() => $('[data-reflasheo="clima2"]', card), "aviso de reflasheo en la ficha");
    assert(aviso.classList.contains("error"), "el aviso de la ficha no quedó marcado en rojo");
    assert(aviso.textContent.includes("Clima 2 ahora es Potencia"), "la ficha no dice «Clima 2 ahora es Potencia»: " + aviso.textContent);
    const boton = $("button", aviso);
    assert(boton && boton.textContent === "Reasignar" && boton.classList.contains("ghost") && !$("a", aviso), "la acción de la ficha no es un botón Reasignar");
    const lista = await until(() => $("[data-reflasheo-dependientes]", aviso), "la lista de ambientes y reglas que dependían del equipo");
    const texto = lista.textContent;
    assert(texto.includes("Clima de la sala") && texto.includes("Aviso de calor"), "no lista el ambiente y la regla que dependían de sus puntos: " + texto);
    assert(!texto.includes("Otro ambiente") && !texto.includes("Otra regla"), "lista lo que no dependía del equipo: " + texto);
  }, "estado", {devices: {devices: [reflasheoClima2()]}, controllers: {controllers: controles}}));
});
