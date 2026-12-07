  // CO₂ muestra por separado sensor, permiso y confirmación del canal.
  const p4Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  const p4Pot = (puerto, rol = "") => ({id: "pot4", name: "pot4", label: "", host: "192.0.2.44", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, units: {},
    seen: ["switch/Salida 7", "switch/Salida 11", "switch/Valvula CO2"],
    settings: [{entity: "select/Puerto de la válvula CO2", name: "Puerto de la válvula CO2", kind: "select", value: puerto,
      options: Array.from({length: 12}, (_, i) => "CH" + (i + 1))}, {entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120}],
    links: [{entity: "switch/Salida 11", key: "pot4/salida_11", role: rol, label: "", apagar_sin_dueno: true},
      {entity: "switch/Valvula CO2", key: "pot4/co2_valvula", role: "", label: "", apagar_sin_dueno: true, no_use: true}],
    admitted_roles: Object.fromEntries(["switch/Salida 7", "switch/Salida 11", "switch/Valvula CO2"].map((e) => [e, {potencia: ["extractor", "co2_valvula", "otro"]}]))});
  const p4Ctx = (devices, guardia) => ({state: {outputs: [], sensors: [], co2_guard: guardia}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices});
  const p4Fila = async (d, contexto) => {
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, contexto);
    card.open = true;
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    const fila = $$("[data-editor-fila]", card).find((x) => x.dataset.editorFila === "switch/Salida 11");
    return {card, fila, sel: $('[data-salida="switch/Salida 11"]', card)};
  };
  const p4Clima = (extra) => ({id: "clima4", name: "clima4", status: "new", driver: "esphome", room: "cuarto", seen: ["sensor/CO2 clima_scd4x_62", "sensor/Temperatura"], links: [], ...extra});

  await test("sin sensor de CO₂, Configurar salidas lleva al sensor (alta o ficha del Clima); con sensor y sin lectura, elegir la válvula lo dice", async () => {
    for (const [equipos, destino] of [[[], "#dispositivos?alta=clima"], [[p4Clima()], "#dispositivos/clima4"]]) {
      // El motivo lo publica el master (role_reasons).
      const d = {...p4Pot("CH7"), role_reasons: {"switch/Salida 11": {co2_valvula: "co2_sensor"}}};
      const {card, fila, sel} = await p4Fila(d, p4Ctx(equipos, {ppm: null, reading_block: "sin sensor de CO2", blocks: []}));
      try {
        assert(sel.querySelector('option[value="co2_valvula"]').disabled, "sin sensor, la válvula se puede elegir");
        assert(/Falta un sensor de CO₂ en el cuarto/.test(p4Texto(fila)), "no dice que falta el sensor");
        const ir = $("[data-co2-sensor]", fila);
        assert(ir && ir.getAttribute("href") === destino, `no lleva a ${destino}: ` + ir?.getAttribute("href"));
      } finally { card.remove(); }
    }
    const conSensor = p4Clima({status: "confirmed", links: [{entity: "sensor/CO2 clima_scd4x_62", key: "clima4/scd4x_62/co2", role: "", label: ""}]});
    const {card, fila, sel} = await p4Fila(p4Pot("CH7"), p4Ctx([conSensor], {ppm: null, reading_block: "sin lectura de CO2", blocks: []}));
    try {
      assert(!sel.querySelector('option[value="co2_valvula"]').disabled, "con el sensor confirmado, la válvula sigue deshabilitada");
      assert(!$("[data-co2-sensor]", fila), "con el sensor confirmado, igual manda a buscarlo");
      sel.value = "co2_valvula";
      sel.dispatchEvent(new Event("change", {bubbles: true}));
      await until(() => /Sin lectura de CO₂/.test(p4Texto(fila)), "el aviso de que todavía no hay lectura");
    } finally { card.remove(); }
  });

  await test("la válvula muestra por separado la lectura, el borne pedido o confirmado y el bloqueo con su causa", async () => {
    const enlace = p4Pot("CH11", "co2_valvula").links[0];
    // El borne lo dice el master (valve_port de la salida); el puerto de los ajustes queda coherente con él.
    const lineas = (puerto, guardia) => lineasValvula(p4Pot(puerto, "co2_valvula"), enlace,
      {co2_guard: guardia, outputs: [{key: enlace.key, valve_port: {channel: "CH11", confirmed: puerto === "CH11"}}]});
    const de = (ls, k) => ls.find((x) => x.dataset[k] !== undefined);
    let ls = lineas("CH11", {ppm: null, reading_block: "sin lectura de CO2", blocks: []});
    assert(/^Sin lectura de CO₂/.test(p4Texto(de(ls, "valvulaSensor"))), "sin lectura: " + p4Texto(de(ls, "valvulaSensor")));
    assert(!de(ls, "valvulaBloqueo"), "la falta de lectura se dice dos veces");
    assert(p4Texto(de(ls, "valvulaCanal")) === "Borne confirmado: CH11", "borne confirmado: " + p4Texto(de(ls, "valvulaCanal")));
    assert(!de(ls, "valvulaBorne"), "confirmado y pendiente a la vez");
    ls = lineas("CH7", {ppm: 812.4, reading_block: "", blocks: []});
    assert(p4Texto(de(ls, "valvulaSensor")) === "CO₂: 812 ppm", "con lectura: " + p4Texto(de(ls, "valvulaSensor")));
    assert(/^No se confirmó el borne de la válvula · pedido: CH11/.test(p4Texto(de(ls, "valvulaBorne"))), "pendiente: " + p4Texto(de(ls, "valvulaBorne")));
    assert(!de(ls, "valvulaCanal") && !de(ls, "valvulaBloqueo"), "pendiente sin otra causa muestra de más");
    ls = lineas("CH11", {ppm: 1600, reading_block: "CO2 en el tope de 1500 ppm", blocks: [{kind: "no_sube", text: "el CO2 no sube"}]});
    const bloqueo = p4Texto(de(ls, "valvulaBloqueo"));
    assert(/^No abre: .*tope de 1500 ppm · .*no sube/.test(bloqueo), "bloqueo con causa: " + bloqueo);
    assert(lineasValvula(p4Pot("CH11", "co2_valvula"), enlace).every((x) => x.dataset.valvulaSensor === undefined), "sin estado inventa una lectura");
  });

  await test("en Estado, la válvula con el borne sin confirmar no abre a mano y dice por qué, como el master", async () => {
    const guardia = {ppm: 800, reading_block: "", blocks: []};
    const salida = (puerto) => salidasConRoles({outputs: [{key: "pot4/salida_11", valve_port: {channel: "CH11", confirmed: puerto === "CH11"}}], co2_guard: guardia},
      [p4Pot(puerto, "co2_valvula")]).outputs[0];
    assert(/borne de la válvula/.test(salida("CH7").gasBloqueo), "borne pendiente sin bloqueo: " + JSON.stringify(salida("CH7").gasBloqueo));
    assert(salida("CH11").gasBloqueo === "", "borne confirmado bloqueado: " + salida("CH11").gasBloqueo);
  });

  // El borne pendiente lo dice el master (valve_port), no los ajustes del equipo.
  await test("el borne pendiente de la válvula sale del master (valve_port), no de los ajustes del equipo", async () => {
    const d = p4Pot("CH11", "co2_valvula"), enlace = d.links[0], guardia = {ppm: 800, reading_block: "", blocks: []};
    const st = {co2_guard: guardia, outputs: [{key: enlace.key, valve_port: {channel: "CH11", confirmed: false}}]};
    const ls = lineasValvula(d, enlace, st), borne = ls.find((x) => x.dataset.valvulaBorne !== undefined);
    assert(/^No se confirmó el borne de la válvula · pedido: CH11/.test(p4Texto(borne)), "pendiente según el master: " + p4Texto(borne));
    assert(!ls.some((x) => x.dataset.valvulaCanal !== undefined), "confirmado por los ajustes contra lo que dice el master");
    assert(/borne de la válvula/.test(salidasConRoles(st, [d]).outputs[0].gasBloqueo), "Estado abre a mano lo que el master rechaza");
    const sinCampo = lineasValvula(d, enlace, {co2_guard: guardia, outputs: [{key: enlace.key}]});
    assert(!sinCampo.some((x) => x.dataset.valvulaBorne !== undefined || x.dataset.valvulaCanal !== undefined), "sin valve_port inventa el borne");
  });
