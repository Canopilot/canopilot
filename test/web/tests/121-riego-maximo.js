// Un máximo confirmado en 0 nunca anuncia un minuto disponible.
// Los máximos positivos se comparten por equipo, y el cebado consume parte del tope.
await test("máximo 0 no ofrece una cantidad en Configurar ni en Ahora", () => conRiego(async (fx) => {
  fx.data.devices.devices[0].settings = [zonaMax(0)];
  fx.data.state.irrigation = {running: false, today: [], next: []};
  await abrir("riego-config", true);
  for (const n of [1, 2]) {
    const tarjeta = await until(() => $(`[data-zona='${n}']`), "zona " + n);
    const boton = $$("button", tarjeta).find((b) => /^Regar(?: |$)/.test(b.textContent));
    assert(boton?.disabled && boton.textContent === "Regar", "ofrece una cantidad con máximo 0: " + boton?.textContent);
    assert(/Compartido por todas las zonas de/.test(tarjeta.textContent), "falta el alcance del máximo");
  }
  await abrir("riego", true);
  const ahora = await until(() => $('[data-riego="ahora"]'), "Ahora");
  const zona = $("[data-zona-riego]", ahora);
  zona.value = "1";
  zona.dispatchEvent(new Event("change", {bubbles: true}));
  const boton = $("button.regar-ya", ahora);
  assert(boton.disabled && boton.textContent === "Regar", "Ahora anuncia una cantidad con máximo 0");
  boton.click();
  assert(!fx.llamadas.some((l) => l.path === "irrigate"), "se pidió riego con máximo 0");
}));

await test("Regar descuenta cebado y pide sólo lo disponible", () => conRiego(async (fx) => {
  fx.data.devices.devices[0].settings = [zonaMax(30)];
  fx.data.state.irrigation = {running: false, today: [], next: []};
  fx.leer = async (path) => path === "irrigation/programs" ? fx.json({zones: [{zone: 1, enabled: false, unit: "s", flow_ml_min: 60, prime_s: 10,
    blocks: [{count: 1, amount: 20, start_min: 60, every_min: 60}]}]}) : null;
  await abrir("riego-config", true);
  const tarjeta = await until(() => $('[data-zona="1"]'), "zona con cebado");
  const boton = $$("button", tarjeta).find((b) => /^Regar(?: |$)/.test(b.textContent));
  assert(boton && !boton.disabled && /20/.test(boton.textContent) && !/1 min/.test(boton.textContent), "no ofrece los 20 s disponibles: " + boton?.textContent);
  await clic(boton);
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "irrigate"), "riego limitado");
  assert(pedido.body.zone === 1 && pedido.body.seconds === 20, "pidió más que el máximo menos cebado: " + JSON.stringify(pedido.body));
}));

await test("cantidad manual sobre el máximo no se ofrece", () => conRiego(async (fx) => {
  fx.data.devices.devices[0].settings = [zonaMax(30)];
  fx.data.state.irrigation = {running: false, today: [], next: []};
  await abrir("riego", true);
  const ahora = await until(() => $('[data-riego="ahora"]'), "Ahora con tope");
  const zona = $("[data-zona-riego]", ahora);
  zona.value = "1";
  zona.dispatchEvent(new Event("change", {bubbles: true}));
  const cant = $("input[type=number]", ahora), boton = $("button.regar-ya", ahora);
  await escribir(cant, "1");
  assert(Number(cant.max) === 0.5 && boton.disabled && boton.textContent === "Regar", "ofrece un minuto con tope de 30 s");
  await escribir(cant, "0.5");
  assert(!boton.disabled && /0.5/.test(boton.textContent), "bloquea el máximo permitido");
}));
