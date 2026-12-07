  // La web no calcula si falta el sensor de CO₂ (válvula) o el de luz (Alimentación): muestra el motivo que
  // publica el master por entidad y rol (role_reasons, junto a admitted_roles).
  const r281Pot = (role_reasons) => ({id: "pot281", name: "pot281", label: "", host: "192.0.2.81", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, units: {}, links: [],
    seen: ["switch/Salida 11", "switch/Lámparas", "light/Luces dim"],
    settings: [{entity: "number/Salida 11 max prendido", name: "Salida 11 max prendido", kind: "number", value: 5}],
    admitted_roles: {"switch/Salida 11": {potencia: ["luz", "deshumidificador", "co2_valvula", "otro"]}}, ...(role_reasons ? {role_reasons} : {})});
  const r281Sensores = [{id: "clima281", name: "clima281", status: "confirmed", driver: "esphome", room: "cuarto",
    seen: ["sensor/CO2 clima_scd4x_62", "sensor/Luz BH1750"], links: [
      {entity: "sensor/CO2 clima_scd4x_62", key: "clima281/scd4x_62/co2", role: "", label: ""},
      {entity: "sensor/Luz BH1750", key: "clima281/bh1750_23/lux", role: "", label: ""}]}];
  const r281Abrir = async (d, devices) => {
    const ctx = {state: {outputs: [], sensors: [], co2_guard: {ppm: 800, reading_block: "", blocks: []}}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices};
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, ctx);
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    const op = (entity, valor) => [...($(`[data-salida="${entity}"]`, card)?.options || [])].find((o) => o.value === valor);
    return {card, co2: op("switch/Salida 11", "co2_valvula"), alim: op("switch/Lámparas", "@alimentacion")};
  };

  await test("motivo por rol: la web sigue al master aunque vea sensores", async () => {
    const {card, co2, alim} = await r281Abrir(r281Pot({"switch/Salida 11": {co2_valvula: "co2_sensor"}, "switch/Lámparas": {"": "light_sensor"}}), r281Sensores);
    try {
      assert(co2 && co2.disabled, "la válvula se puede elegir aunque el master dice que falta el sensor de CO₂");
      assert(alim && alim.disabled, "Alimentación se puede elegir aunque el master dice que falta el sensor de luz");
      assert(/Falta un sensor de CO₂ en el cuarto/.test(card.textContent), "falta el motivo del CO₂");
    } finally { card.remove(); }
  });

  await test("motivo por rol: sin motivo del master, las dos opciones quedan habilitadas", async () => {
    const {card, co2, alim} = await r281Abrir(r281Pot({}), []);
    try {
      assert(co2 && !co2.disabled, "la válvula quedó deshabilitada sin motivo del master");
      assert(alim && !alim.disabled, "Alimentación quedó deshabilitada sin motivo del master");
    } finally { card.remove(); }
  });
