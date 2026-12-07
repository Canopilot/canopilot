// Si el cuarto rechaza la clave, la regla que se había deshabilitado vuelve. Si no, la alimentación queda a medias.
await test("luces: si el cuarto falla, la regla de la alimentacion vuelve a como estaba", async () => {
    const clave = "pot/lamparas";
    const idRegla = "lamparas-antes-del-dia";
    const reglas = [
      {id: idRegla, name: idRegla, enabled: true, when: {kind: "light", light: "on", offset_min: -5}, do: [{kind: "switch", output: clave, on: true}]},
      {id: "fuga-de-luz", name: "fuga-de-luz", enabled: true, when: {kind: "light", light: "on", offset_min: -5}, do: [{kind: "switch", output: clave, on: false}]}
    ];
    const gets = {
      phases: {active: "vege", scheduled: null, phases: [{name: "vege", lights_on: "06:00", light_minutes: 1080, day: {temp: 25, vpd: 1.2}, night: {temp: 20, rh: 60}}]},
      room: {id: "cuarto", light_mode: "schedule", on_lux: 300, off_lux: 100, programs: [{zone: 1, slots: ["06:00"]}], leaf_offset: 0},
      state: {room: "Cuarto", time: {valid: true, local: "2026-11-05 12:00:00", epoch: 1}, phase: "vege", light: {state: "on"}, outputs: [], sensors: [], controllers: []},
      devices: {devices: [{id: "pot", status: "ok", driver: "esphome", settings: [], links: [{entity: "switch/Lamparas", key: clave, role: ""}]}]},
      rules: {rules: reglas}
    };
    const pedidos = [];
    const f0 = window.fetch;
    window.fetch = (u, o) => {
      const url = String(u);
      const i = url.indexOf("/cp/api/");
      const path = i >= 0 ? url.slice(i + 8).split("?")[0] : "";
      if (o && o.method && o.method !== "GET") {
        pedidos.push({path, body: o.body ? JSON.parse(o.body) : null});
        const malo = path === "room";
        return Promise.resolve(new Response(JSON.stringify(malo ? {error: "fallo"} : {ok: true}), {status: malo ? 500 : 200, headers: {"Content-Type": "application/json"}}));
      }
      if (Object.prototype.hasOwnProperty.call(gets, path))
        return Promise.resolve(new Response(JSON.stringify(gets[path]), {status: 200, headers: {"Content-Type": "application/json"}}));
      return f0(u, o);
    };
    try {
      await abrir("luces");
      await elegir($("[data-alimentacion]"), clave);
      await until(() => guardarPantalla() && !guardarPantalla().disabled, "la barra de luces");
      await clic(guardarPantalla());
      const panel = await until(() => $("[data-confirmar]"), "la confirmación de deshabilitar la regla");
      await clic($("button.danger", panel));
      await until(() => pedidos.filter((p) => p.path === "rules").length >= 2, "no revirtio la regla: " + JSON.stringify(pedidos.map((p) => p.path)));
      const deReglas = pedidos.filter((p) => p.path === "rules");
      assert(deReglas[0].body.rules.find((r) => r.id === idRegla).enabled === false, "no deshabilito la duplicada");
      assert(deReglas[1].body.rules.find((r) => r.id === idRegla).enabled === true, "no restituyo la regla");
      assert(pedidos.some((p) => p.path === "room"), "no intento guardar el cuarto");
      assert(pedidos[0].path === "rules", "un cambio de clave sola no empieza por la regla");
      await until(() => $$(".toast").some((t) => t.textContent.includes("No guardé la alimentación")), "no aviso que la alimentacion no se guardo");
      assert(!$$(".toast").some((t) => t.textContent === "Guardado"), "dijo guardado igual");
    } finally {
      window.fetch = f0;
    }
});
