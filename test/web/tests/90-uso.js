// Riego en uso: el singular de «1 riego hoy» y el nombre único de la Zona máxima.
await test("riego: un solo riego hoy dice «1 riego hoy», no «1 riegos»", () => conRiego(async (fx) => {
  fx.data.state.irrigation = {...fx.data.state.irrigation, running: false,
    today: [{zone: 1, at: "07:00", s: 60, ml: null, origin: "manual", completed: true}],
    next: [{zone: 1, at: "19:00", s: 120, ml: null}]};
  await abrir("riego", true);
  await until(() => $('[data-riego="hoy"]'), "la sección Hoy");
  const texto = document.querySelector("#app").innerText;
  assert(/\b1 riego hoy\b/.test(texto) && !/1 riegos hoy/.test(texto), "plural con un solo riego: " + texto.match(/.{0,20}riegos? hoy.{0,20}/)?.[0]);
}));

await test("CO₂ estado: Sólo lectura enlaza a Ambiente para poner objetivo", async () => {
  await conEstado((fx) => { sinCo2(fx); fx.sensors.push({key: "gas/co2", value: 901.6, age_s: 2}); }, async () => {
    const m = $(".metric.co2");
    const enlace = m && $$("a", m).find((a) => /Poner objetivo/.test(a.textContent));
    assert(enlace, "Sólo lectura no ofrece «Poner objetivo»: " + (m && m.innerText));
    assert(enlace.getAttribute("href") === "#control/ambiente", "«Poner objetivo» no va a Ambiente: " + enlace.getAttribute("href"));
  });
});

await test("Control › Tareas: Nueva tarea abre el editor con un clic", async () => {
  await abrir("control/tareas");
  await nuevaTarea();
});

await test("Control › Tareas: la fila no repite «toca:», el resumen ya dice la salida", async () => {
  await conEstado(() => {}, async () => {
    const fx = JSON.parse(JSON.stringify(await get("state")));
    const output = fx.outputs.find((o) => o.key === "potencia/aire") || fx.outputs.find((o) => !o.climate);
    assert(output, "el fixture no publica una salida para la tarea");
    const f0 = window.fetch;
    const tasks = [{id: "t1", name: "Ventilar", path: "manual", body: {output: output.key, minutes: 30}}];
    window.fetch = (u, o = {}) => (String(u).endsWith("/cp/api/tasks") && o.method !== "POST")
      ? Promise.resolve(new Response(JSON.stringify({tasks}))) : f0(u, o);
    try {
      await abrir("control/tareas");
      const fila = await until(() => $('.task-row[data-task-id="t1"]'), "la fila de la tarea");
      assert(!$(".tarea-toca", fila) && !/toca:/.test(fila.innerText), "la fila repite «toca:»: " + fila.innerText);
      assert(/Manual · /.test(fila.innerText), "el resumen no dice la salida: " + fila.innerText);
    } finally { window.fetch = f0; }
  });
});

await test("Control › Tareas: sin zonas, Regar zona avisa dónde se dan de alta", async () => {
  await conEstado(() => {}, async () => {
    await abrir("control/tareas");
    await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
    await nuevaTarea();
    const tipo = await until(() => $$("#app [data-draft]").find((x) => x.dataset.draft === "tarea:nueva:tipo"), "el tipo de tarea");
    tipo.value = "riego";
    tipo.dispatchEvent(new Event("input", {bubbles: true})); tipo.dispatchEvent(new Event("change", {bubbles: true}));
    await until(() => /Todavía no hay zonas: se dan de alta en Equipos/.test(document.querySelector("#app").innerText) ? true : null, "el aviso de zonas");
  }, "estado", {devices: {devices: []}});
});

// El aviso de exceso está en la fila de la zona del programa (riego-config), no en Ahora. Máximo de la fixture: 60 s.
await test("riego programa: el exceso de la zona usa «Máximo de la zona», sin «Zona max abierta»", () => conRiego(async (fx) => {
  fx.data.devices.devices[0].settings = [zonaMax(60)];
  const zona = {zone: 1, enabled: true, unit: "s", flow_ml_min: 0, prime_s: 0, blocks: [{count: 1, amount: 90, start_min: 120, every_min: 120}]};
  fx.leer = async (path) => (path === "irrigation/programs" ? fx.json({zones: [zona]}) : null);
  fx.data.state.irrigation = {today: [], next: []};
  await abrir("riego-config", true);
  const texto = await until(() => { const f = $('[data-riego="zonas"] [data-zona="1"]'); return f && /supera/.test(f.textContent) ? f.textContent : null; }, "el aviso de exceso de la zona 1");
  assert(texto.includes("Máximo de la zona") && !texto.includes("Zona max abierta"), "nombre de la zona máxima: " + texto);
}));
