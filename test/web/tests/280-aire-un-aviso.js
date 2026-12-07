  // Un Aire guardado en un relé se avisa una sola vez en la tarjeta ([data-aire-fuera], con qué hacer), no
  // también como impedimento del progreso.
  await test("aire: un Aire en un relé tiene un solo aviso en la tarjeta", async () => {
    const links = [{entity: "switch/Salida 1", key: "pot280/s1", role: "aire", label: "", impediment: "aire_place"}];
    const d = {id: "pot280", name: "pot280", label: "", host: "192.0.2.80", port: 80, driver: "esphome", status: "confirmed",
      kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["switch/Salida 1"], units: {},
      settings: [], links, admitted_roles: {"switch/Salida 1": {potencia: ["luz", "deshumidificador", "otro"]}}};
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: [d]});
    card.open = true;
    document.body.append(card);
    try {
      const veces = (card.textContent.match(/equipo Aire por IR/g) || []).length;
      assert(veces === 1, "avisos del Aire fuera de lugar: " + veces);
      assert($("[data-aire-fuera]", card), "se perdió el aviso con qué hacer");
    } finally { card.remove(); }
  });
