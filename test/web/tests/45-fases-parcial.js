// Fases guarda sólo lo editado; el CO₂ recuerda cada ambiente.
const tablaFases = (doc) => ({...doc, advanced: !!doc.advanced,
  phases: doc.phases.map((p) => ({...p, duration_days: p.duration_days ?? null,
    day: {...p.day, final: p.day.final ?? null}, night: {...p.night, final: p.night.final ?? null}}))});

const conCo2 = async (controllers, fn) => {
  const phases = await get("phases");
  const posts = [];
  let co2Status = 200;
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const path = String(u).split("/cp/api/")[1]?.split("?")[0];
    if (o?.method === "POST" && (path === "phases" || path === "controllers")) {
      const body = JSON.parse(o.body);
      posts.push({path, body});
      if (path === "controllers" && co2Status !== 200)
        return Promise.resolve(new Response(JSON.stringify({error: "no se pudo guardar controllers"}), {status: co2Status, headers: {"Content-Type": "application/json"}}));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    if ((!o || !o.method || o.method === "GET") && path === "controllers")
      return Promise.resolve(new Response(JSON.stringify({controllers}), {status: 200, headers: {"Content-Type": "application/json"}}));
    if ((!o || !o.method || o.method === "GET") && path === "phases")
      return Promise.resolve(new Response(JSON.stringify(phases), {status: 200, headers: {"Content-Type": "application/json"}}));
    return f0(u, o);
  };
  try { await fn(posts, phases, (status) => { co2Status = status; }); }
  finally { window.fetch = f0; pendiente = null; }
};

const co2De = (id, nombre, extra = {}) => ({id, name: id === "co2a" ? "Inyección" : "Respaldo", variable: "co2", enabled: true,
  source: {op: "single", points: ["clima/co2"]}, band: 100, outputs: [], pulse_s: 5, wait_s: 120, co2_night: false, ...extra,
  targets: extra.targets || [{phase: nombre, day: id === "co2a" ? 1000 : 900, night: id === "co2a" ? 800 : 700}]});

await test("parcial: el borrador de CO₂ de un ambiente sobrevive al pasar por el otro", async () => {
  const nombre = (await get("phases")).active;
  await conCo2([co2De("co2a", nombre), co2De("co2b", nombre)], async (posts) => {
    await abrir("fases");
    const sel = $("[data-ambiente-co2]");
    const input = $(`[data-co2="${nombre}"]`);
    assert(sel && input && input.value === "1000", "no cargó los 1000 ppm de A");
    await escribir(input, 1150);
    assert(!$(".barra-guardar").hidden, "editar A no dejó Guardar a la vista");
    await elegir(sel, "co2b");
    await until(() => input.value === "900", "B no muestra su objetivo");
    await until(() => /sin guardar/.test([...sel.options].find((o) => o.value === "co2a").textContent), "el selector no marca el borrador de A");
    assert(/sin guardar/.test([...sel.options].find((o) => o.value === "co2a").textContent) && !/sin guardar/.test([...sel.options].find((o) => o.value === "co2b").textContent), "marcó el ambiente que no tiene borrador");
    assert(!$(".barra-guardar").hidden, "Guardar desapareció con el borrador en el otro ambiente");
    await elegir(sel, "co2a");
    await until(() => input.value === "1150", "al volver a A se perdió 1150");
    assert(posts.length === 0, "cambiar de ambiente mandó un pedido: " + JSON.stringify(posts));
  });
});

