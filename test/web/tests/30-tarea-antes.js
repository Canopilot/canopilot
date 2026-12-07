// El ícono describe la acción y conserva la confirmación para una tarea de más de un día.
await test("tareas: la fila dice que apaga y confirma si pasa de un dia", async () => {
  const st = await get("state");
  const key = (st.outputs || []).find((o) => o && o.key && !o.climate)?.key;
  assert(key, "el cuarto de prueba no publica una salida");
  const tarea = {id: "larga", name: "Apagar largo", path: "manual", body: {output: key, on: false, minutes: 9999}};
  const posts = [];
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/tasks") && (!o || !o.method || o.method === "GET"))
      return Promise.resolve(new Response(JSON.stringify({tasks: [tarea]}), {status: 200, headers: {"Content-Type": "application/json"}}));
    if (["/cp/api/manual", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o?.method === "POST") {
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  try {
    await abrir("control/tareas", true);
    const fila = await until(() => $('[data-task-id="larga"]'), "la fila de la tarea");
    const resumen = $("[data-order]", fila).title;
    assert(resumen === "apaga " + (nombreSalidaVisible(key) || key) + " · 9999 min", "resumen: " + resumen);
    await clic($("[data-order]", fila));
    const panel = await until(() => $("[data-confirmar]"), "la confirmación de la tarea");
    assert(fila.contains(panel) && panel.previousElementSibling?.textContent === "Ejecutar una vez", "la confirmación no quedó junto a Ejecutar");
    await clic($("button.ghost", panel));
    await sleep(250);
    assert(posts.length === 0, "corrio igual: " + JSON.stringify(posts));
  } finally { window.fetch = f0; }
});

await test("tareas: un riego de mas de un dia pide confirmacion y no sale si se cancela", async () => {
  const tarea = {id: "riegolargo", name: "Regar largo", path: "irrigate", body: {zone: 1, seconds: 90000}};
  const posts = [];
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/tasks") && (!o || !o.method || o.method === "GET"))
      return Promise.resolve(new Response(JSON.stringify({tasks: [tarea]}), {status: 200, headers: {"Content-Type": "application/json"}}));
    if (["/cp/api/irrigate", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o?.method === "POST") {
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  try {
    await abrir("control/tareas", true);
    const fila = await until(() => $('[data-task-id="riegolargo"]'), "la fila de riego");
    const resumen = $("[data-order]", fila).title;
    assert(resumen === "riega zona 1 · 90000 s", "resumen: " + resumen);
    await clic($("[data-order]", fila));
    const panel = await until(() => $("[data-confirmar]"), "la confirmación del riego");
    await clic($("button.ghost", panel));
    await sleep(200);
    assert(posts.length === 0, "rego igual: " + JSON.stringify(posts));
  } finally { window.fetch = f0; }
});
