  const panelNotasCierre = () => $("[data-confirmar] textarea")?.closest("[data-confirmar]");
  const pedirCierre = async (selector = "[data-ciclo-terminar]") => {
    await clic($(selector));
    const confirmar = await until(() => $("[data-confirmar]"), "confirmación del ciclo");
    await clic($("button.danger", confirmar));
    return until(panelNotasCierre, "notas finales del ciclo");
  };

  await test("cerrar ciclo: Terminar confirma en el lugar y Cancelar no envía nada", () => conPlanFases(async ({llamadas}) => {
    const boton = $("[data-ciclo-terminar]");
    // Terminar vive en «Ciclo nuevo o terminar», plegado: se abre como lo haría el usuario.
    const cierre = boton.closest("[data-ciclo-cierre]");
    assert(cierre, "Terminar no está en Ciclo nuevo o terminar");
    cierre.open = true;
    await clic(boton);
    const panel = await until(() => $("[data-confirmar]"), "confirmar Terminar");
    assert(panel.previousElementSibling === boton && /fase y sus ajustes se conservan/.test(panel.textContent), "no explica ni confirma junto al botón");
    await clic($("button.ghost", panel));
    assert(llamadas.length === 0 && !$("[data-confirmar]"), "cancelar cerró el ciclo");
  }));

  await test("cerrar ciclo: Terminar y Ciclo nuevo guardan sólo POST note antes del cierre", async () => {
    for (const [selector, body] of [["[data-ciclo-terminar]", {end: true}], ["[data-ciclo-nuevo]", {new: true}]]) {
      await conPlanFases(async ({llamadas}) => {
        const panel = await pedirCierre(selector);
        await escribir($("textarea", panel), "  cosecha lista  ");
        await clic($("button.danger", panel));
        await until(() => llamadas.some((p) => p.path === "cycle"), "cierre guardado");
        assert(JSON.stringify(llamadas) === JSON.stringify([{path: "note", body: {text: "cosecha lista"}}, {path: "cycle", body}]), "órdenes inesperadas: " + JSON.stringify(llamadas));
      });
    }
  });

  await test("cerrar ciclo: nota vacía o Cancelar omiten la nota y cierran igual", async () => {
    for (const cancelar of [false, true]) await conPlanFases(async ({llamadas}) => {
      const panel = await pedirCierre();
      await escribir($("textarea", panel), cancelar ? "borrador que no se guarda" : "   ");
      await clic($(cancelar ? "button.ghost" : "button.danger", panel));
      await until(() => llamadas.length === 1, "cierre sin nota");
      assert(llamadas[0].path === "cycle" && llamadas[0].body.end === true, "guardó una nota omitida: " + JSON.stringify(llamadas));
    });
  });

  await test("cerrar ciclo: error de nota avisa y continúa; error de archivo conserva la pantalla", async () => {
    await conPlanFases(async (fx) => {
      fx.interceptar = (path) => path === "note" ? fx.json({error: "SD no lista"}, 503) : null;
      const panel = await pedirCierre();
      await escribir($("textarea", panel), "nota de cierre");
      await clic($("button.danger", panel));
      await until(() => fx.llamadas.some((p) => p.path === "cycle"), "cierre pese a fallo de nota");
      assert($$(".toast").some((t) => /No se guardó la nota: SD no lista/.test(t.textContent)), "el error de nota quedó oculto");
    });
    await conPlanFases(async (fx) => {
      fx.interceptar = (path) => path === "cycle" ? fx.json({error: "no se pudo archivar el ciclo"}, 503) : null;
      const boton = $("[data-ciclo-terminar]"), panel = await pedirCierre();
      await clic($("button.ghost", panel));
      await until(() => $$(".toast").some((t) => /no se pudo archivar/.test(t.textContent)), "error de archivo visible");
      assert(boton.isConnected && fx.data.phases.automatic, "el error recargó o cambió el plan");
    });
  });

  await test("cerrar ciclo: borradores bloquean Terminar y cambios durante el diálogo evitan descartarlos", () => conPlanFases(async ({llamadas}) => {
    const horas = campo(planCard("vege"), "Horas de luz"), antes = horas.value;
    await escribir(horas, 17);
    assert($("[data-ciclo-terminar]").disabled && $("[data-ciclo-nuevo]").disabled, "el cierre ignora borradores");
    await escribir(horas, antes);
    assert(!$("[data-ciclo-terminar]").disabled, "Terminar no se rehabilitó");
    const panel = await pedirCierre();
    await escribir(horas, 17);
    await clic($("button.ghost", panel));
    assert(llamadas.length === 0 && horas.isConnected && horas.value === "17", "el cierre descartó el cambio durante el diálogo");
  }));

  await test("cerrar ciclo: navegación cancela notas sin cerrar y 512 bytes limitan sólo Guardar nota", async () => {
    await conPlanFases(async ({llamadas}) => {
      const panel = await pedirCierre();
      await escribir($("textarea", panel), "á".repeat(257));
      assert($("button.danger", panel).disabled && !$("button.ghost", panel).disabled, "no mide bytes UTF-8 o impide omitir");
      await clic($("button.ghost", panel));
      await until(() => llamadas.length === 1, "cierre sin nota demasiado larga");
      assert(llamadas[0].path === "cycle", "guardó la nota demasiado larga");
    });
    await conPlanFases(async ({llamadas}) => {
      await pedirCierre();
      await abrir("estado");
      await until(() => !$("[data-confirmar]"), "notas canceladas al navegar");
      assert(llamadas.length === 0, "navegar terminó el ciclo");
    });
  });

  await test("cerrar ciclo: doble toque y otro cierre durante POST note no duplican órdenes", () => conPlanFases(async (fx) => {
    let responder;
    fx.interceptar = (path) => path === "note" ? new Promise((resolve) => { responder = () => resolve(fx.json({ok: true})); }) : null;
    const panel = await pedirCierre();
    await escribir($("textarea", panel), "nota única");
    await clic($("button.danger", panel));
    await until(() => responder, "POST note pendiente");
    try {
      await clic($("[data-ciclo-terminar]"));
      await clic($("[data-ciclo-nuevo]"));
      assert(!$("[data-confirmar]") && fx.llamadas.length === 1, "un segundo cierre empezó durante la nota");
    } finally { responder(); }
    await until(() => fx.llamadas.length === 2, "único POST cycle");
    assert(fx.llamadas[1].path === "cycle" && fx.llamadas[1].body.end, "el segundo toque reemplazó el cierre");
  }));
