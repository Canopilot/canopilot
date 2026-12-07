// Anclas: #dispositivos|riego|ajustes|fases/<id>[/<campo>] abre el plegado y enfoca por identidad técnica.
// El id y el campo van codificados (encodeURIComponent). Un rótulo visible no es clave.
// Navegar no aprieta botones ni salta el aviso de cambios sin guardar.

  const hashAncla = (...partes) => "#" + partes.map((p) => encodeURIComponent(p)).join("/");
  const irAncla = async (hash) => {
    const marca = document.createElement("i");
    marca.id = "marca-ancla";
    $("#app").replaceChildren(marca);
    pendiente = null;
    if (location.hash === hash) go(); else location.hash = hash;
    await until(() => !$("#marca-ancla") && !$(".cargando") && $("#app").children.length, "que dibuje " + hash);
    assert(!$("#app").textContent.includes("No responde el master"), "falló la carga de " + hash + ": " + $("#app").textContent.slice(0, 180));
  };
  const postsDurante = async (fn) => {
    const vistos = [], f0 = window.fetch;
    window.fetch = (u, o) => { if (o && o.method && o.method !== "GET") vistos.push(String(u) + " " + o.method); return f0(u, o); };
    try { await fn(vistos); } finally { window.fetch = f0; }
  };
  const equipoDe = (id) => $$("#app [data-device-id]").find((e) => e.getAttribute("data-device-id") === id);
  const campoEn = (raiz, clave) => $$("[data-campo]", raiz).find((e) => e.getAttribute("data-campo") === clave);

  await test("ancla: la ruta conserva pantallas, alias y consulta, y guarda id y campo codificados", async () => {
    assert(rutaDe("#dispositivos") === "dispositivos", "dispositivos: " + rutaDe("#dispositivos"));
    assert(rutaDe("#riego") === "riego" && rutaDe("#ajustes") === "ajustes", "riego o ajustes cambiaron");
    assert(rutaDe("#reglas/prueba") === "control/reglas/prueba", "el alias #reglas perdió el id: " + rutaDe("#reglas/prueba"));
    assert(rutaDe("#control/reglas/prueba") === "control/reglas/prueba", "control perdió el id");
    assert(rutaDe("#luces/extra") === "luces" && rutaDe("#no-existe") === "estado", "una pantalla sin ancla no debe conservar basura ni inventar una");
    assert(rutaDe("#dispositivos?salida=potencia%2Fluz") === "dispositivos", "la consulta ?salida no es parte de la ruta");
    const raro = "a/b \"100%";
    assert(rutaDe(hashAncla("dispositivos", raro, "host")) === "dispositivos/" + encodeURIComponent(raro) + "/host",
      "el id con barra, espacio, comillas y % no quedó canónico: " + rutaDe(hashAncla("dispositivos", raro, "host")));
    assert(rutaDe(hashAncla("fases", raro, "horas-luz")) === "fases/" + encodeURIComponent(raro) + "/horas-luz",
      "el enlace de Luces perdió el nombre de fase o el campo horario");
    assert(rutaDe("#dispositivos/%") === "dispositivos/%", "un % mal formado no puede tirar ni borrarse: " + rutaDe("#dispositivos/%"));
    assert(rutaDe("#dispositivos/potencia/host") === "dispositivos/potencia/host", "la ancla de Equipos se perdió: " + rutaDe("#dispositivos/potencia/host"));
    assert(rutaDe("#riego/1/prime_s") === "riego-config/1/prime_s", "la ancla vieja de Riego no fue a riego-config: " + rutaDe("#riego/1/prime_s"));
    assert(rutaDe("#riego/hoy") === "riego/hoy", "la vista de operar de Riego no debe ir a riego-config: " + rutaDe("#riego/hoy"));
    assert(rutaDe("#ajustes/avisos/telegram_token") === "ajustes/avisos/telegram_token", "la ancla de Ajustes se perdió");
  });

  await test("ancla: Equipos abre el equipo y enfoca el campo técnico, sin otros pliegues ni acciones", async () => {
    const lista = await get("devices");
    // Las anclas de los avisos apuntan a sensores (comun-base.js: hashAncla("dispositivos", …)); las salidas se editan en
    // «Configurar salidas» y se enlazan con ?salida, así que la entidad técnica de Editar es un sensor o binary_sensor.
    const deSensor = (d) => (d.links || []).find((l) => /^(sensor|binary_sensor)\//.test(l.entity || ""));
    const dev = [lista.devices.find((d) => d.id === "potencia"), ...lista.devices].find((d) => d && deSensor(d));
    assert(dev, "el cuarto no tiene un equipo con un sensor enlazado");
    const entidad = deSensor(dev).entity;
    assert(entidad, "el equipo no tiene una entidad técnica");
    await postsDurante(async (vistos) => {
      await irAncla(hashAncla("dispositivos", dev.id, "host"));
      const tarjetaEq = equipoDe(dev.id);
      const host = campoEn(tarjetaEq, "host");
      assert(location.hash === hashAncla("dispositivos", dev.id, "host"), "el hash no conservó la ancla: " + location.hash);
      assert(tarjetaEq && tarjetaEq.open && tarjetaEq.classList.contains("resaltado"), "el equipo no se abrió ni se resaltó");
      assert(host && document.activeElement === host, "el foco no quedó en host");
      assert(host.closest("details.conexion-equipo").open, "Conexión no se abrió");
      assert($("details.editar-equipo", tarjetaEq).open, "Editar no se abrió con el host");
      assert(!$("details.avanzado", tarjetaEq).open && !$("details.tecnico-equipo", tarjetaEq).open, "se abrieron pliegues que el campo no pide");
      assert($$("#app details.equipo").filter((d) => d !== tarjetaEq).every((d) => !d.open), "se abrió otro equipo");
      assert(!$(".destino-ausente"), "avisó destino ausente con el equipo en pantalla");
      assert(!$$("button", tarjetaEq).some((b) => b.textContent.startsWith("Confirmar")), "navegar confirmó una acción del equipo");
      assert(!vistos.length, "navegar mandó una acción: " + vistos.join(", "));
      await irAncla(hashAncla("dispositivos", dev.id, entidad));
      const rotulo = campoEn(equipoDe(dev.id), entidad);
      assert(rotulo && document.activeElement === rotulo && rotulo.getAttribute("data-entity-label") === entidad, "no enfocó la entidad " + entidad);
      assert(rotulo.closest("details.editar-equipo").open, "Editar no se abrió para la entidad");
      assert(!vistos.length, "la segunda ancla mandó una acción: " + vistos.join(", "));
    });
  });

  await test("ancla: Riego abre la zona y el bloque por clave técnica y no riega", async () => {
    await postsDurante(async (vistos) => {
      await irAncla(hashAncla("riego", "1", "prime_s"));
      const zona = $$("#app [data-zona]").find((e) => e.getAttribute("data-zona") === "1");
      const cebado = campoEn(zona, "prime_s");
      assert(zona && zona.classList.contains("resaltado"), "la zona 1 no se resaltó");
      assert(zona.closest("[data-calibracion]") && visible(cebado) && document.activeElement === cebado, "el cebado no quedó visible y enfocado en Instalación");
      assert($$("#app [data-zona]").filter((z) => z.getAttribute("data-zona") !== "1").every((z) => !$("details.editor", z).open), "se abrió el editor de otra zona");
      await irAncla(hashAncla("riego", "1", "block:0:amount"));
      const cantidad = campoEn($$("#app [data-zona]").find((e) => e.getAttribute("data-zona") === "1"), "block:0:amount");
      assert(cantidad && document.activeElement === cantidad, "no enfocó la cantidad del primer bloque");
      assert(!vistos.some((p) => /irrigate|irrigation\/programs/.test(p)), "navegar regó o guardó un programa: " + vistos.join(", "));
    });
  });

  await test("ancla: Ajustes usa la clave de la sección, no el rótulo, y abre el pliegue del campo", async () => {
    await irAncla("#ajustes");
    const secciones = $$("#app [data-seccion-ajustes]");
    assert(secciones.length >= 4, "faltan secciones");
    for (const s of secciones) {
      const titulo = $("h2", s);
      assert(titulo && s.getAttribute("data-seccion-ajustes") !== titulo.textContent, "la sección usa el rótulo visible como clave: " + titulo.textContent);
      assert(/^[a-z0-9_]+$/.test(s.getAttribute("data-seccion-ajustes")), "clave inestable: " + s.getAttribute("data-seccion-ajustes"));
    }
    await postsDurante(async (vistos) => {
      await irAncla(hashAncla("ajustes", "avisos", "telegram_token"));
      const avisos = $$("#app [data-seccion-ajustes]").find((s) => s.getAttribute("data-seccion-ajustes") === "avisos");
      const token = campoEn(avisos, "telegram_token");
      assert(avisos && avisos.open && avisos.classList.contains("resaltado"), "Avisos no se abrió por la clave avisos");
      assert(token && document.activeElement === token, "el foco no quedó en telegram_token");
      assert(!$("details.tg-a-mano", avisos).open, "abrir el token desplegó el chat a mano");
      assert($$("#app details.ajustes-seccion").filter((s) => s !== avisos).every((s) => !s.open), "se abrió otra sección");
      await irAncla(hashAncla("ajustes", "avisos", "telegram_chat"));
      const chat = campoEn($$("#app [data-seccion-ajustes]").find((s) => s.getAttribute("data-seccion-ajustes") === "avisos"), "telegram_chat");
      assert(chat && document.activeElement === chat && chat.closest("details.tg-a-mano").open, "el chat a mano no se abrió para telegram_chat");
      await irAncla(hashAncla("ajustes", "Avisos", "telegram_token"));
      assert($(".destino-ausente") && document.activeElement?.getAttribute("data-campo") !== "telegram_token", "el rótulo Avisos sirvió de clave");
      await irAncla(hashAncla("ajustes", "avisos", "Token del bot"));
      assert($(".destino-ausente") && document.activeElement?.getAttribute("data-campo") !== "telegram_token", "el rótulo del campo sirvió de clave");
      assert(!vistos.some((p) => /telegram|settings|wifi|backup/.test(p)), "navegar ejecutó una acción de Ajustes: " + vistos.join(", "));
    });
  });

  await test("ancla: la carga demorada enfoca al terminar y una salida previa no enfoca la pantalla nueva", async () => {
    let soltar = null;
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/settings") && !(o && o.method) && !soltar
      ? new Promise((r) => { soltar = () => r(f0(u, o)); }) : f0(u, o);
    try {
      pendiente = null;
      location.hash = hashAncla("ajustes", "avisos", "telegram_token");
      await until(() => $(".cargando"), "el aviso de carga");
      assert(!$("[data-campo=telegram_token]"), "enfocó el token antes de que Ajustes terminara de cargar");
      soltar(); soltar = null;
      await until(() => document.activeElement && document.activeElement.getAttribute("data-campo") === "telegram_token", "el foco tras la carga");
      window.fetch = (u, o) => String(u).endsWith("/cp/api/devices") && !(o && o.method) && !soltar
        ? new Promise((r) => { soltar = () => r(f0(u, o)); }) : f0(u, o);
      pendiente = null;
      location.hash = hashAncla("dispositivos", "potencia", "host");
      await until(() => $(".cargando"), "la carga de Equipos");
      pendiente = null;
      location.hash = "#estado";
      await until(() => !$(".cargando") && $("#app").dataset.pantalla === "estado", "volver a Estado");
      soltar();
      await sleep(400);
      assert(location.hash === "#estado" && $("#app").dataset.pantalla === "estado", "la carga tarde cambió de pantalla: " + location.hash);
      assert(document.activeElement?.getAttribute("data-campo") !== "host", "la carga tarde enfocó un campo de Equipos");
    } finally { window.fetch = f0; if (soltar) soltar(); }
  });

  await test("ancla: un destino eliminado no resalta otra tarjeta ni ejecuta nada", async () => {
    await postsDurante(async (vistos) => {
      await irAncla(hashAncla("dispositivos", "no-esta-xyz", "host"));
      assert($(".destino-ausente"), "no avisó que el destino no está");
      assert(!$("#app .resaltado"), "resaltó una tarjeta que no era el destino");
      assert($$("#app details.equipo").every((d) => !d.open), "abrió un equipo que no era el destino");
      assert(document.activeElement?.getAttribute("data-campo") !== "host", "enfocó el host de otro equipo");
      await irAncla("#dispositivos/%");
      assert($(".destino-ausente") && $("#app").dataset.pantalla === "dispositivos", "un id mal escapado rompió la pantalla");
      assert(!vistos.length, "el destino ausente mandó una acción: " + vistos.join(", "));
    });
  });

  await test("ancla: un id con barra, espacio, comillas y % abre ese equipo", async () => {
    const raro = "a/b \"100%";
    const f0 = window.fetch;
    window.fetch = async (u, o) => {
      if (String(u).endsWith("/cp/api/devices") && !(o && o.method)) {
        const real = await f0(u, o);
        const cuerpo = await real.json();
        cuerpo.devices = [...(cuerpo.devices || []), {id: raro, driver: "esphome", host: "192.0.2.9", port: 80, status: "ok", kind: "luz", links: [], seen: [], settings: []}];
        return new Response(JSON.stringify(cuerpo), {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    try {
      await irAncla(hashAncla("dispositivos", raro, "label"));
      const tarjetaEq = equipoDe(raro);
      const nombre = campoEn(tarjetaEq, "label");
      assert(tarjetaEq && tarjetaEq.open, "no encontró el equipo de id escapado");
      assert(nombre && document.activeElement === nombre, "no enfocó label del id escapado");
      assert(!$(".destino-ausente"), "tomó el id escapado como ausente");
      assert(location.hash === hashAncla("dispositivos", raro, "label"), "el hash no round-trip: " + location.hash);
    } finally { window.fetch = f0; }
  });

  await test("ancla: volver atrás reabre el mismo campo y con borrador el aviso frena la salida", async () => {
    await irAncla("#estado");
    await irAncla(hashAncla("dispositivos", "potencia", "host"));
    const host = () => campoEn(equipoDe("potencia"), "host");
    assert(document.activeElement === host(), "no llegó al host");
    await irAncla("#riego");
    assert($("#app").dataset.pantalla === "riego", "no llegó a Riego");
    history.back();
    await until(() => location.hash === hashAncla("dispositivos", "potencia", "host") && document.activeElement === host(), "el retroceso no volvió al host");
    assert(host().closest("details.conexion-equipo").open && equipoDe("potencia").open, "el retroceso no reabrió el pliegue");

    await irAncla(hashAncla("riego", "1"));
    const zona = $$("#app [data-zona]").find((e) => e.getAttribute("data-zona") === "1");
    const cebado = campoEn(zona, "prime_s");
    const escrito = String((Number(cebado.value) || 0) + 7);
    await escribir(cebado, escrito);
    await sleep(40);
    assert(typeof pendiente === "function" && pendiente(), "editar el cebado no dejó borrador");
    await postsDurante(async (vistos) => {
      location.hash = hashAncla("ajustes", "avisos", "telegram_token");
      await until(() => $(".aviso-salida") && location.hash === hashAncla("riego-config", "1"), "el aviso de borrador");
      assert(/Hay cambios sin guardar en Riego[.]/.test($(".aviso-salida").innerText), "el aviso no nombra Riego: " + $(".aviso-salida").innerText);
      assert(cebado.value === escrito && document.activeElement !== campoEn(document, "telegram_token"), "se perdió el borrador o se enfocó Ajustes");
      // replaceState del aviso deja el hash en la pantalla actual: el back no cambia el hash y su popstate llega tarde.
      // Si se descarta antes de ese popstate, el retroceso pisa la salida. Se espera el popstate y un aviso nuevo.
      const pop = new Promise((r) => window.addEventListener("popstate", () => r("pop"), {once: true}));
      history.back();
      await Promise.race([pop, sleep(1000)]);
      await until(() => $(".aviso-salida") && cebado.isConnected && cebado.value === escrito && location.hash === hashAncla("riego-config", "1"), "volver atrás con borrador");
      const viejo = $(".aviso-salida");
      viejo.dataset.viejo = "1";
      location.hash = hashAncla("ajustes", "avisos", "telegram_token");
      await until(() => { const a = $(".aviso-salida"); return a && !a.dataset.viejo && location.hash === hashAncla("riego-config", "1"); }, "el aviso para descartar");
      assert(!vistos.some((p) => /irrigate|settings|telegram/.test(p)), "el aviso de salida mandó una acción: " + vistos.join(", "));
      await clic($$(".aviso-salida button").find((b) => b.textContent === "Descartar y salir"));
      await until(() => document.activeElement && document.activeElement.getAttribute("data-campo") === "telegram_token", "descartar no llegó al token");
      assert($$("#app [data-seccion-ajustes]").find((s) => s.getAttribute("data-seccion-ajustes") === "avisos").open, "descartar no abrió Avisos");
    });
  });

  await test("ancla: los enlaces anteriores siguen yendo a su pantalla y ?salida enfoca la salida", async () => {
    const st = await get("state");
    const clave = (st.outputs || []).find((o) => typeof o.key === "string" && o.key.includes("/"));
    assert(clave, "el estado no tiene una salida con barra en la clave");
    await irAncla("#dispositivos?salida=" + encodeURIComponent(clave.key));
    assert(location.hash === "#dispositivos?salida=" + encodeURIComponent(clave.key), "se reescribió el enlace ?salida: " + location.hash);
    assert(document.activeElement && document.activeElement.getAttribute("data-output-key") === clave.key, "no enfocó la salida pedida");
    await irAncla("#riego");
    assert(location.hash === "#riego" && !$(".destino-ausente"), "#riego dejó de ser la pantalla");
    await irAncla("#ajustes");
    assert(location.hash === "#ajustes" && $$("#app details.ajustes-seccion").every((d) => !d.open), "#ajustes abrió secciones solo");
    await conReglas([REGLA], async () => {
      await irAncla("#reglas/prueba");
      assert(location.hash === "#control/reglas/prueba", "#reglas/prueba quedó en " + location.hash);
      await until(() => $("#app [data-regla=prueba].resaltado"), "la regla prueba no se resaltó");
    });
  });
