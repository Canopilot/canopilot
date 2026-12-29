const restaurarFasesDegrade = (antes) => post("phases", {...antes, advanced: !!antes.advanced,
  phases: antes.phases.map((p) => ({...p, duration_days: p.duration_days ?? null,
    day: {...p.day, final: p.day.final ?? null}, night: {...p.night, final: p.night.final ?? null}}))});

await test("degrade web: Estado usa el objetivo de hoy que entrega el master", async () => {
  const fases = await get("phases");
  const p = fases.phases.find((x) => x.name === fases.active);
  p.day = {temp: 26, rh: 60, final: {temp: 18}};
  p.duration_days = 5;
  fases.today = {name: p.name, day: {temp: 23.5, rh: 61}, night: p.night};
  await conEstado((s) => {
    s.phase = p.name;
    s.light.state = "on";
    s.controllers = [];
  }, () => {
    const objetivo = $(".metric.temp").textContent.replaceAll("\u00a0", " ");
    assert(/Objetivo de día 23,5 °C/.test(objetivo), objetivo);
    assert(!/degradé|Dura \(días\)/i.test($("#app").textContent), "Estado agregó texto de edición");
  }, "estado", {phases: fases});
});

await test("degrade web: la rampa por fase conserva el borrador y no crea fases al desplegarla", async () => {
  const antes = await get("phases");
  try {
    const editadas = structuredClone(antes);
    const fase = editadas.phases.find((p) => p.name === antes.active);
    fase.day = {temp: 25, vpd: 1.1};
    await post("phases", editadas);
    await abrir("fases");
    const activa = () => $("details.fase[open]");
    const rampa = () => $("[data-rampa-fase]", activa());
    const final = $("[data-final-temp]", rampa());
    assert(!rampa().open && !visible(final) && visible($(".franja input[type=number]", activa())), "el clima fijo debe quedar visible con la rampa plegada");
    assert(visible($("[data-abrir-alta-fase]")) && !$("[data-mode-fases]"), "falta el alta o quedó el modo global");
    await clic($("summary", rampa()));
    // La duración vive en .fase-tiempos de la tarjeta de la fase: no hay plan plegado aparte.
    const dura = $("[data-duration-days]", activa());
    assert(visible(final) && visible(dura), "faltan los objetivos finales o la duración en el plan");
    await escribir(final, 23);
    await escribir($("[data-final-humidity]", rampa()), 1.3);
    await escribir(dura, 14);
    await clic($("summary", rampa()));
    // Día es la primera fila del resumen; la duración va en [data-plan-resumen].
    assert(!visible(final) && $(".fase-cols > :nth-child(1)", activa()).textContent.replaceAll("\u00a0", " ").includes("25 a 23 °C, 1,1 a 1,3 kPa") && $("[data-plan-resumen]", activa()).textContent.includes("14 días"), "el resumen no muestra la rampa plegada");
    const antesDeGuardar = await get("phases");
    assert(JSON.stringify(antesDeGuardar.phases.map((p) => p.name)) === JSON.stringify(antes.phases.map((p) => p.name))
      && antesDeGuardar.advanced === antes.advanced && antesDeGuardar.phases.find((p) => p.name === antes.active).day.final?.temp !== 23,
      "desplegar o plegar guardó cambios o creó fases");
    await clic($("summary", rampa()));
    assert(final.value === "23" && dura.value === "14", "se perdió el borrador");
    await clic(guardarPantalla());
    await until(async () => (await get("phases")).phases.find((p) => p.name === antes.active)?.duration_days === 14, "duración guardada");
    await abrir("fases");
    assert(rampa().open && $("[data-final-temp]", rampa()).value === "23", "no recuperó la rampa guardada");
  } finally {
    pendiente = null;
    await restaurarFasesDegrade(antes);
  }
});

