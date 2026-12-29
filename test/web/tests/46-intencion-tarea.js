  async function conIntencionTarea(vista, tipo, verificar) {
    const st = await get("state");
    const output = (st.outputs || []).find((o) => o.key === "potencia/deshumidificador")?.key;
    assert(output, "falta la salida simulada");
    const manual = tipo === "manual";
    const tarea = {id: "intencion-tarea", name: "Prueba de intención", path: tipo, body:
      manual ? {output, on: true, minutes: 10} : {zone: 1, seconds: 30}};
    const editada = {...tarea, body: manual ? {output, on: false, minutes: 8} : {zone: 1, seconds: 45}};
    const ctx = {tasks: [tarea], posts: [], tarea, editada, hold: false, race: false};
    const f0 = window.fetch;
    const json = (data, status = 200) => new Response(JSON.stringify(data), {status});
    window.fetch = async (u, o) => {
      const url = String(u);
      if (url.endsWith("/cp/api/tasks") && (!o?.method || o.method === "GET")) {
        if (ctx.hold) await new Promise((resolve) => { ctx.release = resolve; });
        return json({tasks: ctx.tasks});
      }
      if (o?.method === "POST" && /\/cp\/api\/(manual|irrigate|tasks\/run)$/.test(url)) {
        ctx.posts.push({url, body: JSON.parse(o.body)});
        if (ctx.race && url.endsWith("/tasks/run")) {
          ctx.tasks = [editada];
          return json({error: "la tarea cambió", campo: "task"}, 409);
        }
        return json({ok: true});
      }
      return f0(u, o);
    };
    ctx.row = () => $('[data-task-id="intencion-tarea"]');
    ctx.run = () => $("[data-order]", ctx.row());
    ctx.resumen = () => ctx.run()?.title || ctx.row()?.textContent;
    try {
      await abrir(vista === "tareas" ? "control/tareas" : vista, true);
      await until(ctx.row, "la tarjeta de tarea");
      $$(".toast").forEach((t) => t.remove());
      await verificar(ctx);
    } finally { ctx.release?.(); window.fetch = f0; }
  }

  for (const vista of ["tareas"]) {
    for (const tipo of ["manual", "irrigate"]) {
      for (const cambio of ["editada", "borrada"]) {
        await test(vista + " frena tarea " + tipo + " " + cambio, () => conIntencionTarea(vista, tipo, async (ctx) => {
          const override = $("input[data-draft]", ctx.row());
          if (override) await escribir(override, 7);
          ctx.tasks = cambio === "editada" ? [ctx.editada] : [];
          await clic(ctx.run());
          await until(() => ctx.posts.length || (cambio === "borrada" ? !ctx.row() :
            ctx.resumen()?.includes(tipo === "manual" ? "8" : "45 s")), "el resultado de tocar la tarjeta vieja");
          assert(ctx.posts.length === 0, "salió una orden con la tarjeta vieja: " + JSON.stringify(ctx.posts));
          if (cambio === "borrada") {
            assert(!ctx.row(), "la tarjeta borrada siguió visible");
            return;
          }
          if (override) assert($("input[data-draft]", ctx.row())?.value === "", "la duración puntual quedó aplicada a otra revisión");
          assert($$(".toast").some((t) => t.textContent.includes("Volver a tocar Ejecutar")), "no pidió otro toque");
          await clic(ctx.run());
          await until(() => ctx.posts.length, "el segundo pedido");
          assert(ctx.posts.length === 1 && ctx.posts[0].url.endsWith("/tasks/run"), "el segundo toque no hizo un pedido protegido");
          assert(JSON.stringify(ctx.posts[0].body.task) === JSON.stringify(ctx.editada), "se envió otra tarea");
        }));
      }
    }
  }

  await test("un conflicto del master refresca sin reenviar la tarea", () => conIntencionTarea("tareas", "manual", async (ctx) => {
    ctx.race = true;
    await clic(ctx.run());
    await until(() => ctx.posts.length, "el pedido protegido");
    assert(ctx.posts.length === 1 && ctx.posts[0].url.endsWith("/tasks/run"), "no se envió un único pedido protegido");
    await until(() => ctx.resumen()?.includes("8 min"), "la tarjeta refrescada tras el conflicto");
    assert($$(".toast").some((t) => t.textContent.includes("Volver a tocar Ejecutar")), "no pidió otro toque");
  }));

  await test("doble toque con lectura lenta pide un solo riego y el acuse no declara avance", () => conIntencionTarea("tareas", "irrigate", async (ctx) => {
    ctx.hold = true;
    const run = ctx.run();
    run.click();
    run.click();
    await until(() => ctx.release || ctx.posts.length, "la relectura o el pedido de riego");
    ctx.hold = false;
    ctx.release?.();
    await until(() => $$(".toast").some((t) => t.dataset.order === "riego" || /Riego pedido|Riego de la tarea enviado/.test(t.textContent)), "el acuse de riego");
    assert(ctx.posts.length === 1, "salió más de un pedido: " + JSON.stringify(ctx.posts));
    assert($$(".toast").some((t) => t.textContent === "Riego pedido"), "el acuse no dice Riego pedido");
  }));
