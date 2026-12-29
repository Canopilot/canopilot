// En Controladores, un ambiente con keys que deja fuera un aire nuevo lo avisa con «Aire nuevo» y «Sumar al
// ambiente», que guarda por la barra del pie con las keys nuevas; el campo Objetivo explica vacío vs. fijo.

const equiposAire156 = [{id: "diseno", kind: "potencia", driver: "esphome", host: "127.0.0.1", status: "online", cp_node: false,
  seen: [], settings: [], links: [
    {entity: "climate/Aire A", key: "diseno/aire_a", role: "aire"},
    {entity: "climate/Aire B", key: "diseno/aire_b", role: "aire"}]}];
const ambiente156 = {id: "ambiente", name: "Ambiente", variable: "temp", enabled: true, source: {op: "average", points: ["clima"]},
  targets: [], band: 2, outputs: [{role: "aire", direction: "lowers", keys: ["diseno/aire_a"]}], pulse_s: 5, wait_s: 120};
const mod156Aire = (fx) => { fx.controllers = []; fx.outputs = [salidaDiseno("diseno/aire_a"), salidaDiseno("diseno/aire_b")]; };
const ambienteOverride156 = {devices: {devices: equiposAire156}, controllers: {controllers: [ambiente156]}};

await test("aire: el campo Objetivo explica que vacío sigue a la fase y con un valor queda fijo", async () => {
  await conEstado(mod156Aire, async () => {
    const card = await until(() => $('[data-control="ambiente"]'), "la tarjeta del ambiente");
    $("details.editor", card).open = true;
    const nota = await until(() => $(".objetivo-nota", card), "la nota del Objetivo");
    assert(nota.textContent.trim() === "Vacío: sigue a la fase. Con un valor: queda fijo.", "texto de la nota: " + nota.textContent);
  }, "controladores", ambienteOverride156);
});

// El módulo Aire maneja (sin ambiente dueño del aire): la tarjeta de temperatura ya no repite la consigna como chip
// (a propósito); su objetivo es el del aire, y sin manejo del aire vuelve al de la fase.
await test("aire: con el módulo Aire manejando, la tarjeta de temperatura no repite la consigna y muestra su objetivo", async () => {
  for (const [idle, espera] of [["", true], ["sin_contacto", false]]) {
    await conEstado((s) => {
      s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle, output: "aire/aire", device: "aire", setpoint: 23,
        target: 24, temp: 24, emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: true}};
    }, async () => {
      const card = await until(() => $(".metric.temp"), "la tarjeta de temperatura");
      const chip = [...card.querySelectorAll(".fila-equipos [data-equipo-activo]")].find((c) => /Aire 23 °C/.test(c.textContent));
      assert(!chip, "la tarjeta de temperatura repite la consigna del aire como chip con idle «" + idle + "»: " + card.textContent);
      if (espera) assert(/Objetivo de día 24/.test(card.textContent), "falta el objetivo del aire (24 °C) en la tarjeta de temperatura: " + card.textContent);
    });
  }
});
