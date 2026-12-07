  // Con el foco en Salidas, el sondeo repinta sólo el encabezado de cada salida para no
  // desmontar los controles; las líneas de la válvula dependen del estado y también se refrescan.
  const raPot = (id) => ({id, name: id, label: "", host: "192.0.2.49", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, units: {},
    seen: ["switch/Salida 11", "switch/Valvula CO2"],
    settings: [{entity: "select/Puerto de la válvula CO2", name: "Puerto de la válvula CO2", kind: "select", value: "CH7",
      options: Array.from({length: 12}, (_, i) => "CH" + (i + 1))}, {entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120}],
    links: [{entity: "switch/Salida 11", key: id + "/salida_11", role: "co2_valvula", label: "", apagar_sin_dueno: true},
      {entity: "switch/Valvula CO2", key: id + "/co2_valvula", role: "", label: "", apagar_sin_dueno: true, no_use: true}],
    admitted_roles: Object.fromEntries(["switch/Salida 11", "switch/Valvula CO2"].map((e) => [e, {potencia: ["extractor", "co2_valvula", "otro"]}]))});

  await test("con el foco en Salidas, el sondeo también refresca el borne de la válvula", async () => {
    const d = raPot("pot9"), key = "pot9/salida_11";
    const estado = (confirmado) => ({outputs: [{key, on: false, observed: false, owner: "", cause: "", manual: false, command: null,
      reported: {on: false, on_age_s: 2}, valve_port: {channel: "CH11", confirmed: confirmado}}],
      sensors: [], co2_guard: {ppm: 800, reading_block: "", blocks: []}, devices: {silent: []}});
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {},
      {state: estado(false), rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices: [d]});
    card.open = true;
    document.body.append(card);
    try {
      card._actualizarSalidas(estado(false));
      const bloque = await until(() => $(`[data-output-key="${key}"]`, card), "el bloque de la salida");
      assert($("[data-valvula-borne]", bloque), "sin confirmar no avisa el borne");
      // Sin master los botones quedan deshabilitados y no toman foco: el bloque mismo sirve (el sondeo lo conserva).
      const enUso = bloque;
      enUso.tabIndex = -1;
      enUso.focus();
      assert(document.activeElement === enUso, "no tomó el foco");
      card._actualizarSalidas(estado(true), true);
      assert(enUso.isConnected, "el sondeo desmontó el bloque en uso");
      assert(!$("[data-valvula-borne]", card), "«No se confirmó el borne» quedó colgado: " + raTexto($(`[data-output-key="${key}"]`, card)));
      assert(raTexto($("[data-valvula-canal]", card)) === "Borne confirmado: CH11", "falta el borne confirmado");
    } finally { card.remove(); }
  });
