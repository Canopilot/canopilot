  await test("salidas: la revisión avisa Zona 1 duplicada en dos equipos", async () => {
    const riego = {
      id: "riego61", label: "Riego principal", driver: "esphome", kind: "riego", room: "cuarto",
      status: "confirmed", host: "192.0.2.61", port: 80, settings: [], seen: ["switch/Válvula 1"],
      links: [{entity: "switch/Válvula 1", key: "riego61/zona1", role: "zona1"}],
    };
    const otro = {
      ...riego, id: "otro61", label: "Riego auxiliar", host: "192.0.2.62", seen: ["switch/Válvula 2"],
      links: [{entity: "switch/Válvula 2", key: "otro61/zona1", role: "zona1"}],
    };
    await conEstado((fx) => { fx.outputs = []; }, async () => {
      const tarjeta = $('[data-device-id="riego61"]');
      tarjeta.open = true;
      await clic($("[data-configurar-salidas]", tarjeta));
      await clic($("[data-revisar]", tarjeta));
      const aviso = $('[data-revision-duplicada="zona1"]', tarjeta)?.textContent || "";
      assert(aviso.includes("Zona 1") && aviso.includes("Válvula 1") && aviso.includes("Riego auxiliar") && aviso.includes("Válvula 2"),
        "falta identificar los dos bornes que tienen la misma función");
      assert(!$("[data-guardar-salidas]", tarjeta).disabled, "el conflicto impidió guardar");
    }, "dispositivos", {devices: {devices: [riego, otro]}});
  });
