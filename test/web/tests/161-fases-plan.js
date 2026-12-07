  // Calendario y cadena: API simulada; el borrador nunca programa saltos puntuales.
  const conPlanFases = (fn, plegado = false) => conDiseno(async (fixture) => {
    const {data} = fixture, base = data.phases.phases[0];
    data.state.time.local = "2026-11-02T12:00:00";
    data.phases = {active: "vege", advanced: false, automatic: true, gradient: false, scheduled: null, phases: [
      {...structuredClone(base), name: "vege", started_on: "2026-11-01", duration_days: 10, next: "flora"},
      {...structuredClone(base), name: "flora", lights_on: "08:30", light_minutes: 720, duration_days: 20, next: "secado"},
      {...structuredClone(base), name: "secado", light_minutes: 0, duration_days: 7, next: null}
    ]};
    await abrir("fases", plegado);
    await fn(fixture);
  });
  const planFecha = (nombre, pasada = 1) => $(`[data-plan-fecha="${nombre}"][data-plan-pasada="${pasada}"]`);
  const planCard = (nombre) => $$("details.fase").find((c) => $("h2", c)?.textContent === nombreFase(nombre));

  const campoPlan = (nombre, etiqueta) => campo($$(".fase-tiempos").find((n) => n.dataset.faseTiempos === nombre), etiqueta);

  await test("plan fases: los campos de duración y siguiente fase se editan desde el plan", () => conPlanFases(async () => {
    const card = planCard("vege");
    const resumen = $(".fase-plan-resumen", card);
    assert(!card.open, "el fixture abrió la fase antes de comprobar su resumen plegado");
    assert(visible(resumen), "el resumen del plan no se ve con la fase plegada");
    assert(/10 días.*Siguiente fase: Floración/.test(resumen.textContent), "el resumen oculta el plan: " + resumen.textContent);
    assert(!visible(campoPlan("vege", "Dura (días)")), "el plan abre el editor de entrada");
    await clic($("[data-plan-fase='fase:vege'] summary"));
    assert(visible(campoPlan("vege", "Dura (días)")) && visible(campoPlan("vege", "Siguiente fase")), "faltan los campos al desplegar el plan");
    assert(campoPlan("vege", "Siguiente fase").value === "flora", "no leyó next");
    assert($$("[data-plan-fase]").at(-1).querySelector("h4").textContent === "Aviso de vencimiento", "el aviso aparece como fase o antes del final");
    assert($("[data-ciclo-terminar]").compareDocumentPosition($("#app [data-calendario-fases]")) & Node.DOCUMENT_POSITION_PRECEDING, "Terminar ciclo aparece antes del plan");
    assert(planFecha("vege").value === "01/11" && planFecha("vege").disabled, "no usó started_on de la fase activa");
    assert(planFecha("flora").value === "11/11" && planFecha("secado").value === "01/12" && planFecha("fin:secado").value === "08/12", "fechas de la cadena incorrectas");
  }, true));

  await test("plan fases: fechas editables ajustan duración anterior y fin sin guardar", () => conPlanFases(async ({llamadas}) => {
    await escribir(planFecha("flora"), "18/11");
    assert(campoPlan("vege", "Dura (días)").value === "17", "la fecha no ajustó duración anterior");
    assert(planFecha("secado").value === "08/12" && planFecha("fin:secado").value === "15/12", "no recalculó descendientes");
    await escribir(planFecha("fin:secado"), "18/12");
    assert(campoPlan("secado", "Dura (días)").value === "10", "editar fin no ajustó última duración");
    assert(/Vista previa con cambios sin guardar/.test($("[data-calendario-nota]").textContent), "falta aviso de borrador");
    await escribir(campo(planCard("flora"), "Horas de luz"), 11);
    assert($("[data-plan-fase='fase:flora'] [data-plan-preview]").textContent.includes("→ 11 h/día"), "preview ignora horas sin guardar");
    assert(llamadas.length === 0, "editar calendario envió un POST");
    await clic(guardarPantalla());
    const pedido = await until(() => llamadas.find((x) => x.path === "phases"), "patch del plan");
    assert(pedido.body.patch === true && pedido.body.phases.find((p) => p.name === "vege")?.duration_days === 17
      && pedido.body.phases.find((p) => p.name === "secado")?.duration_days === 10, "no guardó duraciones ajustadas: " + JSON.stringify(pedido));
    assert(!llamadas.some((x) => x.path === "phases/schedule"), "convirtió el plan en programación puntual");
  }));

  await test("plan fases: duración vacía deja descendientes sin fecha y al completarla recalcula", () => conPlanFases(async () => {
    await escribir(campoPlan("vege", "Dura (días)"), "");
    for (const nombre of ["flora", "secado", "fin:secado"]) assert(planFecha(nombre)?.value === "", "inventó fecha de " + nombre);
    assert(!planFecha("flora").disabled && planFecha("secado").disabled && planFecha("fin:secado").disabled, "habilitó editar desde un inicio desconocido");
    assert(/Fecha por definir/.test($("[data-plan-fase='fase:flora']").textContent), "no explicó fecha desconocida");
    await escribir(campoPlan("vege", "Dura (días)"), 12);
    assert(planFecha("flora").value === "13/11" && planFecha("fin:secado").value === "10/12", "no retomó fechas al completar duración");
  }));

  await test("plan fases: día y mes respetan la fase anterior aun al pasar de año", () => conPlanFases(async () => {
    await escribir(planFecha("secado"), "1/11");
    const dias = (Date.UTC(2027, 10, 1) - Date.UTC(2026, 10, 11)) / 864e5;
    assert(campoPlan("flora", "Dura (días)").value === String(dias), "tomó un día anterior a la fase de origen");
    assert($("[data-plan-fase='fase:secado']").textContent.includes("01/11/2027"), "el año resuelto no quedó visible");
    await escribir(planFecha("secado"), "29/2");
    assert($("[data-plan-fase='fase:secado']").textContent.includes("29/02/2028"), "omitió el primer 29/02 válido");
  }));

  await test("plan fases: quitar siguiente fase manda next null y conserva fin y aviso", () => conPlanFases(async ({llamadas}) => {
    await elegir(campoPlan("vege", "Siguiente fase"), "");
    assert(!planFecha("flora") && planFecha("fin:vege").value === "11/11", "no terminó la cadena en vege");
    assert(/Vegetativo sigue activa/.test($("[data-plan-fase='fin:vege']").textContent), "falta aviso al terminar sin siguiente");
    await clic(guardarPantalla());
    const pedido = await until(() => llamadas.find((x) => x.path === "phases"), "next null");
    assert(JSON.stringify(pedido.body) === '{"patch":true,"phases":[{"name":"vege","next":null}]}', "PATCH reenvía campos intactos: " + JSON.stringify(pedido.body));
  }));

  await test("plan fases: cambiar siguiente fase guarda sólo next y los ciclos bloquean Guardar", () => conPlanFases(async ({llamadas}) => {
    await elegir(campoPlan("vege", "Siguiente fase"), "secado");
    assert(!planFecha("flora") && planFecha("secado").value === "11/11", "el calendario ignoró next editado");
    await clic(guardarPantalla());
    const pedido = await until(() => llamadas.find((x) => x.path === "phases"), "next editado");
    assert(JSON.stringify(pedido.body) === '{"patch":true,"phases":[{"name":"vege","next":"secado"}]}', "PATCH de next incorrecto");
    await elegir(campoPlan("secado", "Siguiente fase"), "vege");
    assert(guardarPantalla().disabled && /no puede formar un ciclo/.test($("#app").textContent), "permitió un ciclo");
    assert($$("[data-plan-fase]").length < 5, "el calendario recorrió un ciclo sin límite");
  }));

  await test("plan fases: quitar una fila con fecha inválida libera Guardar", () => conPlanFases(async ({llamadas}) => {
    const fecha = planFecha("flora");
    fecha.focus();
    await escribir(fecha, "31/02");
    assert(fecha.getAttribute("aria-invalid") === "true" && guardarPantalla().disabled, "la fecha imposible no bloqueó Guardar");
    await elegir(campoPlan("vege", "Siguiente fase"), "");
    assert(!fecha.isConnected && !guardarPantalla().disabled, "la fecha quitada sigue bloqueando Guardar");
    await clic(guardarPantalla());
    const pedido = await until(() => llamadas.find((x) => x.path === "phases"), "next null después de quitar fecha inválida");
    assert(JSON.stringify(pedido.body) === '{"patch":true,"phases":[{"name":"vege","next":null}]}', "no guardó sólo next null: " + JSON.stringify(pedido.body));
  }));

  await test("plan fases: scheduled reemplaza próximo salto y retoma cadena desde destino", () => conPlanFases(async ({data, llamadas}) => {
    const base = data.phases.phases[0];
    data.phases.phases.push({...structuredClone(base), name: "cura", next: null, duration_days: 5, started_on: null});
    data.phases.phases.find((p) => p.name === "secado").next = "cura";
    data.phases.scheduled = {name: "secado", on: "2026-11-25", at: "10:45"};
    await abrir("fases");
    assert(!planFecha("flora") && planFecha("secado").value === "25/11" && planFecha("secado").disabled, "scheduled no reemplazó el salto");
    assert(planFecha("cura").value === "02/12" && planFecha("fin:cura").value === "07/12", "no retomó cadena del destino");
    assert($("[data-plan-fase='fase:secado']").textContent.includes("25/11 a las 10:45"), "ignoró hora explícita puntual");
    await escribir(campoPlan("vege", "Dura (días)"), 1);
    assert(planFecha("secado").value === "25/11", "duración desplazó override");
    await escribir(campoPlan("secado", "Dura (días)"), 9);
    assert(planFecha("cura").value === "04/12", "descendientes no siguen borrador de duración");
    assert(llamadas.length === 0 && $("[data-transicion-explicacion]"), "tocó API o perdió editor puntual");
  }));

  await test("plan fases: al agregar una fase queda disponible en el plan y en el cambio puntual", () => conPlanFases(async (fixture) => {
    const {data, llamadas} = fixture;
    fixture.interceptar = (path, body) => {
      // Igual que el master, el alta conserva las fechas que no vienen en el pedido.
      if (path === "phases") body.phases = body.phases.map((p) => ({
        started_on: data.phases.phases.find((f) => f.name === p.name)?.started_on ?? null, ...p
      }));
    };
    const alta = $("[data-nueva-fase]");
    await escribir(campo(alta, "Nombre de la fase"), "Flora tardía");
    await clic($$("button", alta).find((b) => b.textContent === "Agregar fase"));
    await until(() => planCard("Flora tardía"), "fase nueva");
    const pedido = llamadas.find((x) => x.path === "phases");
    assert(pedido && !Object.hasOwn(pedido.body, "advanced"), "agregar una fase no debe cambiar la edición del cuarto");
    const selector = campoPlan("flora", "Siguiente fase");
    assert(selector.value === "secado" && [...selector.options].some((o) => o.value === "Flora tardía"), "se perdió el destino anterior o falta la fase nueva");
    await elegir(selector, "Flora tardía");
    assert(planFecha("Flora tardía")?.value === "01/12", "no encadenó la fase nueva");
    const puntual = $("[data-cambio-puntual]");
    puntual.open = true;
    assert([...campo(puntual, "Próxima fase").options].some((o) => o.value === "Flora tardía"), "falta la fase nueva al programar un cambio puntual");
    assert(!llamadas.some((x) => x.path === "phases/schedule"), "elegir siguiente fase programó un cambio por su cuenta");
  }));

  await test("plan fases: scheduled permite volver a la activa y programarla a sí misma sin colisiones", () => conPlanFases(async ({data, llamadas}) => {
    const original = structuredClone(data.phases);
    for (const destino of ["flora", "vege"]) {
      data.phases = structuredClone(original);
      data.phases.phases.find((p) => p.name === "vege").next = null;
      data.phases.phases.find((p) => p.name === "flora").next = "vege";
      data.phases.scheduled = {name: destino, on: "2026-11-25"};
      llamadas.length = 0;
      await abrir("fases");
      const activa = planFecha("vege"), futura = planFecha("vege", 2), fin = planFecha("fin:vege", 2);
      assert(activa?.value === "01/11" && futura && fin, destino + ": perdió la pasada activa, futura o fin");
      assert(activa !== futura && activa.id !== futura.id && activa.disabled, destino + ": colisionaron las fechas");
      const filas = $$("[data-plan-id]");
      assert(new Set(filas.map((f) => f.dataset.planId)).size === filas.length, destino + ": claves de fila repetidas");
      if (destino === "flora") {
        assert(planFecha("flora").value === "25/11" && futura.value === "15/12" && fin.value === "25/12", "cortó el regreso automático a vege");
        await escribir(futura, "18/12");
        assert(campoPlan("flora", "Dura (días)").value === "23" && fin.value === "28/12", "editar la segunda pasada ajustó duración equivocada");
        await escribir(fin, "30/12");
      } else {
        assert(futura.disabled && futura.value === "25/11" && fin.value === "05/12", "scheduled a sí misma no reinició la fecha");
        await escribir(fin, "10/12");
      }
      assert(activa.value === "01/11" && futura.value === (destino === "flora" ? "18/12" : "25/11"), "editar fin desplazó otra pasada");
      await clic(guardarPantalla());
      const pedido = await until(() => llamadas.find((x) => x.path === "phases"), "duraciones de pasada futura");
      const esperadas = destino === "flora" ? [{name: "vege", duration_days: 12}, {name: "flora", duration_days: 23}]
        : [{name: "vege", duration_days: 15}];
      assert(pedido.body.patch === true && JSON.stringify(pedido.body.phases) === JSON.stringify(esperadas), "PATCH de pasada futura: " + JSON.stringify(pedido.body));
      assert(!llamadas.some((x) => x.path === "phases/schedule"), "editar la futura reprogramó scheduled");
    }
  }));
