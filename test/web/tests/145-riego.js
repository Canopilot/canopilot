// Riego sin confirmación de fin del nodo, y límite de riego perdido.
// Se muestra «interrumpido · efectivo incierto (≤ 29 s)», nunca «hecho», y no suma como agua dada.
await test("Hoy: sin confirmación de fin el riego queda interrumpido, efectivo incierto, y no suma", () => conEstado((fx) => {
  fx.irrigation = {...fx.irrigation, running: false, confirmed: true, today_zones: [], next: [], today: [
    {zone: 1, at: "10:00", s: 120, effective_s: null, effective_ml: null, effective_max_s: 29, uncertain: true, estimated: true,
      interrupted: true, completed: false, origin: "manual"}
  ]};
}, async () => {
  const hoy = await until(() => $('[data-hoy-zona="1"]'), "Hoy");
  assert(/interrumpido · efectivo incierto \(≤ 29\s+s\)/.test(hoy.textContent), "falta el rótulo del efectivo incierto: " + hoy.textContent);
  assert(!/hecho/i.test(hoy.textContent), "lo marcó hecho: " + hoy.textContent);
  assert(!/efectivo 120/.test(hoy.textContent) && /sin dato efectivo/.test(hoy.textContent), "lo contó como efectivo: " + hoy.textContent);
  assert(!/total (estimado|efectivo)/.test(hoy.textContent), "sumó como agua dada: " + hoy.textContent);
}, "riego"));

await test("Hoy: el incierto no entra en el total de la zona y el confirmado sí", () => conEstado((fx) => {
  fx.irrigation = {...fx.irrigation, running: false, confirmed: true, today_zones: [], next: [], today: [
    {zone: 1, at: "09:00", s: 60, effective_s: 60, effective_ml: null, estimated: true, completed: true, origin: "manual"},
    {zone: 1, at: "10:00", s: 120, effective_s: null, effective_ml: null, effective_max_s: 29, uncertain: true, estimated: true,
      interrupted: true, completed: false, origin: "manual"}
  ]};
}, async () => {
  const hoy = await until(() => $('[data-hoy-zona="1"]'), "Hoy");
  assert(/total estimado 60\s+s/.test(hoy.textContent) && !/total estimado 1[0-9][0-9]/.test(hoy.textContent), "total mal: " + hoy.textContent);
  assert(/hecho/i.test(hoy.textContent) && /efectivo incierto \(≤ 29\s+s\)/.test(hoy.textContent), "faltan los dos estados: " + hoy.textContent);
}, "riego"));

await test("el equipo reporta 0 y el master tenía otro valor: aviso rojo «El riego perdió su límite»", () => conRiego(async (fx) => {
  fx.leer = async (path) => (path === "irrigation/programs"
    ? fx.json({zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 40, prime_s: 0, blocks: [{count: 4, amount: 120, start_min: 120, every_min: 120}]}]})
    : null);
  fx.data.state.irrigation = {today: [], next: []};
  fx.data.devices.devices[0].settings = [zonaMax(0)];
  fx.data.devices.devices[0].zone_max_configured_s = 120;
  await abrir("riego-config", true);
  const aviso = await until(() => $('[data-riego="zonas"] [data-limite-perdido]'), "el aviso rojo del límite perdido");
  assert(aviso.classList.contains("error") && aviso.classList.contains("notice"), "no es un aviso rojo: " + aviso.className);
  assert(/El riego perdió su límite/.test(aviso.textContent) && /2\s+min\s+00\s+s/.test(aviso.textContent), "texto: " + aviso.textContent);
  assert(!$("a", aviso), "el aviso no lleva enlace de texto");
}));

await test("sin máximo pedido, o con el límite reportado, no hay aviso de límite perdido", async () => {
  for (const caso of [{reportado: 0, pedido: undefined}, {reportado: 120, pedido: 120}]) {
    await conRiego(async (fx) => {
      fx.leer = async (path) => (path === "irrigation/programs"
        ? fx.json({zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 40, prime_s: 0, blocks: [{count: 4, amount: 60, start_min: 120, every_min: 120}]}]})
        : null);
      fx.data.state.irrigation = {today: [], next: []};
      fx.data.devices.devices[0].settings = [zonaMax(caso.reportado)];
      if (caso.pedido !== undefined) fx.data.devices.devices[0].zone_max_configured_s = caso.pedido;
      await abrir("riego-config", true);
      await until(() => $('[data-riego="zonas"]'), "zonas");
      assert(!$("[data-limite-perdido]"), "aviso de límite perdido sin motivo: " + JSON.stringify(caso));
    });
  }
});
