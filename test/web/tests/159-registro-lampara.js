// T94 altura de la lámpara: muestra «N cm, hace D días» y manda sólo lo que cambió a light/height.
await test("Luces: la altura anotada dice cuántos cm y hace cuántos días, y guardar manda sólo lo cambiado", () => conDiseno(async (fx) => {
  fx.data.room.lamp_height_cm = 130;
  fx.data.room.lamp_height_at = Math.floor(Date.now() / 1000) - 3 * 86400 - 600;
  fx.data.room.lamp_height_max_cm = null;
  await abrir("luces", true);
  const tarjeta = await until(() => $("[data-altura-lampara]"), "la tarjeta de altura");
  assert(/130\s*cm, hace 3 días/.test($("[data-altura-dato]", tarjeta).textContent), "dato inesperado: " + $("[data-altura-dato]", tarjeta)?.textContent);
  const guardar = $$("button", tarjeta).find((b) => b.textContent === "Guardar altura");
  await escribir(campo(tarjeta, "Distancia a la copa (cm)"), 100);
  await clic(guardar);
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "light/height"), "el POST light/height");
  assert(pedido.body.cm === 100 && !("max_cm" in pedido.body), "cuerpo inesperado: " + JSON.stringify(pedido.body));
}));

await test("Luces: una altura fuera de 1 a 500 cm bloquea guardar", () => conDiseno(async (fx) => {
  fx.data.room.lamp_height_cm = null; fx.data.room.lamp_height_at = null; fx.data.room.lamp_height_max_cm = null;
  await abrir("luces", true);
  const tarjeta = await until(() => $("[data-altura-lampara]"), "la tarjeta de altura");
  const guardar = $$("button", tarjeta).find((b) => b.textContent === "Guardar altura");
  await escribir(campo(tarjeta, "Avisar si pasa de (cm)"), 900);
  assert(guardar.disabled, "deja guardar 900 cm");
  await escribir(campo(tarjeta, "Avisar si pasa de (cm)"), 60);
  assert(!guardar.disabled, "no deja guardar 60 cm");
  await clic(guardar);
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "light/height"), "el POST light/height");
  assert(pedido.body.max_cm === 60 && !("cm" in pedido.body), "cuerpo inesperado: " + JSON.stringify(pedido.body));
}));
