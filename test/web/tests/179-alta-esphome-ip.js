await test("con equipos en la lista el alta arranca en ESPHome", async () => {
  const clima = {
    id: "climaliv4", label: "Clima", driver: "esphome", kind: "clima", status: "confirmed",
    host: "192.0.2.72", port: 80, settings: [], seen: [], links: [],
  };
  await conEstado(() => {}, async () => {
    const tipo = campo($("details.alta-editor"), "Tipo");
    assert(tipo && tipo.value === "esphome", "el alta no arrancó en ESPHome: " + (tipo && tipo.value));
  }, "dispositivos", {devices: {devices: [clima]}});
});

await test("un ESPHome que no contesta no sugiere Shelly ni Tasmota, y el campo se llama IP", async () => {
  await abrir("dispositivos", true);
  const alta = $("details.alta-editor");
  alta.open = true;
  const tipo = campo(alta, "Tipo");
  await elegir(tipo, "esphome");
  await escribir(campo(alta, "IP"), "192.0.2.73");
  const espera = ALTA_ESPERA_MS;
  ALTA_ESPERA_MS = 0;
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/devices/probe") && o && o.method === "POST")
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    if (url.endsWith("/cp/api/devices"))
      return Promise.resolve(new Response(JSON.stringify({devices: []}), {status: 200, headers: {"Content-Type": "application/json"}}));
    return f0(u, o);
  };
  try {
    await clic($$("button", alta).find((b) => b.textContent === "Agregar"));
    const aviso = await until(() => {
      const el = $("[data-alta-estado]", alta);
      return el && /No responde/.test(el.textContent) ? el : null;
    }, "el aviso de sin contacto");
    assert(!/Shelly o Tasmota/.test(aviso.textContent), "sugirió otro tipo: " + aviso.textContent);
    assert(campo(alta, "IP") && !campo(alta, "Host"), "el campo de la dirección no se llama IP");
  } finally {
    ALTA_ESPERA_MS = espera;
    window.fetch = f0;
  }
});

await test("la conexión del equipo dice IP, no Host", async () => {
  const clima = {
    id: "climaliv4b", label: "Clima", driver: "esphome", kind: "clima", status: "confirmed",
    host: "192.0.2.74", port: 80, settings: [], seen: [], links: [], user: "", auth: false,
  };
  await conEstado(() => {}, async () => {
    const card = $('[data-device-id="climaliv4b"]');
    const conexion = $("details.conexion-equipo", card);
    assert(conexion, "falta la conexión");
    conexion.open = true;
    assert(campo(conexion, "IP") && !campo(card, "Host"), "la conexión sigue diciendo Host");
  }, "dispositivos", {devices: {devices: [clima]}});
});
