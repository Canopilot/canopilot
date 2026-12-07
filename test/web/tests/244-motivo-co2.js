  // En «Configurar salidas», cada motivo de la válvula de CO₂ va por separado (el enlace
  // al sensor, sólo con el del sensor) y la falta de lectura se reevalúa con el editor abierto.
  const raFilaEditor = async (d, contexto, entidad) => {
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, contexto);
    card.open = true;
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    const fila = $$("[data-editor-fila]", card).find((x) => x.dataset.editorFila === entidad);
    return {card, fila, sel: fila && $(`[data-salida="${entidad}"]`, card)};
  };
  const raCtx = (equipos, guardia) => ({state: {outputs: [], sensors: [], co2_guard: guardia}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: equipos});

  await test("sin protección ni sensor, cada motivo de la válvula va aparte y el enlace va con el del sensor", async () => {
    const d = raPot("pot10");
    // Un nodo viejo, sin el select de puerto: la válvula aparte es su propia fila (gas), todavía sin el tope por hora.
    d.settings = [];
    d.links = d.links.map((l) => ({...l, role: "", no_use: false}));
    d.role_reasons = {"switch/Valvula CO2": {co2_valvula: "co2_sensor"}};  // lo publica el master
    const {card, fila} = await raFilaEditor(d, raCtx([], {ppm: null, reading_block: "sin sensor de CO2", blocks: []}), "switch/Valvula CO2");
    try {
      assert(fila, "no está la fila de la válvula");
      const ir = $("[data-co2-sensor]", fila);
      assert(ir, "falta el enlace al sensor");
      const conEnlace = raTexto(ir.closest("p"));
      assert(/^Falta un sensor de CO₂ en el cuarto/.test(conEnlace), "el enlace va con «" + conEnlace + "»");
      assert(/Esperando los ajustes de protección del equipo/.test(raTexto(fila)), "falta el motivo de la protección: " + raTexto(fila));
    } finally { card.remove(); }
  });

  await test("con el editor abierto, «Sin lectura de CO₂» se va cuando llega la lectura", async () => {
    const d = raPot("pot10b");
    d.links = d.links.map((l) => ({...l, role: ""}));
    const sensor = {id: "clima10", name: "clima10", status: "confirmed", driver: "esphome", room: "cuarto", seen: ["sensor/CO2 clima_scd4x_62"],
      links: [{entity: "sensor/CO2 clima_scd4x_62", key: "clima10/scd4x_62/co2", role: "", label: ""}]};
    const {card, fila, sel} = await raFilaEditor(d, raCtx([sensor], {ppm: null, reading_block: "sin lectura de CO2", blocks: []}), "switch/Salida 11");
    try {
      sel.value = "co2_valvula";
      sel.dispatchEvent(new Event("change", {bubbles: true}));
      await until(() => /Sin lectura de CO₂/.test(raTexto(fila)), "el aviso de que todavía no hay lectura");
      card._actualizarSalidas({outputs: [], sensors: [], co2_guard: {ppm: 820, reading_block: "", blocks: []}, devices: {silent: []}}, true);
      await until(() => !/Sin lectura de CO₂/.test(raTexto(fila)), "que se vaya el aviso con la lectura ya llegada", 2000);
    } finally { card.remove(); }
  });
