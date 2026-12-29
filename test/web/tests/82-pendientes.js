// Una regla con una salida que no existe muestra «Elegí qué salida es «X» →» y lleva al selector. La vista previa de Fumigar no se cierra sola en el redibujo del estado. Usa sólo helpers de 00-comun.js.
await test("reglas: una salida que no existe muestra el enlace y lo lleva al selector", async () => {
  const regla = {id: "regla-sin-salida", enabled: true, when: {kind: "time", at: "10:01"}, if: [], do: [{kind: "switch", output: "potencia/inexistente", on: true, minutes: 2}]};
  await conReglasSimuladas([regla], async () => {
    await abrir("reglas");
    const enlace = await until(() => $('[data-regla="regla-sin-salida"] [data-regla-salida="potencia/inexistente"]'), "el enlace para elegir la salida que no existe");
    assert(visible(enlace), "el enlace existe pero no se ve");
    assert(/^Elegir qué salida es «.+» →$/.test(enlace.textContent.trim()), "el texto del enlace no es el esperado: " + enlace.textContent);
    await clic(enlace);
    const fila = $('[data-regla="regla-sin-salida"]');
    const select = $$("select", fila).find((s) => s.value === "potencia/inexistente");
    assert(fila.querySelector("details.editor")?.open, "el enlace no abrió el editor de la regla");
    assert(select && document.activeElement === select, "el enlace no llevó el foco al selector de la salida");
  });
});

await test("atajos: la vista previa de Fumigar sigue abierta en el redibujo del estado; Cancelar la cierra y no vuelve", () => conAtajos(async () => {
  await abrir("estado");
  await clic(botonAtajo("fumigar"));
  const primera = await until(() => { const p = $("[data-atajo-alcance]"); return p && !p.hidden ? p : null; }, "la vista previa de Fumigar abierta");
  const redibujada = await until(() => { const p = $("[data-atajo-alcance]"); return p && p !== primera ? p : null; }, "el redibujo del estado", 12000);
  assert(visible(redibujada), "el redibujo del estado cerró la vista previa de Fumigar sola");
  await clic($$("button", redibujada).find((b) => /^(Cancelar|Cerrar)$/.test(b.textContent)));
  const despues = await until(() => { const p = $("[data-atajo-alcance]"); return p && p !== redibujada ? p : null; }, "el redibujo posterior a Cancelar", 12000);
  assert(despues.hidden, "después de Cancelar, el redibujo volvió a abrir la vista previa");
}));

await test("atajos: la vista previa abierta no vuelve al cambiar de pantalla y volver", () => conAtajos(async (ctx) => {
  await abrir("estado");
  await clic(botonAtajo("fumigar"));
  await until(() => { const p = $("[data-atajo-alcance]"); return p && !p.hidden; }, "la vista previa de Fumigar abierta");
  await abrir("reglas");
  await abrir("estado");
  const panel = await until(() => $("[data-atajo-alcance]"), "el panel de atajos al volver al estado");
  assert(panel.hidden, "la vista previa volvió sola al cambiar de pantalla y volver");
  assert(ctx.posts.every((p) => p.path !== "shortcut") && !ctx.state.shortcut.active, "abrir la vista previa disparó un atajo");
}));
