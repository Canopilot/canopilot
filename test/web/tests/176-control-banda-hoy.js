// Control: «En banda hoy» sigue los conteos del master en su lugar, sin rearmar la tarjeta ni el editor abierto.

await test("control: «En banda hoy» se refresca sin rearmar el editor", async () => {
  const ctrls = {controllers: [{id: "hr", name: "Humedad", variable: "rh", enabled: true, source: {op: "average", points: []}, band: 10,
    outputs: [{role: "deshumidificador", direction: "lowers"}], targets: [], today: {day_in: 300, day_total: 600, night_in: 0, night_total: 0}}]};
  const d0 = Date.now;
  try {
    await conEstado((fx) => { fx.light.state = "on"; }, async () => {
      const card = await until(() => $('[data-control="hr"]'), "la tarjeta del ambiente");
      assert(/50\s*%/.test($("[data-en-banda]", card)?.textContent), "no arranca en 50 %: " + $("[data-en-banda]", card)?.textContent);
      const editor = $("details.editor", card);
      editor.open = true;
      ctrls.controllers[0].today = {day_in: 540, day_total: 600, night_in: 0, night_total: 0};
      Date.now = () => d0() + 120000;  // pasó el minuto entre pedidos de conteo
      await until(() => /90\s*%/.test($("[data-en-banda]", card)?.textContent), "que suba a 90 %", 12000);
      assert(card.isConnected && $("details.editor", card) === editor && editor.open, "rearmó la tarjeta o cerró el editor");
    }, "control", {controllers: ctrls});
  } finally { Date.now = d0; }
});

await test("control: el CO₂ de noche muestra su objetivo de día con el sol", async () => {
  const ctrls = {controllers: [{id: "co2", name: "CO₂", variable: "co2", enabled: true, source: {op: "average", points: []}, band: 100,
    outputs: [{role: "co2_valvula", direction: "raises"}], targets: [{phase: "prueba", day: 1000}]}]};
  await conEstado((fx) => { fx.light.state = "off"; fx.phase = "prueba"; }, async () => {
    const obj = await until(() => $('[data-control="co2"] .control-objetivo'), "el objetivo del CO₂");
    assert(/ de día/.test(obj.textContent) && !/ de noche/.test(obj.textContent), "el objetivo de día del CO₂ salió de noche: " + obj.textContent);
    assert(/día/.test($('[data-control="co2"]').textContent) && !/fijo, noche/.test($('[data-control="co2"]').textContent), "el resumen dice noche: " + $('[data-control="co2"]').textContent);
  }, "control", {controllers: ctrls, phases: {phases: [{name: "prueba", day: {temp: 25}, night: {temp: 22}}]}});
});

await test("estado: una sola hora, la de la barra de la fase", async () => {
  await abrir("estado");
  const marca = await until(() => $(".cycle-now"), "la marca de la hora en la barra");
  // La marca ya no repite la hora: la hora queda una sola vez, arriba, en #hora.
  assert(!marca.textContent, "la marca repite la hora: " + marca.textContent);
  await until(() => !$("#hora").hidden && /\d\d:\d\d/.test($("#hora").textContent), "la hora de arriba sigue a la vista en Estado");
});
