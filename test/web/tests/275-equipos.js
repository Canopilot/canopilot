  // Equipos: la IP/puerto de un equipo confirmado cambia por devices/probe con replace (no por devices/confirm);
  // el aviso de sin respuesta no sugiere el tipo que ya se probó; el bloqueo de una orden es el command.block del master.
  const r3Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  const r3Respuesta = (cuerpo) => new Response(JSON.stringify(cuerpo), {status: 200, headers: {"Content-Type": "application/json"}});
  const r3Ficha = () => ({id: "nodo-r3", label: "Nodo", name: "mdns-nodo", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
    seen: ["sensor/Temperatura"], links: [{entity: "sensor/Temperatura", key: "nodo-r3/temp", role: "", label: ""}], settings: []});
  const r3Probar = async (estadoSonda, alVer) => {
    const f0 = window.fetch, espera0 = ALTA_ESPERA_MS, pedidos = [];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname, post = o.method === "POST";
      if (post && (path === "/cp/api/devices/confirm" || path === "/cp/api/devices/probe")) {
        pedidos.push([path.split("/").pop(), JSON.parse(o.body)]);
        return r3Respuesta({ok: true, id: "sonda"});
      }
      if (!post && path === "/cp/api/devices") return r3Respuesta({devices: [], probes: [{host: "192.0.2.50", port: 8080, driver: "esphome", state: estadoSonda, age_s: 0}]});
      return f0(u, o);
    };
    ALTA_ESPERA_MS = 6000;
    const card = deviceCard(r3Ficha(), {prime_s: []}, () => {}, null);
    document.body.append(card);
    try {
      const editar = $("details.editar-equipo", card);
      await escribir(campo(editar, "IP"), "192.0.2.50");
      await escribir(campo(editar, "Puerto"), "8080");
      await clic($$("button", editar).find((b) => b.textContent === "Guardar equipo"));
      await alVer(card, pedidos);
    } finally { card.remove(); window.fetch = f0; ALTA_ESPERA_MS = espera0; pendiente = null; }
  };
  await test("equipos: cambiar IP y puerto de un equipo confirmado prueba la dirección (devices/probe con replace) y confirm no la lleva", async () => {
    await r3Probar("ok", async (card, pedidos) => {
      await until(() => pedidos.some(([op]) => op === "confirm"), "el guardado devices/confirm: " + JSON.stringify(pedidos), 9000);
      const sondas = pedidos.filter(([op]) => op === "probe");
      assert(sondas.length === 1 && sondas[0][1].replace === "nodo-r3" && sondas[0][1].host === "192.0.2.50" && sondas[0][1].port === 8080 && sondas[0][1].driver === "esphome",
        "sonda: " + JSON.stringify(pedidos));
      const confirm = pedidos.find(([op]) => op === "confirm")[1];
      assert(!("host" in confirm) && !("port" in confirm), "confirm cambió la dirección: " + JSON.stringify(confirm));
      assert(pedidos[0][0] === "probe", "tenía que probar antes de guardar: " + JSON.stringify(pedidos.map((p) => p[0])));
    });
  });
  await test("equipos: si la dirección nueva no responde, no se guarda nada y la ficha dice que sigue como estaba", async () => {
    await r3Probar("no_response", async (card, pedidos) => {
      const aviso = await until(() => { const t = r3Texto($("[data-conexion-estado]", card)); return /sigue como estaba/.test(t) ? t : null; }, "el aviso de sin respuesta", 9000);
      assert(/192\.0\.2\.50:8080/.test(aviso) && /192\.0\.2\.1:80/.test(aviso), "aviso: " + aviso);
      assert(pedidos.every(([op]) => op === "probe"), "guardó pese a no responder: " + JSON.stringify(pedidos));
    });
  });

  await test("equipos: el aviso de sin respuesta no sugiere probar el tipo que ya se probó", () => {
    const sin = (r, tipo) => textoSinRespuesta(r, "10.0.0.1:80", tipo);
    assert(!/Shelly/.test(sin("no_response", "shelly")) && /Tasmota/.test(sin("no_response", "shelly")), "shelly: " + sin("no_response", "shelly"));
    assert(!/Tasmota\./.test(sin("no_response", "tasmota").replace("SetOption128", "")) && /Shelly/.test(sin("no_response", "tasmota")), "tasmota: " + sin("no_response", "tasmota"));
    assert(!/Probar con/.test(sin("no_response", "esphome")), "esphome sin respuesta: " + sin("no_response", "esphome"));
    assert(/Probar con Shelly o Tasmota\./.test(sin("other", "esphome")), "esphome otro: " + sin("other", "esphome"));
    assert(/Probar con Tasmota\./.test(sin("other", "shelly")), "shelly otro: " + sin("other", "shelly"));
  });

  await test("equipos: el bloqueo de una orden sale de command.block, no de buscar palabras en la causa", () => {
    const salida = (command) => ({key: "r3/rele", on: false, observed: false, owner: "base", cause: "", manual: false, reported: {on: false, on_age_s: 3}, command});
    const regla = evidenciaSalida(salida({on: false, cause: "regla:interlock-del-pasillo"}));
    assert(regla.bloqueo === "", "la web lee un bloqueo en el nombre de una regla: " + regla.bloqueo);
    const atajo = evidenciaSalida(salida({on: false, cause: "atajo Noche"}));
    assert(atajo.bloqueo === "", "la web lee un bloqueo en la palabra atajo: " + atajo.bloqueo);
    const co2 = evidenciaSalida(salida({on: false, cause: "bloqueo CO2 (regla)", block: "co2_guard"}));
    assert(co2.bloqueo === "bloqueo CO2 (regla)", "no tomó el bloqueo que publica el master: " + co2.bloqueo);
    const bomba = evidenciaSalida(salida({on: false, cause: "bomba primero (riego)", block: "pump_first"}));
    assert(bomba.bloqueo === "bomba primero (riego)", "bomba primero: " + bomba.bloqueo);
  });
