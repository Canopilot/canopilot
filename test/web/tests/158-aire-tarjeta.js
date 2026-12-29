// Fila Aire: con el módulo prendido el aire sale de Salidas y vive en Equipos como una fila, sin ON/AUTO/OFF.
// (No hay tarjeta de Aire en Estado: su fila de Equipos es el equivalente.)
// El nodo Aire dedicado tiene la misma fila de acceso en manual y en automático.
const aireTarjeta = (extra) => (s) => {
  s.outputs = s.outputs.filter((o) => o.key !== "aire/aire").concat([{...s.outputs[0], key: "aire/aire", on: true, observed: true, manual: false,
    manual_cmd: null, reported: null, command: null, effective_command: null}]);
  s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle: "", output: "aire/aire", device: "aire", setpoint: 26, target: 27, temp: 28,
    emergency: false, alarm: false, door_open: false, text: "Retomo tras el reinicio: consigna 26 °C, la mejor conocida del día.",
    equipment: {device: "aire", assistant: true, configured: true}, ...extra};
};
const filaAire = () => $$("#app details.salida").find((d) => d.dataset.key === "aire/aire");
const filaAireEquipos = () => $("a.fila-salida[data-aire]");

await test("aire: con el módulo prendido su fila está en Equipos, sin otros controles y no figura en Salidas", async () => {
  await conEstado(aireTarjeta({}), async () => {
    const fila = await until(filaAireEquipos, "la fila del Aire en Equipos");
    assert($("[data-aire-estado]", fila).textContent === "Prendido", "estado: " + $("[data-aire-estado]", fila).textContent);
    // Estado muestra sólo el estado, lo que mantiene y lo que pide: sin el porqué de la última corrección.
    assert(/mantiene 27\s°C, le pide 26\s°C/.test($(".salida-sub", fila)?.textContent) && !/Retomo tras el reinicio/.test(fila.textContent), "falta lo que mantiene o pide, o sigue el porqué viejo: " + fila.textContent);
    assert(!$(".selector-salida, button", fila) && fila.getAttribute("href") === "#aire", "la fila trae otros controles que Abrir Aire");
    assert(!filaAire() && !$("[data-resumen-salida='aire/aire']"), "el aire sigue en Salidas");
    const salidas = $("[data-portada='salidas']");
    assert(salidas && salidas.contains(fila), "la fila del Aire no está dentro de Equipos");
  });
});

await test("aire: forzado apagado dice «Apagado forzado» sin texto ni consigna", async () => {
  await conEstado(aireTarjeta({idle: "apagado_forzado"}), async () => {
    const fila = await until(filaAireEquipos, "la fila del Aire en Equipos");
    const pill = $("[data-aire-estado]", fila);
    assert(pill.textContent === "Apagado forzado" && pill.classList.contains("off"), "pastilla: " + pill.outerHTML);
    assert(!$(".salida-sub", fila) && !/Forzar|Soltar|próxima revisión/i.test(fila.textContent), "forzado trae descripción: " + fila.textContent);
    assert(!/26\s°C/.test(fila.textContent), "forzado muestra la consigna: " + fila.textContent);
  });
});

await test("aire: en Manual el nodo dedicado conserva el acceso único y queda sin controles binarios", async () => {
  await conEstado(aireTarjeta({enabled: false, mode: "manual", idle: "apagado"}), async () => {
    const fila = await until(filaAireEquipos, "la fila del Aire en Equipos");
    assert(!filaAire() && !$("button, .selector-salida", fila), "hay un segundo control del Aire");
    assert(fila.dataset.modo === "manual" && fila.getAttribute("href") === "#aire", "falta el modo manual o el acceso");
  });
});
