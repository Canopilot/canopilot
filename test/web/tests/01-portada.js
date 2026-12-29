// Pantalla portada: cabecera, menú, celular y tarjetas de la portada.

  await test("celular: la ventana es de 390 px", async () => {
    assert(innerWidth === 390, "innerWidth = " + innerWidth);
  });

  // ---- menú colapsable ----
  await test("menú: hay un botón de menú (Más) en la barra inferior, cerrado al abrir la web", async () => {
    await abrir("estado");
    const b = $("#menu");
    assert(b, "no hay #menu en la barra inferior");
    assert(b.getAttribute("aria-expanded") === "false", "el menú tendría que estar cerrado");
    assert($$("#nav a").every((a) => !visible(a)), "los links del menú se ven con el menú cerrado");
  });

  await test("menú: abierto muestra los siete destinos sin repetir la barra, dentro del ancho del celular", async () => {
    await abrir("estado");
    await clic($("#menu"));
    assert($("#menu").getAttribute("aria-expanded") === "true", "aria-expanded no pasó a true");
    const links = $$("#nav a");
    assert(links.length === 7, links.length + " accesos, tienen que ser siete sin repetir la barra ni las pestañas de Control");
    // El panel puede hacer scroll y cada destino se debe poder alcanzar.
    for (const a of links) {
      assert(visible(a), "no se ve " + a.textContent);
      a.scrollIntoView({block: "nearest"});
      const r = a.getBoundingClientRect();
      assert(r.left >= 0 && r.right <= innerWidth, a.textContent + " se sale del ancho: " + r.left + ".." + r.right);
      assert(r.bottom <= innerHeight, a.textContent + " no se alcanza ni con scroll");
    }
    assert(links.map((a) => a.textContent).includes("Ajustes"), "falta Ajustes");
    assert(links.some((a) => a.getAttribute("href") === "#aire" && a.textContent === "Aire"), "falta Aire");
    assert(links.every((a) => $("svg.icon", a) && !["#estado", "#control", "#controladores", "#graficos"].includes(a.getAttribute("href"))), "Más repite los accesos o le faltan iconos");
    assert(!$("#nav .nav-grupo"), "el menú tiene encabezados de grupo: " + $("#nav .nav-grupo")?.textContent);
    await clic($("#menu"));
  });

  await test("menú: elegir una pantalla navega y cierra el menú", async () => {
    await abrir("estado");
    await clic($("#menu"));
    $$("#nav a").find((a) => a.textContent === "Ajustes").click();
    await until(() => location.hash === "#ajustes", "el hash de ajustes");
    await until(() => $("#app").textContent.includes("Telegram"), "la pantalla de ajustes");
    assert($("#menu").getAttribute("aria-expanded") === "false", "el menú sigue abierto");
    assert($$("#nav a").every((a) => !visible(a)), "los links siguen a la vista");
  });

  await test("menú: un campo con foco retira la barra en el celular; en PC Estado, Control y Gráficos siguen en el menú", async () => {
    await abrir("riego-config/instalacion");
    const campo = await until(() => $$("#app input:not([type=checkbox]):not([type=radio])").find(visible), "un campo a la vista en Instalación de Riego");
    campo.focus();
    await sleep(60);
    assert(document.body.classList.contains("teclado"), "el foco en " + (campo.id || campo.outerHTML.slice(0, 80)) + " no marcó el teclado");
    assert(!visible($("#atajos")), "en el celular la barra sigue a la vista con el teclado");
    campo.blur();
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:1280px;height:900px;border:0;z-index:99;background:#fff";
    marco.src = location.pathname + "#riego";
    document.body.append(marco);
    try {
      const d = await until(() => marco.contentDocument?.querySelector("#atajos a") && marco.contentDocument, "el menú en el marco de PC");
      // Lo que pone el foco en un campo (comun-app.js); en un marco sin foco el evento no llega.
      d.body.classList.add("teclado");
      await sleep(60);
      const accesos = [...d.querySelectorAll("#atajos a")];
      assert(accesos.length === 3 && accesos.every((a) => a.getBoundingClientRect().height > 0),
        "en PC, con un campo en foco, se escondieron: " + accesos.map((a) => a.textContent).join(", "));
    } finally { marco.remove(); }
  });

  await test("menú: se cierra tocando afuera y con Escape", async () => {
    await abrir("estado");
    await clic($("#menu"));
    $("#velo").click();
    await sleep(60);
    assert($("#menu").getAttribute("aria-expanded") === "false", "no cerró con el toque afuera");
    await clic($("#menu"));
    document.dispatchEvent(new KeyboardEvent("keydown", {key: "Escape", bubbles: true}));
    await sleep(60);
    assert($("#menu").getAttribute("aria-expanded") === "false", "no cerró con Escape");
  });

  await test("portada phases 500: la portada igual pinta el estado y marca la parte que falta", async () => {
    const f0 = window.fetch;
    try {
      const st = await get("state");
      window.fetch = (u, o) => String(u).endsWith("/cp/api/phases")
        ? Promise.resolve(new Response('{"error":"fallo de prueba"}', {status: 500, headers: {"Content-Type": "application/json"}})) : f0(u, o);
      await abrir("estado");
      await until(() => $('.notice.error[role="alert"]') || $$("#app [data-portada]").length > 0, "la portada o su pantalla de error", 8000);
      assert(!$('.notice.error[role="alert"]'), "muestra la pantalla de error en vez de la portada: " + ($('.notice.error[role="alert"]')?.innerText || "").slice(0, 160));
      assert($("#titulo").textContent === st.room, "no pintó el nombre de la sala: " + $("#titulo").textContent);
      assert(/sin respuesta de phases/.test($("#conexion").textContent), "no marca que phases falta: " + $("#conexion").textContent);
    } finally { window.fetch = f0; await abrir("estado"); }
  });

  await test("portada: el editor guarda selección y orden por sala sin tocar vistas", async () => {
    const st = await get("state"), room = st.room || "cuarto";
    const masterAntes = await get("views");
    const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const prefsAnteriores = localStorage.getItem(prefsKey);
    const prefs = JSON.stringify({vistas: [{id: "vista-prueba", nombre: "Prueba", keys: ["clima/temp"]}]});
    try {
      localStorage.removeItem(prefsKey);
      await abrir("estado");
      const ordenBase = ["mediciones", "fase", "objetivo", "salidas", "atajos", "avisos", "riego", "sensores", "notas", "pendientes"];
      const baseIds = $$("#app [data-portada]").map((el) => el.dataset.portada), baseRanks = baseIds.map((id) => ordenBase.indexOf(id));
      if (baseIds.length) assert(baseRanks.every((r, i) => r >= 0 && (i === 0 || r >= baseRanks[i - 1])), "sin preferencia cambió el orden inicial: " + baseIds.join(","));
      localStorage.setItem(prefsKey, prefs);
      await abrir("ajustes");
      const editor = $(`[data-portada-editor]`, tarjeta("Apariencia"));
      assert(editor, "falta el editor de portada en Apariencia");
      const sensores = $(`input[data-portada-visible="sensores"]`, editor);
      assert(sensores && sensores.checked, "Sensores tendría que aparecer seleccionado por defecto");
      await clic(sensores);
      await clic($(`button[data-portada-down="fase"]`, editor));
      await clic($(`button[data-portada-save]`, editor));
      const saved = JSON.parse(localStorage.getItem(prefsKey) || "{}");
      assert(saved.portada && !saved.portada.visibles.includes("sensores"), "no guardó que Sensores esté oculto: " + JSON.stringify(saved));
      assert(saved.portada.orden.indexOf("fase") > saved.portada.orden.indexOf("mediciones"), "no guardó el nuevo orden: " + JSON.stringify(saved.portada.orden));
      assert(JSON.stringify(saved.vistas) === JSON.stringify([{id: "vista-prueba", nombre: "Prueba", keys: ["clima/temp"]}]), "editar la portada alteró vistas de sensores: " + JSON.stringify(saved));

      await abrir("estado");
      const ids = $$("#app [data-portada]").map((el) => el.dataset.portada);
      assert(ids.indexOf("fase") > ids.lastIndexOf("mediciones"), "no aplicó el orden guardado: " + ids.join(","));
      assert(!ids.includes("sensores"), "la tarjeta Sensores siguió visible: " + ids.join(","));

      await conEstado((fx) => { fx.room = room + "-otro"; }, async () => {
        await abrir("ajustes");
        const otra = $(`[data-portada-editor]`, tarjeta("Apariencia"));
        const sensoresOtroCuarto = otra && $(`input[data-portada-visible="sensores"]`, otra);
        assert(sensoresOtroCuarto && sensoresOtroCuarto.checked, "la selección de una sala se filtró a la otra");
      });
    } finally {
      await enviarPreferencias();
      await post("views", {pantalla: masterAntes.pantalla || {}});
      if (prefsAnteriores === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, prefsAnteriores);
    }
  });

  await test("portada: combina la visibilidad anterior de tareas y atajos", () => {
    // Aire ya no es tarjeta de portada (normalizarPortada la descarta): el separador entre tareas y atajos es Salidas.
    const orden = ["tareas", "salidas", "atajos", "notas"];
    const portada = normalizarPortada({orden, visibles: ["tareas", "salidas", "notas"]});
    assert(portada.orden.slice(0, 3).join() === "salidas,atajos,notas" && portada.visibles.includes("atajos"), "se perdió el lugar o la visibilidad");
    assert(!portada.orden.includes("tareas") && !portada.visibles.includes("tareas"), "quedó una preferencia duplicada");
    assert(!normalizarPortada({orden, visibles: ["salidas", "notas"]}).visibles.includes("atajos"), "Atajos apareció aunque ambas tarjetas estaban ocultas");
  });

  await test("portada: Notas respeta el orden elegido y tiene las mismas flechas de edición", async () => {
    const st = await get("state"), room = st.room || "cuarto";
    const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const prefsAnteriores = localStorage.getItem(prefsKey);
    const ordenBase = ["pendientes", "fase", "mediciones", "atajos", "salidas", "riego", "tareas", "control", "sensores", "avisos", "notas"];
    try {
      localStorage.setItem(prefsKey, JSON.stringify({portada: {visibles: ordenBase, orden: ["notas", ...ordenBase.filter((id) => id !== "notas")]}}));
      await abrir("ajustes");
      const editor = $(`[data-portada-editor]`, tarjeta("Apariencia"));
      assert(editor, "falta el editor de portada en Apariencia");
      const ids = $$("li.portada-editor-item input[data-portada-visible]", editor).map((i) => i.dataset.portadaVisible);
      assert(ids[0] === "notas", "Notas perdió su lugar: " + ids.join(","));
      assert($('[data-portada-up="notas"]', editor)?.disabled === true &&
        $('[data-portada-down="notas"]', editor)?.disabled === false, "las flechas no respetan la posición de Notas");
    } finally {
      if (prefsAnteriores === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, prefsAnteriores);
    }
  });

  await test("menú: sin grupos, marca la pantalla actual y el foco va al menú", async () => {
    await abrir("fases");
    assert(!$("#nav .nav-grupo"), "el menú tiene encabezados de grupo: " + $("#nav .nav-grupo")?.textContent);
    assert($$("#nav a").length === 7 && $("#nav a[aria-current=page]").textContent === "Fases", "enlaces: " + $$("#nav a").length);
    $("#menu").click(); await sleep(60);
    assert(document.activeElement && document.activeElement.closest("#nav"), "al abrir el foco tiene que ir al menú");
    menu(false); await sleep(30);
    assert(document.activeElement === $("#menu"), "al cerrar el foco vuelve al botón");
  });

  await test("cabecera: el nombre de la pantalla pesa más que el de la sala", async () => {
    await abrir("estado");
    assert(parseFloat(getComputedStyle($("#seccion")).fontSize) > parseFloat(getComputedStyle($("#titulo")).fontSize), "la pantalla debería ser más grande que la marca");
  });

  await test("portada: una tarjeta cuyo endpoint falla muestra el dato de hace X", async () => {
    await abrir("estado");
    await until(() => $('[data-portada="salidas"]'), "la tarjeta de salidas en la portada", 8000);
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices") ? Promise.reject(new TypeError("Failed to fetch")) : f0(u, o);
    try {
      await until(() => /dato de hace/.test($('[data-portada="salidas"]').textContent), "dato de hace en la tarjeta de salidas", 15000);
    } finally { window.fetch = f0; }
  });

  await test("guardando: el botón que dispara un guardado dice «Guardando…» y queda apagado hasta que responde el master", async () => {
    const f0 = window.fetch;
    let soltar = null;
    window.fetch = (u, o = {}) => String(u).endsWith("/cp/api/prueba-guardando") ? new Promise((r) => { soltar = () => r(new Response("{}")); }) : f0(u, o);
    const b = h("button", {type: "button", onclick: () => save("prueba-guardando", {})}, "Probar");
    document.body.append(b);
    try {
      b.click();
      assert(b.textContent === "Guardando…" && b.disabled && b.getAttribute("aria-busy") === "true", "el botón no dice Guardando…: " + b.textContent);
      await until(() => soltar, "el pedido de guardado");
      soltar();
      await until(() => b.textContent === "Probar", "que el botón recupere su texto");
      assert(!b.disabled && !b.hasAttribute("aria-busy"), "el botón quedó apagado");
      // Un guardado que no sale de un clic (un change, un temporizador) no marca el último botón tocado.
      soltar = null;
      await sleep(20);
      const otro = save("prueba-guardando", {});
      assert(b.textContent === "Probar" && !b.disabled, "un guardado sin clic marcó un botón viejo");
      await until(() => soltar, "el segundo pedido");
      soltar();
      await otro;
    } finally {
      window.fetch = f0;
      b.remove();
      $$(".toast").forEach((t) => t.remove());
    }
  });
