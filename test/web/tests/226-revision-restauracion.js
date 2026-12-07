  // Tras restaurar, una revisión común con lo guardado, los equipos sin contacto,
  // las salidas sin informe y las reglas o tareas en revisión; sigue a la vista al volver a abrir hasta «Listo».
  // La revisión pendiente la guarda el master (GET views «revision») para todos los navegadores.
  // El mock la sirve en views y «Listo» manda {revision: null}. «Guardado» dice lo que guardó el master («respaldo restaurado»), no el mensaje que vio este navegador.
  // Reglas y tareas van en líneas separadas, cada una con su enlace (las tareas viven en #control/tareas, no en Reglas).
  // Las salidas del mock son dos (una informó, otra no) y la línea nombra sólo la que no informó.
  // GET devices, rules y tasks simulados; state es el del master del arnés con sus salidas reemplazadas por las del mock.
  await test("la revisión tras restaurar dice lo guardado, quién no contestó, qué salida no informó y qué queda en revisión; sigue al volver hasta «Listo»", async () => {
    const f0 = window.fetch;
    const json = (x) => Promise.resolve(new Response(JSON.stringify(x), {status: 200, headers: {"Content-Type": "application/json"}}));
    const equipos = [{id: "clima9", name: "clima9", label: "Clima 9", status: "confirmed", driver: "esphome", silent: true, last_seen_age_s: null, links: [], seen: [], settings: []},
      {id: "pot9", name: "pot9", label: "Potencia 9", status: "confirmed", driver: "esphome", silent: false, last_seen_age_s: 2, links: [], seen: [], settings: []}];
    let pendiente = {kind: "restore", epoch: 1765000000};
    const salidas = [{key: "pot9/salida_3", on: false, reported: {on: null, on_age_s: null}, observed: null},
      {key: "pot9/salida_1", on: true, reported: {on: true, on_age_s: 1}, observed: null}];
    const sinInforme = nombresSalidas(salidas, equipos).get("pot9/salida_3");
    const cierres = [];
    window.fetch = async (u, o = {}) => {
      const ruta = new URL(String(u), location.origin).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views" && o.method === "POST" && "revision" in JSON.parse(o.body || "{}")) {
        cierres.push(JSON.parse(o.body).revision); pendiente = null; return json({ok: true});
      }
      if (o.method && o.method !== "GET") return f0(u, o);
      // La del master del arnés (un respaldo restaurado por otro test) no cuenta: la revisión es la del mock.
      if (ruta === "views") { const {revision: _real, ...vistas} = await (await f0(u, o)).json(); return json({...vistas, ...(pendiente ? {revision: pendiente} : {})}); }
      if (ruta === "devices") return json({devices: equipos, probes: []});
      if (ruta === "rules") return json({rules: [{id: "r1", review: true}]});
      if (ruta === "tasks") return json({tasks: [{id: "t1", review: true}, {id: "t2"}]});
      if (ruta === "state") {
        const st = await (await f0(u, o)).json();
        return json({...st, outputs: salidas});
      }
      return f0(u, o);
    };
    const texto = (sel) => ($(sel)?.textContent || "").replace(/\s+/g, " ").trim();
    try {
      for (const vuelta of [1, 2]) {
        await abrir("ajustes", true);
        const card = await until(() => $("#app [data-revision-restauracion]"), `vuelta ${vuelta}: la revisión tras restaurar`);
        assert(/Guardado: respaldo restaurado/.test(texto("#app [data-revision-guardado]")), "no dice lo guardado: " + texto("#app [data-revision-guardado]"));
        await until(() => $("#app [data-revision-equipos]"), "la línea de equipos");
        assert(/Sin contacto todavía: Clima 9$/.test(texto("#app [data-revision-equipos]").replace(/ Ir a Equipos$/, "")), "equipos: " + texto("#app [data-revision-equipos]"));
        assert($("#app [data-revision-equipos] a")?.getAttribute("href") === "#dispositivos", "sin enlace a Equipos");
        assert(texto("#app [data-revision-salidas]") === "Salidas sin informe: " + sinInforme + " Ir a Estado" && $("#app [data-revision-salidas] a")?.getAttribute("href") === "#estado",
          "salidas (sólo la que no informó, " + sinInforme + "): " + texto("#app [data-revision-salidas]"));
        assert(texto("#app [data-revision-reglas]") === "Reglas en revisión: 1 Ir a Reglas" && $("#app [data-revision-reglas] a")?.getAttribute("href") === "#control/reglas",
          "reglas: " + texto("#app [data-revision-reglas]"));
        assert(texto("#app [data-revision-tareas]") === "Tareas en revisión: 1 Ir a Tareas" && $("#app [data-revision-tareas] a")?.getAttribute("href") === "#control/tareas",
          "tareas: " + texto("#app [data-revision-tareas]"));
        assert(card.compareDocumentPosition($("#app [data-seccion-ajustes]")) & Node.DOCUMENT_POSITION_FOLLOWING, "la revisión no está arriba de las secciones");
      }
      await clic($("#app [data-revision-listo]"));
      await until(() => !$("#app [data-revision-restauracion]"), "«Listo» no la cierra");
      assert(cierres.length === 1 && cierres[0] === null, "«Listo» no la cerró en el master: " + JSON.stringify(cierres));
      await abrir("ajustes", true);
      await sleep(300);
      assert(!$("#app [data-revision-restauracion]"), "después de «Listo» vuelve a aparecer");
    } finally { window.fetch = f0; }
  });
