  // Revisar bornes y mostrar qué queda operativo.
  // Contratos observables (textos visibles y atributos estándar, ningún nombre interno nuevo):
  //  - la tarjeta muestra la progresión Responde → Registrado → Funciones asignadas → Listo, con la etapa actual en aria-current="step" hasta «Funciones asignadas» (en Listo la lista se quita);
  //  - un impedimento se dice por función, con su motivo, en la tarjeta (sin abrir el editor);
  //  - la revisión de «Configurar salidas» lista cada canal con CH, nombre, función, NA/NC y el efecto al guardar;
  //  - «Probar salida» sólo en un canal con función de un equipo que responde, como enlace a la salida existente;
  //  - el foco entra al abrir el editor y vuelve a «Configurar salidas» al cancelar;
  //  - si un segundo ajuste falla, el aviso dice qué quedó aplicado en el nodo, qué falta y se reintenta desde ahí.
  const pw3Pot = (extra) => ({id: "pot3", name: "pot3", label: "", host: "192.0.2.43", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: [], units: {}, settings: [], links: [], ...extra});
  const pw3Aj = (entity, value, extra = {}) => ({entity, name: entity.slice(entity.indexOf("/") + 1), kind: entity.slice(0, entity.indexOf("/")), value, ...extra});
  const pw3Ctx = (devices = [], sensors = []) => ({state: {outputs: [], sensors}, rules: [], keys: [], virtuals: [], programs: [], controllers: [], devices});
  const pw3Texto = (el) => (el?.textContent || "").replace(/\s+/g, " ").trim();
  const pw3Tarjeta = (d, ctx = pw3Ctx([d])) => {
    const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, ctx);
    document.body.append(card);
    return card;
  };
  const pw3Etapa = (card) => pw3Texto($$('[aria-current="step"]', card)[0]);
  const pw3Fila = (card, e) => $$("[data-editor-fila]", card).find((x) => x.dataset.editorFila === e);
  const pw3Bornera = (extra = {}) => pw3Pot({seen: ["switch/Salida 5", "switch/Salida 8"],
    settings: [pw3Aj("switch/Salida 5 NC", 0), pw3Aj("switch/Salida 8 NC", 1)],
    links: [{entity: "switch/Salida 5", key: "pot3/deshumidificador", role: "deshumidificador", label: "Deshu del fondo", apagar_sin_dueno: true}], ...extra});
  const pw3Mock = (d, falla = null) => {
    const m = {posts: [], f0: window.fetch, d: JSON.parse(JSON.stringify(d)), falla};
    const json = (x, status = 200) => new Response(JSON.stringify(x), {status, headers: {"Content-Type": "application/json"}});
    window.fetch = async (u, o = {}) => {
      const ruta = String(u).replace(/^.*\/cp\/api\//, "");
      if (!o.method || o.method === "GET") return ruta === "devices" ? json({devices: [m.d]}) : m.f0(u, o);
      const body = JSON.parse(o.body || "{}");
      m.posts.push({ruta, body});
      if (ruta === "devices/setting") {
        if (body.entity === m.falla) return json({error: "rechazado"}, 500);
        m.d.settings = m.d.settings.map((s) => s.entity === body.entity ? {...s, value: body.value} : s);
      }
      return json({ok: true});
    };
    m.fin = () => { window.fetch = m.f0; };
    return m;
  };

  // El impedimento lo publica el master por función (links[].impediment); la web ya no lo deduce de los sensores.
  await test("la tarjeta muestra la progresión Responde → Registrado → Funciones asignadas → Listo, con el impedimento por función", async () => {
    const casos = [
      ["responde", pw3Pot({status: "new", seen: ["switch/Salida 1"]}), pw3Ctx(), /Responde/, /Listo/],
      ["registrado", pw3Pot({seen: ["switch/Salida 1"]}), pw3Ctx(), /Registrado/, /Listo/],
      ["listo", pw3Pot({seen: ["switch/Salida 1"], links: [{entity: "switch/Salida 1", key: "pot3/extractor", role: "extractor", label: ""}]}), pw3Ctx(), null, null],
      ["impedimento", pw3Pot({seen: ["switch/Válvula"], links: [{entity: "switch/Válvula", key: "pot3/co2", role: "co2_valvula", label: "", impediment: "co2_sensor"}]}), pw3Ctx(), /Funciones asignadas/, /Listo/]
    ];
    for (const [nombre, d, ctx, etapa, no] of casos) {
      const card = pw3Tarjeta(d, ctx);
      try {
        if (etapa === null) {
          // Listo ya no muestra la lista de progresión: queda el contenedor sin ol.progreso y ninguna etapa actual.
          assert($("[data-progreso-equipo]", card) && !$("ol.progreso", card), nombre + ": Listo debe quitar la lista de progresión (queda el contenedor sin ol.progreso)");
          assert($$('[aria-current="step"]', card).length === 0, nombre + ": Listo no debe marcar una etapa actual");
        } else {
          assert($$('[aria-current="step"]', card).length > 0, nombre + ": la tarjeta no muestra la progresión (ninguna etapa con aria-current=\"step\")");
          assert(etapa.test(pw3Etapa(card)), nombre + ": la etapa actual (aria-current=\"step\") es «" + pw3Etapa(card) + "»");
          if (no) assert(!no.test(pw3Etapa(card)), nombre + ": declara una etapa que todavía no alcanzó");
          const etapas = $$('[aria-current="step"]', card).length;
          assert(etapas === 1, nombre + ": hay " + etapas + " etapas marcadas como actuales");
          const nombres = pw3Texto(card);
          assert(["Responde", "Registrado", "Funciones asignadas", "Listo"].every((e) => nombres.includes(e)), nombre + ": la progresión no muestra sus cuatro etapas");
          if (nombre === "impedimento") {
            assert(/Válvula de CO₂[^|]*Falta un sensor de CO₂ en la sala|Falta un sensor de CO₂ en la sala[^|]*Válvula de CO₂/.test(nombres), "el impedimento no nombra la función y su motivo en la tarjeta: " + nombres.slice(0, 500));
          }
        }
      } finally { card.remove(); }
    }
  });

  await test("la revisión lista cada canal con CH, nombre, función, NA/NC y el efecto al guardar", async () => {
    const d = pw3Bornera(), card = pw3Tarjeta(d);
    try {
      await clic($("[data-configurar-salidas]", card));
      const sel8 = $('[data-salida="switch/Salida 8"]', card);
      sel8.value = "ventilador"; sel8.dispatchEvent(new Event("change", {bubbles: true}));
      await sleep(40);
      await clic($("[data-revisar]", card));
      const filas = $$("[data-revisar-salida]", card), de = (e) => filas.find((f) => f.dataset.revisarSalida === e);
      assert(de("switch/Salida 5") && de("switch/Salida 8"), "la revisión no lista los dos canales");
      const f5 = pw3Texto(de("switch/Salida 5")), f8 = pw3Texto(de("switch/Salida 8"));
      assert(/CH5/.test(f5) && /Deshu del fondo/.test(f5) && /Deshumidificador/.test(f5) && /\bNA\b/.test(f5), "CH5 sin cambios no muestra CH, nombre, función y NA: «" + f5 + "»");
      assert(/CH8/.test(f8) && /Ventilador/.test(f8) && /\bNC\b/.test(f8), "CH8 no muestra CH, función y NC: «" + f8 + "»");
      assert(/ventilación automática/.test(f8) && !/sin cambios/.test(f8), "CH8 no dice qué efecto tiene guardar: «" + f8 + "»");
      assert(/no cambia|sin cambios/i.test(f5), "CH5 no aclara que guardar no lo cambia: «" + f5 + "»");
    } finally { card.remove(); }
  });

  await test("quitar la función que usa un ambiente lo nombra en la revisión (master real, sin guardar)", async () => {
    const {devices} = await get("devices"), {controllers} = await get("controllers");
    const pot = devices.find((x) => x.id === "potencia");
    const enlace = pot.links.find((l) => l.role === "deshumidificador");
    assert(enlace && controllers.some((c) => (c.outputs || []).some((o) => o.role === "deshumidificador")), "el sim ya no trae un ambiente que dependa del deshumidificador");
    await abrir("dispositivos", true);
    const card = tarjeta("potencia");
    card.open = true;
    await clic($("[data-configurar-salidas]", card));
    const sel = $(`[data-salida="${enlace.entity}"]`, card);
    const nada = [...sel.options].find((o) => /Nada conectado/.test(o.textContent));
    assert(nada, "no ofrece «Nada conectado»");
    sel.value = nada.value; sel.dispatchEvent(new Event("change", {bubbles: true}));
    await sleep(60);
    await clic($("[data-revisar]", card));
    const fila = $$("[data-revisar-salida]", card).find((f) => f.dataset.revisarSalida === enlace.entity);
    const t = pw3Texto(fila);
    assert(/Humedad|\bHR\b/.test(t) && /(deja de|sin salida|quedar[aá] sin|ya no tiene)/i.test(t), "la revisión no dice qué ambiente se queda sin su deshumidificador: «" + t + "»");
    await clic($$("button", card).find((b) => b.textContent === "Volver"));
  });

  await test("«Probar salida» sólo en un canal con función de un equipo que responde, y lleva a la salida existente", async () => {
    const d = pw3Pot({seen: ["switch/Salida 5", "switch/Salida 6", "switch/Salida 8"], settings: [],
      links: [{entity: "switch/Salida 5", key: "pot3/extractor", role: "extractor", label: ""}, {entity: "switch/Salida 8", key: "pot3/ventilador", role: "ventilador", label: ""}]});
    const card = pw3Tarjeta(d);
    try {
      // El botón tiene sólo el nombre del canal como texto; el nombre accesible es «Probar salida X».
      const botones = () => $$("a, button", card).filter((x) => /^Probar salida/.test(x.getAttribute("aria-label") || ""));
      assert(botones().length === 2, "tendría que haber un «Probar salida» por canal con función (2) y no hay " + botones().length);
      for (const b of botones()) assert(b.tagName === "A" && /^#(estado|dispositivos)\?salida=/.test(b.getAttribute("href") || ""), "«Probar salida» no apunta al control existente de la salida: " + b.outerHTML.slice(0, 120));
      const claves = botones().map((b) => decodeURIComponent((b.getAttribute("href") || "").split("salida=")[1]));
      assert(claves.includes("pot3/extractor") && claves.includes("pot3/ventilador") && !claves.some((k) => /salida_6|Salida 6/.test(k)), "apunta a otras salidas: " + claves.join(","));
    } finally { card.remove(); }
    const mudo = pw3Tarjeta({...d, id: "pot3b", name: "pot3b", silent: true, last_seen_age_s: 900});
    try { assert(!$$("a, button", mudo).some((x) => /^Probar salida/.test(x.getAttribute("aria-label") || "")), "ofrece probar la salida de un equipo que no responde"); } finally { mudo.remove(); }
  });

  await test("Configurar salidas pone el foco adentro al abrir y lo devuelve al botón al cancelar", async () => {
    const card = pw3Tarjeta(pw3Bornera());
    try {
      const boton = $("[data-configurar-salidas]", card);
      boton.focus();
      await clic(boton);
      await sleep(80);
      const panel = $(".configurar-salidas", card);
      assert(document.activeElement && document.activeElement !== boton && panel.contains(document.activeElement) && visible(document.activeElement), "al abrir, el foco no entró al editor: " + (document.activeElement && document.activeElement.outerHTML.slice(0, 100)));
      await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
      await sleep(80);
      assert(document.activeElement === $("[data-configurar-salidas]", card),"al cancelar, el foco no volvió a «Configurar salidas»: " + (document.activeElement && document.activeElement.outerHTML.slice(0, 100)));
    } finally { card.remove(); }
  });

  await test("si falla el segundo ajuste, dice qué quedó aplicado, qué falta y reintenta sólo lo que falta", async () => {
    const d = pw3Bornera(), m = pw3Mock(d, "switch/Salida 8 NC"), card = pw3Tarjeta(m.d);
    try {
      await clic($("[data-configurar-salidas]", card));
      await clic($("[data-contacto-nc]", pw3Fila(card, "switch/Salida 5")));
      await clic($("[data-contacto-nc]", pw3Fila(card, "switch/Salida 8")));
      await clic($("[data-revisar]", card));
      await clic($("[data-guardar-salidas]", card));
      await until(() => /CH8/.test(pw3Texto($("[data-fallo-ajuste]", card))) && !$("[data-fallo-ajuste]", card).hidden, "el aviso del segundo ajuste (envíos: " + JSON.stringify(m.posts.map((q) => q.ruta + ":" + (q.body.entity || ""))) + "; texto: " + pw3Texto(card).slice(0, 600) + ")", 8000);
      const antes = m.posts.filter((p) => p.ruta === "devices/setting").map((p) => p.body.entity);
      assert(antes[0] === "switch/Salida 5 NC" && antes.includes("switch/Salida 8 NC"), "el orden de los ajustes cambió: " + antes.join(","));
      const aviso = pw3Texto($("[data-fallo-ajuste]", card));
      assert(/CH5[^.]*(ya quedó|quedó|aplicad|confirm)/i.test(aviso), "no dice que CH5 ya quedó aplicado en el nodo: «" + aviso + "»");
      assert(/CH8[^.]*(falta|pendiente|sin guardar|por guardar|no se aplicó)/i.test(aviso) && /no se guardaron las salidas/i.test(aviso), "no dice qué falta ni que las salidas siguen sin guardar");
      const reintentar = $$("button", card).find((b) => /^Reintentar/.test(b.textContent.trim()) && visible(b));
      assert(reintentar, "falta «Reintentar» desde el ajuste que falló");
      m.falla = null; m.posts.length = 0;
      await clic(reintentar);
      await until(() => m.posts.some((p) => p.ruta === "devices/confirm"), "el confirm tras reintentar", 8000);
      const rehechos = m.posts.filter((p) => p.ruta === "devices/setting").map((p) => p.body.entity);
      assert(rehechos.length === 1 && rehechos[0] === "switch/Salida 8 NC", "el reintento no sigue desde lo que falta: " + rehechos.join(","));
    } finally { m.fin(); card.remove(); }
  });
