  // La revisión es común a restaurar, mudar y reemplazar, y la guarda el master.
  await test("tras mudar un equipo, la revisión dice dónde quedó, qué cambió en su inventario y qué equipo nuevo puede tomar lo de uno quitado", async () => {
    const f0 = window.fetch;
    const json = (x) => Promise.resolve(new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}}));
    const inventario = (missing, nuevas) => ({known: true, collecting: false, truncated: false, added: [], missing, new_outputs: nuevas});
    const equipos = [
      {id: "pot9", label: "Potencia 9", status: "confirmed", driver: "esphome", host: "10.0.0.9", port: 80, silent: false, last_seen_age_s: 1,
        links: [{entity: "switch/Salida 1", key: "pot9/extractor", role: "extractor"}, {entity: "switch/Salida 2", key: "pot9/luz", role: "luz"}],
        inventory: inventario(["switch/Salida 2"], ["switch/Salida 9"]), seen: [], settings: []},
      // Otro equipo con diferencias: mudar revisa sólo el que se mudó.
      {id: "clima9", label: "Clima 9", status: "confirmed", driver: "esphome", host: "10.0.0.8", port: 80, silent: false, last_seen_age_s: 1,
        links: [], inventory: inventario(["sensor/CO2"], []), seen: [], settings: []},
      {id: "enchufe2", label: "Enchufe 2", status: "new", driver: "shelly", host: "10.0.0.5", port: 80, last_seen_age_s: 1, links: [], seen: [], settings: [],
        restore_outputs: [{id: "enchufe1", label: "Enchufe 1", links: [{entity: "switch:0", key: "enchufe1/out", role: "extractor"}]}], replace_references: []}];
    let pendiente = {kind: "move", device: "pot9"};
    window.fetch = async (u, o = {}) => {
      const ruta = new URL(String(u), location.origin).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views" && o.method === "POST" && "revision" in JSON.parse(o.body || "{}")) { pendiente = null; return json({ok: true}); }
      if (o.method && o.method !== "GET") return f0(u, o);
      // La del master del arnés (un respaldo restaurado por otro test) no cuenta: la revisión es la del mock.
      if (ruta === "views") { const {revision: _real, ...vistas} = await (await f0(u, o)).json(); return json({...vistas, ...(pendiente ? {revision: pendiente} : {})}); }
      if (ruta === "devices") return json({devices: equipos, probes: []});
      if (ruta === "rules") return json({rules: []});
      if (ruta === "tasks") return json({tasks: []});
      return f0(u, o);
    };
    const texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
    try {
      await abrir("ajustes", true);
      const card = await until(() => $("#app [data-revision-restauracion]:not([hidden])"), "la revisión tras mudar");
      assert(/cambiar la dirección/.test(texto($("h2", card))), "título: " + texto($("h2", card)));
      assert(/Guardado: Potencia 9 en 10\.0\.0\.9:80/.test(texto($("[data-revision-guardado]", card))), "no dice dónde quedó: " + texto($("[data-revision-guardado]", card)));
      const inv = $$("[data-revision-inventario]", card);
      assert(inv.length === 1, "mudar revisa sólo el equipo mudado: " + inv.map(texto).join(" | "));
      assert(/Potencia 9: falta switch\/Salida 2; salida nueva switch\/Salida 9/.test(texto(inv[0])), "inventario: " + texto(inv[0]));
      assert($("a", inv[0])?.getAttribute("href") === "#dispositivos/pot9", "sin enlace a los bornes del equipo");
      const prop = $("[data-revision-propuesta]", card);
      assert(/Enchufe 2 puede tomar las salidas de Enchufe 1/.test(texto(prop)), "propuesta: " + texto(prop));
      assert($("a", prop)?.getAttribute("href") === "#dispositivos/enchufe2", "la propuesta no lleva a la ficha del nuevo");
      // Reemplazar: el mismo recorrido con su título.
      pendiente = {kind: "replace", device: "pot9"};
      await abrir("ajustes", true);
      await until(() => /reemplazar/.test(texto($("#app [data-revision-restauracion]:not([hidden]) h2"))), "la revisión tras reemplazar");
      await clic($("#app [data-revision-listo]"));
      await until(() => !$("#app [data-revision-restauracion]") && pendiente === null, "«Listo» no la cerró en el master");
    } finally { window.fetch = f0; }
  });

  await test("un equipo confirmado mudo también tiene «Corregir dirección»", () => a80Mock("dispositivos", [
    {id: "pot8", name: "pot8", label: "Potencia 8", host: "10.0.0.8", port: 80, driver: "esphome", status: "confirmed", kind: "potencia", user: "", auth: false,
      cp_node: true, seen: [], units: {}, links: [], settings: [], silent: true, last_seen_age_s: 900, contact: "silent"}], async () => {
    const t = await until(() => tarjeta("pot8"), "la ficha de pot8");
    t.open = true;
    await until(() => $$("button", t).find((b) => b.textContent === "Corregir dirección"), "«Corregir dirección» en un confirmado mudo");
  }));

  // Mock de la revisión tras restaurar: views, devices, state, rules y tasks; «caidas» hace fallar esas lecturas con un 500.
  const r227Mock = async (cfg, fn) => {
    const f0 = window.fetch, refresco0 = typeof REVISION_REFRESCO_MS === "number" ? REVISION_REFRESCO_MS : null;
    const json = (x, status = 200) => Promise.resolve(new Response(JSON.stringify(x), {status, headers: {"Content-Type": "application/json"}}));
    const lecturas = [];
    window.fetch = async (u, o = {}) => {
      const ruta = new URL(String(u), location.origin).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views" && o.method === "POST" && "revision" in JSON.parse(o.body || "{}")) { cfg.pendiente = null; return json({ok: true}); }
      if (o.method && o.method !== "GET") return f0(u, o);
      lecturas.push(ruta);
      if (cfg.caidas.has(ruta)) return json({error: "caído"}, 500);
      if (ruta === "views") { const {revision: _real, ...vistas} = await (await f0(u, o)).json(); return json({...vistas, ...(cfg.pendiente ? {revision: cfg.pendiente} : {})}); }
      if (ruta === "devices") return json({devices: cfg.equipos, probes: []});
      if (ruta === "rules") return json({rules: cfg.reglas});
      if (ruta === "tasks") return json({tasks: cfg.tareas});
      if (ruta === "state") return json({...(await (await f0(u, o)).json()), outputs: cfg.salidas});
      return f0(u, o);
    };
    if (refresco0 !== null) REVISION_REFRESCO_MS = 150;
    try { await fn(lecturas); }
    finally { window.fetch = f0; if (refresco0 !== null) REVISION_REFRESCO_MS = refresco0; await abrir("estado"); }
  };
  const r227Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();

  await test("la revisión tras restaurar se refresca sola mientras los equipos contestan y deja de leer cuando todo contestó", () => {
    const cfg = {pendiente: {kind: "restore"}, caidas: new Set(), reglas: [], tareas: [],
      equipos: [{id: "clima9", label: "Clima 9", status: "confirmed", driver: "esphome", silent: true, last_seen_age_s: null, links: [], seen: [], settings: []}],
      salidas: [{key: "clima9/deshumidificador", on: false, reported: {on: null, on_age_s: null}, observed: null}]};
    return r227Mock(cfg, async (lecturas) => {
      await abrir("ajustes", true);
      const card = await until(() => $("#app [data-revision-restauracion]"), "la revisión tras restaurar");
      assert(/Sin contacto todavía: Clima 9/.test(r227Texto($("[data-revision-equipos]", card))), "equipos: " + r227Texto($("[data-revision-equipos]", card)));
      assert(/Salidas sin informe: /.test(r227Texto($("[data-revision-salidas]", card))), "salidas: " + r227Texto($("[data-revision-salidas]", card)));
      // Contesta el equipo e informa la salida, sin volver a abrir Ajustes.
      Object.assign(cfg.equipos[0], {silent: false, last_seen_age_s: 1, inventory: {known: true, collecting: false, truncated: false, added: [], missing: [], new_outputs: []}});
      cfg.salidas[0].reported = {on: false, on_age_s: 1};
      await until(() => /Todos los equipos contestaron/.test(r227Texto($("[data-revision-equipos]", card))) && /Todas las salidas informaron/.test(r227Texto($("[data-revision-salidas]", card))),
        "se refresca sola: " + r227Texto(card));
      assert($("#app [data-revision-restauracion]") === card, "volvió a pintar Ajustes en vez de refrescar la tarjeta");
      // Todo contestó: las líneas quedan en gris, sin enlaces, y no hay reglas ni tareas que revisar.
      assert(/Inventario sin diferencias/.test(r227Texto($("[data-revision-inventario]", card))), "inventario: " + r227Texto($("[data-revision-inventario]", card)));
      assert(!$("[data-revision-equipos] a, [data-revision-salidas] a", card) && !$("[data-revision-reglas], [data-revision-tareas]", card), "todo contestó y quedó algo pendiente: " + r227Texto(card));
      assert($("[data-revision-listo]", card), "sin «Listo»");
      const leidas = lecturas.length;
      await sleep(600);
      assert(lecturas.length === leidas, "sigue leyendo con todo contestado: " + lecturas.slice(leidas).join(", "));
    });
  });

  await test("si una lectura falla sólo esa línea lo dice, se reintenta sola, y las tareas en revisión llevan a Tareas", () => {
    const cfg = {pendiente: {kind: "restore"}, caidas: new Set(["devices", "rules"]), reglas: [], tareas: [{id: "t1", review: true}],
      equipos: [{id: "pot9", label: "Potencia 9", status: "confirmed", driver: "esphome", silent: false, last_seen_age_s: 1, links: [], seen: [], settings: []}],
      salidas: [{key: "pot9/salida_1", on: true, reported: {on: true, on_age_s: 1}, observed: null}]};
    return r227Mock(cfg, async () => {
      await abrir("ajustes", true);
      const card = await until(() => $("#app [data-revision-restauracion]"), "la revisión con lecturas caídas");
      assert(/Guardado: respaldo restaurado/.test(r227Texto($("[data-revision-guardado]", card))), "sin «Guardado»: " + r227Texto(card));
      assert(/^Equipos: no se pudo leer/.test(r227Texto($("[data-revision-equipos]", card))), "equipos: " + r227Texto($("[data-revision-equipos]", card)));
      assert(/^Reglas: no se pudo leer/.test(r227Texto($("[data-revision-reglas]", card))) && $("[data-revision-reglas] a", card)?.getAttribute("href") === "#control/reglas",
        "reglas: " + r227Texto($("[data-revision-reglas]", card)));
      assert(r227Texto($("[data-revision-salidas]", card)) === "Todas las salidas informaron", "salidas: " + r227Texto($("[data-revision-salidas]", card)));
      assert(r227Texto($("[data-revision-tareas]", card)) === "Tareas en revisión: 1 Ir a Tareas" && $("[data-revision-tareas] a", card)?.getAttribute("href") === "#control/tareas",
        "tareas: " + r227Texto($("[data-revision-tareas]", card)));
      cfg.caidas.clear();
      await until(() => /Todos los equipos contestaron/.test(r227Texto($("[data-revision-equipos]", card))) && !$("[data-revision-reglas]", card), "no reintentó sola: " + r227Texto(card));
    });
  });

  await test("«Corregir dirección» dice por qué no mudó (otro protocolo, otro nodo, guardado fallido) y deja el equipo como estaba", () => a80Mock("dispositivos", [
    {id: "pot8", name: "pot8", label: "Potencia 8", host: "10.0.0.8", port: 80, driver: "esphome", status: "confirmed", kind: "potencia", user: "", auth: false,
      cp_node: true, seen: [], units: {}, links: [], settings: [], silent: true, last_seen_age_s: 900, contact: "silent"}], async (lista, envios) => {
    const t = await until(() => tarjeta("pot8"), "la ficha de pot8");
    t.open = true;
    await clic(await until(() => $$("button", t).find((b) => b.textContent === "Corregir dirección"), "«Corregir dirección»"));
    const alta = a80Alta();
    ALTA_ESPERA_MS = 6000;
    for (const [i, resultado, dice] of [[7, "other", /En 10\.0\.0\.7:80 contesta algo que no es un /], [6, "different", /En 10\.0\.0\.6:80 contesta un nodo de otro tipo: no es este equipo\./],
      [5, "error", /Contestó, pero el master no pudo guardar el cambio\./]]) {
      lista.resultado = resultado;
      await escribir(campo(alta, "IP"), "10.0.0." + i);
      const antes = envios.length;
      await clic(await until(() => $$("button", alta).find((b) => b.textContent === "Probar y cambiar dirección" && !b.disabled), "el botón para probar"));
      const estado = () => r227Texto($("[data-alta-estado]", a80Alta()));
      await until(() => dice.test(estado()) && /El equipo sigue como estaba, en 10\.0\.0\.8:80\./.test(estado()), resultado + ": " + estado(), 9000);
      const nuevos = envios.slice(antes);
      assert(nuevos.length === 1 && nuevos[0][0] === "probe" && nuevos[0][1].replace === "pot8", resultado + ": no fue una sola sonda con replace: " + JSON.stringify(nuevos));
      assert(lista.length === 1 && lista[0].id === "pot8" && lista[0].host === "10.0.0.8" && lista[0].port === 80, resultado + ": el equipo cambió: " + JSON.stringify(lista));
    }
  }));
