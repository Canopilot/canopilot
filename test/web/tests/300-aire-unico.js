  // El aire se maneja sólo en la página Aire, sea el nodo Aire o un climate/ por IR.
  await test("un Ambiente no ofrece Aire, ni con un climate/ por IR con el rol", async () => {
    const emisor = {id: "ir300", name: "ir300", label: "", host: "192.0.2.30", port: 80, driver: "esphome", status: "confirmed",
      kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: [], units: {}, settings: [],
      links: [{entity: "climate/Split", key: "ir300/split", role: "aire"}],
      admitted_roles: {"climate/Split": {potencia: ["aire", "otro"], riego: ["otro"]}}};
    const st = {outputs: [{key: "ir300/split", on: false}]};
    const c = {id: "aire-amb", name: "", variable: "temp", enabled: false, source: {op: "single", points: []}, targets: [], band: 1,
      outputs: [{role: "calefactor", direction: "raises"}], pulse_s: 5, wait_s: 120};
    const form = controllerForm(c, [], [], validator(), () => {}, () => [], {salidasDe: salidasDeRoles(st, [emisor])});
    const sel = $("select", form.el.querySelector(".sub"));
    assert(sel && ![...sel.options].some((o) => o.value === "aire"), "el Ambiente ofrece Aire");
    // Un Ambiente guardado antes con Aire se edita sin esa salida (el master ya no la acepta).
    const viejo = {...c, outputs: [{role: "aire", direction: "lowers"}, {role: "calefactor", direction: "raises"}]};
    const editado = controllerForm(viejo, [], [], validator(), () => {}, () => [], {salidasDe: salidasDeRoles(st, [emisor])});
    assert(![...editado.el.querySelectorAll(".sub select")].some((s) => s.value === "aire"), "el Ambiente conserva una salida Aire");
  });

  await test("la página Aire de un climate/ pide modo y temperatura por /manual y marca la consigna asumida", () => {
    const fija = (fx) => {
      Object.assign(fx.aire, {output: "potencia/aire", device: "potencia", mode: "fixed", idle: "", setpoint: 24,
        equipment: {device: "potencia", via: "climate", assistant: false, configured: true, assumed: true, min_c: 16, max_c: 30, step_c: 0.5}});
      const o = fx.outputs.find((x) => x.key === "potencia/aire");
      if (o) Object.assign(o, {manual: false, manual_cmd: null, reported: {on: true, mode: "cool", temp: 24}});
    };
    return conEstado(fija, async () => {
      const anterior = window.fetch, llamadas = [];
      window.fetch = (url, o) => {
        const ruta = String(url).split("/cp/api/")[1];
        if (o?.method !== "POST" || !["settings", "devices/setting", "manual", "auto"].includes(ruta)) return anterior(url, o);
        llamadas.push({ruta, data: JSON.parse(o.body)});
        return Promise.resolve(new Response("{\"ok\":true}"));
      };
      try {
        await abrir("aire");
        assert($("#app").textContent.includes("Sin confirmar"), "la consigna no dice que está sin confirmar");
        const modo = $("[data-aire-modo]");
        modo.value = "manual";
        modo.dispatchEvent(new Event("change", {bubbles: true}));
        await sleep(60);
        const temp = $("[data-aire-manual=temp]"), equipo = $("[data-aire-manual=mode]");
        assert(visible(temp) && visible(equipo), "faltan modo y temperatura en Manual");
        assert(!$("[data-aire-manual*=Ventilador]"), "un climate/ ofrece el ventilador del nodo Aire");
        assert(Number(temp.min) === 16 && Number(temp.max) === 30, "la temperatura no usa los límites del equipo: " + temp.min + "-" + temp.max);
        await escribir(temp, 22.5);
        equipo.value = "cool";
        equipo.dispatchEvent(new Event("change", {bubbles: true}));
        await sleep(60);
        await clic($(".barra-guardar button", $("[data-aire-seccion=control]")));
        await until(() => llamadas.some((x) => x.ruta === "manual"), "el pedido por /manual");
        const manual = llamadas.find((x) => x.ruta === "manual").data;
        assert(manual.output === "potencia/aire" && manual.on === true && manual.mode === "cool" && manual.temp === 22.5,
          "pedido distinto: " + JSON.stringify(manual));
        assert(!llamadas.some((x) => x.ruta === "devices/setting"), "mandó ajustes del nodo Aire a un climate/");
      } finally { window.fetch = anterior; }
    }, "aire");
  });
