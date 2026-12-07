  // v0.9: reglas y atajos de fábrica son plantillas; una incompleta no dice Activa, no bloquea Guardar y un atajo sin salidas no sale a ciegas.
  const conEnvios = async (datos, fn) => {
    const enviados = [], fetchPrevio = window.fetch;
    window.fetch = (url, opciones) => {
      const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
      if (opciones?.method === "POST") {
        enviados.push({ruta, body: JSON.parse(opciones.body)});
        return Promise.resolve(new Response("{}", {status: 200}));
      }
      return Object.hasOwn(datos, ruta) ? Promise.resolve(new Response(JSON.stringify(datos[ruta]), {status: 200}))
        : fetchPrevio(url, opciones);
    };
    try { await fn(enviados); } finally { window.fetch = fetchPrevio; }
  };

  await test("regla incompleta: dice Pendiente, no figura Activa y se guarda desactivada junto a la buena", async () => {
    const state = JSON.parse(JSON.stringify(await get("state")));
    if (!state.outputs.some((o) => o.key === "potencia/aire")) state.outputs.push({key: "potencia/aire", on: false, observed: false, owner: "", cause: "", manual: false});
    const regla = (id, extra) => ({id, name: id, enabled: true, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "notify", text: "ok"}], ...extra});
    const rules = [regla("incompleta", {when: {kind: "sensor", key: "fantasma/lux", compare: "above", value: 1000, sustain_min: 0}}), regla("buena", {enabled: false})];
    await conEnvios({state, rules: {rules}}, async (enviados) => {
      await abrir("reglas");
      const card = $('[data-regla="incompleta"]');
      const activa = $("label.chk input", card);
      const texto = $$(".regla-no-funciona", card).map((p) => p.textContent).join("|");
      assert(/Pendiente: /.test(texto) && !/No funciona/.test(card.innerText), "texto: " + texto);
      assert(!$("summary .pill", card).textContent.includes("Activa") && !activa.checked && activa.disabled, "una incompleta figura Activa");
      const completa = $('[data-regla="buena"]');
      const buena = $("label.chk input", completa);
      assert($("summary .pill", completa).textContent === "Pausada", "una regla apagada dice Activa");
      await clic(buena);
      assert(buena.checked, "no se pudo activar la regla completa");
      await guardar();
      const envio = enviados.find((r) => r.ruta === "rules");
      assert(envio, "Guardar no mandó las reglas");
      const por = Object.fromEntries(envio.body.rules.map((r) => [r.id, r.enabled]));
      assert(por.incompleta === false && por.buena === true, "se mandó " + JSON.stringify(por));
    });
  });

  await test("atajo con acciones sin salida: muestra qué actúa y qué no antes de lanzar", async () => {
    const state = JSON.parse(JSON.stringify(await get("state")));
    Object.assign(state, {outputs: [{key: "pot/vent", on: false, observed: false, owner: "", manual: false}], shortcut: null});
    const vent = {id: "pot", status: "confirmed", room: state.room, driver: "esphome", kind: "potencia", links: [{entity: "switch/Vent", key: "pot/vent", role: "ventilador"}]};
    const atajo = {id: "fumigar", name: "Fumigar", minutes: 30, actions: [{target: "ventilador", do: "off"}, {target: "luz", do: "off"}]};
    await conEnvios({state, devices: {devices: [vent]}, controllers: {controllers: []}, shortcuts: {shortcuts: [atajo]}}, async (enviados) => {
      await abrir("estado", true);
      await clic($('[data-shortcut="fumigar"]'));
      const panel = $("[data-atajo-alcance]");
      assert(panel && !panel.hidden, "no se mostró el alcance");
      assert(/Ventilador/.test($("[data-alcance-actuan]", panel)?.textContent || "") && /Luz/.test($("[data-alcance-sin]", panel)?.textContent || ""), "alcance: " + panel.textContent);
      assert(!enviados.some((r) => r.ruta === "shortcut"), "se lanzó antes de confirmar");
      await clic($("[data-atajo-lanzar]", panel));
      assert(enviados.some((r) => r.ruta === "shortcut" && r.body.id === "fumigar"), "Lanzar igual no lanzó");
      // Sin ninguna salida que actúe: sólo el motivo, nada que lanzar.
      state.outputs = [];
      vent.links = [];
      enviados.length = 0;
      await abrir("estado", true);
      await clic($('[data-shortcut="fumigar"]'));
      const sola = $("[data-atajo-alcance]");
      assert(sola && !sola.hidden && !$("[data-atajo-lanzar]", sola) && /Luz/.test(sola.textContent), "sin salidas: " + sola?.textContent);
      assert(!enviados.some((r) => r.ruta === "shortcut"), "se lanzó un atajo sin salidas");
    });
  });
