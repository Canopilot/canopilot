  // ---- alta de equipo. Una IP imposible no sale; sin contacto el aviso dice qué mirar, muestra IP:puerto, deja quitar el equipo y no se confirma ----
  // Usa a80Mock / a80Alta / a80Agregar de 80-alta-camino.js (el mismo archivo concatenado).
  await test("alta: una IP imposible como 300.1.1.9 no se manda", () => a80Mock("dispositivos", [], async (lista, envios) => {
    const alta = a80Alta(); alta.open = true;
    await escribir(campo(alta, "IP"), "300.1.1.9");
    await a80Agregar(alta);
    await until(() => /IPv4/.test(document.body.textContent), "el aviso de IP inválida");
    assert(!envios.some(([op]) => op === "add" || op === "probe"), "mandó el alta con una IP imposible: " + JSON.stringify(envios));
  }));

  // el alta normal no deja ficha si el equipo no contesta, así que no hay nada que quitar.
  await test("alta: sin contacto, el aviso dice qué mirar con IP:puerto y no deja ninguna ficha", () => a80Mock("dispositivos", [], async (lista, envios) => {
    const alta = a80Alta(); alta.open = true;
    await escribir(campo(alta, "IP"), "127.0.0.9");
    await escribir(campo(alta, "Puerto"), "6053");
    await escribir(campo(alta, "Nombre"), "clima3");
    ALTA_ESPERA_MS = 0;
    await a80Agregar(alta);
    await until(() => /No responde en 127\.0\.0\.9:6053: revisá IP y puerto/.test($("[data-alta-estado]", a80Alta())?.textContent || "") && /¿está prendido\?/.test($("[data-alta-estado]", a80Alta())?.textContent || ""), "el aviso de sin contacto con la pregunta");
    await sleep(50);
    assert(!tarjeta("clima3") && !lista.length, "quedó una ficha del equipo que no contestó");
    assert(!envios.some(([op]) => op === "add" || op === "remove"), "el alta normal agregó o quitó fichas: " + JSON.stringify(envios));
  }));

  // la ficha sin contacto sale de «Agregar sin contacto» y no ofrece darla de alta hasta que conteste.
  await test("alta: un equipo sin contacto no se da de alta hasta que conteste", () => a80Mock("dispositivos", [], async (lista, envios) => {
    const alta = a80Alta(); alta.open = true;
    await escribir(campo(alta, "IP"), "127.0.0.9");
    await escribir(campo(alta, "Puerto"), "6053");
    await escribir(campo(alta, "Nombre"), "clima3");
    $("details.alta-sin-contacto", alta).open = true;
    await clic($$("button", alta).find((b) => b.textContent === "Agregar sin contacto"));
    const tarjetaSinContacto = await until(() => tarjeta("clima3"), "la tarjeta del equipo sin contacto");
    tarjetaSinContacto.open = true;
    assert(/Pendiente de contacto/.test(tarjetaSinContacto.textContent), "la tarjeta no dice que espera contacto");
    const alta1 = $$("button", tarjetaSinContacto).filter((b) => /^(Dar de alta|Registrar)/.test(b.textContent) && b.checkVisibility());
    assert(!alta1.length, "ofrece dar de alta un equipo que no contestó: " + alta1.map((b) => b.textContent).join(" | "));
    assert(!envios.some(([op]) => op === "confirm"), "dio de alta un equipo que no contestó: " + JSON.stringify(envios));
  }));

  // ---- guardar salidas con la misma función en dos salidas pide confirmar antes de guardar. Mismo escenario que 61-salidas-revision.js ----
  await test("salidas: guardar con la misma zona en dos salidas pide confirmar y no guarda directo", () => {
    const riego10 = {
      id: "riego10", label: "Riego principal", driver: "esphome", kind: "riego", room: "cuarto",
      status: "confirmed", host: "192.0.2.10", port: 80, settings: [], seen: ["switch/Válvula 1"],
      links: [{entity: "switch/Válvula 1", key: "riego10/zona1", role: "zona1"}],
    };
    const otro10 = {
      ...riego10, id: "otro10", label: "Riego auxiliar", host: "192.0.2.11", seen: ["switch/Válvula 2"],
      links: [{entity: "switch/Válvula 2", key: "otro10/zona1", role: "zona1"}],
    };
    return conEstado((fx) => { fx.outputs = []; }, async () => {
      const tarjeta = $('[data-device-id="riego10"]');
      tarjeta.open = true;
      await clic($("[data-configurar-salidas]", tarjeta));
      await clic($("[data-revisar]", tarjeta));
      await clic($("[data-guardar-salidas]", tarjeta));
      const caja = await until(() => $("[data-confirmar]", tarjeta), "la confirmación de guardar con la zona duplicada");
      assert(/más de una salida/.test(caja.textContent) && /Zona 1/.test(caja.textContent),
        "el aviso no dice qué función está duplicada: " + caja.textContent.trim());
      assert($$("button", caja).some((b) => b.textContent === "Guardar igual"), "la confirmación no ofrece Guardar igual");
    }, "dispositivos", {devices: {devices: [riego10, otro10]}});
  });