await test("degrade web: un final igual al inicio permite editar el clima fijo y no muestra flecha", async () => {
  const fases = await get("phases");
  fases.advanced = false;
  const p = fases.phases.find((x) => x.name === fases.active);
  p.day = {temp: 24, vpd: 1, final: {temp: 24, vpd: 1}};
  p.duration_days = 5;
  await conEstado(() => {}, () => {
    const fase = $("details.fase[open]");
    const resumen = $(".fase-cols > :nth-child(1)", fase).textContent.replaceAll("\u00a0", " ");
    assert(resumen === "Día24 °C, 1 kPa", `resumen sin rampa: ${resumen}`);
    assert(visible($(".franja input[type=number]", fase)), "la rampa bloqueó la edición de un objetivo fijo");
  }, "fases", {phases: fases});
});

await test("degrade web: vaciar Final y Dura en Fases los borra de la fase guardada", async () => {
  const antes = await get("phases");
  try {
    const doc = structuredClone(antes);
    doc.advanced = true;
    const p = doc.phases.find((x) => x.name === doc.active);
    p.day.final = {temp: 23};
    p.duration_days = 7;
    await post("phases", doc);
    await abrir("fases");
    const fase = $("details.fase[open]");
    await escribir($("[data-final-temp]", fase), "");
    await escribir($("[data-duration-days]", fase), "");
    const fetchReal = window.fetch;
    let pedido;
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/phases") && o?.method === "POST") pedido = JSON.parse(o.body);
      return fetchReal(u, o);
    };
    try {
      await clic(guardarPantalla());
      await until(() => !!pedido && !pendiente?.(), "borrado de la rampa guardado");
      const guardada = pedido.phases.find((x) => x.name === doc.active);
      assert(guardada.duration_days === null && guardada.day.final?.temp === null, "el POST debe expresar el borrado");
      const data = await get("phases");
      const fila = data.phases.find((x) => x.name === doc.active);
      assert(fila.duration_days == null && fila.day.final?.temp == null, "quedó la rampa anterior");
    } finally { window.fetch = fetchReal; }
  } finally {
    pendiente = null;
    await restaurarFasesDegrade(antes);
  }
});

await test("degrade web: la rampa permite elegir HR o VPD y sólo bloquea valores inválidos", async () => {
  const fases = await get("phases");
  fases.advanced = true;
  const p = fases.phases.find((x) => x.name === fases.active);
  p.day = {temp: 25, vpd: 1.1, final: {temp: 23, vpd: 1.3}};
  delete p.duration_days;
  await conEstado(() => {}, async () => {
    const fase = $("details.fase[open]");
    const dia = $(".franja", fase);
    const modo = $("select", dia);
    const rampa = $("[data-rampa-fase]", fase);
    assert(rampa.open && visible($("[data-final-temp]", rampa)), "ocultó los objetivos finales de la fase guardada");
    const resumen = $(".fase-cols > :nth-child(1)", fase).textContent.replaceAll("\u00a0", " ");
    assert(resumen === "Día25 °C, 1,1 kPa", `resumen sin duración: ${resumen}`);
    modo.value = "rh";
    modo.dispatchEvent(new Event("change", {bubbles: true}));
    const final = $("[data-final-humidity]", rampa);
    assert(visible(final), "falta la humedad final");
    await escribir(final, 101);
    assert(guardarPantalla().disabled, "aceptó HR mayor que 100");
    await escribir(final, 99);
    assert(!guardarPantalla().disabled, "bloqueó una HR válida fuera del default");
    modo.value = "vpd";
    modo.dispatchEvent(new Event("change", {bubbles: true}));
    await escribir(final, 0.3);
    assert(!guardarPantalla().disabled, "bloqueó un VPD válido fuera del default");
  }, "fases", {phases: fases});
});
await test("degrade web: editar el horario en Fases conserva la rampa de clima", async () => {
  const fase = faseVege({duration_days: 12, day: {temp: 25, vpd: 1.2, final: {temp: 23, vpd: 1.4}}});
  await abrirFasesLuz(getsLuces({phases: {active: fase.name, phases: [fase]}}), async (posts) => {
    await escribir(horasDe(), 17);
    await clic(guardarPantalla());
    const guardado = await until(() => posts.find((p) => p.path === "phases"), "horario guardado desde Fases");
    const fila = guardado.body.phases[0];
    assert(guardado.body.patch === true && fila.light_minutes === 17 * 60 && !("day" in fila) && !("duration_days" in fila), "el horario reenvió la rampa: " + JSON.stringify(fila));
  });
});
