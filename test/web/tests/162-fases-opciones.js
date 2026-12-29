  const opcionFases = (clave) => $("[data-fases-" + clave + "]");
  const cambiarOpcionFases = async (clave) => {
    await clic(opcionFases(clave));
    assert(pendiente(), "la opción no quedó en borrador");
  };

  await test("gradient dimmer: ayuda distingue nivel, horas y rampas climaticas sin cambiar consignas", () => conPlanFases(async ({data, llamadas}) => {
    data.phases.gradient = true;
    data.phases.phases[0].light_pct = 30;
    data.phases.phases[1].light_pct = 90;
    data.phases.today = {name: "vege", light_pct: 60};
    await abrir("fases");
    const ayuda = $("#fases-gradient-nota").textContent;
    assert(ayuda.includes("El nivel de luz cambia sólo si las dos fases lo tienen cargado"), "no explica el degradé del dimmer o la consigna ausente");
    assert(ayuda.includes("Las horas de luz y el CO₂ cambian de una vez, al pasar de fase") && ayuda.includes("La rampa de clima de una fase tiene prioridad"),"no distingue horario, CO₂ o prioridad climática");
    assert($("[data-nivel]", planCard("vege")).value === "30" && $("[data-nivel]", planCard("flora")).value === "90", "today reemplazó los extremos guardados");
    assert(campo(planCard("vege"), "Horas de luz").value === String(data.phases.phases[0].light_minutes / 60), "degradé cambió las horas de luz");
    assert(llamadas.length === 0, "abrir el degradé guardó valores derivados");
  }));

  await test("gradient dimmer: API real conserva extremos y resuelve ascenso descenso flags y nivel ausente", async () => {
    const antes = await get("phases"), st = await get("state");
    const potencia = (await get("devices")).devices.find((d) => d.id === "potencia");
    const confirmar = (links) => post("devices/confirm", {id: potencia.id, kind: potencia.kind, label: potencia.label || "", links});
    const origen = antes.active, destino = antes.phases.find((p) => p.name !== origen).name;
    const fecha = new Date(st.time.local.slice(0, 10) + "T12:00:00Z");
    fecha.setUTCDate(fecha.getUTCDate() - 2);
    const inicio = fecha.toISOString().slice(0, 10);
    const casos = [
      {from: 30, to: 90, expected: 60}, {from: 90, to: 30, expected: 60},
      {from: 30, to: 90, automatic: false, expected: 30},
      {from: 30, to: 90, gradient: false, expected: 30},
      {from: 30, to: 90, automatic: false, gradient: false, expected: 30},
      {from: 30, to: 90, next: null, expected: 30},
      {from: null, to: 90, expected: null}, {from: 30, to: null, expected: 30},
      {from: 30, to: 90, manual: true, expected: 60}
    ];
    try {
      await confirmar([...potencia.links.filter((l) => l.entity !== "light/Luces dim"),
        {entity: "light/Luces dim", key: "potencia/luces_dim", role: "luz", dimmable: true}]);
      assert((await get("state")).outputs.some((o) => o.key === "potencia/luces_dim" && o.dimmable), "fixture sin dimmer confirmado");
      for (const c of casos) {
        const day = structuredClone(antes.phases.find((p) => p.name === origen).day);
        delete day.final;
        if (c.manual) day.final = {temp: day.temp};
        await post("phases", {patch: true, automatic: c.automatic ?? true, gradient: c.gradient ?? true, phases: [
          {name: origen, started_on: inicio, duration_days: 5, next: Object.hasOwn(c, "next") ? c.next : destino,
            light_minutes: 1440, light_pct: c.from, day},
          {name: destino, light_pct: c.to, next: null}
        ]});
        const actual = await get("phases");
        assert(actual.today.light_pct === c.expected, "nivel efectivo: " + JSON.stringify({c, today: actual.today}));
        assert((actual.phases.find((p) => p.name === origen).light_pct ?? null) === c.from, "persistió un valor interpolado");
      }
    } finally {
      try { await post("phases", antes); } finally { await confirmar(potencia.links); }
    }
  });

  await test("fases opcionales: configuración vieja entra en manual, con el plan disponible", () => conPlanFases(async ({data, llamadas}) => {
    delete data.phases.automatic;
    delete data.phases.gradient;
    await abrir("fases", true);
    assert(!opcionFases("automatic").checked && !opcionFases("gradient").checked, "una opción nació prendida");
    assert(opcionFases("automatic").getAttribute("role") === "switch", "no usa el interruptor del tema");
    assert(visible($("[data-plan-barra]")) && !visible(opcionFases("gradient")),"manual oculta el plan o muestra degradé");
    assert(!visible($("[data-transicion-explicacion]")), "manual ofrece una transición automática");
    assert($$('button', planCard("flora")).some((b) => b.textContent === "Activar" && !b.disabled), "no permite Activar a mano");
    assert(llamadas.length === 0, "abrir migró configuración mediante un POST");
  }));

  await test("fases opcionales: los interruptores y el plan se guardan juntos", () => conPlanFases(async ({data, llamadas}) => {
    data.phases.automatic = false;
    await abrir("fases");
    const horas = campo(planCard("vege"), "Horas de luz");
    await escribir(horas, 17);
    await elegir(campoPlan("vege", "Siguiente fase"), "secado");
    await cambiarOpcionFases("automatic");
    assert(visible($("[data-plan-barra]")) && visible(opcionFases("gradient")),"prender no desplegó las opciones");
    assert(!opcionFases("gradient").checked, "habilitar automático eligió un degradé");
    await cambiarOpcionFases("gradient");
    await cambiarOpcionFases("automatic");
    assert(!visible(opcionFases("gradient")) && opcionFases("gradient").checked, "pausar perdió el degradé del borrador");
    await cambiarOpcionFases("automatic");
    assert(horas.value === "17" && llamadas.length === 0 && !data.phases.automatic, "editar recargó o escribió la configuración");
    await clic(guardarPantalla());
    await until(() => !pendiente(), "guardado del plan con interruptores");
    assert(llamadas.length === 1 && llamadas[0].path === "phases" && llamadas[0].body.patch === true, "el plan se guardó por partes");
    const {automatic, gradient, phases} = llamadas[0].body;
    assert(automatic === true && gradient === true && phases.length === 1 && phases[0].light_minutes === 1020 && phases[0].next === "secado",
      "el POST perdió una opción o parte del plan: " + JSON.stringify(llamadas[0]));
  }));

  await test("fases opcionales: error conserva interruptores y plan en el borrador", () => conPlanFases(async (fixture) => {
    const {data} = fixture;
    fixture.interceptar = (path) => path === "phases" ? new Response(JSON.stringify({error: "no se pudo guardar"}), {status: 503}) : null;
    await cambiarOpcionFases("gradient");
    await cambiarOpcionFases("automatic");
    await clic(guardarPantalla());
    await until(() => $(".error-guardar")?.textContent.includes("no se pudo guardar"), "error de guardado");
    assert(opcionFases("gradient").checked && !opcionFases("automatic").checked && pendiente(), "el error perdió el borrador");
    assert(!data.phases.gradient && data.phases.automatic, "el error cambió lo guardado");
  }));

  await test("fases opcionales: sin fecha ni duración el plan y el ajuste explican la espera", () => conPlanFases(async ({data, llamadas}) => {
    const activa = data.phases.phases[0];
    activa.started_on = null;
    activa.duration_days = null;
    await abrir("fases");
    assert($("#fases-automatic-nota").textContent.includes("fecha de inicio y duración"), "falta el motivo en el plan automático");
    assert($("[data-plan-resumen]", planCard(activa.name)).textContent.includes("sin duración"),"falta la duración en Ajustes por fase");
    await escribir(campoPlan(activa.name, "Dura (días)"), 9);
    assert($("#fases-automatic-nota").textContent.endsWith("fecha de inicio."), "el plan ignora la duración del borrador");
    assert(llamadas.length === 0, "editar la duración guardó");
  }));

  await test("fases opcionales: una fecha inválida bloquea Guardar aunque se pause el automático", () => conPlanFases(async ({data, llamadas}) => {
    await escribir(planFecha("flora"), "31/02");
    assert(planFecha("flora").getAttribute("aria-invalid") === "true", "el fixture no produjo un error real");
    await cambiarOpcionFases("automatic");
    assert(guardarPantalla().disabled && data.phases.automatic && llamadas.length === 0, "se pudo guardar el plan inválido o aplicar la pausa");
    assert(planFecha("flora").value === "31/02", "se perdió la fecha inválida");
    await escribir(planFecha("flora"), "11/11");
    assert(!guardarPantalla().disabled, "corregir la fecha no recuperó Guardar");
  }));

  await test("fases opcionales: guardado demorado bloquea opciones y acciones del ciclo", () => conPlanFases(async (fixture) => {
    let liberar;
    const espera = new Promise((resolve) => { liberar = resolve; });
    fixture.interceptar = async (path) => { if (path === "phases") await espera; return null; };
    await cambiarOpcionFases("gradient");
    try {
      await clic(guardarPantalla());
      assert(opcionFases("automatic").disabled && opcionFases("gradient").disabled && guardarPantalla().disabled,
        "permite iniciar un segundo guardado mientras espera");
      assert($("[data-ciclo-nuevo]").disabled && $("[data-ciclo-guardar]").disabled
        && $$("button", planCard("flora")).find((b) => b.textContent === "Activar").disabled,
        "permite tocar el ciclo o activar otra fase mientras espera");
    } finally { liberar(); }
    await until(() => !opcionFases("automatic").disabled && !opcionFases("gradient").disabled && !pendiente(), "terminar guardado");
  }));

  await test("fases opcionales: cambiar opciones conserva el borrador de CO₂", () => conPlanFases(async ({data, llamadas}) => {
    data.controllers.controllers.push({id: "co2-opciones", variable: "co2", enabled: true,
      source: {op: "single", points: ["clima1"]}, targets: [{phase: "vege", day: 900}],
      band: 50, outputs: [{role: "co2_valvula", direction: "raises"}], pulse_s: 5, wait_s: 120});
    await abrir("fases");
    const input = $("[data-co2='vege']");
    await escribir(input, 850);
    await cambiarOpcionFases("gradient");
    await cambiarOpcionFases("automatic");
    assert($("[data-co2='vege']") === input && input.value === "850" && !guardarPantalla().disabled, "perdió borrador CO₂");
    assert(llamadas.length === 0, "cambiar una opción envió el borrador CO₂");
  }));

  await test("fases opcionales: opciones persistidas reaparecen al volver a Fases sin cambios pendientes", () => conPlanFases(async ({data}) => {
    await cambiarOpcionFases("gradient");
    await clic(guardarPantalla());
    await until(() => !pendiente(), "degradé guardado");
    await abrir("fases");
    assert(opcionFases("automatic").checked && opcionFases("gradient").checked, "no leyó las opciones del master");
    assert(guardarPantalla().closest(".barra-guardar").hidden, "opciones ya guardadas dejaron cambios pendientes");
    assert(/^Sigue [^.]+ el \d\d\/\d\d a las \d\d:\d\d\./.test($("#fases-automatic-nota").textContent) && $("#fases-gradient-nota").textContent.includes("CO₂")
      && $("#fases-gradient-nota").textContent.includes("rampa de clima"),"falta explicar qué pasa con Activar, CO₂ o rampas manuales");
    await cambiarOpcionFases("automatic");
    await clic(guardarPantalla());
    await until(() => !pendiente(), "pausa guardada");
    await abrir("fases");
    assert(!opcionFases("automatic").checked && !visible(opcionFases("gradient")) && data.phases.gradient, "no conservó la pausa al recargar");
  }));

  await test("fases opcionales: interruptores guardan contra el master y sobreviven una recarga", async () => {
    const antes = await get("phases");
    try {
      await post("phases", {automatic: false, gradient: false});
      await abrir("fases");
      await cambiarOpcionFases("automatic");
      await cambiarOpcionFases("gradient");
      await clic(guardarPantalla());
      await until(() => !pendiente(), "opciones guardadas en el master");
      const guardadas = await get("phases");
      assert(guardadas.automatic === true && guardadas.gradient === true, "el master no guardó las dos opciones");
      await abrir("fases");
      assert(opcionFases("automatic").checked && opcionFases("gradient").checked, "recarga perdió las opciones reales");
      await cambiarOpcionFases("automatic");
      await clic(guardarPantalla());
      await until(async () => !pendiente() && (await get("phases")).automatic === false, "el master guardó la pausa");
      const otra = antes.phases.find((p) => p.name !== antes.active).name;
      const card = planCard(otra);
      await clic($$("button", card).find((b) => b.textContent === "Activar"));
      await clic($("[data-activar-confirmar]", card));
      const mismo = await until(async () => $$('[data-ciclo-confirmar] button').find((b) => b.textContent === "Mismo ciclo" && visible(b))
        || (await get("phases")).active === otra, "activar manualmente o confirmar ciclo");
      if (mismo !== true) await clic(mismo);
      await until(async () => (await get("phases")).active === otra, "fase manual activa con automatismo apagado");
      assert((await get("phases")).automatic === false, "Activar habilitó el automatismo");
    } finally {
      await post("phases/activate", {name: antes.active, started_on: antes.phases.find((p) => p.name === antes.active).started_on});
      await post("phases", antes);
      assert(JSON.stringify((await get("phases")).cycle) === JSON.stringify(antes.cycle), "el test no restauró el historial del ciclo");
    }
  });

  // Disco lleno: la fase nueva ya manda aunque no quedó guardada. La pantalla lo avisa y muestra la que rige.
  await test("fases: activar sin poder guardar sale como advertencia y muestra la fase que rige", async () => {
    const antes = await get("phases"), otra = antes.phases.find((p) => p.name !== antes.active).name, f0 = window.fetch;
    const texto = "Aplicado, pero no se pudo guardar phases: rige hasta que el master reinicie";
    window.fetch = async (u, o) => {
      const r = await f0(u, o);
      return String(u).endsWith("/cp/api/phases/activate") && r.ok ? new Response(JSON.stringify({ok: false, error: texto}), {status: 500}) : r;
    };
    try {
      await abrir("fases");
      await clic($$("button", planCard(otra)).find((b) => b.textContent === "Activar"));
      await clic($("[data-activar-confirmar]", planCard(otra)));
      const mismo = $$("[data-ciclo-confirmar] button", planCard(otra)).find((b) => b.textContent === "Mismo ciclo" && visible(b));
      if (mismo) await clic(mismo);
      const globo = await until(() => $$(".toast").find((t) => t.textContent.includes(texto)), "el aviso de que no quedó guardado");
      assert(globo.classList.contains("warn"), "un cambio que ya rige sale como error");
      // Al activar, la pantalla se redibuja y la tarjeta falta un instante.
      await until(() => planCard(otra) && $$(".cab .pill", planCard(otra)).some((p) => p.textContent === "Activa"), "la fase que rige, marcada Activa");
    } finally {
      window.fetch = f0;
      await post("phases/activate", {name: antes.active, started_on: antes.phases.find((p) => p.name === antes.active).started_on});
      await post("phases", antes);
    }
  });
