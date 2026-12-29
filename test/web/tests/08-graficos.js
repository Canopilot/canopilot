// Gráficos: vistas, cursor, selector, historial, exportación y tiempo real.

  // Las pruebas generales visitan también la pantalla opcional; cada prueba restituye la preferencia.
  await test("gráficos: abrir desde Estado pide observado y estadísticas, sin datos por clave", async () => {
    await abrir("estado");
    const pedidos = [], f0 = window.fetch;
    window.fetch = (u, o) => { pedidos.push(String(u)); return f0(u, o); };
    try { await abrir("graficos"); assert(pedidos.some((u) => { const q = new URL(u, location.href).searchParams; return q.get("observed") === "1" && q.get("stats") === "1"; }) && !pedidos.some((u) => /api\/data\?key=/.test(u)), "Gráficos no pidió sus datos mínimos observados/estadísticos o pidió Extra datos"); }
    finally { window.fetch = f0; }
  });

  await test("history: frontera empatada dura un segundo y conserva flags al colapsar", async () => {
    const t = 3600;
    const vege = {name: "vege", lights_on: "00:00", light_minutes: 0};
    const flora = {name: "flora", lights_on: "00:00", light_minutes: 1440};
    const snap = (at, phase, extras = {}) => ({at, utc_offset_s: 0, phase, controllers: [], ...extras});
    const before = graficosApp.utilidades.contextoHistoricoEn([snap(t - 1, flora)], t);
    const tieContexts = [snap(t - 1, vege), snap(t, vege), snap(t, flora, {boundary_ambiguous: true}), snap(t, vege)];
    const tied = graficosApp.utilidades.contextoHistoricoEn(tieContexts, t);
    const afterTie = graficosApp.utilidades.contextoHistoricoEn(tieContexts, t + 1);
    const after = graficosApp.utilidades.contextoHistoricoEn([snap(t - 1, vege), snap(t + 1, flora)], t);
    const redundant = graficosApp.utilidades.contextoHistoricoEn([snap(t - 1, vege), snap(t, vege), snap(t, vege)], t);
    const recovered = graficosApp.utilidades.contextoHistoricoEn([snap(t, vege, {ambiguous: true, boundary_ambiguous: true}), snap(t, flora)], t);
    const recoveredAfter = graficosApp.utilidades.contextoHistoricoEn([snap(t, vege, {ambiguous: true, boundary_ambiguous: true}), snap(t, flora)], t + 1);
    const remainsAmbiguous = graficosApp.utilidades.contextoHistoricoEn([snap(t, flora), snap(t, vege, {ambiguous: true})], t + 1);
    const recoveredSnapshot = graficosApp.utilidades.contextosHistoricos([snap(t, vege, {ambiguous: true, boundary_ambiguous: true}), snap(t, flora)])[0];
    const ambiguousSnapshot = graficosApp.utilidades.contextosHistoricos([snap(t, flora), snap(t, vege, {ambiguous: true})])[0];
    assert(before?.phase.name === "flora", "el contexto anterior dejó de aplicarse");
    assert(tied === null, "el punto en [at, at+1) heredó una fase");
    assert(afterTie?.phase.name === "vege", "la frontera siguió siendo incierta después de un segundo");
    assert(after?.phase.name === "vege", "el contexto del segundo siguiente contaminó el punto previo");
    assert(redundant?.phase.name === "vege", "snapshots redundantes de igual estado se volvieron inciertos");
    assert(recovered === null, "la frontera previa perdió su incertidumbre al recuperar una secuencia válida");
    assert(recoveredAfter?.phase.name === "flora", "una ambigüedad anterior quedó pegada a la última secuencia válida");
    assert(remainsAmbiguous === null, "un último snapshot ambiguo dejó de ser globalmente incierto");
    assert(recoveredSnapshot?.ambiguous !== true && recoveredSnapshot?.aplicable === true, "la marca global anterior no siguió al último snapshot ordenado");
    assert(ambiguousSnapshot?.ambiguous === true && ambiguousSnapshot?.aplicable === false, "la ambigüedad del último snapshot no invalidó su intervalo");
    const ciclo = graficosApp.utilidades.cicloDeContextos(tieContexts, {from: t - 1, to: t + 3});
    assert(ciclo.segmentos.some((s) => s.desde === t && s.hasta === t + 1 && s.dia === null), "no aisló la franja incierta de un segundo");
    assert(ciclo.segmentos.some((s) => s.desde === t + 1 && s.snapshot?.phase.name === "vege" && s.dia === false), "no retomó la fase conocida desde at+1");
  });

  // CO₂ color y calibración (spec 15-10): 400 y 1500 son límites absolutos; dentro de ellos, la banda del objetivo decide.
  // La escala de color es la de luces prendidas: con las apagadas, bajo el objetivo de día va neutro (02-estado).
  const colorCo2 = (valor, objetivo, fn) => conEstado((fx) => {
    sinCo2(fx);
    fx.light = {...fx.light, state: "on"};
    fx.controllers.push(co2Vivo({value: valor, target: objetivo}));
  }, async () => fn($(".metric.co2")), "estado", {phases: {phases: []}, controllers: {controllers: [{id: "gas", variable: "co2", enabled: true, band: 100}]}});

  await test("CO2 color: menos de 400 ppm es rojo aunque el objetivo esté al lado", async () => {
    await colorCo2(350, 400, (m) => assert(m && m.dataset.estado === "bad", "350 con objetivo 400: " + (m && m.dataset.estado)));
    await colorCo2(350, undefined, (m) => assert(m && m.dataset.estado === "bad", "350 sin objetivo: " + (m && m.dataset.estado)));
  });

  await test("CO2 color: más de 1500 ppm es rojo con y sin objetivo", async () => {
    await colorCo2(1600, 1500, (m) => assert(m && m.dataset.estado === "bad", "1600 con objetivo 1500: " + (m && m.dataset.estado)));
    await colorCo2(1600, undefined, (m) => assert(m && m.dataset.estado === "bad", "1600 sin objetivo: " + (m && m.dataset.estado)));
  });

  // Una sola banda por tarjeta, la del ambiente, también por arriba: con objetivo 1000 y banda 100, de 950 a 1050.
  await test("CO2 color: fuera del verde del objetivo y dentro de 400-1500 es amarillo, también en 1500", async () => {
    for (const valor of [850, 1100, 1250, 1500]) await colorCo2(valor, 1000, (m) => assert(m && m.dataset.estado === "warn", valor + " con objetivo 1000: " + (m && m.dataset.estado)));
  });

  await test("CO2 color: dentro de la banda del objetivo es verde, con el borde incluido", async () => {
    // Banda total 100: verde entre 950 y 1050, con ambos bordes incluidos.
    for (const valor of [950, 1000, 1050]) await colorCo2(valor, 1000, (m) => assert(m && m.dataset.estado === "ok", valor + " con objetivo 1000: " + (m && m.dataset.estado)));
  });

  // Sin objetivo, 400 a 1500 ppm es «Nivel normal», en verde.
  await test("CO2 color: sin objetivo, 400 a 1500 es verde y afuera rojo", async () => {
    for (const [valor, esperado] of [[399, "bad"], [400, "ok"], [1500, "ok"], [1501, "bad"]]) await colorCo2(valor, undefined, (m) => assert(m && m.dataset.estado === esperado, valor + " sin objetivo: " + (m && m.dataset.estado)));
  });

  await test("selectores: __proto__ y constructor se conservan sin herencia", async () => {
    const anterior = CTX;
    try {
      CTX = {...CTX, reglas: ["__proto__"]};
      const p = pick("reglas", "__proto__");
      assert(p.value === "__proto__" && !/no existe/.test(p.selectedOptions[0].textContent), "perdió __proto__");
      const c = pick("reglas", "constructor");
      assert(c.value === "constructor" && /no existe/.test(c.selectedOptions[0].textContent), "constructor heredado");
    } finally { CTX = anterior; }
  });

  await test("diseño Gráficos: Qué ver va debajo del trazado y sigue los chips", async () => {
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const grafico = $(".grafico-card"), seleccion = $("[data-history-selector]");
      const plot = $(".grafico", grafico);
      assert($("#app").contains(grafico) && (plot.compareDocumentPosition(seleccion) & Node.DOCUMENT_POSITION_FOLLOWING) && grafico.contains(seleccion), "Qué ver no quedó debajo del trazado, dentro de la tarjeta");
      assert(!seleccion.open && seleccion.contains($('[data-seccion="curvas"] .fila-sel')) && !visible($('[data-seccion="curvas"] .fila-sel')), "la grilla de curvas no está dentro del selector plegado");
      assert(/3 señales · 1 equipo/.test($("[data-selection-label]").textContent) && $("summary .flecha", seleccion), "falta el resumen de la selección o el chevron");
      await clic($("summary", seleccion));
      assert(visible($('[data-seccion="curvas"] .fila-sel')), "la fila no abre la selección");
      await clic(chipSenal("clima/rh"));
      assert(/2 señales/.test($("[data-selection-label]").textContent) && !franja("rh"), "el resumen o el gráfico no siguen la selección");
    });
  });

  await test("Gráficos: Selección cerrada cuenta señales y equipos y sigue los chips", async () => {
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const seleccion = $("[data-history-selector]"), resumen = () => $("[data-selection-label]").textContent;
      assert(!seleccion.open && /3 señales · 1 equipo/.test(resumen()),
        "el resumen cerrado no cuenta señales y equipos: " + resumen());
      await clic($("summary", seleccion));
      const temaAntes = document.documentElement.getAttribute("data-theme");
      try {
        for (const tema of ["light", "dark"]) {
          document.documentElement.setAttribute("data-theme", tema);
          const elegido = $('[data-evento="potencia/extractor"]', seleccion), estilo = getComputedStyle(elegido);
          assert(estilo.backgroundColor !== getComputedStyle($("[data-apply-history-range]")).backgroundColor &&
            estilo.color === getComputedStyle(seleccion).color, "el chip seleccionado parece una acción primaria en " + tema);
          assert(seleccion.scrollWidth <= seleccion.clientWidth && elegido.getBoundingClientRect().right <= innerWidth,
            "el selector o su chip desbordan en " + tema + ": " + seleccion.scrollWidth + "/" + seleccion.clientWidth);
        }
      } finally {
        if (temaAntes === null) document.documentElement.removeAttribute("data-theme");
        else document.documentElement.setAttribute("data-theme", temaAntes);
      }
      await elegirEventos([]);
      await clic($("summary", seleccion));
      assert(!seleccion.open && /3 señales · sin equipos/.test(resumen()) && !resumen().includes("1 equipo"),
        "el resumen conserva un equipo destildado o falta el estado sin equipos: " + resumen());
      await clic($("summary", seleccion));
      await elegirEventos(["potencia/extractor"]);
      await clic($("summary", seleccion));
      assert(!seleccion.open && resumen().includes("1 equipo"), "el resumen no sigue al chip que se volvió a elegir: " + resumen());
    }, "graficos", {
      state: (st) => ({...st, outputs: [{key: "potencia/extractor", state: false}]}),
      devices: () => ({devices: [{id: "potencia", links: [{key: "potencia/extractor", entity: "switch/Salida 1", role: "extractor", label: "Extractor del fondo"}]}]})
    });
  });

  await test("Gráficos: Mediciones y Equipos conservan sus controles, y plegar no escribe y se recuerda", async () => {
    const plegadasAntes = localStorage.getItem("cp.graficos.plegadas");
    localStorage.removeItem("cp.graficos.plegadas");
    try {
      await conHistoria(completa, async () => {
        await hastaGrafico(2);
        const seleccion = $("[data-history-selector]");
        await clic($("summary", seleccion));
        const seccion = (id) => $(`details[data-seccion="${id}"]`, seleccion), titulo = (id) => $(".seccion-sel-titulo", seccion(id))?.textContent;
        assert(seccion("curvas")?.open && seccion("eventos")?.open && titulo("curvas") === "Mediciones" && titulo("eventos") === "Equipos",
          "faltan Curvas y Eventos abiertas con su título: " + titulo("curvas") + " / " + titulo("eventos"));
        assert(visible($("button.chip-u[data-evento]", seccion("eventos"))) && visible(chipSenal("clima/temp")) &&
          !$(".chip-u .help, .grilla-sel .help", seleccion), "los controles deben quedar visibles dentro de cada grupo");
        const antes = JSON.stringify(graficosApp.sesion.seleccion), escrituras = [], f0 = window.fetch;
        window.fetch = (u, o) => { if (o?.method === "POST") escrituras.push(String(u)); return f0(u, o); };
        try {
          await clic($("summary", seccion("eventos")));
          assert(!seccion("eventos").open && !visible($("button.chip-u[data-evento]")) && visible(chipSenal("clima/temp")), "Eventos no se plegó sola");
          assert(escrituras.length === 0 && JSON.stringify(graficosApp.sesion.seleccion) === antes, "plegar escribió o cambió la selección");
        } finally { window.fetch = f0; }
        // Lo plegado se recuerda al rehacer el selector (cada toque de chip lo rehace).
        await clic(chipSenal("clima/vpd"));
        assert(!seccion("eventos").open && seccion("curvas").open, "rehacer el selector no recordó lo plegado");
        await clic($("summary", seccion("eventos")));
        assert(seccion("eventos").open && visible($("button.chip-u[data-evento]")), "Eventos no vuelve a abrir");
      });
    } finally { if (plegadasAntes === null) localStorage.removeItem("cp.graficos.plegadas"); else localStorage.setItem("cp.graficos.plegadas", plegadasAntes); }
  });

  await test("diseño Gráficos: las vistas van en .grafico-acciones plegadas y cargar una aplica su rango y señales", () => conVistas(async () => {
    const horasAntes = graficosApp.sesion.horas;
    await post("views", {views: [{id: "diseno-vista", nombre: "Temperatura 6 h", puntos: ["clima"], keys: ["clima/temp"], eventos: ["luz"], proyectada: null, hours: 6}]});
    try {
      await conHistoria(completa, async (pedidos) => {
        await hastaGrafico(2);
        const controles = $("[data-graph-controls]"), vistas = $("[data-vistas]"), selector = $("select[aria-label='Vistas guardadas']");
        const cargar = $$("button", vistas).find((b) => b.textContent === "Cargar vista");
        assert(graficosApp.utilidades.RANGOS.every(([, texto]) => $$("button", controles).some((b) => b.textContent === texto)),
          "el rango no tiene sus botones dentro de los controles del gráfico");
        assert($$("select[aria-label='Vistas guardadas']").length === 1 && !vistas.open &&
          $(".grafico-acciones").contains(vistas), "la edición de vistas está abierta, duplicada o fuera de .grafico-acciones");
        await clic($("summary", vistas));
        assert(visible(selector) && visible(cargar), "al abrir Vistas no se ven el selector ni Cargar vista");
        selector.value = "diseno-vista"; await clic(cargar);
        await until(() => pedidos.at(-1).hours === 6 && franjas().length === 1, "la vista aplicada desde el rango");
        assert(pedidos.at(-1).keys === "clima/temp" && franja("temp"), "la vista junto al rango perdió sus señales");
      });
    } finally { graficosApp.sesion.horas = horasAntes; }
  }));

  await test("diseño Gráficos: el rango va en pestañas, el bloque Vistas no lo pisa, el chip de rango fijo queda debajo y en 720 px la fila llena los controles", () => conVistas(async () => {
    // Sin vistas guardadas la fila de vistas está oculta: se siembra una para medir el select.
    await post("views", {views: [{id: "h22-barra", nombre: "Barra 6 h", puntos: ["clima"], keys: ["clima/temp"], eventos: [], proyectada: null, hours: 6}]});
    await conHistoria(completa, async () => {
    await hastaGrafico(2);
    const tarjeta = $(".grafico-card"), controles = $("[data-graph-controls]"), badge = $("[data-fixed-range-badge]");
    const rangos = $(".rangos", controles), vistas = $("[data-vistas]");
    assert(rangos && controles.contains(rangos) && $(".grafico-acciones").contains(vistas), "el rango no está en los controles o el bloque Vistas no está en .grafico-acciones");
    // Una pestaña por rango más el botón Fechas (también aria-pressed, en el mismo grupo).
    assert(rangos.classList.contains("pestanas-vista") && $$("button[aria-pressed]", rangos).length === graficosApp.utilidades.RANGOS.length + 1 && $("[data-fechas]", rangos), "el rango no usa las pestañas del sistema");
    const a = rangos.getBoundingClientRect(), b = vistas.getBoundingClientRect(), t = controles.getBoundingClientRect();
    assert(!(a.left < b.right && b.left < a.right && a.top < b.bottom && b.top < a.bottom), "el segmentado y el bloque Vistas se pisan");
    assert(a.right <= t.right && b.right <= innerWidth && document.documentElement.scrollWidth <= innerWidth, "la barra se sale de los controles o hay scroll horizontal");
    assert(tarjeta.contains(badge) && (controles.compareDocumentPosition(badge) & Node.DOCUMENT_POSITION_FOLLOWING), "el chip de rango fijo no queda debajo de la barra");
    const caja = controles.parentElement, anchoPrevio = caja.style.width;
    try {
      caja.style.width = "720px";
      const csAncha = getComputedStyle(controles), interiorAncho = controles.clientWidth - parseFloat(csAncha.paddingLeft) - parseFloat(csAncha.paddingRight);
      assert(rangos.getBoundingClientRect().width >= interiorAncho - 2, "con la tarjeta de 720 px el rango no llena los controles: " + rangos.getBoundingClientRect().width.toFixed(0) + " de " + interiorAncho.toFixed(0));
    } finally { caja.style.width = anchoPrevio; }
    });
  }));

  await test("diseño Gráficos: el SVG ocupa el ancho de la tarjeta y la leyenda y el detalle quedan debajo", () => conHistoria(completa, async () => {
    await hastaGrafico(2);
    const tarjeta = $(".grafico-card"), svg = $("svg.grafico-u"), leyenda = $(".leyenda-u"), detalle = $("#grafico-detalle");
    const cs = getComputedStyle(tarjeta), interior = tarjeta.clientWidth - parseFloat(cs.paddingLeft) - parseFloat(cs.paddingRight);
    const ancho = svg.getBoundingClientRect().width;
    assert(ancho >= interior - 2, "el gráfico mide " + ancho.toFixed(0) + " px de " + interior.toFixed(0) + " de la tarjeta");
    assert(leyenda && detalle && svg.getBoundingClientRect().bottom <= leyenda.getBoundingClientRect().top + 1 &&
      leyenda.getBoundingClientRect().bottom <= detalle.getBoundingClientRect().top + 1 && tarjeta.contains(detalle), "la leyenda o el detalle no quedan debajo del gráfico");
  }));

  await test("diseño Gráficos: Análisis del rango actualiza su resumen al cambiar de rango", () => conVistas(async () => {
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      const resumen = $("[data-selection-summary]");
      assert(resumen && resumen.querySelectorAll("p[data-selection-key]").length === 2, "el resumen del rango no incluye las señales elegidas");
      // El rango inicial es 24 h (HORAS_INICIALES): primero se pasa a 6 h para que el cambio a 24 h sea visible.
      const boton = (texto) => $$("button", $("#app")).find((b) => b.textContent === texto);
      await clic(boton("6 h"));
      await until(() => boton("6 h")?.getAttribute("aria-pressed") === "true", "pasar a 6 h");
      const desde = $("[data-selection-summary]").dataset.from;
      await clic(boton("24 h"));
      await until(() => $("[data-selection-summary]")?.dataset.from !== desde &&
        $$("[data-selection-summary] p[data-selection-key]").length === 2, "el resumen siguió el rango de 24 h");
      // Volver a 24 h al salir: el rango elegido se recuerda entre tests y el inicial es 24 h.
      await clic(boton("24 h"));
      await until(() => boton("24 h")?.getAttribute("aria-pressed") === "true", "volver a 24 h al salir");
    });
  }));

  await test("vistas: guardar con un nombre que ya existe dice «Vista «X» reemplazada» y no duplica la vista", () => conVistas(async () => {
    await post("views", {views: [{id: "h22-reemplazo", nombre: "Temperatura 6 h", puntos: ["clima"], keys: ["clima/temp"], eventos: [], proyectada: null, hours: 6}]});
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      $("input[placeholder='Nombre de la vista']").value = "Temperatura 6 h";
      await clic($$("button").find((b) => b.textContent === "Guardar vista"));
      const aviso = await until(() => /reemplazada|guardada en el master/.test($("[data-view-status]").textContent) && $("[data-view-status]").textContent, "el aviso de guardar vista");
      assert(aviso === "Vista «Temperatura 6 h» reemplazada en el master: se ve desde cualquier dispositivo.", "aviso: " + aviso);
      const iguales = ((await get("views")).views || []).filter((v) => v.nombre === "Temperatura 6 h");
      assert(iguales.length === 1 && iguales[0].id === "h22-reemplazo", "la vista quedó duplicada o cambió de id: " + JSON.stringify(iguales));
    });
  }));

  await test("diseño Gráficos: Exportar reúne CSV del día y JSON del rango", async () => {
    await conHistoria(completa, async (pedidos) => {
      await hastaGrafico(2);
      const tarjeta = $("[data-history-export-card]"), json = $("[data-history-export]");
      assert($$("[data-history-export-card]").length === 1 && !tarjeta.open && /Exportar/.test($("summary", tarjeta).textContent), "la exportación no está en un único plegable");
      tarjeta.open = true;
      const csv = $("[data-csv-export]", tarjeta), dia = $("input[type=date]", csv), boton = $("button", csv);
      assert(tarjeta.contains(json) && visible(json) && visible(boton) && boton.textContent === T.descargar &&
        json.textContent === "Descargar JSON del rango", "CSV y JSON no están juntos");
      let destino = null;
      csv.addEventListener("submit", (e) => {
        e.preventDefault(); destino = new URL(csv.action);
        destino.search = new URLSearchParams(new FormData(csv)).toString();
      });
      dia.value = "2026-10-13"; await clic(boton);
      assert(csv.method === "get" && destino?.pathname === "/cp/api/export" && destino.searchParams.get("date") === "2026-10-13", "el CSV no usa el día elegido y la descarga existente");
      const create0 = URL.createObjectURL, click0 = HTMLAnchorElement.prototype.click;
      let blob = null, nombre = "";
      try {
        URL.createObjectURL = (archivo) => { blob = archivo; return "blob:diseno-export"; };
        HTMLAnchorElement.prototype.click = function() { nombre = this.download; };
        const antes = pedidos.length; await clic(json);
        const payload = JSON.parse(await blob.text()), rango = pedidos.at(-1);
        assert(blob.type === "application/json" && nombre.endsWith(".json") && payload.selection.from_epoch_s === rango.from &&
          payload.selection.to_epoch_s === rango.to && pedidos.length === antes, "el JSON no descarga el rango ya consultado");
      } finally { URL.createObjectURL = create0; HTMLAnchorElement.prototype.click = click0; }
    });
  });

  await test("gráficos: cambio de sala en refresh rehace el selector, conserva el borrador de la misma sala y las vistas son del master", () => conVistas(async () => {
    const ms0 = STATE_MS, f0 = window.fetch, catalogo0 = graficosApp.sesion.catalogo, sel0 = graficosApp.sesion.seleccion;
    const roomA = "m3-cuarto-a", roomB = "m3-cuarto-b";
    const prefKey = (room) => "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const keyA = prefKey(roomA), keyB = prefKey(roomB), anteriorA = localStorage.getItem(keyA), anteriorB = localStorage.getItem(keyB);
    const stA = JSON.parse(JSON.stringify(await get("state"))), stB = JSON.parse(JSON.stringify(stA));
    stA.room = roomA; stB.room = roomB;
    stB.sensors = [{key: "otro1/temp", value: 23, age_s: 1}, {key: "otro2/temp", value: 24, age_s: 1},
      {key: "otro1/rh", value: 55, age_s: 1}, {key: "otro1/vpd", value: 1.2, age_s: 1}];
    // Vistas con la forma vieja (una variable y sus claves): se abren como los puntos de esas claves.
    const vistaA = {id: "m3-view-a", nombre: "Solo A", variable: "temp", keys: ["clima1/clima/temp", "clima2/clima/temp"], hours: 24};
    const vistaB = {id: "m3-view-b", nombre: "Solo B", variable: "temp", keys: ["otro1/temp", "otro2/temp"], hours: 24};
    // Las vistas son del master, no de la sala: las dos se ven en A y en B. Lo local de cada sala sigue aparte.
    const rawA = JSON.stringify({vistas: []});
    const rawB = JSON.stringify({vistas: []});
    localStorage.setItem(keyA, rawA); localStorage.setItem(keyB, rawB);
    await post("views", {views: [vistaA, vistaB]});
    let usarB = false, estados = 0;
    window.fetch = (u, o = {}) => {
      if (String(u).endsWith("/cp/api/state") && o.method !== "POST") {
        estados++;
        return Promise.resolve(new Response(JSON.stringify(usarB ? stB : stA), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      // El índice de datos también es del master que cambió de sala: el de B no trae los puntos de A.
      if (usarB && String(u).endsWith("/cp/api/data") && o.method !== "POST")
        return Promise.resolve(new Response(JSON.stringify({keys: stB.sensors.map((x) => x.key)}), {status: 200, headers: {"Content-Type": "application/json"}}));
      return f0(u, o);
    };
    generation++; clearInterval(timer);  // la pantalla anterior no redibuja con la selección en null
    STATE_MS = 100; graficosApp.sesion.catalogo = null; graficosApp.sesion.seleccion = null;
    try {
      await abrir("graficos");
      await until(() => $("svg.grafico-u"), "el gráfico de la sala A");
      if (!elegido(chipSenal("clima/temp"))) await clic(chipSenal("clima/temp"));
      if (!elegido(chipSenal("clima/rh"))) await clic(chipSenal("clima/rh"));
      const selector = () => $("select[aria-label='Vistas guardadas']");
      await until(() => selector()?.querySelector(`option[value="${vistaA.id}"]`), "vista de la sala A");
      selector().value = vistaA.id;
      const nombre = $("input[placeholder='Nombre de la vista']");
      nombre.value = "Borrador que conserva A";
      // Sacar una señal es un borrador del selector: el refresco de la misma sala no lo pisa.
      const humedad = () => chipSenal("clima/rh");
      assert(humedad() && elegido(humedad()), "la humedad del punto por defecto no está elegida");
      await clic(humedad());
      assert(!elegido(humedad()), "no se pudo sacar la humedad");
      const antesA = estados;
      await until(() => estados > antesA, "refresh de la misma sala"); await sleep(50);
      assert($("input[placeholder='Nombre de la vista']")?.value === "Borrador que conserva A", "refresh de la misma sala perdió el nombre editado");
      assert(selector()?.value === vistaA.id, "refresh de la misma sala perdió la selección de vista");
      assert(humedad() && !elegido(humedad()) && graficosApp.sesion.seleccion.keys.includes("clima/temp"), "refresh de la misma sala rehízo la selección de señales");

      usarB = true;
      const antesB = estados;
      await until(() => estados > antesB, "refresh que acepta la sala B"); await sleep(50);
      // La ayuda de vistas ya no nombra la sala: esperar el selector reconstruido y su contexto real.
      await until(() => graficosApp.sesion.cuarto === roomB && chipSenal("otro1/temp") && !chipSenal("clima/temp"),
        "preferencias y selector de la sala B");
      assert($("#titulo").textContent === roomB, "la cabecera no acompañó el cambio a la sala B");
      await until(() => selector()?.querySelector(`option[value="${vistaB.id}"]`) && selector().querySelector(`option[value="${vistaA.id}"]`),
        "las vistas del master en la sala B");
      selector().value = vistaB.id;
      // Lo último elegido en A ya se guardó en A (es suyo); lo que se compara es que quitar en B no lo toque.
      const crudoA = localStorage.getItem(keyA);
      await clic($$("button").find((b) => b.textContent === "Quitar vista"));
      const quedan = await until(async () => { const v = (await get("views")).views; return !v.some((x) => x.id === vistaB.id) && v; }, "Quitar vista en el master");
      assert(quedan.map((v) => v.id).join() === vistaA.id, "Quitar vista tocó otra vista: " + JSON.stringify(quedan));
      assert(localStorage.getItem(keyA) === crudoA, "Quitar vista alteró preferencias de la sala A");

      const chips = puntosSelector();
      assert(chips.join() === "otro1,otro2", "el selector no reconstruyó los puntos propios de la sala B: " + chips);
      assert(graficosApp.sesion.seleccion.puntos.join() === "otro1", "la sala B no abrió en su punto por defecto: " + JSON.stringify(graficosApp.sesion.seleccion));
      await elegirPuntos(["otro1", "otro2"]);
      await until(() => elegido(chipSenal("otro2/temp")) && elegido(chipSenal("otro1/temp")), "las dos temperaturas de la sala B elegidas");
      $("input[placeholder='Nombre de la vista']").value = "Nueva solo B";
      await clic($$("button").find((b) => b.textContent === "Guardar vista"));
      const nueva = await until(async () => ((await get("views")).views || []).find((v) => v.nombre === "Nueva solo B"), "Guardar vista en el master");
      assert(nueva.puntos.join() === "otro1,otro2" && nueva.keys.includes("otro2/temp"), "la vista guardada no tiene lo elegido: " + JSON.stringify(nueva));
      assert(localStorage.getItem(keyA) === crudoA, "Guardar vista migró o alteró preferencias de la sala A");
    } finally {
      window.fetch = f0; STATE_MS = ms0; graficosApp.sesion.catalogo = catalogo0; graficosApp.sesion.seleccion = sel0;
      if (anteriorA === null) localStorage.removeItem(keyA); else localStorage.setItem(keyA, anteriorA);
      if (anteriorB === null) localStorage.removeItem(keyB); else localStorage.setItem(keyB, anteriorB);
      await abrir("estado");
    }
  }));

  await test("graficos: salida binaria accesible sin señales de clima", async () => {
    const horasIniciales = graficosApp.sesion.horas;
    graficosApp.sesion.horas = 24;
    const salida = {key: "potencia/deshumidificador", climate: false, on: false, observed: false, owner: "manual", cause: "manual", since_s: 1, duty_24h: {}};
    try {
      await conHistoria(p => ({body: {...base(p), events: [[p.to - 600, salida.key, "on", "manual", "command", null]], series: {}}}), async pedidos => {
        await until(() => $(".carril-u[data-evento='potencia/deshumidificador'] .tramo.abierto"), "el historial binario");
        assert(!franjas().length && /no publica señales de clima/.test($("#app").textContent), "mostró franjas de clima vacías o no avisó que no hay sensores");
        assert(graficosApp.sesion.seleccion.eventos.join() === "potencia/deshumidificador", "eventos por defecto: " + graficosApp.sesion.seleccion.eventos);
        assert(pedidos.some(p => p.hours === 24 && p.keys === ""), "no se pidió el historial de eventos de 24\u00a0h: " + JSON.stringify(pedidos));
        const sieteDias = $$("#app button").find(b => b.textContent === "7 d");
        assert(sieteDias && $("#grafico-detalle"), "faltan los rangos o el detalle de interacción");
        await clic(sieteDias);
        await until(() => pedidos.some(p => p.hours === 168), "el historial binario de 7 días");
        await until(() => $(".carril-u[data-evento='potencia/deshumidificador'] .tramo.abierto"), "el carril en 7 días");
        assert($$("#app button").find(b => b.textContent === "7 d").getAttribute("aria-pressed") === "true", "el rango de 7 días no quedó seleccionado");
        assert(graficosApp.sesion.seleccion.eventos.includes("potencia/deshumidificador"), "se perdió la salida elegida al faltar sensores climáticos");
      }, "graficos", {state: s => ({...s, sensors: [], outputs: [salida]}), data: () => ({keys: []})});
    } finally { graficosApp.sesion.horas = horasIniciales; await abrir("estado"); }
  });

  await test("historial: selector une puntos actuales e historicos solo al consultar sin duplicar ni perder seleccion", async () => {
    const cache = graficosApp.sesion.catalogo;
    graficosApp.sesion.catalogo = null; let catalogos = 0;
    try {
      await conHistoria(p => ({body:{...base(p),events:[],series:Object.fromEntries(p.keys.map(k => [k,[[p.to-1000,k.endsWith("/vpd")?1.2:k.endsWith("/rh")?55:24]]]))}}), async pedidos => {
        await hastaGrafico(2);assert(catalogos===0,"catalogo pedido sin accion del usuario");
        const consultar=$$("#app button").find(b => b.textContent === "Consultar sensores históricos");assert(consultar,"falta consultar sensores historicos");await clic(consultar);
        await until(() => $('button.chip-u[data-punto="retirado"]'),"selector con punto historico");
        const chips=puntosSelector();
        assert(catalogos===1 && graficosApp.sesion.seleccion.puntos.join()==="clima","catalogo repetido o seleccion actual perdida: " + catalogos + " " + graficosApp.sesion.seleccion.puntos);
        assert(chips.includes("retirado") && chips.includes("clima"), "falta punto actual o historico");
        assert(!chipsRepetidos().length, "punto duplicado: " + chipsRepetidos());
        await elegirPuntos(["clima", "retirado"]);
        await until(() => pedidos.some(p => p.keys && p.keys.includes("retirado/temp")), "pedido del punto retirado");
      }, "graficos", {"data?hours=168":() => {catalogos++;return {keys:["retirado/temp","clima/temp","retirado/temp"]};}});
    } finally { graficosApp.sesion.catalogo = cache; }
  });

  await test("gráficos: T, HR y VPD del punto, con selector 6 h / 24 h / 7 d que pide lo que corresponde", async () => {
    await conHistoria(completa, async (pedidos) => {
      await hastaGrafico(2);
      // Sin preferencia guardada Gráficos abre en 24 h (HORAS_INICIALES): el primer pedido ya es de ese rango.
      assert(pedidos[0].hours === 24 && pedidos[0].keys === "clima/temp,clima/rh", "primer pedido: " + JSON.stringify(pedidos[0]));
      // La selección del fixture tiene T y HR: el VPD se pide al tildarlo.
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      assert($$("button.chip-u[data-punto]").some((b) => b.textContent === "Clima" && b.getAttribute("aria-pressed") === "true"), "falta el chip del punto con nombre humano");
      for (const [texto, horas, x] of [["6\u00a0h", 6, /^\d\d:\d\d$/], ["7 d", 168, /^\d\d\/\d\d$/], ["24\u00a0h", 24, /^\d\d:\d\d$/]]) {
        await clic($$("button", $("#app")).find((b) => b.textContent === texto));
        await until(() => pedidos[pedidos.length - 1].hours === horas, "el pedido de " + texto);
        await hastaGrafico(3);
        assert($$("button", $("#app")).find((b) => b.textContent === texto).getAttribute("aria-pressed") === "true", texto + " no quedó marcado");
        const horasEje = $$("svg.grafico-u text.eje-x").map((t) => t.textContent);
        assert(horasEje.length >= 3 && horasEje.every((t) => x.test(t)), "eje de tiempo de " + texto + ": " + horasEje.join(" "));
      }
      assert(franjas().map((g) => g.dataset.variable).join() === "temp,rh,vpd", "franjas: " + franjas().map((g) => g.dataset.variable));
      assert(["Temperatura", "Humedad", "VPD"].every((n) => panel(n)), "títulos: " + franjas().map((g) => $(".gu-titulo", g).textContent));
      const vpd = $$("text.eje-y", franja("vpd")).map((t) => t.textContent);
      // Una franja es más baja que el panel de antes: dos marcas alcanzan si llevan coma y los mismos decimales.
      assert(vpd.length >= 2 && new Set(vpd).size === vpd.length && vpd.every((t) => /^\d+,\d+$/.test(t)) && new Set(vpd.map((t) => t.split(",")[1].length)).size === 1, "eje del VPD (con coma y los mismos decimales): " + vpd.join(" "));
      assert($("svg.grafico-u").getBoundingClientRect().right <= innerWidth, "el gráfico se sale de la pantalla");
      assert(document.documentElement.scrollWidth <= innerWidth, "hay scroll horizontal");
      // Vuelve al default (24 h): el rango elegido queda en la página y la prueba siguiente abriría distinto.
      await clic($$("button", $("#app")).find((b) => b.textContent === "24 h"));
      await hastaGrafico(3);
    });
  });

  await test("gráficos: cada franja lleva al menos dos marcas en el eje, aunque la variable se mueva poco", async () => {
    // 22,3 ± 1,5 pide paso 2: el 20 y el 24 caen afuera y, sin afinar el paso, quedaba sólo el 22.
    for (const amp of [0.3, 0.9, 1.5, 2.5]) {
      const angosta = (p) => { const r = completa(p); r.body.series["clima/temp"] = puntos(p, (i) => 22.3 + Math.sin(i / 30) * amp); return r; };
      await conHistoria(angosta, async () => {
        await hastaGrafico(2);
        const marcas = $$("text.eje-y", franja("temp")).map((t) => t.textContent);
        assert(marcas.length >= 2 && new Set(marcas).size === marcas.length, "amplitud " + amp + ": " + marcas.join(" "));
      // Sin banda de control ni lectura viva que estiren el rango.
      }, "graficos", {controllers: () => ({controllers: []}), state: (st) => ({...st, sensors: st.sensors.map((x) => x.key === "clima/temp" ? {...x, value: 22.3} : x)})});
    }
  });

  await test("gráficos: los apartados de análisis abiertos siguen abiertos después del refresco de 2 s", async () => {
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      // Día y noche ya no es un details: el análisis es una sola tarjeta con el resumen del rango y su lectura de huecos.
      const tarjetas = () => $$("#app [data-history-analysis] details");
      const analisis = $("[data-history-analysis]");
      assert(analisis && $$("#app [data-history-analysis]").length === 1 && tarjetas().length === 2 && tarjetas().every((d) => analisis.contains(d)), "análisis no está en una sola tarjeta con sus apartados");
      for (const d of tarjetas()) d.open = true;
      await sleep(2600);  // el estado llega cada 2 s y dibujar() rehace las tarjetas
      assert(tarjetas().length === 2 && tarjetas().every((d) => d.open), "se plegaron: " + tarjetas().filter((d) => !d.open).map((d) => d.querySelector("summary").textContent).join(", "));
    });
  });

  await test("gráficos: una vista guardada sin señales publicadas no queda seleccionada ni simula una comparación", () => conVistas(async () => {
    const st = await get("state"), room = st.room || "cuarto", key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const anterior = localStorage.getItem(key);
    localStorage.setItem(key, JSON.stringify({vistas: [{id: "fantasma", nombre: "Vista antigua", variable: "temp", keys: ["fuera/temp"], hours: 24}]}));
    try {
      await conHistoria(completa, async () => {
        await hastaGrafico(2);
        const sel = $("select[aria-label='Vistas guardadas']");
        assert(sel && sel.value === "" && sel.options[sel.selectedIndex].textContent === "Elegir vista guardada", "la vista local quedó elegida sin que el usuario la cargue");
        sel.value = "fantasma";
        await clic($$("button", $("#app")).find((b) => b.textContent === "Cargar vista"));
        const estadoVista = $$("#app [role=status]").find((x) => /Vista cargada/.test(x.textContent));
        assert(estadoVista && /Vista cargada; 1 señal/.test(estadoVista.textContent), "la señal ausente no se descartó de forma visible: " + (estadoVista && estadoVista.textContent));
        await until(() => graficosApp.sesion.seleccion.eventos.length && carril(graficosApp.sesion.seleccion.eventos[0]) && !franjas().length, "el gráfico sin franjas inventadas");
        assert(!$('[data-serie^="fuera/"]') && !graficosApp.sesion.seleccion.puntos.length && !$("[data-delta-card] svg[data-history-delta-chart]"), "simuló la señal o una comparación");
      });
    } finally { if (anterior === null) localStorage.removeItem(key); else localStorage.setItem(key, anterior); }
  }));

  await test("vistas: las que guardaba este navegador se suben al master una vez, y la lista es la misma en cualquier dispositivo", () => conVistas(async () => {
    const st = await get("state"), room = st.room || "cuarto", key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const anterior = localStorage.getItem(key);
    const delMaster = {id: "m-compartida", nombre: "Del master", puntos: ["clima"], keys: ["clima/temp"], eventos: ["luz"], proyectada: null, hours: 24};
    const local = {id: "l-local", nombre: "De este navegador", puntos: ["clima"], keys: ["clima/rh"], eventos: [], proyectada: null, hours: 6};
    const repetida = {id: "l-repetida", nombre: "del MASTER", keys: ["clima/vpd"], hours: 24};  // mismo nombre que una del master: queda la del master
    await post("views", {views: [delMaster]});
    localStorage.setItem(key, JSON.stringify({vistas: [local, repetida]}));
    try {
      await conHistoria(completa, async () => {
        await hastaGrafico(2);
        const opciones = () => $$("select[aria-label='Vistas guardadas'] option").map((o) => o.value).filter(Boolean).join();
        assert(opciones() === "m-compartida,l-local", "la lista no junta las del master con las de este navegador: " + opciones());
        const enMaster = (await get("views")).views;
        assert(enMaster.map((v) => v.id).join() === "m-compartida,l-local" && enMaster[1].hours === 6, "no se subieron al master: " + JSON.stringify(enMaster));
        const quedo = JSON.parse(localStorage.getItem(key));
        assert(quedo.vistas.length === 0, "el navegador conservó las vistas: " + JSON.stringify(quedo));
        assert(/se guardan en el master/.test($("[data-view-status]").textContent), "el aviso no dice dónde quedan las vistas");
        // Otro dispositivo agrega una y quita la subida: al volver a abrir se ve eso, sin que la vieja resucite.
        await post("views", {views: [delMaster, {...local, id: "otro-disp", nombre: "Del celular"}]});
        await abrir("graficos"); await hastaGrafico(2);
        assert(opciones() === "m-compartida,otro-disp", "no se ve la lista del master: " + opciones());
      });
    } finally { if (anterior === null) localStorage.removeItem(key); else localStorage.setItem(key, anterior); }
  }));

  await test("gráficos: un hueco de más de un balde corta la línea en dos trazos, y un punto suelto se ve", async () => {
    await conHistoria((p) => ({body: {...base(p), events: [], series: {
      "clima/temp": puntos(p, (i) => 24 + (i % 5) / 10, (i) => (i >= 100 && i < 140) || (i >= 200 && i < 220 && i !== 210)),
      "clima/rh": puntos(p, () => 55), "clima/vpd": puntos(p, () => 1.3)}}}), async () => {
      await hastaGrafico(2);
      const d = $("path.gu-linea", franja("temp")).getAttribute("d");
      assert((d.match(/M/g) || []).length === 3, "la línea tendría que tener 3 trazos (antes del primer hueco, entre huecos y después): " + d.match(/M/g));
      assert(!/NaN/.test(d), "NaN en el trazo");
      const sueltos = $$("circle.gu-suelto", franja("temp")).filter((c) => !/última lectura/.test($("title", c).textContent));
      assert(sueltos.length === 1, "el punto suelto del historial no se ve: " + sueltos.length);
      assert((($("path.gu-linea", franja("rh")).getAttribute("d")).match(/M/g) || []).length === 1, "una serie completa no se corta");
    });
  });

  await test("gráficos: el fotoperíodo queda de fondo y las salidas de luz no vuelven desde el historial ni desde enlaces", async () => {
    const oculta = ["luz", "pot/dimmer", "pot/rele", "pot/linea", "viejo/lamparas", "viejo/luces_dim"];
    const otra = "potencia/deshumidificador";
    let corte = 0;
    await conHistoria((p) => {
      const r = completa(p);
      corte = p.from + 180 * 60;
      const inicio = new Date(p.from * 1000).toISOString().slice(11, 16);
      r.body.contexts = [{at: p.from, utc_offset_s: 0, controllers: [],
        phase: {name: "flora", lights_on: inicio, light_minutes: 180, day: {}, night: {}}}];
      r.body.events = [...oculta, otra].map((id) => [p.from + 480, id, "on", "", "observed", true]);
      return r;
    }, async () => {
      await hastaGrafico(2);
      assert(graficosApp.sesion.seleccion.proyectada !== "pot/rele", "el enlace proyectó la alimentación de luces");
      assert(oculta.every((id) => !carril(id) && !$("button.chip-u[data-evento='" + id + "']")), "se ofreció un carril de luz");
      assert($("button.chip-u[data-evento='" + otra + "']"), "falta el evento de otra salida");
      await elegirEventos([otra]);
      assert(carril(otra) && !$(".gu-proyectada"), "un carril elegido no debe pintar el fondo sin pedirlo");
      assert(franjas().every((g) => $(".fondo-ciclo-dia", g) && $(".fondo-ciclo-noche", g) && $(".cambio-ciclo", g)),
        "el fondo debe mostrar la transición del fotoperíodo aunque los eventos de luz queden ocultos");
      // La barra de arriba es la de Estado: mismo alto y la hora de cada corte.
      const horaCorte = graficosApp.utilidades.horaDe(corte, graficosApp.utilidades.desfaseLocal((await get("state")).time));
      assert(corte && $$(".gu-corte").some((x) => x.textContent === horaCorte), "la barra de luz no dice la hora del corte " + horaCorte + ": " + $$(".gu-corte").map((x) => x.textContent));
      assert($(".gu-luz").getAttribute("height") === "10" && $(".gu-luces .gu-pista").getAttribute("height") === "10", "la barra de luz no mide lo mismo que en Estado");
      const dia = $(".fondo-ciclo-dia", franja("temp")), noche = $(".fondo-ciclo-noche", franja("temp"));
      assert(getComputedStyle(dia).fill !== getComputedStyle(noche).fill, "día y noche se pintan distinto");
    }, "graficos?salida=pot/rele", {
      state: (st) => ({...st, light: {...st.light, power: {key: "pot/rele"}},
        outputs: [...oculta.slice(0, 4).map((key) => ({key})), ...st.outputs]}),
      devices: () => ({devices: [{id: "pot", driver: "esphome", links: [
        {key: "pot/dimmer", entity: "switch/Salida 7", role: "luz"},
        {key: "pot/rele", entity: "switch/Salida 8", role: ""},
        {key: "pot/linea", entity: "switch/Lámparas", role: ""}
      ]}]})
    });
  });

  await test("gráficos: salidas son tramos de ON a OFF, con nombre y causa; los bordes del rango y la fase; las luces no son carril", async () => {
    await conHistoria((p) => { const r = completa(p); r.body.contexts = [{at: p.from, utc_offset_s: 0,
      phase: {name: "vege", lights_on: "00:00", light_minutes: 1440, day: {}, night: {}},
      controllers: [{id: "hr", variable: "rh", enabled: true, source: {op: "single", points: ["clima"]}, targets: [], band: 5, outputs: [{role: "deshumidificador", direction: "lowers"}]}]}]; r.body.events = [
      [p.to - 3000, "potencia/deshumidificador", "off", "controlador:hr (in_band)"], [p.to - 7000, "potencia/deshumidificador", "on", "controlador:hr (demand)"],
      [p.to - 5000, "luz", "prendida", "horario", "event", null], [p.to - 9000, "fase", "flora", "manual"],
      [p.to - 20000, "potencia/aire", "off", "manual"], [p.to - 1000, "potencia/aire", "on", "manual"],
      [p.to - 2000, "riego", "zona 1 sin duración", ""], [p.to - 1500, "aviso", "hola", "regla:a"], [p.to - 6000, "potencia/deshumidificador", "orden bloqueada por atajo", "manual"]];
      return r; }, async () => {
      await hastaGrafico(2);
      await elegirEventos(["potencia/deshumidificador", "potencia/aire"]);
      const tramos = () => $$("svg.grafico-u .carril-u .tramo");
      pintarCuentas();  // Un tick del reloj no debe modificar los tramos del historial.
      assert(tramos().length && tramos().every((t) => $(".gu-relleno, .gu-desconocido", t)), "el reloj de cuentas borró los tramos");
      const nombre = (m) => m.getAttribute("aria-label").replace(" (orden enviada)", "");
      assert(tramos().length === 3 && !$$("svg.grafico-u .marca").length, tramos().length + " tramos y " + $$("svg.grafico-u .marca").length + " marcas (esperaba 3 y ninguna)");
      const titulos = $$("svg.grafico-u .carril-u > .gu-titulo").map((x) => x.textContent);
      // Los carriles van en el orden de los chips, no en el que se tocaron (el orden de las salidas de la sala simulada varía entre corridas).
      const enChips = $$("button.chip-u[data-evento]").filter(elegido).map((b) => b.textContent);
      assert(enChips.slice().sort().join() === "Aire,Deshumidificador" && titulos.join() === enChips.map((n) => n + " · orden enviada").join(),
        "carriles: " + titulos + " / chips: " + enChips);
      // Los márgenes del trazado salen de la pista del primer carril (el diseño nuevo usa 36/6; antes 38/8).
      const svg = $("svg.grafico-u"), ancho = Number(svg.getAttribute("width")), pista = $(".carril-u .gu-pista", svg);
      const ML = Number(pista.getAttribute("x")), MR = ancho - ML - Number(pista.getAttribute("width"));
      const barra = (t) => { const r = $(".gu-relleno, .gu-desconocido", t); return {x: Number(r.getAttribute("x")), w: Number(r.getAttribute("width"))}; };
      const de = (id) => $$(".tramo", carril(id));
      const deshumidificador = de("potencia/deshumidificador")[0];
      assert(de("potencia/deshumidificador").length === 1 && /Deshumidificador prendido de \d\d:\d\d a \d\d:\d\d \(/.test(nombre(deshumidificador)), "Deshumidificador: " + tramos().map(nombre).join(" | "));
      assert(/ambiente de humedad · pide/.test(nombre(deshumidificador)), "el tramo no dice por qué prendió: " + nombre(deshumidificador));
      assert(Math.abs(barra(deshumidificador).w - 4000 / 86400 * (ancho - ML - MR)) < 1, "el largo del tramo no es su duración: " + barra(deshumidificador).w);
      const aires = de("potencia/aire"), desconocido = aires.find((t) => t.dataset.desconocido), sinFin = aires.find((t) => t.dataset.sinFin);
      assert(aires.length === 2 && desconocido && sinFin, "Aire: " + aires.map(nombre).join(" | "));
      assert(Math.abs(barra(desconocido).x - ML) < 0.6 && /Aire: estado desconocido hasta las \d\d:\d\d/.test(nombre(desconocido)) && !/prendido/.test(nombre(desconocido)) && $(".gu-desconocido", desconocido),
        "un OFF sin ON antes es un tramo desconocido desde el borde izquierdo, nunca un encendido: " + JSON.stringify(barra(desconocido)) + " " + nombre(desconocido));
      assert(Math.abs(barra(sinFin).x + barra(sinFin).w - (ancho - MR)) < 0.6 && /sigue así/.test(nombre(sinFin)), "un ON sin OFF tiene que llegar hasta ahora: " + JSON.stringify(barra(sinFin)) + " " + nombre(sinFin));
      // El día y la noche van de fondo: el evento «luz» del historial no es un carril ni un chip.
      assert(!carril("luz") && !$('button.chip-u[data-evento="luz"]'), "las luces volvieron como carril o chip");
      assert(!tramos().some((m) => /controlador:|in_band|luz:horario/.test(nombre(m))), "queda una clave cruda: " + tramos().map(nombre).join(" | "));
      assert($("title", deshumidificador) && /Deshumidificador \(orden enviada\) prendido/.test($("title", deshumidificador).textContent), "falta el tooltip con el mouse");
      // Tocar un tramo lo cuenta abajo, proyecta esa salida sobre las franjas y lleva el cursor a su inicio.
      const etiqueta = deshumidificador.getAttribute("aria-label"), desde = Number(deshumidificador.dataset.desde);
      deshumidificador.dispatchEvent(new MouseEvent("click", {bubbles: true}));
      assert($("#grafico-detalle").textContent === etiqueta, "el toque no muestra el detalle: " + $("#grafico-detalle").textContent);
      const elegida = $(".carril-u[data-evento='potencia/deshumidificador'] .tramo.elegida");
      assert(elegida && elegida.getAttribute("aria-label") === etiqueta && carril("potencia/deshumidificador").classList.contains("proyectada"), "el tramo tocado no quedó marcado ni proyectado");
      assert(franjas().every((g) => $$(".gu-proyectada", g).length === 1) && graficosApp.sesion.cursor === desde, "la salida no se proyectó en cada franja o el cursor no fue al inicio: " + graficosApp.sesion.cursor + " vs " + desde);
      assert($("[data-event-projection-legend]")?.dataset.eventProjectionLegend === "potencia/deshumidificador" &&
        /Franjas: Deshumidificador prendido.*orden enviada/.test($("[data-event-projection-legend]").textContent), "la leyenda no explica el evento proyectado ni distingue la orden");
    });
  });

  await test("gráficos: la grilla elige cada curva por variable y punto, con el color del punto, tope de 4 puntos y 16 señales", async () => {
    const extra = ["p1", "p2", "p3", "p4"];
    // Toda clave pedida tiene historia: la franja de una señal recién elegida dibuja su línea.
    const todas = (p) => { const r = completa(p); for (const k of p.keys) if (k && !r.body.series[k]) r.body.series[k] = puntos(p, (i) => 20 + k.length % 7 + Math.sin(i / 40)); return r; };
    const conPuntos = (st) => ({...st, sensors: [...st.sensors, ...extra.flatMap((p, i) => ["temp", "rh", "vpd", "co2", "lux"].map((v) => ({key: p + "/" + v, value: 20 + i, age_s: 1})))]});
    await conHistoria(todas, async (pedidos) => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const sel = () => graficosApp.sesion.seleccion, fila = (v) => $(`.fila-sel[data-variable="${v}"]`), en = (v, p) => $(`button.chip-u[data-punto="${p}"]`, fila(v));
      // Cada fila es una variable y ofrece sólo los puntos que la miden: hay una que p1 mide y Clima no.
      assert(["temp", "rh", "vpd", "co2", "lux"].every((v) => en(v, "p1")) && ["co2", "lux"].some((v) => !en(v, "clima")) && en("temp", "clima"),
        "las filas no ofrecen cada punto donde mide: " + $$(".fila-sel[data-variable]").map((f) => f.dataset.variable + ":" + $$("button", f).map((b) => b.dataset.punto)).join(" "));
      // Un chip es una sola curva: p1 entra sólo con su temperatura.
      await clic(chipSenal("p1/temp"));
      assert(sel().puntos.includes("p1") && sel().keys.filter((k) => k.startsWith("p1/")).join() === "p1/temp" && elegido(chipSenal("p1/temp")), "p1 entró con: " + sel().keys);
      await clic(chipSenal("p1/co2"));
      await until(() => franja("co2") && pedidos.some((p) => p.keys.split(",").includes("p1/co2")), "la franja de CO₂ de p1");
      // El color es de la medición (--m por variable): los chips de un punto comparten swatch, y con varios puntos el trazo (s0..s3) los separa.
      const color = (el) => [...el.classList].find((c) => /^s\d$/.test(c));
      const colorDe = (p) => [...new Set($$(`button.chip-u[data-punto="${p}"]`).map(color))];
      assert(sel().puntos.every((p) => colorDe(p).length === 1 && colorDe(p)[0]), "un punto con chips de distinto color: " + sel().puntos.map((p) => p + ":" + colorDe(p)).join(" "));
      const trazoDe = (p) => color($(`path.gu-linea[data-serie="${p}/temp"]`));
      const trazos = ["clima", "p1"].map(trazoDe);
      assert(trazos.every(Boolean) && new Set(trazos).size === 2, "los dos puntos no tienen trazo propio: " + trazos);
      assert(color($('path.gu-linea[data-serie="p1/co2"]')) === trazoDe("p1"), "la línea de p1/co2 no tiene el trazo de su punto");
      // Apagar la última curva de un punto lo saca de la selección.
      await clic(chipSenal("p1/temp")); await clic(chipSenal("p1/co2"));
      assert(!sel().puntos.includes("p1") && !sel().keys.some((k) => k.startsWith("p1/")), "p1 quedó elegido sin curvas: " + JSON.stringify(sel()));
      for (const p of ["p1", "p2", "p3"]) await clic(chipSenal(p + "/temp"));
      assert(sel().puntos.length === 4, "no quedaron 4 puntos: " + sel().puntos);
      await clic(chipSenal("p4/temp"));
      assert(!elegido(chipSenal("p4/temp")) && !sel().puntos.includes("p4") && /Hasta 4 sensores/.test($("[data-selector-status]").textContent), "el quinto punto entró o no se avisó");
      // Prender todas las curvas de los 4 puntos (más de 16) se frena en el tope del master y lo avisa.
      const libres = () => $$("button.chip-u[data-senal]").filter((b) => sel().puntos.includes(b.dataset.punto) && !elegido(b));
      for (let i = 0; i < 30 && libres().length && !/hasta 16 señales/.test($("[data-selector-status]").textContent); i++) await clic(libres()[0]);
      assert(sel().keys.length === 16 && /hasta 16 señales/.test($("[data-selector-status]").textContent), "el tope de 16 señales: " + sel().keys.length + " · " + $("[data-selector-status]").textContent);
      await until(() => pedidos.some((p) => p.keys.split(",").length === 16), "el pedido de 16 señales");
      assert(pedidos.every((p) => p.keys.split(",").length <= 16), "pidió más de 16 señales");
    }, "graficos", {state: conPuntos});
  });

  await test("gráficos: vuelve a abrir en lo último elegido (señales, eventos y rango), y una vista vieja se carga como sus puntos", () => conVistas(async () => {
    const st = await get("state"), room = st.room || "cuarto", key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const anterior = localStorage.getItem(key), horasAntes = graficosApp.sesion.horas;
    const todas = (p) => { const r = completa(p); for (const k of p.keys) if (k && !r.body.series[k]) r.body.series[k] = puntos(p, (i) => 23 + Math.sin(i / 40)); return r; };
    try {
      await conHistoria(todas, async (pedidos) => {
        await hastaGrafico(2);
        // Lo elegido es distinto del default: el VPD queda tildado y eso es lo que tiene que volver a abrir.
        await clic(chipSenal("clima/vpd"));
        await elegirEventos(["potencia/aire"]);
        await clic($$(".rangos button").find((b) => b.textContent === "6\u00a0h"));
        await until(() => pedidos[pedidos.length - 1].hours === 6, "el pedido de 6\u00a0h");
        const ultima = leerPreferencias(room).ultima;
        assert(ultima && ultima.hours === 6 && ultima.keys.join() === "clima/temp,clima/rh,clima/vpd" && ultima.eventos.join() === "potencia/aire", "no guardó lo último elegido: " + JSON.stringify(ultima));
        // Con la página recargada no queda nada en memoria: abre desde lo guardado en el navegador.
        generation++; clearInterval(timer); graficosApp.sesion.seleccion = null; graficosApp.sesion.horas = 24;
        await abrir("graficos"); await hastaGrafico(3);
        const ultimo = pedidos[pedidos.length - 1];
        assert(graficosApp.sesion.horas === 6 && $$(".rangos button").find((b) => b.textContent === "6\u00a0h").getAttribute("aria-pressed") === "true" && ultimo.hours === 6, "no volvió al rango de 6\u00a0h");
        assert(ultimo.keys === "clima/temp,clima/rh,clima/vpd" && graficosApp.sesion.seleccion.eventos.join() === "potencia/aire" && carril("potencia/aire"), "no volvió a lo elegido: " + JSON.stringify(graficosApp.sesion.seleccion));
        // Una vista de antes (una variable y sus claves) abre como los puntos de esas claves con esas señales.
        const pref = leerPreferencias(room);
        pref.vistas = [{id: "vieja", nombre: "Vieja", variable: "temp", keys: ["clima/temp", "clima1/clima/temp"], hours: 24}];
        escribirPreferencias(room, pref);
        await abrir("graficos"); await hastaGrafico(3);
        $("select[aria-label='Vistas guardadas']").value = "vieja";
        await clic($$("#app button").find((b) => b.textContent === "Cargar vista"));
        await until(() => franjas().length === 1 && $$("path.gu-linea, circle.gu-suelto", franja("temp")).length >= 2, "la vista vieja con sus dos temperaturas");
        assert(graficosApp.sesion.seleccion.puntos.join() === "clima,clima1/clima" && graficosApp.sesion.seleccion.keys.join() === "clima/temp,clima1/clima/temp" && graficosApp.sesion.horas === 24, "la vista vieja abrió: " + JSON.stringify(graficosApp.sesion.seleccion));
        assert(/^Vista cargada\.$/.test($("[data-view-status]").textContent) && !$('[data-delta-card]'), "falta el aviso o aparece la diferencia retirada");
      });
    } finally { graficosApp.sesion.horas = horasAntes; if (anterior === null) localStorage.removeItem(key); else localStorage.setItem(key, anterior); }
  }));

  await test("gráficos: un carril sin cambios en el rango lo dice y no inventa tiempo prendido", async () => {
    await conHistoria(completa, async () => {
      await hastaGrafico(2); await elegirEventos(["potencia/aire"]);
      for (const id of ["potencia/aire"]) {
        const c = carril(id);
        assert(c && $(".gu-total", c).textContent === "sin cambios en el rango" && !$(".gu-escalon, .tramo", c), id + ": " + (c && $(".gu-total", c).textContent));
      }
    });
  });

  await test("gráficos: el cursor se mueve con las flechas por baldes, dice la hora y los valores de ese momento, y Escape lo saca", async () => {
    await conHistoria(completa, async (pedidos) => {
      await hastaGrafico(2);
      const svg = $("svg.grafico-u"), tecla = (key) => svg.dispatchEvent(new KeyboardEvent("keydown", {key, bubbles: true}));
      // Sin cursor, un valor vivo no lleva hora: [data-cuando] sólo aparece con cursor o si el último dato no es vivo (ver el test de «Ahora»).
      assert(!$("[data-cuando]", franja("temp")) && $(".gu-cursor").getAttribute("visibility") === "hidden", "sin cursor el encabezado pone hora a un valor vivo, o el cursor no está oculto");
      svg.focus(); tecla("ArrowLeft"); const c1 = graficosApp.sesion.cursor; tecla("ArrowLeft"); const c2 = graficosApp.sesion.cursor;
      assert(Number.isFinite(c1) && c1 >= pedidos[0].to - 240 - 5 && c1 - c2 === 240, "la flecha arranca desde el final y avanza un balde (240\u00a0s): " + [pedidos[0].to - c1, c1 - c2]);
      tecla("ArrowRight");
      assert(graficosApp.sesion.cursor === c1, "la flecha a la derecha no volvió un balde");
      assert($(".gu-cursor").getAttribute("visibility") === "visible" && /^\d\d:\d\d$/.test($(".gu-chip-texto").textContent) && !$("[data-cuando]"), "el cursor no se ve o no dice la hora");
      const valor = $('[data-valor-serie="clima/temp"]').textContent;
      assert(/^\d+,\d$/.test(valor) && franjas().every((g) => $$(".gu-punto-cursor", g).some((c) => c.getAttribute("visibility") === "visible")), "el encabezado no tomó el valor del cursor: " + valor);
      tecla("Escape");
      assert(graficosApp.sesion.cursor === null && $(".gu-cursor").getAttribute("visibility") === "hidden" && !$("[data-cuando]", franja("temp")), "Escape no sacó el cursor ni devolvió el valor vivo sin hora");
    });
  });

  await test("unknown graph: observed unknown corta ON y deja un hueco hasta OFF; command no lo rellena", async () => {
    let tiempos;
    await conHistoria((p) => {
      const r = completa(p), salida = "potencia/deshumidificador";
      const t0 = p.to - 90, t1 = p.to - 60, t2 = p.to - 30;
      tiempos = [t0, t1, t2];
      r.body.events = [
        [t0, salida, "on", "", "observed", true],
        [t0, salida, "on", "manual", "command", null],
        [t1, salida, "unknown", "", "observed", null],
        [t2, salida, "off", "", "observed", false],
        [t2, salida, "off", "manual", "command", null]
      ];
      return r;
    }, async () => {
      await hastaGrafico(2);
      await elegirEventos(["potencia/deshumidificador"]);
      const c = await until(() => carril("potencia/deshumidificador"), "el carril de potencia/deshumidificador");
      // El carril muestra lo que confirmó el equipo; las órdenes (ON t0–t2) no tapan el hueco desconocido.
      assert(!/orden enviada/.test($(".gu-titulo", c).textContent), "eligió las órdenes habiendo estado observado");
      const tramos = $$(".tramo", c), [t0, t1, t2] = tiempos;
      assert(tramos.length === 2 &&
        Number(tramos[0].dataset.desde) === t0 && Number(tramos[0].dataset.hasta) === t1 && !tramos[0].dataset.desconocido &&
        Number(tramos[1].dataset.desde) === t1 && Number(tramos[1].dataset.hasta) === t2 && tramos[1].dataset.desconocido === "1",
        "observado debe ser ON t0–t1 y unknown t1–t2: " + tramos.map((t) => [t.dataset.desde, t.dataset.hasta, t.dataset.desconocido]).join(" | "));
      assert(!tramos.some((t) => Number(t.dataset.desde) === t0 && Number(t.dataset.hasta) === t2), "la orden rellenó el hueco desconocido");
    });
  });

  await test("history contract: cuerpo real conserva ciclo y objetivo histórico", async () => {
    const body = window.__cpHistoryFixture;
    assert(body && body.contexts.every(c => Array.isArray(c.controllers.controllers)), "falta fixture real sin transformar");
    // El fixture real no tiene salidas en el control: se le agrega una (en el mismo contenedor) para que haya banda.
    const conSalida = JSON.parse(JSON.stringify(body));
    for (const c of conSalida.contexts) c.controllers.controllers[0].outputs = [{role: "humidificador", direction: "lowers"}];
    const secado = {name: "secado", lights_on: "06:00", light_minutes: 0, day: {temp: 20, vpd: .5}, night: {temp: 18, vpd: .4}};
    await conHistoria(() => ({body: conSalida}), async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3); const g = franja("vpd");
      assert($$(".fondo-ciclo-dia", g).length && $$(".fondo-ciclo-noche", g).length, "faltan fondos día/noche con el contenedor real");
      const bandas = $$("rect.gu-histeresis", g).map((r) => [Number(r.dataset.abajo), Number(r.dataset.arriba)]);
      assert(bandas.some(([a, b]) => Math.abs(a - 1.6) < 1e-9 && Math.abs(b - 1.8) < 1e-9), "falta la banda histórica centrada de flora (de 1,6 a 1,8\u00a0kPa): " + JSON.stringify(bandas));
      assert(!bandas.some(([a]) => a < 0.6), "usó el objetivo vivo de secado: " + JSON.stringify(bandas));
    }, "graficos", {state: s => ({...s, time: {...s.time, epoch: body.to}, phase: "secado"}),
      phases: () => ({active: "secado", phases: [...FASES, secado]}),
      controllers: () => ({controllers: [CTRL("vpd", "vpd", {targets: [{phase: "secado", day: .4, night: .3}]})]})});
  });

  await test("history contract: contexto ambiguo no inventa ciclo ni objetivo", async () => {
    await conHistoria(p => { const r = completa(p); r.body.contexts = [{at: p.from - 1, utc_offset_s: 0, ambiguous: true,
      phase: {...FASES[0], lights_on: "00:00", light_minutes: 1440}, controllers: [CTRL("vpd", "vpd", {targets: [{phase: "vege", day: 1.3, night: .8}]})]}]; return r;
    }, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3); const g = franja("vpd");
      assert($$(".fondo-ciclo-incierto", g).length === 1 && !$$(".fondo-ciclo-dia,.fondo-ciclo-noche", g).length, "el contexto ambiguo se pintó como conocido");
      assert(!$$(".gu-histeresis", g).length, "inventó la banda de un contexto ambiguo");
    });
  });

  const historiaCo2 = (p) => { const r = completa(p); r.body.contexts = [{at: p.from, utc_offset_s: 0,
    phase: {...FASES[0], lights_on: "00:00", light_minutes: 1440}, controllers: [controlCo2]}];
    r.body.series["clima/co2"] = puntos(p, (i) => 800 + Math.sin(i / 20) * 50); return r; };

  await test("gráficos: un aviso del historial (sin-lectura:, discrepan:) no aparece como evento para elegir", async () => {
    await conHistoria((p) => {
      const r = historiaCo2(p);
      r.body.events = [...DIA_NOCHE(p), [p.to - 2000, "potencia/co2_valvula", "on", "controlador:gas (demand)"],
        [p.to - 1900, "sin-lectura:clima2/sht3x_44/rh", "on", ""], [p.to - 1800, "discrepan:clima1/sht3x_44|clima1/sht3x_45", "on", ""]];
      return r;
    }, async () => {
      await hastaGrafico(2);
      await until(() => $('button.chip-u[data-evento="potencia/co2_valvula"]'), "el chip de la salida histórica");
      const ids = $$("button.chip-u[data-evento]").map((b) => b.dataset.evento);
      assert(!ids.some((id) => id.includes(":")), "avisos ofrecidos como eventos: " + ids.join(","));
    }, "graficos", {...apiCo2, state: (st) => ({...apiCo2.state(st), controllers: [co2Vivo({target: 1100})]})});
  });

  await test("nombres de punto: los A/B de dos Clima llevan su equipo y un chip de luz se llama Luz", async () => {
    const antes = [slotsPuntosGuardados, slotsPuntosVisibles, nombresPuntosGuardados, equiposRotulos];
    try {
      const slots = {"clima1/sht3x_44": "A", "clima1/sht3x_45": "B", "clima2/sht3x_44": "A", "clima2/sht3x_45": "B"};
      slotsPuntosGuardados = Object.assign(Object.create(null), Object.fromEntries(Object.entries(slots).map(([p, s]) => [p, {device: p.split("/")[0], slot: s}])));
      slotsPuntosVisibles = Object.assign(Object.create(null), slots);
      nombresPuntosGuardados = Object.create(null);
      equiposRotulos = [];
      const dos = ["clima1/sht3x_44", "clima1/sht3x_45", "clima2/sht3x_44", "clima2/sht3x_45", "clima1/bh1750_5c", "clima2/bh1750_23"];
      const nombres = dos.map((l) => nombrePunto(l, dos)).join(" | ");
      assert(nombres === "Sensor A (Clima 1) | Sensor B (Clima 1) | Sensor A (Clima 2) | Sensor B (Clima 2) | Luz (Clima 1) | Luz (Clima 2)", "con dos Clima: " + nombres);
      const uno = ["clima1/sht3x_44", "clima1/sht3x_45", "clima1/bh1750_5c"];
      assert(uno.map((l) => nombrePunto(l, uno)).join(" | ") === "Sensor A | Sensor B | Luz", "con un Clima: " + uno.map((l) => nombrePunto(l, uno)).join(" | "));
      equiposRotulos = [{id: "clima2", label: "Carpa chica", links: []}];
      assert(nombrePunto("clima2/sht3x_44", dos) === "Sensor A (Carpa chica)", "no usa el nombre visible del equipo: " + nombrePunto("clima2/sht3x_44", dos));
    } finally {
      [slotsPuntosGuardados, slotsPuntosVisibles, nombresPuntosGuardados, equiposRotulos] = antes;
    }
  });

  await test("nombres de punto: las letras A/B salen de /state y /devices sin pasar por Estado", async () => {
    const antes = [slotsPuntosGuardados, slotsPuntosVisibles, equiposRotulos, salaPuntos, nombresPuntosGuardados, anclaHora], fetchReal = window.fetch;
    const links = (d) => ["sht3x_44", "sht3x_45"].flatMap((p) => ["temp", "rh"].map((v) => ({key: d + "/" + p + "/" + v, role: ""})));
    const devices = ["clima1", "clima2"].map((id) => ({id, status: "confirmed", room: "Sala X", links: links(id)}));
    const point_slots = {"clima1/sht3x_44": {device: "clima1", slot: "A"}, "clima1/sht3x_45": {device: "clima1", slot: "B"},
      "clima2/sht3x_44": {device: "clima2", slot: "A"}, "clima2/sht3x_45": {device: "clima2", slot: "B"}};
    try {
      slotsPuntosVisibles = Object.create(null); equiposRotulos = []; salaPuntos = null;
      window.fetch = async (url) => new Response(JSON.stringify(/\/state$/.test(url) ? {room: "Sala X", time: 0, point_slots} : {devices}), {status: 200});
      await api("devices"); await api("state");
      const puntos = Object.keys(point_slots), nombres = puntos.map((l) => nombrePunto(l, puntos)).join(" | ");
      assert(nombres === "Sensor A (Clima 1) | Sensor B (Clima 1) | Sensor A (Clima 2) | Sensor B (Clima 2)", "sin Estado: " + nombres);
    } finally {
      window.fetch = fetchReal;
      [slotsPuntosGuardados, slotsPuntosVisibles, equiposRotulos, salaPuntos, nombresPuntosGuardados, anclaHora] = antes;
    }
  });

  await test("CO₂ gráficos: cuarto panel en ppm, objetivo de día y pulsos cortos de la válvula visibles", async () => {
    await conHistoria((p) => {
      const r = historiaCo2(p);
      r.body.events = [...DIA_NOCHE(p), [p.to - 2000, "potencia/co2_valvula", "on", "controlador:gas (demand)"], [p.to - 1995, "potencia/co2_valvula", "off", "controlador:gas (co2_wait)"]];
      return r;
    }, async (pedidos) => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await clic(chipSenal("clima/co2"));
      await hastaGrafico(4);
      assert(pedidos.at(-1).keys === "clima/temp,clima/rh,clima/vpd,clima/co2", "no pidió CO₂: " + JSON.stringify(pedidos.at(-1)));
      assert(franjas().map((g) => g.dataset.variable).join() === "temp,rh,vpd,co2", "orden de franjas: " + franjas().map((g) => g.dataset.variable));
      const m = franja("co2");
      // Un valor vivo no lleva hora: [data-cuando] sólo aparece con cursor o si el último dato no es vivo.
      assert(!$("[data-cuando]", m) && $('[data-valor-serie="clima/co2"]', m)?.textContent === "850" && $("path.gu-linea", m), "falta lectura/serie en ppm o lleva hora siendo vivo: " + $("[data-valores]", m).textContent);
      // Banda total centrada en el objetivo del snapshot histórico (1000), no del vivo (1100).
      const bandas = $$("rect.gu-histeresis", m), ancho = Number($("svg.grafico-u").getAttribute("width"));
      assert(bandas.length === 1 && Number(bandas[0].dataset.abajo) === 950 && Number(bandas[0].dataset.arriba) === 1050, "banda del CO₂: " + bandas.map((b) => b.dataset.abajo + "–" + b.dataset.arriba));
      assert(Number(bandas[0].getAttribute("x")) <= 38.1 && Number(bandas[0].getAttribute("x")) + Number(bandas[0].getAttribute("width")) >= ancho - 8.1, "la banda ocupa el día respaldado por el snapshot");
      assert(/inicia pulsos desde 950\u00a0ppm; tras cada espera repite si sigue bajo el objetivo/.test($("title", bandas[0]).textContent), "el tooltip de la banda: " + $("title", bandas[0]).textContent);
      assert($("svg.grafico-u").getBoundingClientRect().right <= innerWidth && !/NaN|Infinity/.test(m.innerHTML), "gráfico fuera de pantalla o coordenadas inválidas");
      // Sin un enlace vigente, la salida histórica se distingue por su clave literal.
      const clave = "potencia/co2_valvula", titulo = "Válvula de CO₂ (potencia) · " + clave;
      const chip = await until(() => $(`button.chip-u[data-evento="${clave}"]`), "el chip de la salida histórica");
      assert($('button.chip-u[data-evento="potencia/co2"]')?.textContent === "Válvula de CO₂" && chip.textContent === titulo,
        "rótulos de la válvula vigente e histórica: " + $('button.chip-u[data-evento="potencia/co2"]')?.textContent + " / " + chip.textContent);
      await elegirEventos([clave]);
      const c = carril(clave), pulso = c && $(".tramo", c);
      assert(c && $(".gu-titulo", c).textContent === titulo + " · orden enviada", "carril: " + (c && $(".gu-titulo", c).textContent));
      assert(pulso && pulso.dataset.hasta - pulso.dataset.desde === 5, "falta el pulso de 5 segundos");
      pintarCuentas();
      const compacto = ancho <= 390;
      const marca = $(compacto ? ".gu-pulso" : ".gu-relleno", pulso), minimo = compacto ? 1 : 4;
      assert(marca && Number(marca.getAttribute("width")) >= minimo && marca.getBoundingClientRect().width >= minimo - 0.1,
        "el pulso no se ve o el reloj lo borró");
      if (compacto) assert(pulso.dataset.pulsos === "1" && pulso.dataset.encendidoS === "5", "el marcador alteró la duración del pulso");
      pulso.dispatchEvent(new MouseEvent("click", {bubbles: true}));
      const detalle = $("#grafico-detalle").textContent;
      assert(detalle.includes(titulo + " (orden enviada) prendida") && /5\u00a0s.*ambiente de CO₂ · pide/.test(detalle), "detalle del pulso: " + detalle);
    }, "graficos", {...apiCo2, state: (st) => ({...apiCo2.state(st), controllers: [co2Vivo({target: 1100})]})});
  });

  await test("CO₂ gráficos: sin lectura viva conserva el historial; sin datos de CO₂ no agrega panel", async () => {
    const estado = (st) => ({...apiCo2.state(st), sensors: [...st.sensors, {key: "clima/co2", value: null, age_s: 400}]});
    await conHistoria(historiaCo2, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await clic(chipSenal("clima/co2"));
      await hastaGrafico(4);
      const cuando = $("[data-cuando]", franja("co2"))?.textContent.trim();
      assert(/^\d\d:\d\d$/.test(cuando) && $("path.gu-linea", franja("co2")), "historia confundida con lectura viva: " + cuando);
    }, "graficos", {...apiCo2, state: estado});
    // Un sensor de CO₂ que no midió nada en el rango lo dice en su franja, sin inventar una línea.
    await conHistoria(completa, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await clic(chipSenal("clima/co2"));
      await hastaGrafico(4);
      assert(/Sin datos en este rango/.test(franja("co2").textContent) && !$("path.gu-linea", franja("co2")) && !$("[data-cuando]", franja("co2")), "CO₂ sin datos dibujó algo");
    }, "graficos", {...apiCo2, state: estado});
    await conHistoria(completa, async (pedidos) => {
      await hastaGrafico(2);
      assert(!franja("co2") && !pedidos[0].keys.includes("/co2") && !$('.fila-sel[data-variable="co2"]'), "sin CO₂ se pide o se ofrece CO₂");
    }, "graficos", {state: (st) => { sinCo2(st); return st; }, controllers: () => ({controllers: []}),
      // La grilla ofrece todo punto con historia: sin CO₂ en la sala, el índice de datos tampoco lo tiene.
      data: (st) => ({keys: st.sensors.map((s) => s.key).filter((k) => !k.endsWith("/co2"))})});
  });

  await test("CO₂ gráficos: un punto que sólo mide CO₂ puede seleccionarse y no toma el objetivo de otro punto", async () => {
    await conHistoria((p) => { const r = historiaCo2(p); r.body.series["gas/co2"] = puntos(p, () => 600); return r; }, async (pedidos) => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await clic(chipSenal("clima/co2"));
      await hastaGrafico(4);
      assert($('button.chip-u[data-punto="gas"]'), "el punto de CO₂ no está en el selector");
      assert($$("rect.gu-histeresis", franja("co2")).length === 1, "la banda del control de Clima no está sobre Clima");
      await elegirPuntos(["gas"]);
      await until(() => pedidos.some((p) => p.keys.includes("gas/co2")) && franjas().length === 1 && $('path.gu-linea[data-serie="gas/co2"]'), "el CO₂ del punto Gas");
      assert($$("rect.gu-histeresis", franja("co2")).length === 0, "dibujó la banda del controlador de Clima sobre Gas");
    }, "graficos", {...apiCo2, state: (st) => ({...apiCo2.state(st), sensors: [...apiCo2.state(st).sensors, {key: "gas/co2", value: null, age_s: 400}]})});
  });

  await test("gráficos: la banda del control va de día y de noche, del snapshot; el objetivo va como línea sólo donde hay objetivo", async () => {
    await conObjetivos(FASES, [CTRL("vpd", "vpd"), CTRL("hr", "rh", {band: 5, targets: [{phase: "vege", day: 60, night: 58}], outputs: [{role: "deshumidificador", direction: "lowers"}]})], DIA_NOCHE, async () => {
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const bandas = (v) => $$("rect.gu-histeresis", franja(v)).sort((a, b) => Number(a.getAttribute("x")) - Number(b.getAttribute("x")));
      const rango = (v) => bandas(v).map((b) => b.dataset.abajo + "–" + b.dataset.arriba).join(" ");
      // El VPD cruza el ancho total 0,2: ±0,1 alrededor del objetivo de cada franja.
      assert(rango("vpd") === "1–1.2 0.8–1 1–1.2", "VPD (día, noche, día): " + rango("vpd"));
      const [dia, noche] = bandas("vpd");
      assert(Number(noche.getAttribute("y")) > Number(dia.getAttribute("y")) && Number(dia.getAttribute("height")) > 5, "la banda de noche tiene que quedar más abajo que la de día");
      assert(/^Banda del ambiente de día \(Deshumidificador\), según Clima: para subir, prende en 1\u00a0kPa y apaga en 1,2\u00a0kPa\.$/.test($("title", dia).textContent), "tooltip: " + $("title", dia).textContent);
      // La HR también cruza la banda centrada, ±2,5 respecto del objetivo propio.
      assert(rango("rh") === "57.5–62.5 55.5–60.5 57.5–62.5", "HR (día, noche, día): " + rango("rh"));
      assert(/de noche.*para bajar, prende en 60,5\u00a0% y apaga en 55,5\u00a0%/.test($("title", bandas("rh")[1]).textContent), "tooltip de noche: " + $("title", bandas("rh")[1]).textContent);
      assert(franjas().every((g) => $$(".gu-histeresis-borde", g).length === 2 * $$(".gu-histeresis", g).length), "cada banda lleva sus dos bordes");
      assert(!bandas("temp").length, "la temperatura no tiene control: no hay banda");
      // Objetivos como línea sólo en rangos de hasta 2 días (24 h entra). El objetivo es el centro de la banda: el VPD lo dibuja en 1,1 y 0,9; la HR en 58 o 60.
      const centrosVpd = bandas("vpd").map((b) => (Number(b.dataset.abajo) + Number(b.dataset.arriba)) / 2);
      const objetivosVpd = $$("svg.grafico-u .gu-objetivo[data-objetivo]", franja("vpd")).map((l) => Number(l.dataset.objetivo));
      assert(objetivosVpd.length >= 1 && objetivosVpd.every((v) => centrosVpd.some((c) => Math.abs(c - v) < 1e-9)), "la línea de objetivo del VPD no está en el centro de su banda: " + objetivosVpd.join(" ") + " vs " + centrosVpd.join(" "));
      const objetivos = $$("svg.grafico-u .gu-objetivo[data-objetivo]", franja("rh")).map((l) => Number(l.dataset.objetivo));
      assert(objetivos.length >= 1 && objetivos.every((v) => v === 58 || v === 60), "línea del objetivo de HR: " + objetivos.join(" "));
      assert(/Banda del ambiente/.test($(".leyenda-u").textContent), "falta la leyenda: " + $(".leyenda-u").textContent);
      // La muestra de la leyenda se ve igual que el borde que explica.
      const opacidadMuestra = Number(getComputedStyle($(".muestra-u.banda")).borderTopColor.match(/[/,]\s*([\d.]+)\)$/)?.[1] ?? 1);
      const opacidadBorde = Number(getComputedStyle($(".gu-histeresis-borde")).strokeOpacity);
      assert(Math.abs(opacidadMuestra - opacidadBorde) < 0.01, "la muestra de la banda va a " + opacidadMuestra + " y su borde en el gráfico a " + opacidadBorde);
      assert(!/NaN/.test($("#app").innerHTML), "NaN en el gráfico");
    });
  });

  await test("gráficos: sin una banda única (dos controles, humedad derivada, sin control) no se dibuja; para los dos lados va de borde a borde", async () => {
    const eventos = () => [];
    const rango = (v) => $$("rect.gu-histeresis", franja(v)).map((b) => b.dataset.abajo + "–" + b.dataset.arriba).join(" ");
    await conObjetivos(FASES, [CTRL("a", "vpd"), CTRL("b", "vpd")], eventos, async () => {
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      assert(rango("vpd") === "" && !/Banda del ambiente/.test($(".leyenda-u").textContent), "dos controles del mismo VPD: no hay banda que dibujar");
    });
    await conObjetivos(FASES, [CTRL("a", "vpd", {outputs: [{role: "deshumidificador", direction: "raises"}, {role: "aire", direction: "lowers"}]})], eventos, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const b = $("rect.gu-histeresis", franja("vpd"));
      assert(rango("vpd") === "1–1.2", "ambos sentidos comparten los bordes objetivo ± media banda: " + rango("vpd"));
      assert(/para bajar, prende en 1,2\u00a0kPa y apaga en 1\u00a0kPa; para subir, prende en 1\u00a0kPa y apaga en 1,2\u00a0kPa/.test($("title", b).textContent), "tooltip: " + $("title", b).textContent);
    });
    await conObjetivos(FASES, [CTRL("hr", "rh", {band: 5})], eventos, async () => {
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      assert(rango("rh") === "", "la fase va por VPD: la HR es derivada y no lleva banda");
    });
    await conObjetivos(FASES, [], eventos, async () => {
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      assert(rango("vpd") === "" && rango("rh") === "" && rango("temp") === "", "sin controles no hay banda");
    });
    await conObjetivos(FASES, [CTRL("a", "vpd")], (p) => [[p.to - 40000, "fase", "flora", "manual"]], async () => {
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const b = $$("rect.gu-histeresis", franja("vpd"));
      assert(rango("vpd") === "1.5–1.7", "desde el cambio a flora rige la banda de flora: " + rango("vpd"));
      assert(Number(b[0].getAttribute("x")) > 38 + 100, "antes del cambio de fase no se sabe cuál regía: no se dibuja");
    });
  });

  await test("gráficos: fotoperíodo y objetivos históricos salen del snapshot con su offset, no del estado vivo", async () => {
    await conHistoria((p) => {
      const r = completa(p);
      r.body.contexts = [{at: p.from - 1, utc_offset_s: -10800, phase: {...FASES[0], lights_on: "06:00", light_minutes: 720},
        controllers: [CTRL("t", "temp", {band: 1, outputs: [{role: "aire", direction: "lowers"}]})]}];
      return r;
    }, async () => {
      await hastaGrafico(2);
      const temp = franja("temp"), fondos = $$(".fondo-ciclo-dia", temp).length + $$(".fondo-ciclo-noche", temp).length;
      const bandas = [...new Set($$("rect.gu-histeresis", temp).map((b) => b.dataset.abajo + "–" + b.dataset.arriba))].sort();
      assert(fondos >= 2 && !$(".fondo-ciclo-incierto", temp), "el offset/fotoperíodo del snapshot no cubrió día y noche");
      assert(bandas.join(" ") === "20.5–21.5 24.5–25.5", "bandas históricas de vege (25 de día, 21 de noche), no de la flora viva: " + bandas.join(" "));
    }, "graficos", {state: (st) => ({...st, phase: "flora", light: {...st.light, state: "off"}})});
  });

  await test("gráficos: sin snapshot aplicable la historia queda desconocida aunque /state tenga fase y luces", async () => {
    await conHistoria((p) => {
      const r = completa(p);
      r.body.contexts = [{at: p.to - 3600, utc_offset_s: 0,
        phase: {...FASES[0], lights_on: "00:00", light_minutes: 1440}, controllers: [CTRL("t", "temp", {band: 1, outputs: [{role: "aire", direction: "lowers"}]})]}];
      return r;
    }, async () => {
      await hastaGrafico(2);
      const temp = franja("temp"), bandas = $$("rect.gu-histeresis", temp), pista = $("svg.grafico-u .gu-pista"), ML = Number(pista.getAttribute("x")), PW = Number(pista.getAttribute("width"));
      assert($$(".fondo-ciclo-incierto", temp).length > 0, "el tiempo anterior al primer snapshot dejó de ser desconocido");
      assert(bandas.length === 1 && bandas[0].dataset.abajo === "24.5" && Number(bandas[0].getAttribute("x")) > ML + PW * 0.9,
        "se usó una fase viva o se perdió el tramo respaldado por snapshot: " + bandas.map((b) => b.dataset.abajo + " x=" + b.getAttribute("x")));
    }, "graficos", {state: (st) => ({...st, phase: "flora", light: {...st.light, state: "off"}})});
  });

  await test("gráficos: resumen consume cycle_stats del API: día y noche, sin franja vacía", async () => {
    await conHistoria((p) => {
      const r = completa(p);
      r.body.cycle_stats = {"clima/temp": {
        day: {avg: 25, min: 23, max: 27, n: 8, samples: 8, coverage_s: 480},
        night: {avg: 20, min: 19, max: 21, n: 0, samples: 2, coverage_s: 0},
        unknown: {avg: null, min: null, max: null, n: 0, samples: 0, coverage_s: 0}
      }};
      return r;
    }, async () => {
      await hastaGrafico(2);
      // Día y noche es una tabla en el análisis (sin details): una fila por medición, columnas Día y Noche con promedio y rango.
      await until(() => $("tr[data-resumen-variable=temp]", $("[data-dia-noche]")), "la tabla de día y noche de temperatura");
      const resumen = $("[data-dia-noche]"), fila = $("tr[data-resumen-variable=temp]", resumen);
      const dia = $("td[data-franja=day]", fila), noche = $("td[data-franja=night]", fila);
      assert($$("td[data-franja]", fila).length === 2 && dia && noche, "faltan las columnas de día y de noche: " + fila.innerText);
      assert(/^25(,0)?$/.test($("b", dia)?.textContent ?? "") && /^23(,0)? a 27(,0)?$/.test($("small", dia)?.textContent ?? ""), "día: " + dia.innerText);
      assert(/^20(,0)?$/.test($("b", noche)?.textContent ?? "") && /^19(,0)? a 21(,0)?$/.test($("small", noche)?.textContent ?? ""), "noche: " + noche.innerText);
      assert(!$("[data-sin-fase]", resumen) && !/Sin fase registrada|Desconocido/.test(resumen.innerText), "cycle_stats: " + resumen.innerText);
    });
  });

  await test("gráficos: si el master no tiene hora (409) lo explica, sin 'Error 409'", async () => {
    await conHistoria(() => ({status: 409, body: {error: "falta hora válida"}}), async () => {
      await until(() => /todavía no tiene la hora/i.test($("#app").innerText), "el mensaje de que falta la hora: " + $("#app").innerText);
      assert(!/409|Error|undefined|NaN/.test($("#app").innerText), "texto roto: " + $("#app").innerText);
      assert(!$("svg.grafico-u"), "dibuja gráficos sin datos");
    });
  });

  await test("gráficos: sin historial ni lecturas vivas lo dice y no dibuja NaN", async () => {
    await conHistoria((p) => ({body: {...base(p), events: [], series: {}}}), async () => {
      await hastaGrafico(2);
      assert(franjas().every((g) => /Sin datos en este rango/.test(g.textContent) && !$("path.gu-linea, circle.gu-suelto", g)), "una franja sin datos no lo dice o dibuja algo");
      assert(!/NaN|undefined|null/.test($("#app").innerText) && !/NaN/.test($("svg.grafico-u").innerHTML), "texto roto");
    }, "graficos", {state: (st) => ({...st, sensors: st.sensors.map((x) => ({...x, value: null}))})});
  });

  // Igual que conEstado, para cualquier GET de la API.
  const conApi = async (sufijo, mod, fn, pantalla) => {
    const real = JSON.parse(JSON.stringify(await get(sufijo)));
    mod(real);
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/" + sufijo) && !(o && o.method === "POST")
      ? Promise.resolve(new Response(JSON.stringify(real), {status: 200, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    try { await abrir(pantalla); await fn(real); } finally { window.fetch = f0; }
  };

  await test("VPD/HR fases: una franja por VPD muestra el VPD, la HR derivada, y se puede pasar a HR sin cambiar el objetivo", async () => {
    await conFases(async () => {
      await abrir("fases");
      const vege = tarjeta("vegetativo");
      const modo = campo(vege, "Humedad por", 0);
      assert(modo && modo.value === "vpd", "vege de fábrica tendría que ir por VPD: " + (modo && modo.value));
      assert(campo(vege, "VPD (kPa)", 0), "falta el campo VPD");
      assert(!campo(vege, "HR (%)", 0), "hay un campo de HR con la franja por VPD");
      await escribir(campo(vege, "Temperatura °C", 0), 25);
      await escribir(campo(vege, "VPD (kPa)", 0), 1.2);
      assert($(".derivada", vege).textContent === "≈ 62\u00a0% HR a 25\u00a0°C", "derivada: " + $(".derivada", vege).textContent);
      await elegir(modo, "rh");
      const hr = campo(vege, "HR (%)", 0);
      assert(hr && Math.abs(Number(hr.value) - 62.1) < 0.2, "no convirtió el valor a HR: " + (hr && hr.value));
      const etiquetasDia = $$("label", $$(".franja", vege)[0]).map((l) => l.firstChild.textContent);
      assert(!etiquetasDia.includes("VPD (kPa)") && etiquetasDia.includes("HR (%)"), "la franja de día quedó con: " + etiquetasDia.join(" | "));
      assert(campo(vege, "VPD (kPa)", 0), "la noche (por VPD) perdió su campo");
      assert($(".derivada", vege).textContent === "≈ 1,2\u00a0kPa de VPD a 25\u00a0°C", "derivada en HR: " + $(".derivada", vege).textContent);
      await clic(guardarPantalla());
      await sleep(300);
      const dia = (await get("phases")).phases.find((p) => p.name === "vege").day;
      assert(dia.rh !== undefined && dia.vpd === undefined, "el servidor no guardó la franja por HR: " + JSON.stringify(dia));
      assert(dia.derived_vpd > 1.19 && dia.derived_vpd < 1.21, "derived_vpd: " + dia.derived_vpd);
    });
  });

  await test("VPD/HR fases: el mismo objetivo físico da el mismo VPD en la web que en el core", async () => {
    assert(Math.abs(vpdHoja(25, 65, 0) - 1.109) < 0.005, "vpdHoja(25, 65, 0) = " + vpdHoja(25, 65, 0));
    assert(Math.abs(rhParaVpdHoja(25, vpdHoja(25, 65, 0), 0) - 65) < 1e-6, "rhParaVpdHoja no es la inversa");
  });

  await test("VPD/HR fases: un VPD imposible se marca en rojo junto al campo y no deja guardar", async () => {
    await conFases(async () => {
      await abrir("fases");
      const vege = tarjeta("vegetativo");
      const vpd = campo(vege, "VPD (kPa)", 0);
      await escribir(vpd, 6);
      const nota = vpd.nextElementSibling;
      assert(nota && nota.classList.contains("nota") && !nota.hidden && /VPD tiene que ser/.test(nota.textContent), "sin error al lado del VPD: " + (nota && nota.textContent));
      assert(vpd.getAttribute("aria-invalid") === "true", "el campo no quedó marcado");
      assert(guardarPantalla().disabled, "Guardar sigue habilitado con un VPD de 6");
      assert(getComputedStyle(nota).color !== getComputedStyle(vege).color, "la nota no se ve distinta al texto común");
      await escribir(campo(vege, "Temperatura °C", 0), 20);
      await escribir(vpd, 3);
      assert(/máximo posible es 2,33\u00a0kPa/.test(vpd.nextElementSibling.textContent), "no dice el máximo a 20\u00a0°C: " + vpd.nextElementSibling.textContent);
      assert(guardarPantalla().disabled, "Guardar habilitado con un VPD que la HR no puede dar");
      await escribir(vpd, 1);
      assert(!guardarPantalla().disabled && vpd.nextElementSibling.hidden, "no se destrabó al corregir");
    });
  });

  await test("VPD/HR fases: HR fuera de 1–100 % y temperatura imposible son errores; un valor raro es sólo una advertencia", async () => {
    await conFases(async () => {
      await abrir("fases");
      const secado = tarjeta("secado");
      const hr = campo(secado, "HR (%)", 0), temp = campo(secado, "Temperatura °C", 0);
      await escribir(hr, 120);
      assert(!hr.nextElementSibling.hidden && guardarPantalla().disabled, "HR 120 tendría que ser un error");
      await escribir(hr, 90);
      assert(!hr.nextElementSibling.hidden && hr.nextElementSibling.classList.contains("warn") && !guardarPantalla().disabled, "HR 90 tendría que ser una advertencia que deja guardar");
      await escribir(temp, 80);
      assert(guardarPantalla().disabled && !temp.nextElementSibling.hidden, "80\u00a0°C tendría que ser un error");
      await escribir(temp, 18);
      await escribir(hr, 60);
      assert(!guardarPantalla().disabled, "no se destrabó");
    });
  });

  await test("VPD/HR fases: el offset de hoja de la sala vuelve «VPD de hoja» la franja de día y su HR derivada; la noche sigue en VPD", async () => {
    await conApi("room", (d) => { d.leaf_offset = -2; }, async () => {
      assert(!$("[data-offset-hoja]"), "el offset se edita en Medición, no en Fases");
      const vege = tarjeta("vegetativo"), [dia, noche] = $$(".franja", vege);
      assert(campo(dia, "VPD de hoja (kPa)") && campo(noche, "VPD (kPa)"), "rótulos: " + $$("label", vege).map((l) => l.firstChild.textContent).join(" | "));
      await escribir(campo(dia, "Temperatura °C"), 25);
      await escribir(campo(dia, "VPD de hoja (kPa)"), 1.2);
      const hr = Math.round((svp(23) - 1.2) / svp(25) * 100);
      assert($(".derivada", dia).textContent === "≈ " + hr + "\u00a0% HR a 25\u00a0°C", "derivada de hoja (" + hr + " %): " + $(".derivada", dia).textContent);
    }, "fases");
  });

  await test("VPD/HR medición: la barra valida el offset y no reenvía un ambiente confirmado si falla la sala", async () => {
    const antes = await get("room"), ambientes = await get("controllers"), f0 = window.fetch;
    const envios = [];
    let rechazar = true;
    window.fetch = (u, o) => {
      const path = String(u).split("/cp/api/")[1];
      if (o?.method === "POST" && ["room", "controllers"].includes(path)) {
        envios.push(path);
        if (path === "room" && rechazar) return Promise.resolve(new Response('{"error":"Offset rechazado"}', {status: 503}));
      }
      return f0(u, o);
    };
    try {
      await abrir("controladores");
      const tarjetaHoja = $("[data-offset-hoja]"), offset = campo(tarjetaHoja, "Offset de hoja °C"), guardar = guardarPantalla();
      assert(!visible(guardar) && !$("button:not(.help)", tarjetaHoja), "Medición tiene otro guardado o la barra aparece sin cambios");
      await escribir(offset, 40);
      assert(visible(guardar) && guardar.disabled && offset.getAttribute("aria-invalid") === "true", "un offset inválido no bloquea la barra");
      await escribir(offset, -1.5);
      const card = $$("#app .card[data-control]")[0];
      $("details.editor", card).open = true;
      await escribir(campo(card, "Nombre (opcional)"), "Nombre de prueba");
      assert(!guardar.disabled && envios.length === 0, "fila válida bloqueada o guardada automáticamente");
      await clic(guardar);
      await until(() => $(".barra-guardar .error-guardar"), "el rechazo del segundo guardado");
      assert(envios.join() === "controllers,room" && offset.value === "-1.5" && visible(guardar), "no conservó el offset pendiente");
      rechazar = false;
      await clic(guardar);
      await until(async () => (await get("room")).leaf_offset === -1.5, "el offset guardado en la sala");
      assert(envios.join() === "controllers,room,room", "el reintento volvió a guardar el ambiente");
    } finally {
      window.fetch = f0;
      await post("room", {...antes, leaf_offset: antes.leaf_offset ?? 0});
      await post("controllers", ambientes);
    }
  });

  await test("VPD/HR estado: cada métrica dice el objetivo de la franja que rige (temperatura, VPD, y la HR: el suyo o el que implica el VPD)", async () => {
    const m = (n) => $$(".metrics .metric").find((x) => x.innerText.split("\n")[0] === n).textContent; // la franja va como insignia; la palabra, oculta para lectores
    await conEstado((fx) => { fx.light.state = "on"; fx.phase = "vege"; }, async () => {
      assert(/Objetivo de día [\d,]+\u00a0°C/.test(m("Temperatura")), "temperatura: " + m("Temperatura"));
      assert(/Objetivo de día [\d,]+\u00a0kPa/.test(m("VPD")), "VPD: " + m("VPD"));
      assert(/Objetivo de día (≈ )?[\d,]+\u00a0%/.test(m("Humedad")), "HR: " + m("Humedad"));
    });
    await conEstado((fx) => { fx.light.state = "off"; }, async () => {
      assert(/Objetivo de noche [\d,]+\u00a0°C/.test(m("Temperatura")), "temperatura de noche: " + m("Temperatura"));
      assert(/Objetivo de noche [\d,]+\u00a0kPa/.test(m("VPD")), "VPD de noche: " + m("VPD"));
      assert(/Objetivo de noche (≈ )?[\d,]+\u00a0%/.test(m("Humedad")) && !/objetivo de día/i.test($(".metrics").textContent), "HR de noche: " + m("Humedad"));
    });
  });

  await test("VPD/HR estado: 'la fase controla por VPD/HR' se lee en castellano", async () => {
    await conEstado((fx) => {
      fx.controllers = [{id: "hr", variable: "rh", active: false, why: "phase_by_vpd", no_data: false},
        {id: "vpd", variable: "vpd", active: false, why: "phase_by_rh", no_data: false}];
    }, async () => {
      const c = $(".metrics").innerText;
      assert(/la fase controla por VPD/i.test(c) && /la fase controla por HR/i.test(c), "falta el texto: " + c);
      assert(!/phase_by/.test($("#app").innerText), "quedó una clave interna");
    });
  });

  await test("botones: uno deshabilitado no muestra cursor de espera; sólo el que está enviando", async () => {
    const b = document.createElement("button"); b.textContent = "x"; b.disabled = true; document.body.append(b);
    const normal = getComputedStyle(b).cursor; b.setAttribute("aria-busy", "true");
    const ocupado = getComputedStyle(b).cursor; b.remove();
    assert(normal === "not-allowed" && ocupado === "progress", "cursores: " + normal + " / " + ocupado);
  });

  await test("gráficos: dos OFF seguidos no dibujan un encendido ni tramos superpuestos", async () => {
    await conHistoria((p) => { const r = completa(p); r.body.events = [[p.to - 5000, "potencia/aire", "off", "manual"], [p.to - 3000, "potencia/aire", "off", "manual"]]; return r; }, async () => {
      await hastaGrafico(2); await elegirEventos(["potencia/aire"]);
      const tramos = $$(".tramo", carril("potencia/aire"));
      assert(tramos.length === 1 && tramos[0].dataset.desconocido && !/prendid/.test(tramos[0].getAttribute("aria-label")), "tramos: " + tramos.map((t) => t.getAttribute("aria-label")));
      assert(/^Aire/.test($(".gu-titulo", carril("potencia/aire")).textContent) && $(".gu-total", carril("potencia/aire")).textContent === "Registro parcial",
        "el total suma un encendido que no hubo: " + $(".gu-total", carril("potencia/aire")).textContent);
    });
  });

  await test("gráficos: la banda sólo va sobre el punto que mira el control, y su tooltip dice cuál es", async () => {
    const ctrl = (extra) => CTRL("hr", "rh", {band: 5, targets: [{phase: "vege", day: 60, night: 58}], outputs: [{role: "deshumidificador", direction: "lowers"}], ...extra});
    await conObjetivos(FASES, [ctrl({})], DIA_NOCHE, async () => {
      await hastaGrafico(2);
      await clic(chipSenal("clima/vpd"));
      await hastaGrafico(3);
      const bandas = $$("rect.gu-histeresis", franja("rh"));
      assert(bandas.length === 3 && bandas.every((b) => /según Clima:/.test($("title", b).textContent)), "control del punto: " + bandas.map((b) => $("title", b).textContent));
      assert(!$("rect.gu-histeresis", franja("vpd")), "VPD sin control con banda");
    });
    await conObjetivos(FASES, [ctrl({source: {op: "single", points: ["clima1/clima"]}})], DIA_NOCHE, async () => {
      await hastaGrafico(2);
      assert(!$("rect.gu-histeresis", franja("rh")), "dibujó sobre Clima la banda de un control de otro punto");
      // Al sumar el punto que mira el control, su banda aparece.
      await elegirPuntos(["clima", "clima1/clima"]);
      await until(() => $$("[data-valor-serie]", franja("rh")).length === 2, "las dos humedades");
      assert($$("rect.gu-histeresis", franja("rh")).length === 3, "con el punto del control elegido falta su banda");
    });
    await conObjetivos(FASES, [ctrl({source: {op: "average", points: ["clima", "clima1/clima"]}})], DIA_NOCHE, async () => {
      await hastaGrafico(2);
      assert(!$("rect.gu-histeresis", franja("rh")), "un promedio no es este punto");
    });
  });

  await test("gráficos: una lectura viva no lleva hora; sin lectura viva dice de cuándo es la última muestra", async () => {
    const vivo = (valor) => (st) => ({...st, sensors: st.sensors.filter((x) => x.key !== "clima/temp").concat(valor === null ? [] : [{key: "clima/temp", value: valor, age_s: 1}])});
    const encabezado = () => [$("[data-cuando]", franja("temp"))?.textContent.trim(), $('[data-valor-serie="clima/temp"]', franja("temp"))?.textContent];
    await conHistoria((p) => completa(p), async () => {
      await hastaGrafico(2);
      assert(!encabezado()[0] && encabezado()[1] === "31,5", "vivo: " + encabezado());
    }, "graficos", {state: vivo(31.5)});
    await conHistoria((p) => completa(p), async () => {
      await hastaGrafico(2);
      const [cuando, valor] = encabezado();
      assert(/^\d\d:\d\d$/.test(cuando) && /^\d+,\d$/.test(valor), "sin lectura viva: " + encabezado());
    }, "graficos", {state: vivo(null)});
  });

  await test("honestidad: sin observado dice sin estado reportado; la diferencia y el reporte se leen aparte", async () => {
    for (const pantalla of ["estado", "controladores"]) {
      for (const [on, observed, esperado] of [[true, null, "Sin respuesta"], [false, null, "Sin respuesta"],
        [true, false, "Sin confirmar"], [false, true, "Sin confirmar"],
        [true, true, "Orden confirmada"], [false, false, "Orden confirmada"]]) {
        await conEstado((fx) => {
          fx.outputs.forEach((o) => { o.manual = false; });
          if (fx.devices) fx.devices.silent = [];
          Object.assign(fx.outputs.find((o) => o.key === "potencia/aire"), {on, observed, manual: true, manual_remaining_s: 120, manual_cmd: null, reported: null, command: null, effective_command: null});
        }, async () => {
          const fila = pantalla === "estado" ? salida("potencia/aire") : $(".manual-activa[data-key='potencia/aire']");
          // Una orden manual dice pedido y estado por separado; si coinciden, «Orden confirmada» una vez. En las dos pantallas.
          const chip = [...($$(".manual-confirmacion", fila).pop()?.querySelectorAll(".pill") || [])].pop();
          assert(chip?.textContent === esperado, pantalla + ": " + chip?.textContent + " (esperaba " + esperado + ")");
        }, pantalla);
      }
    }
  });

  await test("honestidad: gráficos rotula el historial de órdenes Órdenes enviadas", async () => {
    await conHistoria((p) => { const r = completa(p); r.body.events = [[p.to - 3000, "potencia/aire", "on", "manual"]]; return r; }, async () => {
      await hastaGrafico(2); await elegirEventos(["potencia/aire"]);
      const c = carril("potencia/aire");
      assert($(".gu-titulo", c)?.textContent === "Aire · orden enviada" && /\(orden enviada\)/.test($(".tramo", c).getAttribute("aria-label")),
        "un carril de órdenes no dice que son órdenes: " + $(".gu-titulo", c)?.textContent);
    });
  });

  // ---- Tiempo real: reloj, edad de lecturas, cola viva, cobertura y notas ----
  const conRelojCliente = async (fn) => {
    const original = performance.now, base = original.call(performance);
    let avance = 0;
    performance.now = () => base + avance;
    try { await fn((s) => { avance = s * 1000; }); } finally { performance.now = original; }
  };

  await test("tiempo real: el reloj avanza cada segundo, cruza medianoche y se corrige con /state", async () => {
    const ms0 = STATE_MS; STATE_MS = 60000;
    try {
      await conRelojCliente(async (avanzar) => {
        await conEstado((s) => { s.time = {valid: true, local: "2026-10-01 23:59", epoch: 1790899199}; }, async (fx) => {
          assert($("#hora").textContent === "23:59", "la hora tiene que ser HH:MM: " + $("#hora").textContent);
          avanzar(1);
          await until(() => $("#hora").textContent === "00:00", "el tick del reloj sin otro /state", 1500);
          // El marcador ya no lleva hora en texto: se mide su posición, 00:00 = 0 %
          assert(parseFloat($(".cycle-now").style.left) < 0.1, "el marcador quedó en ayer: " + $(".cycle-now").style.left);
          fx.time = {valid: true, local: "2026-10-02 00:00:08", epoch: 1790899208};
          await api("state");
          assert($("#hora").textContent === "00:00", "no corrigió el desvío con la respuesta");
          avanzar(53);
          await until(() => $("#hora").textContent === "00:01", "el minuto desde la nueva ancla", 1500);
          fx.time = {valid: false}; await api("state");
          avanzar(3); await sleep(1100);
          assert($("#hora").textContent === "Sin hora", "siguió inventando la hora tras invalidarse");
        });
      });
    } finally { STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: una hora estimada se marca en el reloj y en los avisos", async () => {
    await conEstado((s) => { s.time = {valid: true, est: true, local: "2026-10-01 23:59", epoch: 1790899199}; }, async () => {
      assert($("#hora").textContent === "≈ 23:59" && /estimada/.test($("#hora").title), "el reloj no marca la estimada: " + $("#hora").textContent);
      assert($$(".notice").some((n) => n.textContent.includes(T.horaEstimada)), "no avisa que la hora es estimada");
    });
  });

  await test("tiempo real: Estado pide cada 2000 ms y una respuesta lenta no solapa pedidos", async () => {
    assert(STATE_MS === 2000, "STATE_MS = " + STATE_MS);
    const ms0 = STATE_MS; STATE_MS = 40;
    try {
      await conEstado(() => {}, async (fx) => {
        const f0 = window.fetch;
        let pendientes = 0, max = 0, pedidos = 0;
        window.fetch = async (u, o) => {
          if (!String(u).endsWith("/cp/api/state")) return f0(u, o);
          pedidos++; pendientes++; max = Math.max(max, pendientes);
          await sleep(180); pendientes--;
          return new Response(JSON.stringify(fx), {status: 200});
        };
        try {
          await until(() => pedidos >= 2, "dos sondeos lentos");
          assert(max === 1, "hubo " + max + " /state simultáneos");
        } finally {
          clearInterval(timer); timer = null;
          await until(() => pendientes === 0, "el último pedido lento");
          window.fetch = f0;
        }
      });
    } finally { STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: cada lectura muestra su edad y envejece entre respuestas", async () => {
    const ms0 = STATE_MS; STATE_MS = 60000;
    try {
      await conRelojCliente(async (avanzar) => {
        await conEstado((s) => {
          s.controllers = []; s.sensors = [];
          for (const [v, edad] of [["temp", 3], ["rh", 7], ["vpd", 11]]) {
            s.sensors = s.sensors.filter((x) => x.key !== "clima/" + v);
            s.sensors.push({key: "clima/" + v, value: v === "vpd" ? 1.3 : 25, age_s: edad});
          }
        }, async () => {
          const edades = (raiz) => $$(".edad-lectura", raiz).map((e) => e.textContent).join(" | ");
          for (const raiz of [$("#app"), sensoresAbiertos()])
            for (const edad of [3, 7, 11]) assert(edades(raiz).includes("hace " + edad + "\u00a0s"), "edad de cada lectura: " + edades(raiz));
          avanzar(2);
          await until(() => edades($("#app")).includes("hace 13\u00a0s"), "edad sin otro /state", 1500);
          // el panel de sensores se repinta aparte: se espera, no se lee en el mismo tick
          await until(() => [5, 9, 13].every((edad) => edades(sensoresAbiertos()).includes("hace " + edad + "\u00a0s")), "edad detenida: " + edades(sensoresAbiertos()), 1500);
        });
      });
    } finally { STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: el último /state llega al gráfico sin recargar ni modificar el historial", async () => {
    const ms0 = STATE_MS; STATE_MS = 60;
    let fx, muestra, ultima;
    const cursorAnterior = graficosApp.sesion.cursor; graficosApp.sesion.cursor = null;
    try {
      await conHistoria((p) => {
        muestra = p.to;
        const r = completa(p); ultima = r.body.series["clima/temp"].at(-1); return r;
      }, async (pedidos) => {
        await hastaGrafico(2);
        const linea = () => $('path.gu-linea[data-serie="clima/temp"]', franja("temp"));
        const vivos = () => $$("circle.gu-suelto", franja("temp")).filter((p) => $("title", p).textContent.includes("última lectura"));
        const valor = () => $('[data-valor-serie="clima/temp"]', franja("temp"));
        const cuando = () => $("[data-cuando]", franja("temp"));
        const antes = linea().getAttribute("d");
        // A partir de acá sólo /state cambia: la cola se reemplaza, el historial queda igual.
        const lecturasAntes = pedidos.length;
        fx.time.epoch = muestra + 4;
        Object.assign(fx.sensors.find((x) => x.key === "clima/temp"), {value: 32.5, age_s: 0});
        await until(() => valor()?.textContent === "32,5" && !cuando(), "el dato vivo entre recargas");
        const vivo = vivos()[0], svg = $("svg.grafico-u"), pista = $(".gu-pista", svg), derecha = Number(pista.getAttribute("x")) + Number(pista.getAttribute("width"));
        assert(vivo && Number(vivo.getAttribute("cx")) === derecha &&
          $("title", vivo).textContent.includes("32,5\u00a0°C"), "el extremo no tiene la lectura nueva en la hora actual");
        assert(linea().getAttribute("d") !== antes, "sólo cambió el rótulo, no la serie");
        assert(vivos().length === 1, "acumuló lecturas como historial");
        assert(pedidos.length === lecturasAntes, "volvió a pedir /history entre recargas");
        fx.time.epoch += 2;
        fx.sensors.find((x) => x.key === "clima/temp").value = 33.5;
        await until(() => vivos().some((p) => $("title", p).textContent.includes("33,5\u00a0°C")) && valor()?.textContent === "33,5", "el reemplazo de la cola");
        assert(vivos().length === 1 && pedidos.length === lecturasAntes, "acumuló muestras o recargó historial");
        const historial = Object.freeze([Object.freeze([muestra - 240, 24]), Object.freeze([muestra, 25])]);
        const serie = graficosApp.utilidades.serieConLectura(historial, {value: 33.5, age_s: 0}, {valid: true, epoch: muestra + 6});
        assert(serie.length === 3 && serie[0] === historial[0] && serie[1] === historial[1] && historial.length === 2, "modificó los baldes originales");
        clearInterval(timer); timer = null;
        fx.time.epoch += 2;
        fx.sensors.find((x) => x.key === "clima/temp").value = null;
        await graficos(); await hastaGrafico(2);
        assert(vivos().length === 0 && cuando()?.textContent.trim() === graficosApp.utilidades.horaDe(ultima[0], graficosApp.utilidades.desfaseLocal(fx.time)) &&
          valor()?.textContent === ultima[1].toFixed(1).replace(".", ","), "agregó una lectura vencida o perdió la última muestra histórica");
      }, "graficos", {state: (s) => {
        if (!fx) { fx = JSON.parse(JSON.stringify(s)); fx.sensors.forEach((x) => { x.value = null; }); }
        return fx;
      }});
    } finally { STATE_MS = ms0; graficosApp.sesion.cursor = cursorAnterior; await abrir("estado"); }
  });

  await test("tiempo real: la edad cuenta desde /state aunque Equipos tarde en responder", async () => {
    const ms0 = STATE_MS, f0 = window.fetch, fx = await get("state");
    STATE_MS = 60000;
    fx.controllers = [];
    sinCo2(fx);  // el CO₂ de otro punto lleva su propia edad en la métrica: aquí se mira sólo la cabecera del punto
    fx.sensors.forEach((x) => { x.age_s = 3; });
    try {
      await conRelojCliente(async (avanzar) => {
        window.fetch = async (u, o) => {
          if (String(u).endsWith("/cp/api/state")) return new Response(JSON.stringify(fx), {status: 200});
          const r = await f0(u, o);
          if (String(u).endsWith("/cp/api/devices")) { await sleep(80); avanzar(4); }
          return r;
        };
        await abrir("estado");
        const edades = $$(".point-head .edad-lectura").map((e) => e.textContent);
        assert(edades.length === 1 && edades[0] === "hace 7\u00a0s" && !$(".metrics .edad-lectura"), "ocultó la espera de Equipos: " + edades.join(" | "));
      });
    } finally { window.fetch = f0; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: el historial sigue recargando a los 60 s, con cola viva aunque no haya baldes", async () => {
    const ms0 = STATE_MS; STATE_MS = 60;
    let estados = 0;
    try {
      await conRelojCliente(async (avanzar) => {
        await conHistoria((p) => ({body: {...base(p), events: [], series: {}}}), async (pedidos) => {
          const vivos = () => $$("circle.gu-suelto", franja("temp")).filter((p) => $("title", p).textContent.includes("última lectura"));
          await until(() => franja("temp") && vivos().length === 1, "el gráfico con sólo la lectura viva");
          assert(pedidos.length === 1 && !$("path.gu-linea", franja("temp")), "inventó historial sin baldes");
          avanzar(59);
          const antes = estados;
          await until(() => estados > antes, "el sondeo antes del minuto");
          assert(pedidos.length === 1, "recargó historial antes de 60\u00a0s");
          avanzar(60);
          await until(() => pedidos.length === 2, "la recarga de los 60\u00a0s");
          assert(vivos().length === 1 && $$("circle.gu-suelto", franja("temp")).length === 1, "duplicó el punto vivo al recargar");
        }, "graficos", {state: (s) => { estados++; return {...s, sensors: [{key: "clima/temp", value: 25, age_s: 0}]}; }});
      });
    } finally { STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: la cola del gráfico usa la edad, respeta huecos y no reemplaza un balde", async () => {
    let fx, to;
    const cursorAnterior = graficosApp.sesion.cursor, horasAnteriores = graficosApp.sesion.horas;
    graficosApp.sesion.cursor = null; graficosApp.sesion.horas = 24;
    try { await conHistoria((p) => {
      to = p.to;
      return {body: {...base(p), events: [], series: {"clima/temp": [[p.to - 1000, 24], [p.to - 760, 25]]}}};
    }, async () => {
      const vivos = () => $$("circle.gu-suelto", franja("temp")).filter((p) => $("title", p).textContent.includes("última lectura"));
      await until(() => franja("temp") && vivos().length === 1, "la lectura aislada");
      // Márgenes de la pista (x y ancho del trazado): el diseño nuevo los cambió (antes 38 y 46 de ancho menos).
      const pista = $("svg.grafico-u .gu-pista"), ML = Number(pista.getAttribute("x")), pw = Number(pista.getAttribute("width"));
      const cx = ML + pw * (to - 3 - (to - graficosApp.sesion.horas * 3600)) / (graficosApp.sesion.horas * 3600);
      const cola = graficosApp.utilidades.serieConLectura([[to - 1000, 24], [to - 760, 25]], fx.sensors[0], fx.time);
      assert(cola.at(-1)[0] === to - 3 &&
        $("title", vivos()[0]).textContent.includes(graficosApp.utilidades.horaDe(to - 3, graficosApp.utilidades.desfaseLocal(fx.time))) &&
        !$("title", vivos()[0]).textContent.includes(graficosApp.utilidades.horaDe(to, graficosApp.utilidades.desfaseLocal(fx.time))) &&
        Math.abs(Number(vivos()[0].getAttribute("cx")) - cx) <= 0.051, "usó recepción en vez de edad");
      // El dibujo agrupa muestras por celda (porGrupo): dos muestras a 240 s dan uno o dos puntos según la hora del reloj. Lo que se verifica es que la línea histórica no llegue a la lectura viva.
      const xsHist = ($('path.gu-linea[data-serie="clima/temp"]', franja("temp")).getAttribute("d").match(/-?\d+(\.\d+)?/g) || []).filter((_, i) => i % 2 === 0).map(Number);
      assert(vivos().length === 1 && $("title", vivos()[0]).textContent.includes("· 26\u00a0°C") &&
        xsHist.length >= 1 && xsHist.length <= 2 && Math.max(...xsHist) < Number(vivos()[0].getAttribute("cx")) - 0.5, "unió el hueco sin datos");
      clearInterval(timer); timer = null;
      fx.sensors.find((x) => x.key === "clima/temp").age_s = 760;
      await graficos();
      await until(() => $('path.gu-linea[data-serie="clima/temp"]', franja("temp")), "el historial sin punto nuevo");
      assert(vivos().length === 0 && $('[data-valor-serie="clima/temp"]', franja("temp")).textContent === "25,0" &&
        [1, 2].includes(($('path.gu-linea[data-serie="clima/temp"]', franja("temp")).getAttribute("d").match(/[ML]/g) || []).length), "reemplazó el último balde con el valor de /state");
    }, "graficos", {state: (s) => {
      if (!fx) {
        // La edad cruza de minuto: el title prueba la adquisición aunque cx se redondee a décimas de píxel.
        s.time.epoch = Math.floor(s.time.epoch / 60) * 60 + 2;
        fx = JSON.parse(JSON.stringify(s)); fx.sensors = [{key: "clima/temp", value: 26, age_s: 3}];
      }
      return fx;
    }}); } finally {
      graficosApp.sesion.cursor = cursorAnterior; graficosApp.sesion.horas = horasAnteriores; await abrir("estado");
    }
  });

  await test("tiempo real: cobertura parcial al lado del valor, ausente o completa sin aviso", async () => {
    for (const members of [{used: 1, expected: 3}, {used: 0, expected: 3}, {used: 3, expected: 3}, undefined]) {
      await conEstado((s) => { Object.assign(s.controllers[0], {value: 55, variable: "rh", target: 60, active: true, no_data: false, why: "in_band"});
        delete s.controllers[0].members; if (members) s.controllers[0].members = members;
      }, async () => {
        const c = $(".metric.rh"), parcial = members && members.used < members.expected;
        assert(c && !!$(".members", c) === !!parcial, "aviso de cobertura: " + c?.innerText);
        // La cobertura va en un pie bajo el valor (metric-foot), ya no dentro de .big
        if (parcial) assert($(".big", c).textContent.includes("55\u00a0%") && $(".members", c)?.classList.contains("metric-foot") && $(".members", c).textContent === members.used + " de 3 puntos", "cobertura mal puesta: " + c.innerText);
      });
    }
  });

  await test("tiempo real: nota vacía no se manda; el borrador y el foco sobreviven al sondeo", async () => {
    const ms0 = STATE_MS; STATE_MS = 60;
    try {
      await conEstado(() => {}, async (fx) => {
        const nota = $("textarea", tarjeta("Notas")), guardar = $("button", tarjeta("Notas"));
        assert(nota && guardar && guardar.disabled, "falta la caja corta o permite una nota vacía");
        nota.value = "   "; nota.dispatchEvent(new Event("input"));
        assert(guardar.disabled, "permite sólo espacios");
        // Notas es un details plegable sin open por defecto; el usuario lo abre para escribir
        const det = nota.closest("details"); if (det) det.open = true;
        nota.value = "Cambié el agua"; nota.dispatchEvent(new Event("input")); nota.focus();
        fx.sensors.find((x) => x.key.endsWith("/temp")).value = 42;
        await until(() => sensoresAbiertos().innerText.includes("42\u00a0°C"), "el sondeo con la nota enfocada");
        assert($("textarea", tarjeta("Notas")).value === "Cambié el agua" && document.activeElement === nota, "perdió nota o foco");
      });
    } finally { delete drafts.nota; STATE_MS = ms0; await abrir("estado"); }
  });

  await test("tiempo real: guardar nota manda sólo text, evita doble envío y avisa con toast", async () => {
    await conEstado(() => {}, async () => {
      const f0 = window.fetch, pedidos = []; let responder;
      window.fetch = (u, o) => {
        if (!String(u).endsWith("/cp/api/note")) return f0(u, o);
        pedidos.push(o); return new Promise((r) => { responder = r; });
      };
      try {
        const nota = $("textarea", tarjeta("Notas")), guardar = $("button", tarjeta("Notas"));
        nota.value = "  Cambié el agua  "; nota.dispatchEvent(new Event("input"));
        guardar.click(); guardar.click();
        assert(pedidos.length === 1 && guardar.disabled, "solapó notas");
        assert(pedidos[0].method === "POST" && pedidos[0].headers["Content-Type"] === "application/json" && pedidos[0].body === JSON.stringify({text: "Cambié el agua"}), "contrato de nota: " + pedidos[0].body);
        responder(new Response('{"ok":true}', {status: 200}));
        await until(() => $$(".toast").some((t) => t.textContent === "Nota guardada"), "el toast de nota");
        assert(nota.value === "" && guardar.disabled, "no limpió el borrador enviado");
      } finally { window.fetch = f0; delete drafts.nota; }
    });
  });

  await test("notas: se leen en la tarjeta con fecha, fase y día; las viejas plegadas; guardar refresca", async () => {
    const base = 1790700000;
    let notas = [1, 2, 3, 4, 5].map((i) => ({epoch: base - i * 3600, text: "nota " + i + (i === 1 ? "\nsegunda línea" : ""), actor: i === 2 ? "bot" : "web",
      phase: "vege", phase_day: 12, cycle_day: 40}));
    notas.push({epoch: null, text: "sin hora", actor: "web", phase: "", phase_day: null, cycle_day: null});
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/notes") ? Promise.resolve(new Response(JSON.stringify({notes: notas, capacity: 50})))
      : String(u).endsWith("/cp/api/note") ? Promise.resolve(new Response('{"ok":true}')) : f0(u, o);
    try {
      await conEstado(() => {}, async () => {
        const card = () => tarjeta("Notas");
        await until(() => $$(".notas-lista > ul > li", card()).length === 3, "las 3 notas recientes");
        const primera = $(".notas-lista > ul > li", card());
        assert($(".nota-texto", primera).textContent === "nota 1\nsegunda línea", "el texto de la nota con su salto de línea");
        const meta = $("small", primera).textContent;
        assert(meta.includes(nombreFase("vege") + ", día 12") && meta.includes("ciclo día 40") && !meta.includes("web"), "la meta de la nota: " + meta);
        assert($$(".notas-lista > ul > li small", card())[1].textContent.endsWith(" · bot"), "quién la escribió si no fue la web");
        const plegadas = $(".notas-lista details", card());
        assert(plegadas && !plegadas.open && plegadas.textContent.includes("(3)"), "las anteriores plegadas");
        assert($$("li small", plegadas).some((s) => s.textContent.startsWith("sin hora")), "una nota sin hora no inventa fecha");
        notas = [{epoch: base, text: "recién", actor: "web", phase: "vege", phase_day: 12, cycle_day: 40}, ...notas];
        const nota = $("textarea", card());
        nota.value = "recién"; nota.dispatchEvent(new Event("input")); $("button", card()).click();
        await until(() => $(".notas-lista .nota-texto", card())?.textContent === "recién", "la lista refrescada después de guardar");
      });
    } finally { window.fetch = f0; delete drafts.nota; }
  });

  await test("tiempo real: falla al guardar nota conserva texto y permite reintentar", async () => {
    await conEstado(() => {}, async () => {
      const f0 = window.fetch;
      window.fetch = (u, o) => String(u).endsWith("/cp/api/note")
        ? Promise.resolve(new Response('{"error":"No se pudo guardar la nota"}', {status: 503})) : f0(u, o);
      try {
        const nota = $("textarea", tarjeta("Notas")), guardar = $("button", tarjeta("Notas"));
        nota.value = "Revisar clima"; nota.dispatchEvent(new Event("input")); guardar.click();
        await until(() => $$(".toast").some((t) => t.textContent === "No se pudo guardar la nota"), "el toast de error");
        assert(nota.value === "Revisar clima" && !guardar.disabled, "perdió la nota o bloqueó el reintento");
      } finally { window.fetch = f0; delete drafts.nota; }
    });
  });

  await test("gráficos: el foco de teclado sobre un tramo sobrevive al refresco de 2 s", async () => {
    await conHistoria((p) => { const r = completa(p); r.body.events = [[p.to - 3000, "potencia/deshumidificador", "off", "controlador:hr (in_band)"],
      [p.to - 7000, "potencia/deshumidificador", "on", "controlador:hr (demand)"]]; return r; }, async () => {
      await hastaGrafico(2);
      await elegirEventos(["potencia/deshumidificador"]);
      const el = await until(() => $(".tramo", carril("potencia/deshumidificador")) || $(".marca", carril("potencia/deshumidificador")), "un tramo o marca en Órdenes enviadas");
      assert($(".gu-titulo", carril("potencia/deshumidificador")).textContent.includes("orden enviada"), "el fixture no muestra órdenes enviadas");
      el.focus();
      await sleep(2600);  // el estado llega cada 2 s y dibujar() rehace el SVG entero
      // dibujar() rehace el nodo en cada refresco: el foco tiene que volver al mismo tramo (misma etiqueta), no al nodo viejo.
      const act = document.activeElement;
      assert(!el.isConnected && act && act !== document.body && act.closest('g.carril-u[data-evento="potencia/deshumidificador"]') &&
        act.getAttribute("aria-label") === el.getAttribute("aria-label") && act.dataset.desde === el.dataset.desde && act.dataset.epoch === el.dataset.epoch, "el foco se perdió a los 2,6\u00a0s (ahora en " + (act?.tagName || "nada") + ")");
    });
  });

  await test("gráficos: el tramo de estado desconocido conserva el foco cuando la historia se vuelve a pedir", async () => {
    const hora = performance.now.bind(performance);
    let n = 0;
    await conHistoria((p) => { const r = completa(p); r.body.from += 60 * n++; r.body.events = [[p.to - 3000, "potencia/deshumidificador", "off", "controlador:hr (in_band)"]]; return r; }, async (pedidos) => {
      await hastaGrafico(2);
      await elegirEventos(["potencia/deshumidificador"]);
      const el = await until(() => $(".tramo[data-desconocido]", carril("potencia/deshumidificador")), "un tramo de estado desconocido");
      const desde = Number(el.dataset.desde);
      const texto = el.getAttribute("aria-label");
      el.focus();
      performance.now = () => hora() + 61000;  // la historia se vuelve a pedir pasados 60 s
      try {
        await until(() => pedidos.length >= 2, "que se vuelva a pedir la historia", 8000);
        await sleep(300);
        const act = document.activeElement;
        assert(!el.isConnected && act && act.closest('g.carril-u[data-evento="potencia/deshumidificador"]') &&
          act.dataset.desconocido === "1" && Number(act.dataset.desde) > desde && act.getAttribute("aria-label") === texto, "el foco del tramo desconocido se perdió al refrescar la historia (ahora en " + (act?.tagName || "nada") + ")");
      } finally { delete performance.now; }
    });
  });

  await test("gráficos: si la hora llega después del primer render, el historial se dibuja sin recargar", async () => {
    let conHora = false;
    await conHistoria(completa, async (pedidos) => {
      await until(() => /todavía no tiene la hora/i.test($("#app").innerText), "el mensaje de que falta la hora");
      await sleep(2300);  // pasa al menos un ciclo de Estado con la hora inválida: sin hora no se pide el historial
      assert(pedidos.length === 0, "pidió historial sin hora (" + pedidos.length + " pedidos)");
      conHora = true;
      await hastaGrafico(2);
      assert(pedidos.length >= 1, "dibujó sin pedir el historial");
    }, "graficos", {state: (st) => conHora ? st : {...st, time: {valid: false}}});
  });

  const bodyFijoA2 = (p, extra = {}) => {
    const bucket_s = Math.max(60, Math.ceil((p.to - p.from) / 360));
    const series = {
      "clima/temp": [[p.from, 25, 25, 25, 1, 1, 60, 1, 0]],
      "clima/rh": [[p.from, 55, 55, 55, 1, 1, 60, 1, 0]],
      "clima/vpd": [[p.from, 1.2, 1.2, 1.2, 1, 1, 60, 1, 0]]
    };
    const selection_stats = {
      "clima/temp": {avg: 25, min: 25, max: 25, n: 1, samples: 1,
        coverage_s: 60, weight: 1, derived_samples: 0},
      "clima/rh": {avg: 55, min: 55, max: 55, n: 1, samples: 1,
        coverage_s: 60, weight: 1, derived_samples: 0},
      "clima/vpd": {avg: 1.2, min: 1.2, max: 1.2, n: 1, samples: 1,
        coverage_s: 60, weight: 1, derived_samples: 0}
    };
    return {range_mode: "explicit-v1", from: p.from, to: p.to, bucket_s,
      events: [], contexts: [], series, selection_stats, ...extra};
  };

  const bodyCruceA2 = (p) => {
    const bucket_s = Math.ceil((p.to - p.from) / 360);
    const tupleEpoch = p.from;
    return {
      range_mode: "explicit-v1", from: p.from, to: p.to, bucket_s,
      events: [], contexts: [],
      series: {"clima/temp": [[tupleEpoch, 25, 25, 25, 1, 1, 2, 1, 0]]},
      selection_stats: {"clima/temp": {avg: 25, min: 25, max: 25, n: 1,
        samples: 1, coverage_s: 60, weight: 1, derived_samples: 0}}
    };
  };

  const validarFixtureCruceA2 = (p, body, sourceEpoch) => {
    const span = p.to - p.from;
    const bucket = body.bucket_s;
    const row = body.series["clima/temp"][0];
    const tupleEpoch = row[0];
    const minuteEnd = sourceEpoch + 60;
    const firstIntervalEnd = p.from + bucket;
    const tupleCoverage = Math.max(0,
      Math.min(minuteEnd, firstIntervalEnd, p.to) - Math.max(sourceEpoch, p.from));
    const globalCoverage = Math.min(minuteEnd, p.to) - Math.max(sourceEpoch, p.from);
    const tupleIndex = Math.floor((tupleEpoch - p.from) / bucket);
    const tupleCoverageSum = Object.values(body.series).flat()
      .reduce((sum, tuple) => sum + tuple[6], 0);
    assert(span === 367 * 60 && bucket === Math.ceil(span / 360) && bucket === 62,
      "el fixture no representa el rango/resolución calculados");
    assert(tupleEpoch === p.from + tupleIndex * bucket && tupleIndex === 0,
      "epoch de la tupla no es el inicio público del bucket 0");
    assert(tupleEpoch === p.from,
      "la primera tupla no exporta el inicio del primer bucket");
    assert(sourceEpoch >= p.from && sourceEpoch < p.to && sourceEpoch % 60 === 0,
      "la muestra fuente no representa un minuto UTC dentro de bounds");
    assert(Math.floor((sourceEpoch - p.from) / bucket) === 0 &&
      Math.floor((minuteEnd - 1 - p.from) / bucket) === 1,
      "el minuto no cruza del intervalo con fila a un intervalo vacío");
    assert(row.length === 9 && row[6] === tupleCoverage && tupleCoverage === 2,
      "coverage_s de la tupla no coincide con los 2\u00a0s recortados en su intervalo");
    assert(globalCoverage === 60 && body.selection_stats["clima/temp"].coverage_s === globalCoverage &&
      globalCoverage > tupleCoverageSum,
      "selection_stats no conserva la cobertura global de 60\u00a0s sobre una tupla de 2\u00a0s");
  };

  const fechaMasterA2 = (epoch, offset) =>
    new Date((epoch + offset) * 1000).toISOString().slice(0, 16);

  const offsetMasterA2 = (time) => {
    const match = /^(\d+)-(\d+)-(\d+) (\d+):(\d+)/.exec(time.local || "");
    return match
      ? Math.round((Date.UTC(match[1], match[2] - 1, match[3], match[4], match[5]) /
        1000 - time.epoch) / 900) * 900
      : 0;
  };

  const boundsA2 = (time, duration = 3600) => {
    const to = Math.floor(time.epoch / 60) * 60 - 60;
    return {from: to - duration, to, offset: offsetMasterA2(time)};
  };

  const aplicarBoundsA2 = async (bounds) => {
    const desde = $("[data-history-from]"), hasta = $("[data-history-to]");
    desde.value = fechaMasterA2(bounds.from, bounds.offset);
    hasta.value = fechaMasterA2(bounds.to, bounds.offset);
    await clic($("[data-apply-history-range]"));
  };

  await test("cargar una vista relativa después de un intervalo fijo sale del modo fijo", () => conVistas(async () => {
    const st = await get("state"), room = st.room || "cuarto";
    const key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const anterior = localStorage.getItem(key), fijoAnterior = graficosApp.sesion.intervalo;
    const cursorAnterior = graficosApp.sesion.cursor, horasAnteriores = graficosApp.sesion.horas, estadoMs = STATE_MS;
    const vista = {id: "m6-a2-relativa-tras-fija", nombre: "Vista relativa", variable: "temp",
      keys: ["clima/temp", "clima/rh"], hours: 6};
    localStorage.setItem(key, JSON.stringify({vistas: [vista]}));
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = null; graficosApp.sesion.horas = 24; STATE_MS = 60000;
    try {
      await conHistoria((p) => p.explicit ? {body: {...base(p), events: [], series: {
        "clima/temp": [[p.from, 24]], "clima/rh": [[p.from, 55]]}}} : completa(p), async (pedidos, master) => {
        await hastaGrafico(2);
        const bounds = boundsA2(master.time, 120);
        const antesFijo = pedidos.length;
        await aplicarBoundsA2(bounds);
        await until(() => pedidos.length === antesFijo + 1 && pedidos.at(-1).explicit,
          "confirmación del intervalo fijo inicial");
        assert(graficosApp.sesion.intervalo && graficosApp.sesion.intervalo.from === bounds.from,
          "el fixture no dejó activo el intervalo fijo antes de cargar la vista");

        const selector = $("select[aria-label='Vistas guardadas']");
        selector.value = vista.id;
        const antesVista = pedidos.length;
        await clic($$("button", $("#app")).find((b) => b.textContent === "Cargar vista"));
        await until(() => pedidos.length > antesVista, "consulta posterior a cargar la vista");
        const request = pedidos.at(-1);
        assert(request.hours === vista.hours && !request.explicit && graficosApp.sesion.intervalo === null,
          "cargar la vista no volvió al rango relativo: " + JSON.stringify(request));
      });
    } finally {
      if (anterior === null) localStorage.removeItem(key); else localStorage.setItem(key, anterior);
      graficosApp.sesion.intervalo = fijoAnterior; graficosApp.sesion.cursor = cursorAnterior;
      graficosApp.sesion.horas = horasAnteriores; STATE_MS = estadoMs;
      await abrir("estado");
    }
  }));

  await test("el intervalo confirmado comparte cursor y resume cobertura exacta", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = null;
    try {
      await conHistoria((p) => p.explicit ? {body: bodyCruceA2(p)} : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const antes = pedidos.length, bounds = boundsA2(st.time, 367 * 60);
        const fixture = bodyCruceA2(bounds);
        validarFixtureCruceA2(bounds, fixture, bounds.from + 60);
        await aplicarBoundsA2(bounds);
        await until(() => pedidos.length === antes + 1 && pedidos.at(-1).explicit &&
          $("[data-fixed-range-badge]")?.dataset.from === String(bounds.from), "consulta explícita confirmada");
        const query = pedidos.at(-1);
        assert(query.from === bounds.from && query.to === bounds.to && query.hours === null && query.stats === "1",
          "bounds explícitos incorrectos");
        assert(fixture.series["clima/temp"][0][6] === 2 && fixture.selection_stats["clima/temp"].coverage_s === 60,
          "el fixture inventó cobertura por tupla o perdió la cobertura global");
        const svg = $("svg.grafico-u"), rect = svg.getBoundingClientRect();
        svg.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1,
          clientX: rect.left + Number($(".gu-pista", svg).getAttribute("x")) * rect.width / Number(svg.getAttribute("width")), clientY: rect.top + 30}));
        svg.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1}));
        assert(graficosApp.sesion.cursor === bounds.from, "el cursor no comenzó en el payload confirmado");
        const count = pedidos.length;
        svg.focus();
        const derecha = new KeyboardEvent("keydown", {key: "ArrowRight", bubbles: true, cancelable: true});
        svg.dispatchEvent(derecha);
        assert(derecha.defaultPrevented && graficosApp.sesion.cursor === bounds.from + 62,
          "ArrowRight no avanzó un intervalo completo");
        assert(pedidos.length === count, "mover el cursor consultó el backend");
        const faltas = [], verificar = (cond, msg) => { if (!cond) faltas.push(msg); };
        verificar($('[data-valor-serie="clima/temp"]', franja("temp")).textContent === "—" &&
          $$('.gu-punto-cursor[visibility="visible"]', franja("temp")).length === 0,
          "se usó el punto vecino para llenar el hueco");
        const linea = $("path.gu-cursor", svg);
        assert(linea.getAttribute("visibility") === "visible" &&
          (linea.getAttribute("d").match(/M/g) || []).length === franjas().length + $$("g.carril-u", svg).length,
          "el cursor no comparte el epoch entre todas las franjas y carriles");
        const izquierda = new KeyboardEvent("keydown", {key: "ArrowLeft", bubbles: true, cancelable: true});
        svg.dispatchEvent(izquierda);
        assert(izquierda.defaultPrevented && graficosApp.sesion.cursor === bounds.from,
          "ArrowLeft no volvió un intervalo y respetó el inicio");
        assert(pedidos.length === count, "las flechas del cursor consultaron el backend");
        assert(!$$("circle.gu-suelto title", svg).some((t) => t.textContent.includes("última lectura")),
          "una lectura viva entró en la selección histórica fija");
        // El diseño nuevo quitó estos consumidores. Se conserva su contrato: no convertir su ausencia en verde.
        const resumen = $("[data-selection-summary]"), compacto = $("[data-history-compact-summary]");
        const inspector = $("[data-history-inspector]"), detalles = $("[data-inspection-details]");
        verificar(resumen?.dataset.from === String(bounds.from) && resumen?.textContent.includes("con datos 1\u00a0min"),
          "falta el resumen de los 60\u00a0s de coverage global del Master");
        verificar(inspector && !inspector.open, "falta el inspector plegado por defecto");
        verificar(detalles && !detalles.open, "faltan conteos y huecos plegados por defecto");
        const textoCompacto = compacto?.textContent || "";
        verificar(textoCompacto.includes("Un promedio cada 1\u00a0min") && textoCompacto.includes("tiempo con datos") &&
          textoCompacto.includes("Temperatura 1\u00a0min") && textoCompacto.includes("Humedad sin datos"),
          "falta resolución y cobertura publicada por señal");
        verificar(resumen && !resumen.textContent.includes("filas fuente"), "falta el resumen sin conteos detallados por defecto");
        if (inspector) inspector.open = true;
        verificar($('[data-selection-gaps="clima/temp"]')?.textContent.includes("intervalos sin datos"),
          "faltan los intervalos vacíos en el detalle");
        assert(faltas.length === 0, faltas.join("; "));
      });
    } finally { graficosApp.sesion.intervalo = fijoAnterior; graficosApp.sesion.cursor = cursorAnterior; }
  });

  await test("bounds incorrectos descartan el intervalo solicitado", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const intervaloEstado = STATE_MS, hora = performance.now.bind(performance);
    let fallas = 0;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    STATE_MS = 60;
    try {
      await conHistoria((p) => p.explicit
        ? fallas++ === 0
          ? {body: {...bodyFijoA2(p), to: p.to - 60}}
          : fallas === 2
            ? {status: 500, body: {error: "historial temporalmente caído"}}
            : {body: bodyFijoA2(p)}
        : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const bounds = boundsA2(st.time, 120), previas = pedidos.length;
        await aplicarBoundsA2(bounds);
        await until(() => /bounds|intervalo fijo/i.test($("[data-range-status]").textContent),
          "rechazo de bounds");
        assert($("[data-range-status]").textContent.includes("sin respuesta confirmada"),
          "el estado presentó como aceptado un rango rechazado");
        assert($("[data-range-status]").textContent.includes("se conservaron los límites") &&
          $("[data-range-status]").textContent.includes("Aplicar para reintentar"),
          "el rechazo no explicó que conserva bounds y permite reintentar");
        assert(!$("svg.grafico-u") && $("[data-fixed-range-badge]").hidden &&
          !$("[data-fixed-range-badge]").dataset.from && $("[data-history-export]").disabled,
          "quedaron visibles datos del rango anterior");
        assert(pedidos.length === previas + 1 && pedidos.at(-1).explicit,
          "la primera selección no hizo una sola consulta explícita");
        assert($("[data-history-from]").value === fechaMasterA2(bounds.from, bounds.offset) &&
          $("[data-history-to]").value === fechaMasterA2(bounds.to, bounds.offset),
          "el rechazo borró los límites solicitados");

        performance.now = () => hora() + 61000;
        const trasRechazo = pedidos.length;
        await sleep(240);
        assert(pedidos.length === trasRechazo && pedidos.every((p, i) => i < previas || p.explicit),
          "el polling salió solo del modo fijo o pidió una ventana relativa tras el rechazo");

        await clic($("[data-apply-history-range]"));
        await until(() => pedidos.length === trasRechazo + 1 && pedidos.at(-1).explicit,
          "reintento explícito después del rechazo");
        await until(() => /sin respuesta confirmada/i.test($("[data-range-status]").textContent) &&
          $("[data-range-status]").textContent.includes("historial temporalmente caído"),
          "error HTTP 500 del reintento");
        assert($("[data-history-from]").value === fechaMasterA2(bounds.from, bounds.offset) &&
          $("[data-history-to]").value === fechaMasterA2(bounds.to, bounds.offset),
          "el error HTTP 500 borró los límites solicitados");
        const tras500 = pedidos.length;
        await sleep(180);
        assert(pedidos.length === tras500 && pedidos.every((p, i) => i < previas || p.explicit),
          "el polling salió solo del modo fijo después del error HTTP 500");

        await clic($("[data-apply-history-range]"));
        await until(() => pedidos.length === tras500 + 1 && pedidos.at(-1).explicit &&
          $("[data-range-status]").textContent.includes("Mostrando del"),
          "reintento aplicado y confirmado");
        const antesVolver = pedidos.length;
        await clic($("[data-live-history-range]"));
        await until(() => pedidos.length === antesVolver + 1 && !pedidos.at(-1).explicit,
          "salida explícita a rango relativo");
      });
    } finally {
      delete performance.now;
      STATE_MS = intervaloEstado;
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
    }
  });

  await test("un ACK ausente no conserva el rango como aceptado", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    try {
      await conHistoria((p) => p.explicit
        ? {body: {...bodyFijoA2(p), range_mode: undefined}}
        : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        await aplicarBoundsA2(boundsA2(st.time, 120));
        await until(() => /sin respuesta confirmada/i.test($("[data-range-status]").textContent),
          "rechazo sin range_mode");
        assert(!$("svg.grafico-u") && $("[data-fixed-range-badge]").hidden &&
          !$("[data-fixed-range-badge]").dataset.from && $("[data-history-export]").disabled,
          "se mostró información antes del ACK explícito");
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
    }
  });

  await test("Enter aplica una vez y descarta una respuesta A cuando B llegó después", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const respuestas = [];
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    try {
      await conHistoria((p) => p.explicit
        ? {promise: new Promise((resolve) => respuestas.push({p, resolve}))}
        : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const baseCount = pedidos.length, offset = offsetMasterA2(st.time);
        const aTo = Math.floor(st.time.epoch / 60) * 60 - 600;
        const a = {from: aTo - 600, to: aTo, offset};
        const bTo = aTo + 300;
        const b = {from: bTo - 300, to: bTo, offset};
        await aplicarBoundsA2(a);
        await until(() => respuestas.length === 1, "A pendiente");

        const desde = $("[data-history-from]"), hasta = $("[data-history-to]");
        desde.value = fechaMasterA2(b.from, offset);
        hasta.value = fechaMasterA2(b.to, offset);
        hasta.dispatchEvent(new KeyboardEvent("keydown", {key: "Enter", bubbles: true}));
        await until(() => respuestas.length === 2, "B enviado con Enter");
        assert(pedidos.length === baseCount + 2,
          "Enter no creó exactamente una segunda consulta");

        respuestas[1].resolve({body: bodyFijoA2(respuestas[1].p)});
        await until(() => $("[data-fixed-range-badge]")?.dataset.from === String(b.from),
          "B confirmado");
        respuestas[0].resolve({body: bodyFijoA2(respuestas[0].p)});
        await new Promise((resolve) => setTimeout(resolve, 0));
        assert($("[data-fixed-range-badge]").dataset.from === String(b.from) &&
          $("[data-fixed-range-badge]").dataset.to === String(b.to),
          "la respuesta A tardía reemplazó el intervalo B");
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
    }
  });

  await test("el catálogo histórico se consulta solo con acción y bounds explícitos", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const catalogoAnterior = graficosApp.sesion.catalogo;
    let llamadas = 0, recibido;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    graficosApp.sesion.catalogo = null;
    try {
      await conHistoria((p) => p.explicit
        ? {body: bodyFijoA2(p)} : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const bounds = boundsA2(st.time, 600);
        await aplicarBoundsA2(bounds);
        await until(() => pedidos.some((p) => p.explicit), "historial explícito");
        assert(llamadas === 0, "se consultó el catálogo automáticamente");
        const boton = $$("#app button").find((b) =>
          /Consultar sensores históricos|Actualizar sensores históricos/.test(b.textContent));
        await clic(boton);
        await until(() => llamadas === 1, "consulta explícita de catálogo");
        assert(recibido.from === bounds.from && recibido.to === bounds.to,
          "el catálogo ignoró el intervalo fijo");
      }, "graficos", {
        "data?from/to": (state, url) => {
          llamadas++;
          recibido = {from: Number(url.searchParams.get("from")),
            to: Number(url.searchParams.get("to"))};
          return {range_mode: "explicit-v1", ...recibido, keys: ["archivo-viejo/temp"]};
        }
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
      graficosApp.sesion.catalogo = catalogoAnterior;
    }
  });

  await test("un catálogo A tardío no invalida el historial B", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const catalogoAnterior = graficosApp.sesion.catalogo;
    let resolverCatalogo, boundsCatalogo, llamadas = 0;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    graficosApp.sesion.catalogo = null;
    try {
      await conHistoria((p) => p.explicit
        ? {body: bodyFijoA2(p)} : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const offset = offsetMasterA2(st.time);
        const ahora = Math.floor(st.time.epoch / 60) * 60;
        const a = {from: ahora - 1200, to: ahora - 600, offset};
        const b = {from: ahora - 300, to: ahora - 60, offset};
        await aplicarBoundsA2(a);
        await until(() => $("[data-fixed-range-badge]")?.dataset.from === String(a.from),
          "A confirmado");
        const boton = $$("#app button").find((item) =>
          /Consultar sensores históricos|Actualizar sensores históricos/.test(item.textContent));
        await clic(boton);
        await until(() => llamadas === 1, "catálogo A pendiente");

        await aplicarBoundsA2(b);
        await until(() => $("[data-fixed-range-badge]")?.dataset.from === String(b.from),
          "B confirmado");
        const solicitudesAntes = pedidos.length;
        resolverCatalogo({range_mode: "explicit-v1", ...boundsCatalogo, keys: []});
        await new Promise((resolve) => setTimeout(resolve, 0));
        assert($("[data-fixed-range-badge]").dataset.from === String(b.from) &&
          $("[data-fixed-range-badge]").dataset.to === String(b.to),
          "el catálogo A restauró el intervalo anterior");
        assert(pedidos.length === solicitudesAntes,
          "el catálogo tardío ejecutó go() y volvió a consultar historial");
      }, "graficos", {
        "data?from/to": (state, url) => {
          llamadas++;
          boundsCatalogo = {from: Number(url.searchParams.get("from")),
            to: Number(url.searchParams.get("to"))};
          return new Promise((resolve) => { resolverCatalogo = resolve; });
        }
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
      graficosApp.sesion.catalogo = catalogoAnterior;
    }
  });

  await test("el cursor inspecciona payload relativo y el click en serie lo comparte", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor, horasAnteriores = graficosApp.sesion.horas;
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = 0; graficosApp.sesion.horas = 24;
    let responder6h = null, consulta6h = null;
    try {
      // El estado vuelve siempre con la hora de la consulta: en el rango relativo el gráfico estira «to» hasta la hora
      // viva, y si el segundo cambiaba entre la lectura de conHistoria y la de la pantalla, el cursor se pegaba ahí.
      await conHistoria((p) => p.hours === 6 ? {promise: new Promise((resolve) => {
        consulta6h = p; responder6h = () => resolve({body: completa(p).body});
      })} : completa(p), async (pedidos) => {
        await hastaGrafico(2);
        await clic(chipSenal("clima/vpd"));
        await hastaGrafico(3);
        clearInterval(timer); timer = null;  // un refresco en el medio trae otro «to» y el cursor se pega a ese, no al de bounds
        const inicial = pedidos.length, bounds = pedidos.at(-1), svg = $("svg.grafico-u");
        const faltas = [], verificar = (cond, msg) => { if (!cond) faltas.push(msg); };
        // Un cursor de otra ventana no dice nada de esta: se borra en vez de pegarse al borde.
        verificar(graficosApp.sesion.cursor === null &&
          $$('.gu-punto-cursor[visibility="visible"]', svg).length === 0,
          "un cursor previo fuera del payload siguió puesto en el rango relativo confirmado");
        const mover = (target, epoch, dibujo = $("svg.grafico-u")) => {
          const rect = dibujo.getBoundingClientRect(), width = Number(dibujo.getAttribute("width"));
          const pista = $(".gu-pista", dibujo), ML = Number(pista.getAttribute("x")), PW = Number(pista.getAttribute("width"));
          const x = ML + PW * (epoch - bounds.from) / (bounds.to - bounds.from);
          target.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1,
            clientX: rect.left + x * rect.width / width, clientY: rect.top + 40}));
          dibujo.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1}));
        };
        mover(svg, bounds.from - 60);
        assert(graficosApp.sesion.cursor === bounds.from, "el cursor relativo no respeta el límite inferior del payload");
        mover(svg, bounds.to + 60);
        assert(graficosApp.sesion.cursor === bounds.to, "el cursor relativo no respeta el límite superior del payload");
        mover(svg, bounds.from + 60);
        assert(graficosApp.sesion.cursor === bounds.from + 60 && pedidos.length === inicial,
          "mover el cursor relativo consultó el backend o perdió el epoch");
        assert($$('.gu-punto-cursor[visibility="visible"]', svg).length === 3 &&
          ($("path.gu-cursor", svg).getAttribute("d").match(/M/g) || []).length === franjas().length + $$("g.carril-u", svg).length,
          "el cursor relativo no se comparte entre franjas y carriles");
        const linea = $('path.gu-linea[data-serie="clima/temp"]', franja("temp"));
        mover(linea, Math.round((bounds.from + bounds.to) / 2));
        assert(graficosApp.sesion.cursor > bounds.from + 60, "el toque sobre la serie no movió el cursor común");
        assert(pedidos.length === inicial, "el toque en la serie consultó o hizo zoom");
        verificar($("[data-selection-summary]")?.textContent.includes("sin la lectura en vivo"),
          "falta el resumen que identifica la inspección del payload relativo aceptado sin lectura viva");
        const cantidadInicial = pedidos.length;
        await clic($$("#app .rangos button").find((boton) => boton.textContent.trim() === "6\u00a0h"));
        await until(() => pedidos.length === cantidadInicial + 1 && pedidos.at(-1).hours === 6 && responder6h,
          "consulta relativa de seis horas pendiente");
        assert(!$("svg.grafico-u") && !$("path.gu-cursor") && !$("[data-history-compact-summary]") &&
          !$("[data-selection-summary]")?.dataset.from && $("[data-history-export]").disabled && $("[data-history-pending]"),
          "durante la consulta de seis horas siguió visible el resumen, gráfico o cursor de la respuesta anterior");
        const nuevaConsulta = consulta6h;
        responder6h();
        await until(() => $("svg.grafico-u") && !$("[data-history-export]").disabled && !$("[data-history-pending]"),
          "ACK del nuevo rango relativo de seis horas");
        const nuevo = $("svg.grafico-u"), rect = nuevo.getBoundingClientRect(), width = Number(nuevo.getAttribute("width"));
        nuevo.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1,
          clientX: rect.left, clientY: rect.top + 40}));
        nuevo.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1}));
        assert(graficosApp.sesion.cursor === nuevaConsulta.from, "el ACK no reemplazó el límite inferior del cursor");
        nuevo.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1,
          clientX: rect.left + rect.width, clientY: rect.top + 40}));
        nuevo.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1}));
        assert(graficosApp.sesion.cursor === nuevaConsulta.to && pedidos.length === cantidadInicial + 1,
          "el ACK no reemplazó el límite superior o mover el cursor hizo otra consulta");
        verificar($("[data-selection-summary]")?.dataset.from === String(nuevaConsulta.from) &&
          $("[data-selection-summary]")?.dataset.to === String(nuevaConsulta.to) &&
          $("[data-selection-summary]")?.textContent.includes("sin la lectura en vivo"),
          "falta el resumen del ACK con los bounds nuevos y sin lectura viva");
        assert(faltas.length === 0, faltas.join("; "));
      }, "graficos", {state: (st) => st});
    } finally { graficosApp.sesion.intervalo = fijoAnterior; graficosApp.sesion.cursor = cursorAnterior; graficosApp.sesion.horas = horasAnteriores; }
  });

  await test("sin clima se puede fijar el intervalo e inspeccionar eventos con teclado", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const catalogoAnterior = graficosApp.sesion.catalogo;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    graficosApp.sesion.catalogo = [];
    try {
      await conHistoria((p) => p.explicit
        ? {body: bodyFijoA2(p, {series: {}, selection_stats: {},
          events: [[p.from + 150, "potencia/deshumidificador", "on", "manual", "command", null]]})}
        : completa(p), async (pedidos, st) => {
        await until(() => $("[data-exploration]"), "Exploración sin clima");
        assert(franjas().length === 0, "el fixture mantuvo franjas de clima activas");
        const bounds = boundsA2(st.time, 600);
        await aplicarBoundsA2(bounds);
        await until(() => pedidos.some((p) => p.explicit) &&
          $("[data-fixed-range-badge]")?.dataset.from === String(bounds.from), "historial fijo sin clima confirmado");
        await elegirEventos(["potencia/deshumidificador"]);
        const tramo = await until(() => $('.tramo:not([data-desconocido])', carril("potencia/deshumidificador")), "evento binario histórico");
        const eventoEpoch = Number(tramo.dataset.desde);
        assert(eventoEpoch % 60 === 30, "el fixture no ubica el evento en el segundo :30");
        tramo.focus();
        const enter = new KeyboardEvent("keydown", {key: "Enter", bubbles: true, cancelable: true});
        tramo.dispatchEvent(enter);
        await until(() => graficosApp.sesion.cursor === eventoEpoch, "cursor colocado en el evento");
        assert(enter.defaultPrevented && $("path.gu-cursor").getAttribute("visibility") === "visible" &&
          $("#grafico-detalle").textContent === tramo.getAttribute("aria-label") && franjas().length === 0,
          "el cursor o detalle del evento quedó oculto sin puntos de clima");
        const horaExacta = new Date((eventoEpoch + bounds.offset) * 1000).toISOString().slice(11, 19);
        assert($(".gu-chip-texto").textContent.includes(horaExacta) || $("#grafico-detalle").textContent.includes(horaExacta),
          "el cursor y el detalle truncaron los segundos exactos del evento (:30)");
      }, "graficos", {
        state: (state) => ({...state,
          sensors: (state.sensors || []).filter((sensor) =>
            !["temp", "rh", "vpd", "co2", "lux"].includes(variableDe(sensor.key)))}),
        data: (state, url) => url.searchParams.has("key") ? {samples: []} : {keys: []}
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
      graficosApp.sesion.catalogo = catalogoAnterior;
    }
  });

  await test("el offset de entrada no cambia al refrescar el Master y Lecturas conserva su huso", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor;
    const catalogoAnterior = graficosApp.sesion.catalogo, intervaloEstado = STATE_MS;
    let masterState, consultasEstado = 0;
    graficosApp.sesion.intervalo = null;
    graficosApp.sesion.cursor = null;
    graficosApp.sesion.catalogo = null;
    STATE_MS = 60;
    try {
      await conHistoria((p) => p.explicit
        ? {body: bodyFijoA2(p, {contexts: [{at: p.from, utc_offset_s: 0,
          phase: {name: "vege", lights_on: "00:00", light_minutes: 1440}, controllers: []}]})}
        : completa(p), async (pedidos, st) => {
        await hastaGrafico(2);
        const bounds = boundsA2(st.time, 120);
        await aplicarBoundsA2(bounds);
        await until(() => $("[data-fixed-range-badge]")?.dataset.from === String(bounds.from),
          "intervalo con contexto horario");
        assert($(".grafico .leyenda-u").textContent.includes("Horas: UTC+00:00"),
          "el gráfico fijo no usó el offset histórico del contexto");
        const svg = $("svg.grafico-u"), rect = svg.getBoundingClientRect();
        svg.dispatchEvent(new PointerEvent("pointerdown", {bubbles: true, pointerId: 1,
          clientX: rect.left + Number($(".gu-pista", svg).getAttribute("x")) * rect.width / Number(svg.getAttribute("width")), clientY: rect.top + 30}));
        svg.dispatchEvent(new PointerEvent("pointerup", {bubbles: true, pointerId: 1}));
        assert(graficosApp.sesion.cursor === bounds.from && $(".gu-chip-texto", svg).textContent === graficosApp.utilidades.horaRango(bounds.from, 0, bounds),
          "el cursor no usó el mismo offset histórico del eje");

        const previas = consultasEstado;
        masterState.time.epoch += 3600;
        masterState.time.local = fechaMasterA2(masterState.time.epoch,
          bounds.offset + 3600).replace("T", " ");
        await until(() => consultasEstado > previas, "refresh del estado Master");
        const count = pedidos.length;
        await clic($("[data-apply-history-range]"));
        await until(() => pedidos.length === count + 1, "reaplicación con reloj actualizado");
        assert(pedidos.at(-1).from === bounds.from && pedidos.at(-1).to === bounds.to,
          "la fecha escrita cambió de epoch al actualizar el offset del Master");

        const epochHastaVolver = Math.floor(masterState.time.epoch / 60) * 60;
        const epochDesdeVolver = epochHastaVolver - graficosApp.sesion.horas * 3600;
        const antesVolver = pedidos.length;
        await clic($("[data-live-history-range]"));
        await until(() => pedidos.length === antesVolver + 1 && !pedidos.at(-1).explicit,
          "Volver con offset Master actualizado");
        const antesApplyVolver = pedidos.length;
        await clic($("[data-apply-history-range]"));
        await until(() => pedidos.length === antesApplyVolver + 1 && pedidos.at(-1).explicit,
          "Apply después de Volver");
        assert(pedidos.at(-1).from === epochDesdeVolver && pedidos.at(-1).to === epochHastaVolver,
          "Volver y Apply no conservaron los epochs al usar el offset fijado al abrir");
      }, "graficos", {
        state: (state) => {
          if (!masterState) masterState = JSON.parse(JSON.stringify(state));
          consultasEstado++;
          return masterState;
        },
        data: (state, url) => url.searchParams.has("key") ? {samples: []} : {keys: ["clima/temp"]}
      });
    } finally {
      graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior;
      graficosApp.sesion.catalogo = catalogoAnterior;
      pintarMenu(pantallaActual);
      STATE_MS = intervaloEstado;
    }
  });

  await test("export usa el mismo payload fijo aceptado sin GET", async () => {
    const f0 = URL.createObjectURL, click0 = HTMLAnchorElement.prototype.click;
    const fijoPrevio = graficosApp.sesion.intervalo, cursorPrevio = graficosApp.sesion.cursor, horasPrevias = graficosApp.sesion.horas;
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = null; graficosApp.sesion.horas = 24;
    let descargado = null, esperado = null;
    URL.createObjectURL = (blob) => { descargado = blob; return "blob:m6-c"; };
    HTMLAnchorElement.prototype.click = function() {};
    try {
      await conHistoria((p) => {
        if (!p.explicit) return completa(p);
        const series = {
          "clima/temp": [[p.from + 60, 24, 23, 25, 1, 1, 60, 1, 0]],
          "clima/rh": [[p.from + 60, 50, 49, 51, 1, 1, 60, 1, 0]],
          "clima/vpd": [[p.from + 60, 1.2, 1.1, 1.3, 1, 1, 60, 1, 0]]
        };
        const events = [[p.from + 60, "evt-c", "on", "fixture", "event", null]];
        const contexts = [{from: p.from, to: p.to, offset_s: -10800, phase: "vege"}];
        const selection_stats = {"clima/temp": {avg: 24, min: 24, max: 24, n: 1, samples: 1,
          coverage_s: 60, weight: 1, derived_samples: 0}};
        esperado = {series, events: [{epoch: events[0][0], id: events[0][1], value: events[0][2],
          cause: events[0][3], source: events[0][4], observed_state: null}], contexts, selection_stats};
        return {body: {range_mode: "explicit-v1", from: p.from, to: p.to, bucket_s: 60,
          events, contexts, series, selection_stats}};
      }, async (pedidos, st) => {
        await hastaGrafico(2); await aplicarBoundsA2(boundsA2(st.time, 420));
        await until(() => !$('[data-history-export]').disabled, "ACK aceptado");
        const antes = pedidos.length;
        graficosApp.redibujar(); graficosApp.redibujar();
        assert(pedidos.length === antes, "dos renders del mismo ACK dispararon consultas extra");
        await clic($('[data-history-export]'));
        assert(pedidos.length === antes, "el export disparó una consulta");
        const payload = JSON.parse(await descargado.text());
        assert(payload.selection.mode === "fixed" && payload.selection.from_epoch_s === graficosApp.sesion.intervalo.from &&
          payload.selection.to_epoch_s === graficosApp.sesion.intervalo.to &&
          JSON.stringify(payload.series.map((x) => [x.key, x.tuples])) === JSON.stringify(Object.entries(esperado.series).sort(([a], [b]) => a.localeCompare(b))),
          "el JSON no preservó epochs y tuplas exactas del payload aceptado");
        assert(JSON.stringify(payload.events) === JSON.stringify(esperado.events) &&
          JSON.stringify(payload.contexts) === JSON.stringify(esperado.contexts) &&
          JSON.stringify(payload.selection_stats) === JSON.stringify(esperado.selection_stats),
          "el JSON alteró eventos, contextos o selection_stats del payload aceptado");
        assert(!("state" in payload) && payload.series.every((serie) => serie.tuples.every((row) => !Array.isArray(row) || row[1] !== 999)),
          "el JSON incorporó la lectura viva de prueba");
      }, "graficos", {
        state: (s) => ({...s, sensors: ["temp", "rh", "vpd"].map((v) =>
          ({key: "clima/" + v, value: v === "temp" ? 999 : 1, age_s: 1}))}),
        data: () => ({keys: ["clima/temp", "clima/rh", "clima/vpd"]})
      });
    } finally {
      URL.createObjectURL = f0; HTMLAnchorElement.prototype.click = click0;
      graficosApp.sesion.intervalo = fijoPrevio; graficosApp.sesion.cursor = cursorPrevio; graficosApp.sesion.horas = horasPrevias;
    }
  });

  await test("export agrupado conserva desconocidos sin inferir unidad o contexto", async () => {
    const p = graficosApp.utilidades.payloadHistoriaAgrupado({from: 100, to: 160, bucket_s: 60,
      series: {"clima/mystery": [[100, 7, null, null, -1, 1, 60, 1, 0]]}, events: [], contexts: []},
      {mode: "fixed", from: 100, to: 160}, "clima", {});
    assert(p && p.series[0].unit === null && p.contexts.length === 0 && p.series[0].tuples[0][0] === 100,
      "se inventó unidad/contexto o se perdió la clave/tupla publicada");
    assert(!("timezone" in p.selection) && !("state" in p), "se agregó zona inferida o estado vivo");
  });

  await test("explícito invalida y polling conserva ACK durante espera/fallo", async () => {
    const fijoAnterior = graficosApp.sesion.intervalo, cursorAnterior = graficosApp.sesion.cursor, horasAnteriores = graficosApp.sesion.horas;
    const ms0 = STATE_MS, now0 = performance.now.bind(performance); let avance = 0;
    const room = (await get("state")).room || "cuarto";
    const key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const previo = localStorage.getItem(key);
    localStorage.setItem(key, JSON.stringify({vistas: []}));
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = null; graficosApp.sesion.horas = 24;
    STATE_MS = 50; performance.now = () => now0() + avance;
    let resolverSeis = null, resolverPoll = null, fase = 0;
    try { await conHistoria((p) => {
      if (p.explicit) return {body: {range_mode: "legacy", from: p.from, to: p.to,
        bucket_s: 60, events: [], contexts: [], series: {}}};
      const body = completa(p).body;
      body.series["clima2/temp"] = body.series["clima/temp"].map((row) => row.slice());
      body.series["clima3/temp"] = body.series["clima/temp"].map((row) => row.slice());
      body.events = [[p.from + 60, "evt-poll", "on", "fixture", "event", null]];
      if (p.hours === 6 && fase === 0) return {promise: new Promise((resolve) => {
        resolverSeis = () => resolve({status: 200, body});
      })};
      if (p.hours === 6 && fase === 1) return {promise: new Promise((resolve) => {
        resolverPoll = () => resolve({status: 500, body: {error: "poll temporalmente caído"}});
      })};
      return {body};
    }, async (pedidos) => {
      await hastaGrafico(2);
      await elegirPuntos(["clima", "clima2"]);
      await until(() => !$('[data-history-export]').disabled &&
        pedidos.at(-1).keys.includes("clima2/temp"), "payload inicial de 24\u00a0h para los dos puntos");
      assert(franja("temp") && !$("[data-delta-card]"), "la selección inicial perdió sus series o muestra el comparador");
      await clic($$('button').find((button) => button.textContent === "6\u00a0h"));
      await until(() => resolverSeis !== null, "request explícito de seis horas en vuelo");
      assert($('[data-history-export]').disabled && $$('[data-history-pending]').length === 1,
        "el cambio explícito no limpió consumidores del ACK anterior");
      resolverSeis();
      await until(() => pedidos.at(-1)?.hours === 6 && !$('[data-history-export]').disabled,
        "ACK relativo de seis horas");
      assert(franja("temp") && !$('[data-history-pending]'),
        "el ACK de seis horas no restauró los consumidores desde la respuesta nueva");
      fase = 1; avance += 61000;
      const franjaAntes = franja("temp");
      await until(() => resolverPoll !== null, "poll diferido de la misma selección");
      assert(!$('[data-history-export]').disabled && franja("temp") === franjaAntes &&
        !$('[data-history-pending]'),
        "el polling deshabilitó o reemplazó consumidores del último ACK");
      resolverPoll();
      await until(() => /Falló la actualización/.test($('[data-selector-status]').textContent), "fallo del polling");
      assert(!$('[data-history-export]').disabled && franja("temp") === franjaAntes,
        "el polling fallido descartó el payload aceptado");
      fase = 2;
      await elegirPuntos(["clima", "clima2", "clima3"]);
      await until(() => pedidos.at(-1)?.hours === 6 && !$('[data-history-export]').disabled &&
        pedidos.at(-1).keys.includes("clima3/temp"), "ACK con tres señales");
      assert(!$("[data-delta-card]"), "reapareció el comparador con tres señales");
      await elegirPuntos(["clima", "clima2"]);
      assert(!$('[data-history-export]').disabled && !graficosApp.sesion.seleccion.keys.includes("clima3/temp") &&
        franja("temp"), "sacar el tercer punto descartó los datos de los dos restantes");
      await aplicarBoundsA2(boundsA2((await get("state")).time, 420));
      await until(() => pedidos.at(-1)?.explicit && $('[data-history-export]').disabled &&
        /sin respuesta confirmada|no confirmó/i.test($('[data-exploration]').textContent), "ACK fijo rechazado");
      assert($('[data-history-export]').disabled, "un ACK fijo incorrecto dejó descargar historial");
    }, "graficos", {data: () => ({keys: ["clima/temp", "clima2/temp", "clima3/temp", "clima/rh", "clima/vpd"]})}); }
    finally {
      delete performance.now; STATE_MS = ms0; graficosApp.sesion.intervalo = fijoAnterior;
      graficosApp.sesion.cursor = cursorAnterior; graficosApp.sesion.horas = horasAnteriores;
      if (previo === null) localStorage.removeItem(key); else localStorage.setItem(key, previo);
    }
  });

  await test("vistas fijas validan bounds, esperan ACK al guardar y mantienen badge", () => conVistas(async () => {
    const key = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent("Sala");
    const fijoPrevio = graficosApp.sesion.intervalo, cursorPrevio = graficosApp.sesion.cursor, horasPrevias = graficosApp.sesion.horas;
    const seleccionPrevia = graficosApp.sesion.seleccion, catalogoPrevio = graficosApp.sesion.catalogo;
    graficosApp.sesion.intervalo = null; graficosApp.sesion.cursor = null; graficosApp.sesion.horas = 24;
    graficosApp.sesion.seleccion = null; graficosApp.sesion.catalogo = null;
    const previo = localStorage.getItem(key), from = 1700000000, to = from + 3600;
    const vistas = {vistas: [
      {id: "fixed-c", nombre: "Fija C", puntos: ["clima", "clima2"], keys: ["clima/temp", "clima2/temp"],
        eventos: ["potencia/deshumidificador"], proyectada: null, hours: 24,
        range: {mode: "fixed", from, to}},
      {id: "invalid-c", nombre: "Fija inválida", puntos: ["clima", "clima2"], keys: ["clima/temp", "clima2/temp"],
        eventos: ["potencia/deshumidificador"], proyectada: null, hours: 24,
        range: {mode: "fixed", from: String(from), to}},  // el master la guarda tal cual: un texto vuelve texto (un decimal volvería redondeado)
      {id: "legacy-c", nombre: "Legacy C", variable: "temp", keys: ["clima/temp", "clima2/temp"], hours: 6}]};
    localStorage.setItem(key, JSON.stringify(vistas));
    let liberarFijo = null;
    try {
      await conHistoria((p) => p.explicit ? {promise: new Promise((resolve) => {
        liberarFijo = () => resolve({status: 200, body: {range_mode: "explicit-v1", from: p.from, to: p.to,
          bucket_s: 60, events: [], contexts: [], series: {"clima/temp": [], "clima2/temp": []}}});
      })} : completa(p), async (pedidos) => {
        await hastaGrafico(2); const selectVista = $("select[aria-label='Vistas guardadas']");
        selectVista.value = "fixed-c"; await clic($$('button').find((b) => b.textContent === "Cargar vista"));
        await until(() => pedidos.at(-1)?.explicit && pedidos.at(-1).from === from && pedidos.at(-1).to === to && liberarFijo,
          "request de bounds fijos exactos");
        $("input[placeholder='Nombre de la vista']").value = "Fija confirmada";
        await clic($$('button').find((b) => b.textContent === "Guardar vista"));
        assert(!(await get("views")).views.some((v) => v.nombre === "Fija confirmada") &&
          /Esperando la respuesta aceptada/.test($("[data-view-status]").textContent),
          "guardar pendiente persistió bounds viejos o guardó horas relativas");
        liberarFijo();
        await until(async () => !$('[data-fixed-range-badge]').hidden &&
          (await get("views")).views.some((v) => v.nombre === "Fija confirmada" &&
            v.range?.from === from && v.range?.to === to), "ACK fijo y guardado diferido");
        const guardada = (await get("views")).views.find((v) => v.nombre === "Fija confirmada");
        assert(guardada.puntos.join() === "clima,clima2" && guardada.keys.join() === "clima/temp,clima2/temp" &&
          guardada.eventos.join() === "potencia/deshumidificador" && guardada.proyectada === null, "la vista confirmada perdió la selección unificada");
        $('[data-exploration]').open = false;
        const badgeFijo = $('[data-fixed-range-badge]');
        const fechaFrom = graficosApp.utilidades.momentoDe(from, graficosApp.sesion.intervalo.offset_s), fechaTo = graficosApp.utilidades.momentoDe(to, graficosApp.sesion.intervalo.offset_s);
        assert(!badgeFijo.hidden && badgeFijo.dataset.from === String(from) && badgeFijo.dataset.to === String(to) &&
          badgeFijo.textContent.includes(fechaFrom) && badgeFijo.textContent.includes(fechaTo) &&
          !badgeFijo.textContent.includes(String(from)) &&
          !badgeFijo.textContent.includes(String(to)),
          "el badge fijo perdió bounds exactos o dejó de mostrar la fecha/hora de la sala con detalles cerrados");
        const previas = pedidos.length;
        selectVista.value = "invalid-c"; await clic($$('button').find((b) => b.textContent === "Cargar vista"));
        assert(pedidos.length === previas && graficosApp.sesion.intervalo?.from === from && graficosApp.sesion.intervalo?.to === to &&
          /fechas inválidas/.test($("[data-view-status]").textContent),
          "una vista fija no entera se degradó a horas o alteró la selección vigente");
        selectVista.value = "legacy-c"; await clic($$('button').find((b) => b.textContent === "Cargar vista"));
        await until(() => pedidos.at(-1)?.hours === 6, "rango relativo legacy");
        assert(graficosApp.sesion.intervalo === null, "vista relativa legacy no limpió el intervalo fijo");
      }, "graficos", {
        state: (s) => ({...s, room: "Sala", sensors: ["clima/temp", "clima/rh", "clima/vpd", "clima2/temp"].map((key) =>
          ({key, value: 1, age_s: 1}))}),
        data: () => ({keys: ["clima/temp", "clima/rh", "clima/vpd", "clima2/temp"]})
      });
    } finally {
      if (previo === null) localStorage.removeItem(key); else localStorage.setItem(key, previo);
      graficosApp.sesion.intervalo = fijoPrevio; graficosApp.sesion.cursor = cursorPrevio; graficosApp.sesion.horas = horasPrevias;
      graficosApp.sesion.seleccion = seleccionPrevia; graficosApp.sesion.catalogo = catalogoPrevio;
    }
  }));

  await test("delta curva une variable/unidad y epoch exacto con huecos", async () => {
    const cursorPrevio = graficosApp.sesion.cursor;
    try {
      const out = graficosApp.utilidades.deltaHistoryExacto({"a/temp": [[120, 22], [60, 20]], "b/temp": [[60, 18], [120, 19]]},
        "a/temp", "°C", "b/temp", "°C");
      assert(out.ok && out.pairs.length === 2 && out.pairs[0].epoch === 60 && out.pairs[1].delta === 3,
        "el delta no hizo join por epoch exacto entre puntos");
      const ui = graficosApp.utilidades.dibujarDeltaExacto(out, {from: 60, to: 120, bucket_s: 60}, 60, "Punto A", "Punto B", "°C");
      const host = document.createElement("div");
      host.style.cssText = "position:absolute;left:-10000px;top:0;width:700px";
      host.append(ui); document.body.append(host);
      try {
        const svg = $("[data-history-delta-chart]", host), puntos = $$('[data-delta-epoch]', svg);
        const box = svg.getBBox();
        assert(svg && box.width > 0 && box.height > 0 && svg.getAttribute("role") === "group" &&
          svg.getAttribute("fill") === "currentColor" &&
          Math.abs(svg.viewBox.baseVal.width - svg.getBoundingClientRect().width) < 2 &&
          $$("text", svg).every((t) => { const px = parseFloat(getComputedStyle(t).fontSize); return px >= 11 && px <= 13; }) &&
          $$('path.delta-line[fill="none"][stroke="currentColor"]', svg).length === 1 &&
          $$('circle.delta-point[fill="currentColor"]', svg).length === 2 &&
          puntos.length === 2 &&
          $('[data-delta-selected]', host).textContent.includes("Punto A − Punto B") &&
          $$('text.delta-y-label', svg).length > 0 && $$('text.delta-x-label', svg).some((n) => /^\d{2}:\d{2}$/.test(n.textContent)) &&
          $$('text', svg).some((n) => n.textContent === "Hora de la sala") &&
          svg.getAttribute("aria-label").includes("°C") && $$('text', svg).some((n) => n.textContent === "Diferencia (°C)"),
          "el renderer no dibujó una curva visible con ejes en unidades y horas");
        puntos.find((p) => p.dataset.deltaEpoch === "120").dispatchEvent(new MouseEvent("click", {bubbles: true}));
        assert(graficosApp.sesion.cursor === 120 && $('[data-delta-selected]', host).textContent.includes("01/01 00:02"),
          "seleccionar un punto delta no actualizó el epoch compartido exacto");
      } finally { host.remove(); }
      const separados = graficosApp.utilidades.deltaHistoryExacto({"a/temp": [[60, 20], [180, 22]], "b/temp": [[60, 18], [180, 19]]},
        "a/temp", "°C", "b/temp", "°C");
      const conHueco = graficosApp.utilidades.dibujarDeltaExacto(separados, {from: 60, to: 180, bucket_s: 60}, 120,
        "Punto A", "Punto B", "°C");
      assert($$('[data-delta-epoch]', $('[data-history-delta-chart]', conHueco)).length === 2 &&
        !$('path.delta-line', conHueco) && $('[data-delta-selected]', conHueco).textContent.includes("no tiene medición de los dos"),
        "la curva rellenó un epoch ausente o acercó el cursor al vecino");
      const gap = graficosApp.utilidades.deltaHistoryExacto({"a/temp": [[60, 20]], "b/temp": [[120, 19]]},
        "a/temp", "°C", "b/temp", "°C");
      assert(gap.pairs.length === 0 && gap.missingA.includes(120) && gap.missingB.includes(60),
        "un hueco se emparejó por posición o cercanía");
    } finally { graficosApp.sesion.cursor = cursorPrevio; }
  });

  await test("delta incompatible o no finito queda ausente, nunca cero", async () => {
    const incompatible = graficosApp.utilidades.deltaHistoryExacto({}, "a/temp", "°C", "b/rh", "%");
    assert(!incompatible.ok, "se permitió comparar variables/unidades distintas");
    const incompatibleUi = graficosApp.utilidades.dibujarDeltaExacto(incompatible, {from: 60, to: 120, bucket_s: 60}, 60,
      "Punto A", "Punto B", "°C");
    assert(incompatibleUi.matches("[data-delta-unavailable]") && !$('[data-history-delta-chart]', incompatibleUi),
      "renderer presentó una curva para variables/unidades incompatibles");
    const out = graficosApp.utilidades.deltaHistoryExacto({"a/temp": [[60, NaN]], "b/temp": [[60, 3]]}, "a/temp", "°C", "b/temp", "°C");
    assert(out.ok && out.pairs.length === 0 && out.missingA.includes(60), "un promedio no finito se convirtió en delta cero");
    const emptyUi = graficosApp.utilidades.dibujarDeltaExacto(out, {from: 60, to: 120, bucket_s: 60}, 60,
      "Punto A", "Punto B", "°C");
    assert(emptyUi.matches("[data-delta-empty]") && !$('[data-history-delta-chart]', emptyUi) &&
      !$('path.delta-line', emptyUi), "renderer dibujó o imputó un cero sin pareja finita");
  });

  await test("graficos: catalogo fisico sin virtual, historial, mismo canal, nombre duplicado y clave vieja", async () => {
    const canal = "clima9/sht3x_44", otro = "clima9/sht3x_45", suelto = "clima9/canal-co2";
    const catalog = [
      {key: canal + "/temp", point: canal, variable: "temp", label: "Aire", unit: "°C"},
      {key: canal + "/rh", point: canal, variable: "rh", label: "Aire", unit: "%"},
      {key: otro + "/temp", point: otro, variable: "temp", label: "Aire", unit: "°C"},
      {key: suelto, point: suelto, variable: "co2", label: "CO2 suelto", unit: "ppm"},
    ];
    const cache = graficosApp.sesion.catalogo;
    graficosApp.sesion.catalogo = null;
    try {
      await conHistoria((p) => ({body: {...base(p), events: [], series: Object.fromEntries((p.keys || []).filter(Boolean).map((k) => [k, [[p.to - 1000, 21]]]))}}), async (pedidos) => {
        const chips = puntosSelector;
        await until(() => chips().includes(canal), "el clima fisico no aparecio sin virtual");
        const lista = chips();
        assert(!lista.includes("clima") && !lista.includes("libre") && lista.includes("retirado") && lista.includes(otro) && lista.includes(suelto), "puntos: " + lista);
        assert(!chipsRepetidos().length, "punto duplicado: " + chipsRepetidos());
        const texto = (p) => $(`button.chip-u[data-punto="${p}"]`).textContent;
        assert(texto(canal) !== texto(otro) && texto(canal).includes("Aire · ") && texto(otro).includes("Aire · "), "nombre duplicado: " + texto(canal) + " / " + texto(otro));
        assert(texto(suelto) === "CO2 suelto", "el rotulo unico no se partio: " + texto(suelto));
        await elegirPuntos([canal]);
        await until(() => elegido(chipSenal(`${canal}/temp`)) && elegido(chipSenal(`${canal}/rh`)), "el mismo canal no ofrece temp y hr");
        assert(!chipSenal(`${canal}/vpd`), "invento un vpd");
        await until(() => pedidos.some((p) => p.keys && p.keys.includes(canal + "/temp") && p.keys.includes(canal + "/rh")), "el historial no pidio las claves fisicas");
        await elegirPuntos(["retirado"]);
        await until(() => pedidos.some((p) => p.keys && p.keys.includes("retirado/temp")), "la clave vieja dejo de pedirse");
        assert(!$$("button.chip-u[data-senal]").some((el) => el.dataset.senal === "libre"), "una clave sin metadata se listo como magnitud");
        await elegirPuntos([suelto]);
        await until(() => elegido(chipSenal("clima9/canal-co2")), "la clave sin sufijo no se eligio");
        assert(!chipSenal("clima9/canal-co2/co2"), "rearmo la clave como sufijo");
      }, "graficos", {
        state: (s) => ({...s, sensors: []}),
        data: () => ({keys: ["retirado/temp", "libre"], catalog}),
      });
    } finally { graficosApp.sesion.catalogo = cache; }
  });

  for (const [status, texto] of [[404, "No hay datos de ese día"], [507, "demasiado grande para exportarlo"]]) {
    await test(`W3 export CSV ${status}: muestra el mensaje en vez de navegar`, async () => {
      await abrir("graficos");
      const csv = await until(() => $("[data-csv-export]"), "el formulario CSV", 8000);
      const f0 = window.fetch;
      window.fetch = (u, o) => String(u).includes("/cp/api/export") ? Promise.resolve(new Response(JSON.stringify({ok: false, error: "x"}), {status})) : f0(u, o);
      const noNavega = (e) => e.preventDefault();
      csv.addEventListener("submit", noNavega);
      try {
        csv.requestSubmit();
        await until(() => $$(".toast").some((t) => t.textContent.includes(texto)), "toast del CSV " + status, 6000);
      } finally { window.fetch = f0; csv.removeEventListener("submit", noNavega); }
    });
  }


  await test("el carril de CO₂ agrupa por píxel sin sumar los huecos", async () => {
    const key = "gas/co2", anterior = graficosApp.sesion.horas;
    graficosApp.sesion.horas = 6;
    try {
      await conHistoria((p) => {
        const r = completa(p);
        r.body.events = [[2, true], [4, false], [17, true], [23, false], [180, true], [360, false]]
          .map(([s, on]) => [p.from + s, key, on ? "on" : "off", "", "observed", on]);
        return r;
      }, async () => {
        const grafico = $(".grafico");
        await until(() => $(".tramo", carril(key) || grafico), "los pulsos de la válvula");
        const ancho = (value) => {
          Object.defineProperty(grafico, "clientWidth", {configurable: true, value});
          graficosApp.redibujar();
        };
        try {
          ancho(390);
          const movil = carril(key), grupo = $(".pulso-agrupado", movil);
          assert($(".gu-titulo", movil).textContent === "Válvula de CO₂" && $$(".tramo", movil).length === 2, "los dos pulsos cortos deben ocupar un marcador y conservar el tramo largo");
          assert(grupo?.dataset.pulsos === "2" && grupo.dataset.encendidoS === "8", "se perdieron pulsos o se contó el hueco como encendido");
          grupo.dispatchEvent(new KeyboardEvent("keydown", {key: "Enter"}));
          assert(/2 pulsos.*8/.test($("#grafico-detalle").textContent), "falta el detalle al seleccionar el grupo");
          ancho(1280);
          assert(!$(".pulso-agrupado", carril(key)) && $$(".tramo", carril(key)).length === 3, "se alteró el detalle de escritorio");
        } finally { delete grafico.clientWidth; }
      }, "graficos", {
        state: (st) => ({...st, outputs: [{key}]}),
        devices: () => ({devices: [{id: "gas", links: [{key, entity: "switch/Válvula", role: "co2_valvula"}]}]})
      });
    } finally { graficosApp.sesion.horas = anterior; }
  });

  await test("Gráficos distingue un fallo del catálogo y conserva los sensores de Estado", () => conDiseno(async (fx) => {
    fx.data.state.sensors.push({key: "clima1/co2", value: 850, age_s: 2});
    let falla = true;
    fx.leer = async (ruta) => ruta === "data" && falla ? fx.json({error: "error de catálogo"}, 503) : null;
    await abrir("graficos");
    const aviso = await until(() => $("[data-error-catalogo-grafico]"), "el error de catálogo");
    assert($('[data-senal="clima1/temp"]') && !$("#grafico-card").textContent.includes("no publica señales de clima"), "perdió los sensores que sí recibió");
    const medicion = $('details[data-seccion="curvas"] [data-variable="co2"] button[data-senal="clima1/co2"]');
    const valvula = $('details[data-seccion="eventos"] button[data-evento="clima1/gas"]');
    assert(medicion && valvula?.textContent === "Válvula de CO₂", "el selector debe mostrar la medición y la válvula en sus secciones, con rótulos distintos");
    falla = false;
    boton(aviso, "Reintentar").click();
    await until(() => $("#grafico-card") && !$("[data-error-catalogo-grafico]"), "el catálogo se recuperó");
  }));
