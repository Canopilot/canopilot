// El objetivo de CO₂ va una sola vez (en el pie). El nombre del control se escribe con el subíndice.
await test("estado: el objetivo de CO2 figura una sola vez y el nombre lleva subindice", async () => {
  const cfg = {controllers: []};
  await conEstado((fx) => {
    sinCo2(fx);
    fx.light.state = "on";
    fx.sensors.push({key: "clima/co2", value: 650, age_s: 2});
    fx.controllers.push(co2Vivo({name: "CO2 de flor", target: 1000}));
    cfg.controllers = [{id: "gas", name: "CO2 de flor", variable: "co2", targets: []}];
  }, async () => {
    const m = await until(() => $(".metric.co2"), "la metrica de CO2");
    const veces = m.innerText.split("1000").length - 1;
    assert(veces === 1, "el objetivo aparece " + veces + " veces: " + m.innerText);
    // Opción B: el nombre del ambiente no va en la tarjeta; se llega con el lápiz.
    assert($(".editar-objetivo", m)?.getAttribute("href") === "#control/ambiente/gas", "falta el lápiz al ambiente");
    assert(!m.innerText.includes("CO2"), "quedo CO2 sin subindice: " + m.innerText);
  }, "estado", {controllers: cfg});
});

await test("estado: CO2 sin nombre no repite el objetivo como Ambiente", async () => {
  await conEstado((fx) => {
    sinCo2(fx);
    fx.light.state = "on";
    fx.sensors.push({key: "clima/co2", value: 650, age_s: 2});
    fx.controllers.push(co2Vivo({target: 1000}));
  }, async () => {
    const m = await until(() => $(".metric.co2"), "la metrica de CO2");
    const veces = m.innerText.split("1000").length - 1;
    assert(veces === 1, "el objetivo aparece " + veces + " veces: " + m.innerText);
    assert(!$(".nombre-control", m), "sin nombre igual armo una linea de control");
    assert(!/Ambiente/.test(m.innerText), "repitio el objetivo como Ambiente: " + m.innerText);
  });
});
