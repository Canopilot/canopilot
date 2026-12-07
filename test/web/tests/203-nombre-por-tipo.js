  // Un ESPHome agregado por IP sin nombre escrito entra con el nombre de su tipo, que el nodo dice
  // en GET /cp/node («project»), y no como «Equipo N». Corre contra el master del sim: «candidato» es un Clima sin
  // registrar en el puerto base+5. El firmware viejo, sin «project», lo fija test_alta_sonda.cpp.
  await test("alta: un equipo agregado por IP sin nombre entra con el nombre de su tipo («Clima N»), no «Equipo N»", async () => {
    const antes = (await get("devices")).devices, ids = antes.map((d) => d.id);
    const candidato = antes.find((d) => d.id === "clima1").port + 5;
    let n = 1;
    while (antes.some((d) => d.id === "clima" + n || d.label === "Clima " + n)) n++;
    try {
      await abrir("dispositivos", true);
      const alta = $("#app details.alta-editor");
      alta.open = true;
      const tipo = campo(alta, "Tipo");
      tipo.value = "esphome"; tipo.dispatchEvent(new Event("change", {bubbles: true}));
      await escribir(campo(alta, "IP"), "127.0.0.1");
      await escribir(campo(alta, "Puerto"), String(candidato));
      assert(!campo(alta, "Nombre").value, "el campo Nombre no quedó vacío");
      await clic($$("button", alta).find((b) => b.textContent.trim() === "Agregar"));
      const ficha = await until(() => $$("#app [data-device-id]").find((c) => !ids.includes(c.dataset.deviceId)), "la ficha del equipo que contestó", 30000);
      assert(ficha.dataset.deviceId === "clima" + n, "no entró con el id de su tipo: " + ficha.dataset.deviceId);
      const titulo = ($("h2", ficha) || $("summary", ficha)).textContent;
      assert(titulo.includes("Clima " + n) && !/Equipo/.test(titulo), "la ficha no se llama por su tipo: " + titulo);
      const d = (await get("devices")).devices.find((x) => x.id === "clima" + n);
      assert(d && d.label === "Clima " + n, "el nombre guardado no es el de su tipo: " + JSON.stringify(d && [d.id, d.label]));
    } finally {
      for (const d of (await get("devices")).devices) if (!ids.includes(d.id)) await post("devices/remove", {id: d.id});
    }
  });
