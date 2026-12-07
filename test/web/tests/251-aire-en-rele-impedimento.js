  // Un Aire guardado en un relé (config de antes de la regla) no controla. El master lo
  // publica como impedimento «aire_place»: el progreso no lo da por listo, no le pide la protección del compresor y la
  // tarjeta no ofrece «Probar salida» para esa función. El aviso con lo que hay que hacer ([data-aire-fuera]) sigue.
  const i3Pot = (links) => ({id: "pot251", name: "pot251", label: "", host: "192.0.2.51", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: links.map((l) => l.entity), units: {}, settings: [], links,
    admitted_roles: {"switch/Salida 1": {potencia: ["luz", "deshumidificador", "otro"]}, "switch/Salida 2": {potencia: ["luz", "deshumidificador", "otro"]}}});
  const i3Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();

  await test("Aire en un relé: un Aire en un relé se impide por el lugar y no se ofrece para probar", async () => {
    const d = i3Pot([{entity: "switch/Salida 1", key: "pot251/s1", role: "aire", label: "", impediment: "aire_place"},
      {entity: "switch/Salida 2", key: "pot251/s2", role: "luz", label: ""}]);
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: [d]});
    card.open = true;
    document.body.append(card);
    try {
      const etapa = i3Texto($$('[aria-current="step"]', card)[0]);
      assert(etapa === "Funciones asignadas", "etapa «" + etapa + "»");
      // Un solo aviso: el impedimento sigue frenando el progreso, pero no se lista
      // aparte; lo dice sólo [data-aire-fuera].
      const items = $$("[data-impedimentos] li", card).map(i3Texto);
      assert(items.length === 0, "impedimentos " + JSON.stringify(items));
      const probar = $$("[data-progreso-equipo] a", card).map(i3Texto);
      assert(!probar.some((t) => /Aire/.test(t)), "ofrece probar el Aire del relé: " + JSON.stringify(probar));
      assert(probar.some((t) => /Luz/.test(t)), "dejó de ofrecer probar la luz: " + JSON.stringify(probar));
      assert($("[data-aire-fuera]", card), "se perdió el aviso de qué hacer");
    } finally { card.remove(); }
  });
