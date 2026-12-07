// El manual de CO₂ no pasa de 5 min: ni al guardar la tarea ni al ejecutarla.
const json = (x, status = 200) => Promise.resolve(new Response(JSON.stringify(x), {status, headers: {"Content-Type": "application/json"}}));

async function conSalidaCo2(tasks, fn) {
  const st = JSON.parse(JSON.stringify(await get("state")));
  const dev = JSON.parse(JSON.stringify(await get("devices")));
  st.outputs = [...(st.outputs || []).filter((o) => o.key !== "sala/co2"), {key: "sala/co2", on: false, manual: false, observed: false}];
  dev.devices = [...(dev.devices || []), {id: "sala-gas", driver: "esphome", links: [{key: "sala/co2", role: "co2", label: "Valvula CO2", entity: "switch/co2"}]}];
  const posts = [];
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/state") && (!o || !o.method || o.method === "GET")) return json(st);
    if (url.endsWith("/cp/api/devices") && (!o || !o.method || o.method === "GET")) return json(dev);
    if (url.endsWith("/cp/api/tasks") && (!o || !o.method || o.method === "GET")) return json({tasks});
    if (["/cp/api/tasks", "/cp/api/manual", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o?.method === "POST") {
      posts.push({path: url.split("/cp/api/")[1], body: JSON.parse(o.body)});
      return json(url.endsWith("/cp/api/tasks") ? {tasks: []} : {});
    }
    return f0(u, o);
  };
  try { await fn(posts); } finally { window.fetch = f0; }
}

await test("tareas: CO2 de mas de 5 min no se guarda y el campo avisa el tope", async () => {
  await conSalidaCo2([], async (posts) => {
    await abrir("control/tareas");
    await nuevaTarea();
    const salida = campo($(".tareas-editor"), "Salida");
    assert(salida && [...salida.options].some((o) => o.value === "sala/co2"), "falta la salida de CO2");
    salida.value = "sala/co2";
    salida.dispatchEvent(new Event("change", {bubbles: true}));
    const minutos = await until(() => {
      const m = campo($(".tareas-editor"), "Minutos");
      return m && m.max === "5" ? m : null;
    }, "el tope de 5 min");
    await escribir(campo($(".tareas-editor"), "Nombre de tarea"), "Gas largo");
    const caja = campo($(".tareas-editor"), "Minutos");
    caja.value = "30";
    caja.dispatchEvent(new Event("input", {bubbles: true}));
    await clic($$("button", $(".tareas-editor")).find((b) => b.textContent === "Guardar tarea"));
    const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("no pasa de 5")), "el aviso de 5 min");
    assert(aviso, "no aviso el tope");
    await sleep(150);
    assert(posts.length === 0, "guardo la tarea: " + JSON.stringify(posts));
    assert(campo($(".tareas-editor"), "Minutos").value === "30", "reescribio los 30 min");
    assert(minutos.max === "5", "el tope no quedo en 5");
  });
});

await test("tareas: ejecutar CO2 de mas de 5 min no manda la orden", async () => {
  const tarea = {id: "gas30", name: "Gas", path: "manual", body: {output: "sala/co2", on: true, minutes: 30}};
  await conSalidaCo2([tarea], async (posts) => {
    await abrir("control/tareas", true);
    const fila = await until(() => $('[data-task-id="gas30"]'), "la fila");
    await clic($("[data-order]", fila));
    const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("no pasa de 5")), "el aviso de 5 min");
    assert(aviso, "no aviso el tope");
    await sleep(150);
    assert(posts.length === 0, "mando el manual: " + JSON.stringify(posts));
  });
});
