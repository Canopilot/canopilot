  const salida60 = (entity, key, extra = {}) => ({entity, key: "prueba60/" + key, ...extra});
  const equipo60 = (links, extra = {}) => ({id: "prueba60", label: "Prueba", driver: "esphome", kind: "potencia",
    status: "confirmed", host: "192.0.2.60", port: 80, seen: links.map((l) => l.entity), links, settings: [], ...extra});
  const verEquipo60 = async (d, fn) => conEstado((fx) => {
    fx.outputs = d.links.map((l) => ({key: l.key, on: true, observed: true, owner: "", cause: ""}));
  }, async () => {
    const tarjeta = await until(() => $('[data-device-id="prueba60"]'), "ficha de prueba");
    tarjeta.open = true;
    await fn(tarjeta);
  }, "dispositivos", {devices: {devices: [d]}});

  await test("salidas: un inventario nuevo quita la desaparecida de Estado y del asistente", async () => {
    const d = equipo60([salida60("light/Luces dim", "vieja", {role: "luz", present: false}),
      salida60("switch/Lámparas", "alimentacion", {present: true})], {
      seen: ["switch/Lámparas", "switch/Salida 8"],
      inventory: {known: true, collecting: false, missing: ["light/Luces dim"], added: ["switch/Salida 8"]},
    });
    await conEstado((fx) => {
      fx.outputs = d.links.map(({key}) => ({key, on: false, observed: false, owner: "", cause: ""}));
    }, async () => {
      const aviso = $("[data-firmware-outputs]");
      assert(aviso?.textContent.includes("1 salida ya no existe") && aviso.textContent.includes("1 es nueva"), "falta el recuento en Estado");
      assert(!$('[data-salida="prueba60/vieja"]'), "Estado ofrece la salida huérfana");
      await clic($("a", aviso));
      await until(() => $('[data-editor-salidas]:not([hidden])'), "asistente de reasignación");
      assert(!$('[data-editor-fila="light/Luces dim"]') && $('[data-editor-fila="switch/Salida 8"]'), "el asistente mezcló inventarios");
    }, "estado", {devices: {devices: [d]}});
  });

  await test("salidas: un Tasmota muestra sólo sus salidas disponibles, con estado y aviso de corte", async () => {
    const usar = salida60("POWER1", "humedad", {role: "humidificador"});
    const ignorar = salida60("POWER2", "sin_uso", {no_use: true, label: "Libre"});
    await verEquipo60(equipo60([usar, ignorar], {driver: "tasmota"}), async (d) => {
      const fila = $('[data-output-key="prueba60/humedad"]', d);
      assert(fila?.textContent.includes("ON") && !d.textContent.includes("Sin señales enlazadas"), "no muestra la salida reportada");
      assert(!$('[data-output-key="prueba60/sin_uso"]', d), "No la uso siguió con botones");
      await clic($("[data-configurar-salidas]", d));
      assert($('[data-master-off]', d)?.textContent.includes("queda como está"), "falta el comportamiento de corte");
      assert($('[data-salida="POWER2"]', d).value === OPCION_NO_USO, "no reabre la exclusión");
      await abrir("estado");
      assert($("[data-outputs-no-backup]")?.textContent.includes("Prueba"), "Estado no identifica el equipo sin respaldo de humedad");
    });
  });

  // Aire ya no va en un relé: el rol repetido del ensayo es el deshumidificador.
  await test("salidas: la revisión avisa dos deshumidificadores y permite guardar, y el OFF nombra el borne", async () => {
    const l1 = salida60("switch/Canal 1", "primera", {role: "deshumidificador"});
    const l2 = salida60("switch/Canal 2", "segunda", {role: "deshumidificador"});
    await verEquipo60(equipo60([l1, l2]), async (d) => {
      const off = $('[data-output-key="prueba60/segunda"] [data-modo="OFF"]', d);
      assert(off?.textContent === "OFF" && off.getAttribute("aria-label").includes("Canal 2"), "OFF no identifica la salida");
      await clic($("[data-configurar-salidas]", d));
      await clic($("[data-revisar]", d));
      const aviso = $("[data-revision-duplicada]", d);
      assert(aviso?.textContent.includes("Deshumidificador") && aviso.textContent.includes("Canal 1") && aviso.textContent.includes("Canal 2"), "falta el aviso previo");
      assert(!$("[data-guardar-salidas]", d).disabled, "el aviso impidió seguir");
    });
  });

  await test("salidas: un climate no ofrece Luz como función", async () => {
    await verEquipo60(equipo60([salida60("climate/Aire", "aire", {role: "aire"})]), async (d) => {
      await clic($("[data-configurar-salidas]", d));
      assert(!$('[data-salida="climate/Aire"] option[value="luz"]', d), "sugiere Luz para el aire");
    });
  });

  await test("salidas: revisar una tarea con salida perdida pide elegir la sustituta", async () => {
    const d = equipo60([salida60("switch/Sustituta", "sustituta", {role: "ventilador"})]);
    const task = {id: "pausa60", name: "Pausa circulación", path: "manual",
      body: {output: "prueba60/ausente", on: false, minutes: 10}, review: true};
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/tasks") ? Promise.resolve(new Response(JSON.stringify({tasks: [task]}))) : f0(u, o);
    try {
      await conEstado((fx) => { fx.outputs = [{key: d.links[0].key}]; }, async () => {
        await abrir("control/tareas");
        const revisar = await until(() => $$('[data-task-id="pausa60"] button').find((b) => b.textContent === "Revisar"), "Revisar en Control › Tareas");
        await clic(revisar);
        const sel = await until(() => $(".tareas-editor [data-task-replacement]"), "selector de salida sustituta");
        assert(sel.value === "" && [...sel.options].some((o) => o.value === d.links[0].key), "la selección sustituta debe ser explícita");
      }, "estado", {devices: {devices: [d]}});
    } finally { window.fetch = f0; }
  });

  await test("salidas: reincorporar ofrece un borrador con el cableado todavía reportado", async () => {
    const d = equipo60([], {status: "new", seen: ["switch/Canal 1"], restore_outputs: [{id: "anterior", kind: "potencia", links: [
      salida60("switch/Canal 1", "actual", {role: "extractor"}),
      salida60("switch/Vieja", "vieja", {role: "aire"}),
    ]}]});
    await verEquipo60(d, async (card) => {
      const oferta = $('[data-restore-output-offer]:not([hidden])', card);
      assert(oferta?.textContent.includes("Este equipo estuvo antes"), "falta la oferta de restauración");
      await clic($("button", oferta));
      assert($('[data-salida="switch/Canal 1"]', card)?.value === "extractor", "no restauró la función en el borrador");
      assert(!$('[data-editor-fila="switch/Vieja"]', card), "ofreció un borne que el equipo no reportó");
      assert($('[data-editor-salidas]:not([hidden])', card), "el borrador no quedó para revisar");
    });
  });
