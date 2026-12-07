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

// El módulo Aire maneja (sin ambiente dueño del aire): la tarjeta de temperatura muestra la consigna como salida, bajo el estado.
await test("aire: con el módulo Aire manejando, la tarjeta de temperatura muestra «Aire 23 °C» bajo el estado", async () => {
  for (const [idle, espera] of [["", true], ["sin_contacto", false]]) {
    await conEstado((s) => {
      s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle, output: "aire/aire", device: "aire", setpoint: 23,
        target: 24, temp: 24, emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: true}};
    }, async () => {
      const card = await until(() => $(".metric.temp"), "la tarjeta de temperatura");
      const chip = [...card.querySelectorAll(".fila-equipos [data-equipo-activo]")].find((c) => /Aire 23 °C/.test(c.textContent));
      assert(!!chip === espera, (espera ? "falta" : "sobra") + " el chip «Aire 23 °C» con idle «" + idle + "»: " + card.textContent);
      if (espera) {
        const ultimoDato = card.querySelector(".fila-estado") || card.querySelector(".big");
        assert(ultimoDato.compareDocumentPosition(chip) & Node.DOCUMENT_POSITION_FOLLOWING, "el chip no va debajo de la lectura o el estado");
      }
    });
  }
});
