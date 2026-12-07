await test("la confirmación sin tildar recibe el foco", async () => {
  const pot = {
    id: "potliv3", label: "Potencia", name: "potliv3", driver: "esphome", kind: "potencia", room: "cuarto",
    status: "confirmed", host: "192.0.2.71", port: 80, settings: [], user: "", auth: false,
    seen: ["switch/Salida 1"], links: [], inventory: {missing: []},
  };
  await conEstado(() => {}, async () => {
    const tarjeta = $('[data-device-id="potliv3"]');
    tarjeta.open = true;
    const pregunta = $("[data-pregunta-familia]", tarjeta);
    if (pregunta && !pregunta.hidden) await clic($("[data-familia=potencia]", pregunta));
    await clic($("[data-configurar-salidas]", tarjeta));
    await elegir($('[data-salida="switch/Salida 1"]', tarjeta), "calefactor");
    await clic($("[data-revisar]", tarjeta));
    const casilla = await until(() => $("[data-confirma-conexion]", tarjeta), "la casilla del calefactor");
    const foco = document.activeElement;
    assert(foco === casilla, "el foco quedó en " + (foco ? foco.tagName + (foco.id ? "#" + foco.id : "") : "nada"));
    const r = casilla.getBoundingClientRect();
    assert(r.top >= 0 && r.bottom <= innerHeight, "la casilla quedó fuera de la pantalla");
  }, "dispositivos", {devices: {devices: [pot]}});
});
