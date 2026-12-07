// Regar y Parar no ofrecen Deshacer: no hay stop ni un riego nuevo detrás del aviso.
await test("riego: Regar 1 min no trae Deshacer", () => conRiegoOrdenes(async (llamadas) => {
  const ahora = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
  $$(".toast").forEach((t) => t.remove());
  // Con dos válvulas el botón nace deshabilitado. En la corrida completa, 03-riego.js deja riego:zona en 2.
  await escribir(campo(ahora, "Zona"), 1);
  await escribir(campo(ahora, "Unidad"), "min");
  await escribir(campo(ahora, "Cantidad"), 1);
  await clic($$("button", ahora).find((b) => b.textContent === "Regar 1 min"));
  const aviso = await until(() => $$(".toast").find((t) => t.textContent.includes("Riego de 1 min pedido")), "el aviso");
  assert(!$$("button", aviso).some((b) => b.textContent === "Deshacer"), "Regar 1 min ofrece Deshacer");
  await sleep(150);
  assert(llamadas.length === 1 && llamadas[0].path === "irrigate" && !llamadas.some((l) => l.path === "irrigate/stop"), "salio otra orden: " + JSON.stringify(llamadas));
}));
