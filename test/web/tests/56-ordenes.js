await test("órdenes: pedido manual y reporte se distinguen en Estado y Equipos", async () => {
  const key = "prueba/extractor";
  const devices = {devices: [{id: "prueba", host: "127.0.0.1", port: 80, driver: "esphome", status: "confirmed", seen: [], settings: [], links: [{entity: "switch/extractor", key, role: "extractor"}]}]};
  for (const pantalla of ["estado", "dispositivos"]) await conEstado((s) => {
    s.devices = {total: 1, new: 0, silent: []};
    s.outputs = [{key, on: true, observed: false, owner: "manual", manual: true,
      manual_cmd: {on: true}, manual_remaining_s: 120, reported: {on: false, on_age_s: 7}}];
  }, async (s) => {
    const fila = () => $(`[data-key="${key}"], [data-output-key="${key}"]`);
    assert(/Pedido ON/.test(fila().textContent) && /Último estado OFF.*7/.test(fila().textContent), fila().textContent);
    assert(!/Orden confirmada/.test(fila().textContent), "el pedido se mostró como confirmado");
    s.devices.silent = ["prueba"];
    await until(() => /Sin respuesta/.test(fila().textContent), "sin respuesta del equipo", 12000);
    assert(/cuando vuelva.*sigue vigente/i.test(fila().textContent), fila().textContent);
    s.devices.silent = [];
    s.outputs[0].observed = s.outputs[0].reported.on = true;
    s.outputs[0].reported.on_age_s = 0;
    await until(() => /Orden confirmada/.test(fila().textContent) && !/Pedido ON/.test(fila().textContent), "confirmación del equipo", 12000);
  }, pantalla, {devices});
});

await test("órdenes: frescura separa master de equipos y un corte bloquea Fumigar", async () => {
  await conAtajos(async ({state, posts}) => {
    state.devices = {total: 2, new: 0, silent: ["clima"]};
    await abrir("estado");
    assert(/^clima sin respuesta$/i.test($("#frescura").textContent) && $("#frescura").classList.contains("bad") && /Master responde/.test($("#frescura").title), $("#frescura").textContent + " | " + $("#frescura").title);
    const f0 = window.fetch, boton = () => $('[data-shortcut="fumigar"]');
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? Promise.reject(new TypeError("Corte simulado")) : f0(u, o);
    try {
      await until(() => boton()?.disabled, "Fumigar no disponible durante el corte", 10000);
      assert(/master no responde/i.test(boton().title), boton().title);
      await clic(boton());
      assert(posts.length === 0, "salió una orden durante el corte");
    } finally { window.fetch = f0; }
    await until(() => !boton().disabled, "Fumigar vuelve al recuperar conexión", 10000);
  });
});
