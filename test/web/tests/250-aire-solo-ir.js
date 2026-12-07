  // Aire sólo en un equipo Aire por IR: switch/Aire del nodo Aire o un climate/ de ESPHome; nunca un
  // relé, un enchufe ni un switch genérico.
  const a1Equipo = (extra) => ({id: "pot177", name: "pot177", label: "", host: "192.0.2.77", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: [], units: {}, settings: [], links: [], ...extra});
  const a1Ctx = (devices = []) => ({state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices});
  const a1Tarjeta = (d) => {
    const card = deviceCard(d, {id: "cuarto", prime_s: []}, () => {}, a1Ctx([d]));
    card.open = true;
    document.body.append(card);
    return card;
  };

  await test("aire 1: fuera del nodo Aire ningún selector ofrece Aire", async () => {
    assert(!rolesSalida("potencia", "comun").includes("aire"), "la lista local del Potencia ofrece Aire");
    assert(JSON.stringify(rolesSalida("aire", "comun")) === '["aire"]', "el nodo Aire no ofrece sólo Aire: " + JSON.stringify(rolesSalida("aire", "comun")));
    const {devices} = await api("devices");
    let salidas = 0;
    for (const d of devices) for (const [entity, tabla] of Object.entries(d.admitted_roles || {})) {
      if (Array.isArray(tabla[""])) continue;
      salidas++;
      for (const [familia, roles] of Object.entries(tabla))
        assert(entity === "switch/Aire" || entity.startsWith("climate/") || !roles.includes("aire"), `el master admite Aire en ${d.id} ${entity} (${familia})`);
    }
    assert(salidas > 0, "el sim no publicó ninguna salida con admitted_roles");
    // Sin admitted_roles (fixture o master viejo) manda la lista local.
    const card = a1Tarjeta(a1Equipo({seen: ["switch/Salida 1"]}));
    try {
      await clic($("[data-configurar-salidas]", card));
      const sel = await until(() => $('[data-salida="switch/Salida 1"]', card), "el selector de switch/Salida 1");
      assert(![...sel.options].some((o) => o.value === "aire"), "el selector del Potencia ofrece Aire");
    } finally { card.remove(); }
  });

  await test("aire 2: un relé guardado con Aire dice qué hacer y el nodo Aire no", async () => {
    const rele = a1Tarjeta(a1Equipo({links: [{entity: "switch/Salida 1", key: "pot177/s1", role: "aire"}],
      admitted_roles: {"switch/Salida 1": {potencia: ["luz", "deshumidificador", "otro"]}}}));
    const nodo = a1Tarjeta(a1Equipo({id: "cp-aire177", name: "cp-aire177", kind: "", links: [{entity: "switch/Aire", key: "cp-aire177/aire", role: "aire"}],
      admitted_roles: {"switch/Aire": {potencia: ["aire", "otro"], riego: ["otro"]}}}));
    try {
      const aviso = $("[data-aire-fuera]", rele);
      assert(aviso && !aviso.hidden, "la tarjeta del relé no avisa");
      assert(/equipo Aire/.test(aviso.textContent) && /otra función/.test(aviso.textContent), "el aviso no dice qué hacer: " + aviso.textContent);
      assert(!$("[data-aire-fuera]", nodo), "la tarjeta del nodo Aire avisa");
    } finally { rele.remove(); nodo.remove(); }
  });

  // El aire, nodo o climate/, se maneja sólo en la página Aire; ningún Ambiente lo ofrece.
  await test("aire 3: un Ambiente no ofrece Aire, ni con un relé viejo ni con un climate/ por IR", async () => {
    const rele = a1Equipo({links: [{entity: "switch/Salida 1", key: "pot177/s1", role: "aire"}],
      admitted_roles: {"switch/Salida 1": {potencia: ["luz", "deshumidificador", "otro"]}}});
    const emisor = a1Equipo({id: "ir177", name: "ir177", kind: "", links: [{entity: "climate/Split", key: "ir177/split", role: "aire"}],
      admitted_roles: {"climate/Split": {potencia: ["aire", "otro"], riego: ["otro"]}}});
    const ofrece = (devices) => {
      const st = {outputs: devices.flatMap((d) => d.links.map((l) => ({key: l.key, on: false})))};
      const c = {id: "aire-amb", name: "", variable: "temp", enabled: false, source: {op: "single", points: []}, targets: [], band: 1,
        outputs: [{role: "calefactor", direction: "raises"}], pulse_s: 5, wait_s: 120};
      const form = controllerForm(c, [], [], validator(), () => {}, () => [], {salidasDe: salidasDeRoles(st, devices)});
      const sel = $("select", form.el.querySelector(".sub"));
      return [...sel.options].some((o) => o.value === "aire");
    };
    assert(!ofrece([rele]), "con sólo un relé viejo con Aire, el Ambiente ofrece Aire");
    assert(!ofrece([rele, emisor]), "con un climate por IR con Aire, el Ambiente ofrece Aire");
  });
