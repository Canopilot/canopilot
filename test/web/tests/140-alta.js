// Alta de equipo por IP. La dirección se corrige en el mismo formulario, la URL pegada se limpia,
// la IP inválida avisa junto al campo y el aviso sin contacto sugiere probar otro tipo.
await test("una URL pegada en la IP se limpia a IP y puerto", () => a80Mock("dispositivos", [], async (lista, envios) => {
  const alta = a80Alta(); alta.open = true;
  await escribir(campo(alta, "IP"), "https://192.0.2.7:8443/api");
  campo(alta, "IP").dispatchEvent(new Event("change", {bubbles: true}));
  await sleep(30);
  assert(campo(alta, "IP").value === "192.0.2.7", "la IP quedó con la URL entera: " + campo(alta, "IP").value);
  assert(campo(alta, "Puerto").value === "8443", "el puerto no se tomó de la URL: " + campo(alta, "Puerto").value);
  assert(!envios.some(([op]) => op === "add" || op === "probe"), "mandó el alta sin que el usuario la confirme");
}));

await test("una IP inválida avisa junto al campo y no manda el alta", () => a80Mock("dispositivos", [], async (lista, envios) => {
  const alta = a80Alta(); alta.open = true;
  await escribir(campo(alta, "IP"), "300.1.1.9");
  await a80Agregar(alta);
  const junto = await until(() => {
    const contenedor = campo(a80Alta(), "IP")?.parentElement;
    return contenedor && /IPv4/.test(contenedor.textContent) ? contenedor : null;
  }, "el aviso de IP inválida junto al campo IP");
  assert(junto, "el aviso no está junto al campo IP");
  assert(!envios.some(([op]) => op === "add" || op === "probe"), "mandó el alta con una IP imposible: " + JSON.stringify(envios));
}));

await test("sin contacto a los 10 s, el aviso sugiere probar otro tipo que no es el probado", () => a80Mock("dispositivos", [], async (lista, envios) => {
  const alta = a80Alta(); alta.open = true;
  await a80Elegir(campo(alta, "Tipo"), "tasmota");
  await escribir(campo(alta, "IP"), "127.0.0.9");
  await escribir(campo(alta, "Puerto"), "6053");
  await escribir(campo(alta, "Nombre"), "clima3");
  ALTA_ESPERA_MS = 0;
  await a80Agregar(alta);
  await until(() => /¿está prendido\?/.test($("[data-alta-estado]", a80Alta())?.textContent || ""), "el aviso de sin contacto");
  assert(/¿Es otro tipo de equipo\? Probá con Shelly\. En Tasmota/.test($("[data-alta-estado]", a80Alta())?.textContent || ""),
    "el aviso no sugiere probar otro tipo: " + ($("[data-alta-estado]", a80Alta())?.textContent || ""));
}));

await test("un equipo sin contacto tiene Corregir dirección, que reabre el alta con IP, puerto y tipo", () => a80Mock("dispositivos", [], async (lista, envios) => {
  const alta = a80Alta(); alta.open = true;
  await a80Elegir(campo(alta, "Tipo"), "shelly");
  await escribir(campo(alta, "IP"), "127.0.0.9");
  await escribir(campo(alta, "Puerto"), "6053");
  await escribir(campo(alta, "Nombre"), "clima3");
  // La ficha sin contacto sale de «Agregar sin contacto» (el alta normal no deja ficha si no contesta).
  $("details.alta-sin-contacto", alta).open = true;
  await clic($$("button", alta).find((b) => b.textContent === "Agregar sin contacto"));
  const corregir = await until(() => $$("#app button").find((b) => b.textContent === "Corregir dirección"), "el botón Corregir dirección");
  await clic(corregir);
  await until(() => campo(a80Alta(), "IP")?.value === "127.0.0.9", "el formulario con la IP del equipo");
  assert(campo(a80Alta(), "Puerto").value === "6053", "el puerto no quedó cargado: " + campo(a80Alta(), "Puerto").value);
  assert(campo(a80Alta(), "Tipo").value === "shelly", "el tipo no quedó cargado (no debe volver a Tasmota): " + campo(a80Alta(), "Tipo").value);
}));

// Quitar un equipo lista por nombre los ambientes y reglas que dependen de él (mismo criterio que referenciasDelEquipo).
await test("quitar lista por nombre el ambiente y la regla que dependen del equipo, y no los que no", () => {
  const rele = {
    id: "clima1", label: "Relé de la sala", driver: "esphome", kind: "clima", room: "cuarto",
    status: "confirmed", host: "192.0.2.20", port: 80, settings: [], seen: ["switch/Calefactor"],
    links: [{entity: "switch/Calefactor", key: "clima1/calefactor", role: "aire"}],
  };
  const controles = [
    {id: "aire-cuarto", name: "Aire de la sala", variable: "temp", enabled: true, source: {op: "average", points: ["otro"]}, targets: [], band: 1, outputs: [{role: "aire", direction: "lowers"}], pulse_s: 5, wait_s: 120},
    {id: "humedad-cuarto", name: "Humedad de la sala", variable: "rh", enabled: true, source: {op: "average", points: ["otro"]}, targets: [], band: 1, outputs: [{role: "deshumidificador", direction: "lowers"}], pulse_s: 5, wait_s: 120},
  ];
  const reglas = [
    {id: "calor-manana", name: "Calor de la mañana", enabled: true, when: {kind: "time", at: "07:00"}, if: [], do: [{kind: "switch", output: "clima1/calefactor", on: true, minutes: 5}]},
    {id: "luz-noche", name: "Luz de la noche", enabled: true, when: {kind: "time", at: "22:00"}, if: [], do: [{kind: "switch", output: "otro/luz", on: true, minutes: 5}]},
  ];
  // conEstado no sustituye las reglas: conGets las sirve y conEstado delega en él el resto de los GET.
  return conGets({rules: {rules: reglas}}, () => conEstado(() => {}, async () => {
    const card = $('[data-device-id="clima1"]');
    card.open = true;
    await clic($("[data-quitar-equipo]", card));
    const dependientes = await until(() => $("[data-quitar-dependientes]", card), "la lista de ambientes y reglas que dependen del equipo");
    const texto = dependientes.textContent;
    assert(texto.includes("Aire de la sala"), "no lista el ambiente que depende del equipo: " + texto);
    assert(texto.includes("Calor de la mañana"), "no lista la regla que depende del equipo: " + texto);
    assert(!texto.includes("Humedad de la sala") && !texto.includes("Luz de la noche"), "lista lo que no depende del equipo: " + texto);
  }, "dispositivos", {devices: {devices: [rele]}, controllers: {controllers: controles}}));
});
