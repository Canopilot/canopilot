  // Una regla cambia un ajuste de un equipo: sólo los que el master marca con rule_output, con las opciones publicadas.
  const ra295Equipo = (settings) => ({id: "frio295", name: "frio295", kind: "aire", confirmed: true, silent: false, last_seen_age_s: 2, rssi_dbm: -50,
    seen: ["switch/Aire"], links: [{entity: "switch/Aire", key: "frio295/aire", role: "aire", enabled: true}], settings});
  const ra295Ventilador = {entity: "select/Ventilador", kind: "select", name: "Ventilador", value: "Auto", options: ["Auto", "Baja", "Media", "Alta"], config: false, rule_output: "frio295/aire"};
  const ra295Modo = {entity: "select/Modo", kind: "select", name: "Modo", value: "Frío", options: ["Frío", "Ventilar"], config: false};
  const ra295Regla = (id, accion, extra) => ({id, name: id, enabled: true, when: {kind: "light", light: "on", offset_min: 0}, if: [], do: [accion], ...extra});
  const ra295Con = async (settings, rules, fn) => {
    const state = JSON.parse(JSON.stringify(await get("state")));
    state.outputs.push({key: "frio295/aire", on: false, observed: true, owner: "", cause: "", manual: false, dimmable: false, climate: false});
    const devices = {devices: [ra295Equipo(settings)]}, posts = [], f0 = window.fetch;
    window.fetch = (u, o) => {
      if (!String(u).endsWith("/cp/api/rules") || o?.method !== "POST") return f0(u, o);
      posts.push(JSON.parse(o.body));
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    try { await conGets({state, devices, rules: {rules}}, async () => { await abrir("reglas"); await fn(posts); }); }
    finally { window.fetch = f0; pendiente = null; }
  };
  const ra295Card = (id) => $('[data-regla="' + id + '"]');
  const ra295Tipo = (id) => $$("select", ra295Card(id)).find((s) => [...s.options].some((o) => o.value === "notify"));

  await test("regla ajuste: ofrece el ventilador con sus opciones y guarda salida, ajuste y valor", async () => {
    await ra295Con([ra295Ventilador, ra295Modo], [ra295Regla("ra295a", {kind: "notify", text: "hola"})], async (posts) => {
      assert(opciones(ra295Tipo("ra295a")).includes("setting"), "no ofrece cambiar un ajuste");
      await elegir(ra295Tipo("ra295a"), "setting");
      const ajuste = campo(ra295Card("ra295a"), "ajuste");
      const nombres = [...ajuste.options].filter((o) => o.value).map((o) => o.textContent);
      assert(nombres.length === 1 && /Velocidad del ventilador$/.test(nombres[0]), "ofrece un ajuste no permitido o mal nombrado: " + nombres.join(" | "));
      assert(ajuste.selectedOptions[0].dataset.entity === "select/Ventilador", "con uno solo, no quedó elegido");
      const valor = campo(ra295Card("ra295a"), "valor");
      assert(opciones(valor).join() === ",Auto,Baja,Media,Alta", "las opciones no son las publicadas: " + opciones(valor).join());
      assert(guardarPantalla().disabled, "deja guardar sin elegir el valor");
      await elegir(valor, "Media");
      assert(/poner «.*Velocidad del ventilador» en MID/.test(ra295Card("ra295a").textContent), "el resumen no la dice: " + ra295Card("ra295a").textContent.slice(0, 300));
      await guardar();
      const hecho = posts[0]?.rules.find((r) => r.id === "ra295a")?.do[0];
      assert(JSON.stringify(Object.entries(hecho || {}).sort()) === JSON.stringify([["entity", "select/Ventilador"], ["kind", "setting"], ["output", "frio295/aire"], ["value", "Media"]]),
        "guardó otra cosa: " + JSON.stringify(hecho));
    });
  });

  await test("regla ajuste: sin equipos con ajustes permitidos no se ofrece", async () => {
    await ra295Con([ra295Modo], [ra295Regla("ra295b", {kind: "notify", text: "hola"})], async () => {
      assert(!opciones(ra295Tipo("ra295b")).includes("setting"), "ofrece una acción que no se puede armar");
    });
  });

  await test("regla ajuste: una opción que ya no existe se marca y explica la revisión", async () => {
    const turbo = {kind: "setting", output: "frio295/aire", entity: "select/Ventilador", value: "Turbo"};
    await ra295Con([ra295Ventilador], [ra295Regla("ra295c", turbo, {enabled: false, review: true})], async () => {
      const texto = ra295Card("ra295c").textContent;
      assert(/el equipo ya no tiene la opción elegida/.test(texto) && !/Cambió la función de una salida/.test(texto), "no dice por qué está en revisión");
      const valor = campo(ra295Card("ra295c"), "valor");
      assert(valor.value === "Turbo" && /no existe/.test(valor.selectedOptions[0].textContent), "perdió el valor guardado: " + valor.value);
      assert($$(".regla-no-funciona", ra295Card("ra295c")).some((p) => !p.hidden && /Turbo/.test(p.textContent)), "no dice qué falta");
    });
    const aviso = "Regla «Aire de noche» en revisión: Ventilador ya no tiene la opción «Turbo»";
    const t = TRADUCCIONES_AVISOS.find(({re}) => re.test(aviso));
    assert(t && aviso.replace(t.re, t.en) === "Rule «Aire de noche» needs review: Ventilador no longer has the option «Turbo»", "el aviso no tiene traducción");
  });

  await test("regla ajuste: con el nodo callado conserva lo guardado y no lo da por roto", async () => {
    await ra295Con([], [ra295Regla("ra295d", {kind: "setting", output: "frio295/aire", entity: "select/Ventilador", value: "Baja"})], async () => {
      assert(campo(ra295Card("ra295d"), "valor").value === "Baja", "perdió el valor guardado");
      assert($$(".regla-no-funciona", ra295Card("ra295d")).every((p) => p.hidden), "sin dato del nodo la marcó rota");
    });
  });
