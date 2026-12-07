await test("la revisión de salidas no imprime null arriba de Guardar", async () => {
  const pot = {
    id: "potliv2", label: "Potencia", name: "potliv2", driver: "esphome", kind: "potencia", room: "cuarto",
    status: "confirmed", host: "192.0.2.70", port: 80, settings: [], user: "", auth: false,
    seen: ["switch/Salida 1"], links: [], inventory: {missing: []},
  };
  await conEstado(() => {}, async () => {
    const tarjeta = $('[data-device-id="potliv2"]');
    tarjeta.open = true;
    const pregunta = $("[data-pregunta-familia]", tarjeta);
    if (pregunta && !pregunta.hidden) await clic($("[data-familia=potencia]", pregunta));
    await clic($("[data-configurar-salidas]", tarjeta));
    await elegir($('[data-salida="switch/Salida 1"]', tarjeta), "extractor");
    await clic($("[data-revisar]", tarjeta));
    const guardar = $("[data-guardar-salidas]", tarjeta);
    assert(guardar, "no llegó a Guardar salidas");
    const paso = guardar.parentElement.parentElement;
    const nulo = [...paso.childNodes].some((n) => n.nodeType === Node.TEXT_NODE && n.data.trim() === "null");
    assert(!nulo, "la revisión imprime el texto null arriba de Guardar");
  }, "dispositivos", {devices: {devices: [pot]}});
});
