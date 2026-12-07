// El acuse de una tarea no adelanta lo que informa el estado de riego.
await test("tareas: el acuse de riego dice Riego pedido aunque traiga queued", async () => {
  pedidoRiego = null; // un pedido de otro test no cambia la tarjeta
  const tarea = {id: "encola", name: "Regar", path: "irrigate", body: {zone: 1, seconds: 60}};
  const state = await get("state");
  state.irrigation = {...state.irrigation, running: false, test: null, queue: [], confirmed: true};
  for (const o of state.outputs.filter((o) => o.key.startsWith("riego/"))) {
    o.on = false;
    o.observed = false;
  }
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/state"))
      return Promise.resolve(new Response(JSON.stringify(state)));
    if (url.endsWith("/cp/api/tasks") && (!o || !o.method || o.method === "GET"))
      return Promise.resolve(new Response(JSON.stringify({tasks: [tarea]}), {status: 200, headers: {"Content-Type": "application/json"}}));
    if (["/cp/api/irrigate", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o?.method === "POST")
      return Promise.resolve(new Response(JSON.stringify({ok: true, queued: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    return f0(u, o);
  };
  try {
    await abrir("control/tareas", true);
    const fila = await until(() => $('[data-task-id="encola"]'), "la fila");
    $$('.toast[data-order="riego"]').forEach((t) => t.remove());
    await clic($("[data-order]", fila));
    const aviso = await until(() => $('.toast[data-order="riego"]'), "el acuse de riego");
    assert(aviso.textContent === "Riego pedido", "el acuse anunció avance: " + aviso.textContent);
    await abrir("estado", true);
    assert($("[data-chip-riego]")?.textContent === "Detenido", "la tarjeta cambió de etapa por el acuse: " + $("[data-chip-riego]")?.textContent);
    state.irrigation = {...state.irrigation, running: true, stage: "valve_open", zone: 1};
    await abrir("estado", true);
    assert($("[data-chip-riego]")?.textContent === "Abriendo zona", "la tarjeta no respeta la etapa del estado");
  } finally { window.fetch = f0; }
});