await test("parcial: si el CO₂ falla, el horario queda guardado y el reintento manda sólo el CO₂", async () => {
  const phases = await get("phases");
  const nombre = phases.active;
  await conCo2([co2De("co2a", nombre, {targets: [{phase: nombre, day: 1000, night: 800}]})], async (posts, _phases, estado) => {
    estado(503);
    await abrir("fases");
    const fase = $$("#app details.fase").find((d) => $(".cab .pill", d)?.textContent === "Activa");
    const horas = campo(fase, "Horas de luz");
    const antes = horas.value;
    await escribir(horas, antes === "17" ? "16" : "17");
    await escribir($(`[data-co2="${nombre}"]`), 1150);
    await clic(guardarPantalla());
    await until(() => posts.some((p) => p.path === "controllers"), "no intentó guardar el CO₂");
    const horario = posts.find((p) => p.path === "phases");
    assert(horario && horario.body.patch === true, "el horario no fue un patch: " + JSON.stringify(horario && horario.body));
    assert(posts.filter((p) => p.path === "phases").length === 1, "mandó las fases más de una vez");
    const aviso = await until(() => $(".error-guardar"), "falta el aviso del guardado parcial");
    assert(/Horario guardado\. No se pudo guardar el CO₂/.test(aviso.textContent), aviso.textContent);
    assert(!$(".barra-guardar").hidden, "el CO₂ pendiente no dejó Guardar");
    const ya = posts.length;
    estado(200);
    await clic(guardarPantalla());
    await until(() => posts.length > ya && !pendiente?.(), "el reintento no terminó");
    const resto = posts.slice(ya);
    assert(resto.length === 1 && resto[0].path === "controllers", "el reintento volvió a mandar el horario: " + JSON.stringify(resto));
    assert(resto[0].body.patch === true && resto[0].body.controllers.length === 1 && resto[0].body.controllers[0].id === "co2a", "no reintentó sólo ese ambiente");
    const objetivo = resto[0].body.controllers[0].targets.find((t) => t.phase === nombre);
    assert(objetivo && objetivo.day === 1150 && objetivo.night === 800, "el reintento no conservó día y noche: " + JSON.stringify(objetivo));
  });
});

await test("parcial: guardar el CO₂ manda sólo ese ambiente y conservar la noche", async () => {
  const nombre = (await get("phases")).active;
  await conCo2([co2De("co2a", nombre), co2De("co2b", nombre)], async (posts) => {
    await abrir("fases");
    await escribir($(`[data-co2="${nombre}"]`), 1150);
    await clic(guardarPantalla());
    const pedido = await until(() => posts.find((p) => p.path === "controllers"), "no guardó el CO₂");
    assert(!posts.some((p) => p.path === "phases"), "un cambio de CO₂ reenvió las fases");
    assert(pedido.body.patch === true, "no fue patch");
    assert(pedido.body.controllers.length === 1 && pedido.body.controllers[0].id === "co2a", "reenvió otros ambientes: " + JSON.stringify(pedido.body.controllers));
    const claves = Object.keys(pedido.body.controllers[0]).sort();
    assert(claves.length === 2 && claves[0] === "id" && claves[1] === "targets", "reenvió la copia vieja del ambiente: " + claves.join());
    const objetivo = pedido.body.controllers[0].targets.find((t) => t.phase === nombre);
    assert(objetivo.day === 1150 && objetivo.night === 800 && !("band" in pedido.body.controllers[0]), "no conservó la noche: " + JSON.stringify(objetivo));
  });
});

await test("parcial: CO₂ vacío quita el objetivo de día y deja la noche", async () => {
  const nombre = (await get("phases")).active;
  await conCo2([co2De("co2a", nombre, {targets: [{phase: nombre, day: 1000, night: 800}]})], async (posts) => {
    await abrir("fases");
    await escribir($(`[data-co2="${nombre}"]`), "");
    await clic(guardarPantalla());
    const pedido = await until(() => posts.find((p) => p.path === "controllers"), "no guardó el vacío");
    const objetivo = pedido.body.controllers[0].targets.find((t) => t.phase === nombre);
    assert(objetivo && !("day" in objetivo) && objetivo.night === 800, "no sacó sólo el día: " + JSON.stringify(objetivo));
  });
});

await test("parcial: Fases manda sólo las horas tocadas, sin clima ni nivel en blanco", async () => {
  const flora = faseVege({name: "flora", light_minutes: 720, day: {temp: 24, vpd: 1.1, final: {temp: 22, vpd: 1.3}}, duration_days: 9});
  const vege = faseVege({duration_days: 12, light_pct: 40, day: {temp: 25, vpd: 1.2, final: {temp: 23, vpd: 1.4}}});
  await abrirFasesLuz(getsLuces({phases: {active: "vege", phases: [vege, flora]}, devices: [dimmer()]}), async (posts) => {
    await escribir(horasDe(), 17);
    await clic(guardarPantalla());
    const body = (await until(() => posts.find((p) => p.path === "phases"), "no guardó las horas")).body;
    assert(body.patch === true && body.phases.length === 1 && body.phases[0].name === "vege", "mandó fases de más: " + JSON.stringify(body));
    const fila = body.phases[0];
    assert(fila.light_minutes === 1020 && !("day" in fila) && !("night" in fila) && !("duration_days" in fila) && !("light_pct" in fila) && !("lights_on" in fila), "reenvió clima o nivel: " + JSON.stringify(fila));
  });
  await abrirFasesLuz(getsLuces({phases: {active: "vege", phases: [faseVege()]}}), async (posts) => {
    assert(nivelDe().value === "", "el nivel no estaba en blanco");
    await escribir(horasDe(), 17);
    await clic(guardarPantalla());
    const fila = (await until(() => posts.find((p) => p.path === "phases"), "no guardó el nivel en blanco")).body.phases[0];
    assert(!("light_pct" in fila) && !("day" in fila), "el nivel en blanco viajó en el pedido: " + JSON.stringify(fila));
  });
});

