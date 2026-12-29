// Ejecutar vuelve a leer /tasks. Si se borró o el pedido falla, no sale la orden vieja.
const tareaManual = (key, minutes) => ({id: "ventilar", name: "Ventilar", path: "manual", body: {output: key, on: false, minutes}});

async function conTareas(modoAlClick, fn) {
  const st = await get("state");
  const key = (st.outputs || []).find((o) => o && o.key && !o.climate)?.key;
  assert(key, "la sala de prueba no publica una salida");
  const lista = [tareaManual(key, 10)];
  const posts = [];
  let modo = "lista";
  const f0 = window.fetch;
  window.fetch = (u, o) => {
    const url = String(u);
    if (url.endsWith("/cp/api/tasks") && (!o || !o.method || o.method === "GET")) {
      if (modo === "falla") return Promise.resolve(new Response(JSON.stringify({error: "no"}), {status: 500, headers: {"Content-Type": "application/json"}}));
      const tasks = modo === "vacia" ? [] : lista;
      return Promise.resolve(new Response(JSON.stringify({tasks}), {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    if (["/cp/api/manual", "/cp/api/tasks/run"].some((p) => url.endsWith(p)) && o?.method === "POST") {
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  try {
    await abrir("control/tareas", true);
    const boton = await until(() => $('[data-task-id="ventilar"] [data-order]'), "el boton Ejecutar");
    modo = modoAlClick;
    await clic(boton);
    await fn(posts, key);
  } finally { window.fetch = f0; }
}

await test("tareas: si se borro al ejecutar, no corre la que habia en pantalla", async () => {
  await conTareas("vacia", async (posts) => {
    const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("ya no está")), "el aviso de tarea borrada");
    assert(aviso, "no aviso que la tarea ya no esta");
    await sleep(150);
    assert(posts.length === 0, "corrio la tarea borrada: " + JSON.stringify(posts));
  });
});
await test("tareas: si no puede revalidar, no corre la copia vieja", async () => {
  await conTareas("falla", async (posts) => {
    const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("No se pudo revalidar")), "el aviso de revalidacion");
    assert(aviso, "no aviso que no pudo revalidar");
    await sleep(150);
    assert(posts.length === 0, "corrio sin revalidar: " + JSON.stringify(posts));
  });
});
