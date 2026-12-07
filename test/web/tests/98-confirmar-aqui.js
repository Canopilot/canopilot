// Confirmación en el lugar (confirmarAqui de comun-base.js): la pregunta sale junto al botón tocado, Cancelar no manda nada y no se usa window.confirm.
await test("confirmar en el lugar: Ciclo nuevo pregunta junto al botón y Cancelar no manda el ciclo", async () => {
  const f0 = window.fetch, nativo = window.confirm, enviados = [], nativas = [];
  window.confirm = (m) => { nativas.push(m); return true; };
  window.fetch = (u, o) => String(u).endsWith("/cp/api/cycle") && o?.method === "POST"
    ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})))
    : f0(u, o);
  try {
    await abrir("fases");
    await until(() => { const b = $("#app [data-ciclo-nuevo]"); return b && !b.disabled ? b : null; }, "el botón Ciclo nuevo habilitado");
    await clic($("#app [data-ciclo-nuevo]"));
    const panel = await until(() => $("[data-confirmar]"), "la pregunta de Ciclo nuevo en el lugar");
    assert(panel.previousElementSibling === $("#app [data-ciclo-nuevo]"), "la pregunta no quedó junto al botón Ciclo nuevo");
    assert(panel.textContent.includes("Se archiva el ciclo actual"), "la pregunta no dice que se archiva el ciclo: " + panel.textContent.trim());
    await clic($("button.ghost", panel));
    await until(() => !$("[data-confirmar]"), "que la pregunta se cierre al cancelar");
    assert(enviados.length === 0, "Cancelar mandó POST cycle: " + JSON.stringify(enviados));
    assert(nativas.length === 0, "se usó window.confirm nativo: " + nativas.join(" | "));
  } finally { window.fetch = f0; window.confirm = nativo; }
});

// Forzar apagado sólo existe con salida de aire, y Soltar (forzado ya activo) no pregunta: por eso el test se registra sólo en ese caso, como 17-aire.js.
// El cuarto arranca con el aire forzado (manual de cuarto.sh) y en la corrida entera lo suelta 17-aire.js; en una tanda de
// sim/web_test.sh que empieza después, el cuarto llega recién armado: se suelta acá para no depender del orden.
if ((await get("state")).aire?.output && (await get("state")).aire.idle === "apagado_forzado") {
  await post("auto", {output: (await get("state")).aire.output});
  await until(async () => (await get("state")).aire.idle !== "apagado_forzado", "el aire soltado antes de Forzar apagado");
}
if ((await get("state")).aire?.output && (await get("state")).aire.idle !== "apagado_forzado") await test("confirmar en el lugar: Forzar apagado del aire pregunta junto al botón y Cancelar no manda manual", () => conOrdenes(async (llamadas) => {
  const nativo = window.confirm, nativas = [];
  window.confirm = (m) => { nativas.push(m); return true; };
  try {
    const forzar = await until(() => { const b = $("[data-aire-forzar]"); return visible(b) && b.textContent === "Forzar apagado" ? b : null; }, "el botón Forzar apagado del aire");
    await clic(forzar);
    const panel = await until(() => $("[data-confirmar]"), "la pregunta de Forzar apagado en el lugar");
    assert(panel.previousElementSibling === forzar, "la pregunta no quedó junto a Forzar apagado");
    assert(panel.textContent.includes("Apagar el aire"), "la pregunta no pide apagar el aire: " + panel.textContent.trim());
    assert($$("button", panel).some((b) => b.textContent === "Apagar el aire"), "el panel no trae el botón Apagar el aire");
    await clic($("button.ghost", panel));
    await until(() => !$("[data-confirmar]"), "que la pregunta se cierre al cancelar");
    assert(llamadas.length === 0, "Cancelar mandó una orden al aire: " + JSON.stringify(llamadas));
    assert(nativas.length === 0, "se usó window.confirm nativo: " + nativas.join(" | "));
  } finally { window.confirm = nativo; }
}, "aire"));