await test("parcial: 17 h no pisa los 27 °C que otra sesión guardó en Fases", async () => {
  const antes = await get("phases");
  const nombre = antes.active;
  try {
    const base = structuredClone(antes);
    const fase = base.phases.find((p) => p.name === nombre);
    fase.light_minutes = 18 * 60;
    fase.day = {...fase.day, temp: 25};
    await post("phases", tablaFases(base));
    await abrir("fases");
    const horas = campo($(`[data-fase-editor="${nombre}"]`), "Horas de luz");
    const fresco = await get("phases");
    const cambiada = structuredClone(fresco);
    cambiada.phases.find((p) => p.name === nombre).day.temp = 27;
    await post("phases", tablaFases(cambiada));
    await escribir(horas, 17);
    await clic(guardarPantalla());
    await until(async () => {
      const guardada = (await get("phases")).phases.find((p) => p.name === nombre);
      return guardada && guardada.light_minutes === 17 * 60 && guardada.day.temp === 27;
    }, "la fase no quedó en 17 h y 27 °C");
  } finally {
    pendiente = null;
    await post("phases", tablaFases(antes));
  }
});

await test("parcial: guardar la temperatura en Fases no pisa las horas de otra sesión", async () => {
  const antes = await get("phases");
  const nombre = antes.active;
  try {
    const base = structuredClone(antes);
    const fase = base.phases.find((p) => p.name === nombre);
    fase.light_minutes = 18 * 60;
    fase.day = {...fase.day, temp: 25};
    await post("phases", tablaFases(base));
    await abrir("fases");
    const fresco = await get("phases");
    const cambiada = structuredClone(fresco);
    cambiada.phases.find((p) => p.name === nombre).light_minutes = 17 * 60;
    await post("phases", tablaFases(cambiada));
    const tarjeta = $$("#app details.fase").find((d) => $(".cab .pill", d)?.textContent === "Activa");
    await escribir(campo($(".franja", tarjeta), "Temperatura °C"), 27);
    await clic(guardarPantalla());
    await until(async () => {
      const guardada = (await get("phases")).phases.find((p) => p.name === nombre);
      return guardada && guardada.light_minutes === 17 * 60 && guardada.day.temp === 27;
    }, "la fase no quedó en 17 h y 27 °C al revés");
  } finally {
    pendiente = null;
    await post("phases", tablaFases(antes));
  }
});

await test("parcial: guardar el horario de una fase no pisa el clima de otra", async () => {
  const antes = await get("phases");
  const otra = antes.phases.find((p) => p.name !== antes.active);
  assert(otra, "hace falta otra fase");
  try {
    await abrir("fases");
    const fresco = await get("phases");
    const cambiada = structuredClone(fresco);
    const ajena = cambiada.phases.find((p) => p.name === otra.name);
    const temperatura = ajena.day.temp === 27 ? 26 : 27;
    ajena.day = {...ajena.day, temp: temperatura};
    await post("phases", tablaFases(cambiada));
    const fila = $(`[data-fase-editor="${antes.active}"]`);
    const horas = campo(fila, "Horas de luz");
    const minutos = Math.round(Number(horas.value) * 60) === 16 * 60 ? 15 : 16;
    await escribir(horas, minutos);
    await clic(guardarPantalla());
    await until(async () => {
      const data = await get("phases");
      const mia = data.phases.find((p) => p.name === antes.active);
      const suya = data.phases.find((p) => p.name === otra.name);
      return mia && mia.light_minutes === minutos * 60 && suya && suya.day.temp === temperatura;
    }, "guardar una fase pisó el clima de la otra");
  } finally {
    pendiente = null;
    await post("phases", tablaFases(antes));
  }
});
