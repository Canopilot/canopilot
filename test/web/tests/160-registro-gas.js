// T92 litros y tubo: Control › Ambiente › Gas de CO₂ muestra segundos y, con caudal, litros y kg; «Registrar tubo nuevo» sólo anota.
await test("Gas de CO₂: con caudal muestra litros, kg y días que quedan; el botón manda los pesos a co2/tube", () => conDiseno(async (fx) => {
  fx.data["co2/usage"] = {gas: true, flow_l_min: 2, today: {valve_s: 600, liters: 20}, tube: {since: Math.floor(Date.now() / 1000) - 5 * 86400,
    valve_s: 3600, liters: 120, kg: 0.2208, weight_kg: 14, content_kg: 10, days_left: 36.4}};
  await abrir("controladores", true);
  const tarjeta = await until(() => { const c = $("[data-gas]"); return c && !c.hidden ? c : null; }, "la tarjeta de gas");
  assert(/20\s*L/.test($("[data-gas-hoy]", tarjeta).textContent), "falta el litro de hoy: " + $("[data-gas-hoy]", tarjeta).textContent);
  const tubo = $("[data-gas-tubo]", tarjeta).textContent;
  assert(/120\s*L/.test(tubo) && /0,22\s*kg/.test(tubo), "falta litros o kg del tubo: " + tubo);
  assert(/36/.test($("[data-gas-quedan]", tarjeta).textContent), "faltan los días que quedan");
  await escribir(campo(tarjeta, "Peso del tubo (kg, opcional)"), 15);
  await escribir(campo(tarjeta, "Contenido (kg, opcional)"), 10);
  await clic($$("button", tarjeta).find((b) => b.textContent === "Registrar tubo nuevo"));
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "co2/tube"), "el POST co2/tube");
  assert(pedido.body.weight_kg === 15 && pedido.body.content_kg === 10, "cuerpo inesperado: " + JSON.stringify(pedido.body));
}));

await test("Gas de CO₂: sin caudal sólo hay segundos y un aviso; sin gas no hay tarjeta", () => conDiseno(async (fx) => {
  fx.data["co2/usage"] = {gas: true, flow_l_min: null, today: {valve_s: 90, liters: null}, tube: null};
  await abrir("controladores", true);
  const tarjeta = await until(() => { const c = $("[data-gas]"); return c && !c.hidden ? c : null; }, "la tarjeta de gas");
  const hoy = $("[data-gas-hoy]", tarjeta).textContent;
  assert(/Hoy/.test(hoy) && !/ L\b/.test(hoy.replace(/\u00a0/g, " ")), "muestra litros sin caudal: " + hoy);
  assert(!$("[data-gas-quedan]", tarjeta), "muestra días que quedan sin tubo");
  fx.data["co2/usage"] = {gas: false, flow_l_min: null, today: {valve_s: 0, liters: null}, tube: null};
  await abrir("controladores", true);
  await until(() => $("[data-medicion]"), "la pantalla de control");
  assert($("[data-gas]").hidden, "muestra la tarjeta sin gas");
}));
