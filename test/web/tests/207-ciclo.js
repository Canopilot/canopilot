  // Preparar, iniciar y cerrar un ciclo con el efecto a la vista. Antes de mandar nada,
  // la revisión dice la fecha de inicio y el próximo cambio de fase (por plan o por la transición puntual vigente), o qué
  // falta para fecharlo. Estado, sin lectura vigente, lleva a preparar el plan; con lectura, revisa antes de empezar.
  const p7Dia = (iso, dias = 0) => { const [a, m, d] = iso.split("-").map(Number); const f = new Date(Date.UTC(a, m - 1, d) + dias * 864e5);
    return String(f.getUTCDate()).padStart(2, "0") + "/" + String(f.getUTCMonth() + 1).padStart(2, "0"); };
  // Plan del master con tres fases encadenadas: la activa, otra de 10 días que sigue a una tercera, y la tercera sin siguiente.
  // Con el cambio automático activado: el master cambia de fase sólo así (el de fábrica viene apagado).
  const p7Plan = async (cambiar = () => {}) => {
    const ph = JSON.parse(JSON.stringify(await get("phases")));
    const [a, b, c] = ph.phases;
    ph.active = a.name;
    ph.automatic = true;
    Object.assign(b, {duration_days: 10, next: c.name});
    Object.assign(c, {duration_days: null, next: null});
    cambiar(ph, {a, b, c});
    return ph;
  };
  const p7Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();
  const p7Efectos = (raiz) => $$("[data-efecto-inicio]", raiz).map(p7Texto).join(" | ");
  const p7Activar = async (nombre) => {
    const det = await until(() => $(`details.fase[data-fase-editor="${nombre}"]`), "la tarjeta de " + nombre);
    det.open = true;
    const boton = $$(".fase-activar button", det).find((b) => visible(b));
    assert(boton, "la fase " + nombre + " no ofrece activar");
    await clic(boton);
    return until(() => { const r = $("[data-activar-resumen]", det); return r && !r.hidden && r; }, "la revisión de activar " + nombre);
  };

  await test("activar una fase dice desde cuándo y el próximo cambio, o qué falta para fecharlo", async () => {
    const ph = await p7Plan();
    const [, b, c] = ph.phases;
    await conEstado((fx) => { fx.phase = ph.active; }, async (fx) => {
      const hoy = fx.time.local.slice(0, 10);
      const conDuracion = p7Efectos(await p7Activar(b.name));
      assert(conDuracion.includes(p7Dia(hoy)) && /día 1/.test(conDuracion), "no dice que empieza hoy, día 1: " + conDuracion);
      assert(conDuracion.includes("Próximo cambio: " + nombreFase(c.name) + " el " + p7Dia(hoy, 10)), "no fecha el próximo cambio por la duración: " + conDuracion);
      const ultima = p7Efectos(await p7Activar(c.name));
      assert(/Sin cambio automático/.test(ultima), "la fase sin siguiente no dice que no cambia sola: " + ultima);
    }, "fases", {phases: ph});
    const sinDuracion = await p7Plan((x, {b: fb, c: fc}) => { fb.duration_days = null; fb.next = fc.name; });
    await conEstado((fx) => { fx.phase = sinDuracion.active; }, async () => {
      const efectos = p7Efectos(await p7Activar(sinDuracion.phases[1].name));
      assert(/sin fecha: .* no tiene duración/.test(efectos), "no dice que falta la duración para fechar el cambio: " + efectos);
    }, "fases", {phases: sinDuracion});
  });

  await test("con una transición puntual vigente, la revisión fecha el cambio por ella", async () => {
    let fecha = "";
    const ph = await p7Plan((x, {c}) => { x.scheduled = {name: c.name, on: "2099-03-05"}; fecha = "05/03"; });
    await conEstado((fx) => { fx.phase = ph.active; }, async () => {
      const efectos = p7Efectos(await p7Activar(ph.phases[1].name));
      assert(efectos.includes(nombreFase(ph.phases[2].name) + " el " + fecha), "no usa la transición puntual: " + efectos);
    }, "fases", {phases: ph});
  });

  await test("Estado sin lectura vigente lleva a preparar el plan; con lectura revisa el efecto antes de empezar el ciclo", async () => {
    const ph = await p7Plan();
    const sinInicio = (fx) => { fx.phase = ph.active; fx.phase_progress = {started_on: null, day: null, week: null}; fx.cycle = {started_on: null, day: null, week: null, entries: []}; };
    await conEstado((fx) => { sinInicio(fx); fx.sensors = fx.sensors.map((x) => ({...x, value: null})); }, async () => {
      const card = await until(() => $(".phase-card"), "la tarjeta de fase");
      assert(!$$("button", card).some((b) => /Empezar ciclo hoy/.test(b.textContent)), "sin lectura vigente promueve empezar el ciclo");
      assert($("a[data-preparar-plan]", card)?.getAttribute("href") === "#fases", "sin lectura vigente no lleva a preparar el plan");
    }, "estado", {phases: ph});
    await conEstado(sinInicio, async (fx) => {
      const card = await until(() => $(".phase-card"), "la tarjeta de fase");
      const empezar = $$("button", card).find((b) => b.textContent.trim() === "Empezar ciclo hoy");
      assert(empezar, "con lectura vigente no ofrece empezar el ciclo");
      await conActivar(async (enviados) => {
        await clic(empezar);
        assert(!enviados.length, "empezó el ciclo sin mostrar antes el efecto");
        const resumen = await until(() => $("[data-iniciar-resumen]:not([hidden])"), "la revisión de empezar el ciclo");
        const texto = p7Efectos(resumen);
        assert(texto.includes(p7Dia(fx.time.local.slice(0, 10))) && /Próximo cambio|Sin cambio automático/.test(texto), "la revisión no dice fecha y próximo cambio: " + texto);
        await clic($("[data-iniciar-confirmar]", resumen));
        await until(() => enviados.length === 1, "el pedido de phases/activate");
        assert(enviados[0].name === ph.active && enviados[0].new_cycle === true, "no empieza el ciclo de la fase activa: " + JSON.stringify(enviados[0]));
      });
    }, "estado", {phases: ph});
    await conEstado((fx) => { sinInicio(fx); fx.time = {...fx.time, valid: false}; }, async () => {
      const card = await until(() => $(".phase-card"), "la tarjeta de fase");
      const empezar = $$("button", card).find((b) => b.textContent.trim() === "Empezar ciclo hoy");
      assert(empezar, "sin hora no se ve por qué no se puede empezar el ciclo");
      await clic(empezar);
      const resumen = await until(() => $("[data-iniciar-resumen]:not([hidden])"), "la revisión sin hora");
      assert(/no tiene hora/.test(p7Efectos(resumen)) && $("[data-iniciar-confirmar]", resumen).disabled, "sin hora válida deja confirmar el inicio");
    }, "estado", {phases: ph});
  });

  // Abre la revisión de «Empezar ciclo hoy» con el botón que está en la página: Estado puede repintar la tarjeta justo
  // después de aparecer, y un toque sobre la tarjeta ya reemplazada no se ve hasta el próximo sondeo.
  const p7Empezar = () => until(() => {
    const abierta = $("[data-iniciar-resumen]:not([hidden])");
    if (abierta) return abierta;
    $$(".phase-card button").find((x) => x.textContent.trim() === "Empezar ciclo hoy")?.click();
    return null;
  }, "la revisión de empezar el ciclo");

  // Con el cambio automático apagado el master no cambia de fase (ni por plan ni por la transición
  // puntual): la revisión no promete un próximo cambio y dice que es manual, en Fases y en Estado.
  await test("con el cambio automático apagado la revisión dice que el cambio es manual y no promete fecha", async () => {
    const ph = await p7Plan((x, {c}) => { x.automatic = false; x.scheduled = {name: c.name, on: "2099-03-05"}; });
    const [, b, c] = ph.phases;
    const sinPromesa = (texto, donde) => assert(/cambio de fase es manual/.test(texto) && !/Próximo cambio/.test(texto) && !/no tiene fase siguiente/.test(texto),
      donde + ": con el cambio automático apagado promete otra cosa: " + texto);
    await conEstado((fx) => { fx.phase = ph.active; }, async () => {
      sinPromesa(p7Efectos(await p7Activar(b.name)), "activar " + b.name);
      sinPromesa(p7Efectos(await p7Activar(c.name)), "activar " + c.name);
    }, "fases", {phases: ph});
    const sinInicio = (fx) => { fx.phase = ph.active; fx.phase_progress = {started_on: null, day: null, week: null}; fx.cycle = {started_on: null, day: null, week: null, entries: []}; };
    await conEstado(sinInicio, async () => {
      sinPromesa(p7Efectos(await p7Empezar()), "Estado");
    }, "estado", {phases: ph});
  });

  // Si /phases no contesta en la primera carga de Estado, la revisión dice que no se pudo leer el
  // plan, no «Sin cambio automático».
  await test("sin el plan de fases en la primera carga, la revisión de Estado dice que no se pudo leer", async () => {
    const ph = await p7Plan(), f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/phases") && !o?.method
      ? Promise.resolve(new Response('{"error":"caído"}', {status: 503, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    try {
      await conEstado((fx) => { fx.phase = ph.active; fx.phase_progress = {started_on: null, day: null, week: null}; fx.cycle = {started_on: null, day: null, week: null, entries: []}; }, async () => {
        const texto = p7Efectos(await p7Empezar());
        assert(/No se pudo leer el plan/.test(texto) && !/Sin cambio automático/.test(texto), "sin el plan lo da por leído: " + texto);
      });
    } finally { window.fetch = f0; }
  });
