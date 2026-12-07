// Tarjeta Aire: con el módulo prendido el aire sale de Salidas y tiene su tarjeta, sin ON/AUTO/OFF.
// El nodo Aire dedicado tiene la misma tarjeta de acceso en manual y en automático.
const aireTarjeta = (extra) => (s) => {
  s.outputs = s.outputs.filter((o) => o.key !== "aire/aire").concat([{...s.outputs[0], key: "aire/aire", on: true, observed: true, manual: false,
    manual_cmd: null, reported: null, command: null, effective_command: null}]);
  s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle: "", output: "aire/aire", device: "aire", setpoint: 26, target: 27, temp: 28,
    emergency: false, alarm: false, door_open: false, text: "Retomo tras el reinicio: consigna 26 °C, la mejor conocida del día.",
    equipment: {device: "aire", assistant: true, configured: true}, ...extra};
};
const filaAire = () => $$("#app details.salida").find((d) => d.dataset.key === "aire/aire");

await test("aire: con el módulo prendido tiene su tarjeta y no figura en Salidas", async () => {
  await conEstado(aireTarjeta({}), async () => {
    const card = await until(() => $(".aire-card[data-aire]"), "la tarjeta del Aire");
    assert($("[data-aire-estado]", card).textContent === "Consigna automática", "estado: " + $("[data-aire-estado]", card).textContent);
    // El porqué de la última corrección es de otro momento: Estado muestra sólo modo, objetivo y consigna.
    assert(/Dinámico/.test($(".aire-modo", card)?.textContent) && !$(".aire-texto", card) && !/Retomo tras el reinicio/.test(card.textContent), "falta el modo o sigue el porqué viejo: " + card.textContent);
    assert(!$(".selector-salida, button", card) && $$("a.btn", card).length === 1 && $("a.btn", card).getAttribute("href") === "#aire", "la tarjeta trae otros controles que Abrir Aire");
    assert(!filaAire() && !$("[data-resumen-salida='aire/aire']"), "el aire sigue en Salidas");
    const salidas = $("[data-portada='salidas']");
    assert(!salidas || salidas.compareDocumentPosition(card) & Node.DOCUMENT_POSITION_PRECEDING, "la tarjeta de Aire no queda antes de Salidas");
  });
});

await test("aire: forzado apagado dice «Apagado forzado» sin texto ni consigna", async () => {
  await conEstado(aireTarjeta({idle: "apagado_forzado"}), async () => {
    const card = await until(() => $(".aire-card[data-aire]"), "la tarjeta del Aire");
    const pill = $("[data-aire-estado]", card);
    assert(pill.textContent === "Apagado forzado" && pill.classList.contains("off"), "pastilla: " + pill.outerHTML);
    assert(!$(".aire-texto", card) && !/Forzar|Soltar|próxima revisión/i.test(card.textContent), "forzado trae descripción: " + card.textContent);
    assert(!/26\s°C/.test(card.textContent), "forzado muestra la consigna: " + card.textContent);
  });
});

await test("aire: en Manual el nodo dedicado conserva el acceso único y queda sin controles binarios", async () => {
  await conEstado(aireTarjeta({enabled: false, mode: "manual", idle: "apagado"}), async () => {
    const card = await until(() => $(".aire-card[data-aire]"), "la tarjeta del Aire");
    assert(!filaAire() && !$("button, .selector-salida", card), "hay un segundo control del Aire");
    assert($("[data-aire-estado]", card).textContent === "Consigna manual" && $("a.btn[href='#aire']", card), "falta el modo manual o el acceso");
  });
});
