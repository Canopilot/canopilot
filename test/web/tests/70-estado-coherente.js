await test("Estado muestra equipos pendientes y el estado de salidas sin abrirlas", async () => {
  const key = "pot/rele";
  const devices = {devices: [{id: "pot", display_name: "Tablero de potencia", status: "confirmed",
    driver: "esphome", seen: [], settings: [], links: [{key, entity: "switch/rele", role: "extractor"}]}]};
  await conEstado((s) => {
    s.devices = {total: 2, new: 0, responding: 1, pending: ["pot"], silent: []};
    s.outputs = [{key, on: false, observed: false, owner: "base", manual: false}];
  }, async (s) => {
    assert(/1 de 2 equipos confirmados/.test($("#frescura").title), $("#frescura").title);
    const fila = () => $("[data-key='pot/rele'] > summary");
    // la pastilla de la fila cerrada ya dice el estado («Apagada»: lo que informa el equipo).
    assert(visible(fila()) && $("[data-salida-estado]", fila())?.textContent === "Apagada", fila()?.textContent);
    s.devices.pending = [];
    s.devices.silent = ["pot"];
    await until(() => /Tablero de potencia.*sin respuesta/.test($("[data-equipos-sin-respuesta]")?.textContent || ""), "identificación del equipo en Estado", 12000);
    assert(/^Tablero de potencia sin respuesta$/.test($("#frescura").textContent), $("#frescura").textContent);
  }, "estado", {devices});
});

await test("Estado avisa transición de atajo sin confundirla con horario ni fallo", async () => {
  const key = "pot/luz";
  const devices = {devices: [{id: "pot", status: "confirmed", seen: [], settings: [],
    links: [{key, entity: "light/luz", role: "luz"}]}]};
  await conEstado((s) => {
    s.devices = {total: 1, new: 0, responding: 1, pending: [], silent: []};
    s.outputs = [{key, on: false, observed: true, owner: "atajo", cause: "Fumigar", command_pending: true, manual: false}];
  }, async () => {
    assert(/apagadas por Fumigar/i.test($(".luz-aviso")?.textContent || ""), "el atajo no explica las luces apagadas");
    assert(!/distinto de la orden|sin respuesta/i.test($("[data-key='pot/luz']").textContent), "la transición se anuncia como fallo");
  }, "estado", {devices});
});
