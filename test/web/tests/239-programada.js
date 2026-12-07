  // Decisión del dueño (parte 3): el master publica si la zona se programó alguna vez (programmed) y la web lo lee. Una zona
  // guardada apagada con el bloque de fábrica conserva su programa; una nunca programada arranca en blanco y no es origen de Copiar.
  await test("C9 programa: guardada apagada con el bloque de fábrica conserva su programa; la nunca programada arranca en blanco y no se copia", () => conRiego(async (fx) => {
    const fabrica = {enabled: false, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 4, amount: 120, start_min: 120, every_min: 120}]};
    fx.data["irrigation/programs"] = {zones: [{zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, programmed: true,
      blocks: [{count: 2, amount: 35, start_min: 0, every_min: 60}]}, {zone: 2, ...fabrica, programmed: true},
      {zone: 3, ...fabrica, programmed: false}, {zone: 4, ...fabrica, programmed: false}]};
    const riego = fx.data.devices.devices[0];
    for (const z of [3, 4]) {
      fx.data.state.outputs.push({...fx.data.state.outputs[2], key: "riego/zona" + z});
      riego.seen.push("switch/Zona " + z);
      riego.links.push({entity: "switch/Zona " + z, key: "riego/zona" + z, role: "zona" + z});
    }
    await abrir("riego-config");
    await until(() => $('[data-zona="4"]'), "las cuatro zonas");
    const campos = (n) => {
      const zona = $('[data-zona="' + n + '"]');
      $("details.editor", zona).open = true;
      return ["amount", "count", "start_min", "every_min"].map((k) => $('[data-campo="block:0:' + k + '"]', zona)?.value);
    };
    const z2 = campos(2), z3 = campos(3);
    assert(z2.every((v) => v !== "" && v !== undefined), "la zona guardada apagada de fábrica quedó en blanco: " + z2.join(", "));
    assert(z3.every((v) => v === ""), "la zona nunca programada trae valores: " + z3.join(", "));
    const origenes = $$('select[aria-label="Zona de origen"] option', $('[data-zona="3"]')).map((o) => o.value);
    assert(origenes.join() === "1,2", "Copiar programa ofrece como origen: " + origenes.join());
  }));
