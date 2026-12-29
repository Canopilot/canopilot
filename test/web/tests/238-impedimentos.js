  // UX p13 (8): la progresión del equipo impide sólo lo que el master no ejecutaría y eso lo dice el master por función
  // (links[].impediment). Lo demás es aviso: un DIM sin relé de alimentación avisa y no impide.
  const c13Pot = (links, extra = {}) => ({id: "pot13", name: "pot13", label: "", host: "192.0.2.53", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: links.map((l) => l.entity), units: {}, settings: [], links, ...extra});
  const c13Tarjeta = (d, room = {id: "Sala", prime_s: []}) => {
    const card = deviceCard(d, room, () => {}, {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: [d]});
    document.body.append(card);
    return card;
  };
  const c13Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  // Listo ya no muestra la lista de progreso: sin ol.progreso y con su contenedor, la etapa es Listo.
  const c13Etapa = (card) => {
    const actual = $$('[aria-current="step"]', card)[0];
    if (actual) return c13Texto(actual);
    return $("[data-progreso-equipo]", card) && !$("ol.progreso", card) ? "Listo" : "";
  };

  await test("el impedimento es el que publica el master; sin él la función no se impide aunque la web no vea el sensor", async () => {
    const sinImpedimento = c13Tarjeta(c13Pot([{entity: "switch/Salida 2", key: "pot13/co2", role: "co2_valvula", label: ""}]));
    try {
      assert(c13Etapa(sinImpedimento) === "Listo", "la web impide por su cuenta: etapa «" + c13Etapa(sinImpedimento) + "»");
      assert(!$("[data-impedimentos]", sinImpedimento), "la web copia la regla del sensor de CO₂");
    } finally { sinImpedimento.remove(); }
    const casos = [["absent", "El nodo no publica esta salida"], ["valve_port", "El nodo no confirmó el borne de la válvula"],
      ["protection", "Falta que el nodo confirme la protección"], ["co2_sensor", "Falta un sensor de CO₂ en la sala"]];
    for (const [codigo, texto] of casos) {
      const card = c13Tarjeta(c13Pot([{entity: "switch/Salida 3", key: "pot13/f", role: "extractor", label: "Extractor del fondo", impediment: codigo},
        {entity: "switch/Salida 4", key: "pot13/g", role: "ventilador", label: "Ventilador", impediment: null}]));
      try {
        assert(c13Etapa(card) === "Funciones asignadas", codigo + ": etapa «" + c13Etapa(card) + "»");
        const items = $$("[data-impedimentos] li", card).map(c13Texto);
        assert(items.length === 1 && items[0] === "Extractor del fondo · " + texto, codigo + ": impedimentos " + JSON.stringify(items));
      } finally { card.remove(); }
    }
  });

  // El aviso lo publica el master (links[].warning); la sala ya no lo decide en la web.
  await test("un DIM sin relé de alimentación avisa y el equipo queda Listo; con alimentación no avisa", async () => {
    const d = c13Pot([{entity: "light/Luces dim", key: "pot13/luz", role: "luz", label: "", warning: "no_power_relay"}]);
    const sin = c13Tarjeta(d, {id: "Sala", prime_s: [], light_power_key: ""});
    try {
      assert(c13Etapa(sin) === "Listo", "un aviso impide: etapa «" + c13Etapa(sin) + "»");
      assert(!$("[data-impedimentos]", sin), "el DIM sin alimentación figura como impedimento");
      const avisos = $$("[data-avisos-equipo] li", sin).map(c13Texto);
      assert(avisos.length === 1 && /· Sin relé de alimentación$/.test(avisos[0]), "sin el aviso del DIM: " + JSON.stringify(avisos));
    } finally { sin.remove(); }
    const con = c13Tarjeta(c13Pot([{entity: "light/Luces dim", key: "pot13/luz", role: "luz", label: ""}]), {id: "Sala", prime_s: [], light_power_key: "pot13/lamparas"});
    try {
      assert(!$("[data-avisos-equipo]", con), "avisa con el relé de alimentación asignado");
    } finally { con.remove(); }
  });
