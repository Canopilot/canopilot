// Debajo de «Confirmado ON», la etiqueta de una salida manual confirmada no muestra «null» (el hijo null de replaceChildren se vuelve texto). Usa sólo helpers de 00-comun.js.
await test("estado: la etiqueta de una salida manual confirmada no lleva null debajo de Confirmado", () => conEstado((fx) => {
  fx.controllers = [];
  fx.outputs = [{key: "nodo/bomba", on: true, observed: true, manual: true, manual_remaining_s: null, manual_until_s: null,
    owner: "manual", cause: "manual", since_s: 1, manual_cmd: {on: true}, command: {on: true, cause: "manual"},
    effective_command: {on: true}, reported: {on: true, on_age_s: 2}}];
}, async () => {
  const confirmacion = await until(() => $("#app [data-confirmacion-manual] [data-salida-estado]")?.closest("[data-confirmacion-manual]"), "la etiqueta de la salida manual confirmada");
  assert(confirmacion.textContent.trim() === "Prendida", "la etiqueta dice «" + confirmacion.textContent + "» en vez de «Prendida» (bomba confirmada a mano)");
  $$("#app [data-confirmacion-manual]").forEach((el) => assert(!el.textContent.includes("null"), "la confirmación muestra null: " + el.textContent));
}));
