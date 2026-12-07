// Regresiones: los puntos retirados, las entidades de otro firmware y las órdenes que requieren revisión.
  await test("referencias: el virtual conserva un punto retirado y lo marca ausente", async () => {
    const pts = knownPoints([{key: "vivo/temp", value: null}], [], ["retirado"]);
    const picker = pointPicker(pts, ["retirado"], "");
    assert(/ausente/.test($('[data-punto="retirado"]', picker.el).textContent), "confunde un punto retirado con una lectura sin datos");
    assert(!/ausente/.test($('[data-punto="vivo"]', picker.el).textContent), "un sensor sin lectura no es un punto ausente");
    assert(picker.value()[0] === "retirado", "borró la referencia retirada");
  });

  await test("referencias: quitar enumera señales y virtuales transitivos antes de confirmar", async () => {
    const d = {id: "clima", remove_impact: {signals: ["clima/temp"], outputs: [], virtuals: ["promedio", "respaldo"]}};
    const el = impactoQuitarEquipo(d);
    assert(el.textContent.includes("clima/temp") && el.textContent.includes("promedio") && el.textContent.includes("respaldo"), "el impacto no incluye referencias transitivas");
    assert(/historial/.test(el.textContent), "no aclara qué pasa con el historial");
  });

  await test("referencias: inventario distingue nuevas y ausentes y permite limpiar sólo ausentes", async () => {
    const posts = [], anterior = api;
    api = async (path, body) => { posts.push({path, body}); return {}; };
    try {
      const el = inventarioEquipo({id: "clima", inventory: {known: true, collecting: false, added: ["sensor/Nuevo"], missing: ["sensor/Viejo"]}}, () => {});
      // Se nombran por el borne, sin el tipo crudo («sensor/»).
      const agregadas = $('[data-inventory-added]', el).textContent;
      assert(agregadas.includes("Nuevo") && !agregadas.includes("sensor/"), "falta la entidad nueva: " + agregadas);
      assert($('[data-inventory-missing]', el).textContent.includes("Viejo (no existe)") && !$('[data-inventory-missing]', el).textContent.includes("sensor/"), "falta la entidad ausente");
      const boton = $('[data-prune-missing]', el);
      await clic(boton); assert(posts.length === 0, "limpió sin mostrar confirmación");
      await clic(boton);
      assert(posts.length === 1 && posts[0].path === "devices/prune" && posts[0].body.id === "clima", "limpieza no usa el endpoint acotado");
    } finally { api = anterior; }
  });

  await test("revisión: regla pendiente conserva la marca hasta revisar su propio editor", async () => {
    const anterior = CTX;
    CTX = {...CTX, telegram: true, tocaDe: () => [], sensores: [], salidas: [], reglas: ["pendiente"], fases: [], controladores: []};
    try {
      const r = {id: "pendiente", name: "Pendiente", enabled: false, review: true, when: {kind: "every", minutes: 10}, if: [], do: [{kind: "notify", text: "Aviso"}]};
      const f = ruleForm(r, validator());
      assert(f.collect().review === true, "guardar otra regla borra review de ésta");
      assert(f.collect().enabled === false, "reactivó la regla sola");
      assert($('[data-rule-review]', f.el), "falta Revisar");
      await clic($('[data-rule-reviewed]', f.el));
      assert(f.collect().review !== true && f.collect().enabled === false, "revisar debe liberar la marca sin activar automáticamente");
    } finally { CTX = anterior; }
  });

  await test("revisión: tarea pendiente bloquea Ejecutar en Estado y en Control", async () => {
    const task = {id: "pendiente", name: "Ventilar", review: true, path: "manual", body: {output: "potencia/salida1", on: true, minutes: 2}};
    const b = botonEjecutarTarea([], task, "Ejecutar", () => {});
    assert(b.disabled && /Revisar/.test(b.textContent), "la tarea pendiente todavía ofrece ejecutar");
  });
