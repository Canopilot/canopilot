// Ajustes y Telegram: salas, avisos, WiFi, MQTT, tema y guardado.

  await test("ajustes: al final dice la versión que trae /state", async () => {
    await abrir("ajustes");
    const st = await (await fetch("/cp/api/state")).json();
    await until(() => $$(".ajustes-version").length === 1, "el renglón de versión en Ajustes");
    const dice = $(".ajustes-version").textContent.trim();
    assert(dice === "Versión " + st.version, "dice «" + dice + "» y /state trae «" + st.version + "»");
  });

  await test("ajustes: sin configurar lo dice, y Probar avisa qué falta", async () => {
    await conTelegram([{configured: false, pending: false, last: null, test: null}], {status: 400, body: {error: "cargar el token del bot y el chat de Telegram"}}, async () => {
      assert(/Sin configurar/.test(tarjeta("Avisos").innerText), "no dice que está sin configurar: " + tarjeta("Avisos").innerText);
      assert(probar(), "no hay botón Probar");
      await clic(probar());
      await until(() => /cargar el token/.test($$(".toast").map((t) => t.textContent).join(" ")), "el aviso de que falta el token");
      // Además queda junto al botón hasta que se resuelve o se descarta.
      assert(/cargar el token/.test($(".error-guardar", tarjeta("Avisos"))?.textContent || ""), "el error no quedó junto al botón");
    });
  });

  await test("ajustes: Probar manda el aviso, espera y muestra que llegó", async () => {
    await conTelegram([{configured: true, pending: false, last: null, test: null}, {configured: true, pending: true, last: null, test: null},
      {configured: true, pending: false, last: null, test: {ok: true, status: 200, detail: "", age_s: 0}}], {status: 200, body: {ok: true}}, async (llamadas) => {
      await clic(probar());
      await until(() => /llegó/.test(tarjeta("Avisos").innerText), "que diga que llegó");
      assert(llamadas.prueba === 1, "mandó " + llamadas.prueba + " avisos de prueba");
    });
  });

  await test("ajustes Telegram: la prueba durante un lote muestra su resultado aunque last sea de una alerta", async () => {
    const alerta = {ok: false, status: 503, detail: "alerta en reintento", age_s: 0};
    await conTelegram([
      {configured: true, pending: false, last: alerta, test: null},
      {configured: true, pending: true, last: null, test: null},
      {configured: true, pending: false, last: alerta, test: {ok: true, status: 200, detail: "", age_s: 0}}
    ], {status: 200, body: {ok: true}}, async (llamadas) => {
      await clic(probar());
      await until(() => /Prueba: llegó/.test(tarjeta("Avisos").innerText), "resultado propio de la prueba");
      assert(llamadas.prueba === 1, "la prueba se duplicó o se reintentó");
      assert(!/Prueba:.*503/.test(tarjeta("Avisos").innerText), "mostró el fallo de una alerta como resultado de la prueba");
    });
  });

  await test("ajustes: si Telegram rechaza, se ve el estado y el motivo", async () => {
    await conTelegram([{configured: true, pending: false, last: null, test: null}, {configured: true, pending: false, last: null, test: {ok: false, status: 401, detail: "Unauthorized", age_s: 0}}],
      {status: 200, body: {ok: true}}, async () => {
      await clic(probar());
      await until(() => /401/.test(tarjeta("Avisos").innerText), "el status del rechazo");
      assert(/Unauthorized/.test(tarjeta("Avisos").innerText), "falta el motivo: " + tarjeta("Avisos").innerText);
    });
  });

  await test("ajustes: un resultado viejo no hace pasar por contestada una prueba nueva", async () => {
    await conTelegram([{configured: true, pending: false, last: {ok: true, status: 200, detail: "", age_s: 600}, test: null}], {status: 200, body: {ok: true}}, async () => {
      await clic(probar());
      await until(() => /no contestó/.test(tarjeta("Avisos").innerText), "que diga que no contestó");
      assert(!/llegó/.test(tarjeta("Avisos").innerText), "dio por llegada una prueba que nadie contestó");
    });
  });

  await test("ajustes: al abrir muestra cómo salió el último aviso", async () => {
    await conTelegram([{configured: true, pending: false, last: {ok: false, status: -1, detail: "sin conexión con Telegram", age_s: 300}, test: null}],
      {status: 200, body: {ok: true}}, async () => {
      assert(/no salió/.test(tarjeta("Avisos").innerText) && /sin conexión/.test(tarjeta("Avisos").innerText), tarjeta("Avisos").innerText);
    });
  });

  await test("ajustes Telegram: cuenta los avisos que no salieron desde el arranque", async () => {
    await conTelegram([{configured: true, pending: false, last: {ok: false, status: 503, detail: "", age_s: 40}, test: null, sin_enviar: 2}],
      {status: 200, body: {ok: true}}, async () => {
      assert(/2 avisos sin enviar desde el arranque/.test(tarjeta("Avisos").innerText), tarjeta("Avisos").innerText);
    });
    await conTelegram([{configured: true, pending: false, last: {ok: true, status: 200, detail: "", age_s: 40}, test: null, sin_enviar: 1}],
      {status: 200, body: {ok: true}}, async () => {
      assert(/1 aviso sin enviar desde el arranque/.test(tarjeta("Avisos").innerText), tarjeta("Avisos").innerText);
    });
  });

  // ---- Ajustes sin lo que no aplica ----
  const hayEtiqueta = (raiz, t) => $$("label", raiz).some((l) => l.textContent === t && visible(l));
  // El modo de las luces se elige sólo en Luces: Ajustes lo dice y sigue lo guardado. Para ver el modo sensor,
  // el GET de la sala dice «sensor» sin tocar el master. La sección se abre para que visible() la vea.
  const cuartoAbierto = () => { const c = tarjeta("Sala"); if (c) c.open = true; return c; };
  const conCuartoSensor = async (fn) => {
    const real = await get("room"), f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/room") && !o?.method
      ? Promise.resolve(new Response(JSON.stringify({...real, light_mode: "sensor"}), {status: 200, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    try { await abrir("ajustes"); await fn(cuartoAbierto()); } finally { window.fetch = f0; pendiente = null; }
  };

  await test("ajustes: el modo de las luces no se elige en Ajustes: lo dice y lleva a Luces", async () => {
    await abrir("ajustes");
    const cuarto = cuartoAbierto(), texto = $("[data-modo-luces]", cuarto);
    assert(!campo(cuarto, "Luces") && !$("select", cuarto), "Ajustes todavía elige el modo de las luces");
    assert(texto && texto.dataset.modoLuces === "schedule" && /Luces por horario/.test(texto.textContent), "el texto del modo dice: " + texto?.textContent);
    assert($("a[href='#luces']", texto), "falta el enlace a Luces");
  });

  await test("ajustes: los lux no están en Sala, ni con sensor: se editan en Luces", async () => {
    await abrir("ajustes");
    const cuarto = cuartoAbierto();
    assert(campo(cuarto, "Nombre") && !hayEtiqueta(cuarto, "Prende con lux ≥") && !hayEtiqueta(cuarto, "Apaga con lux ≤"), "Ajustes muestra los lux con las luces por horario");
    await conCuartoSensor(async (c) => {
      assert(campo(c, "Nombre") && !hayEtiqueta(c, "Prende con lux ≥") && !hayEtiqueta(c, "Apaga con lux ≤"), "Ajustes muestra los lux con sensor");
    });
  });

  await test("ajustes: la sala manda los lux de una lectura fresca, no los de la carga de la página", async () => {
    await abrir("ajustes");
    const cuarto = cuartoAbierto(), nombre = campo(cuarto, "Nombre"), f0 = window.fetch, posts = [];
    const fresco = {...(await get("room")), on_lux: 450, off_lux: 120};
    window.fetch = (u, o) => {
      const url = String(u);
      if (url.endsWith("/cp/api/room") && o && o.method && o.method !== "GET") { posts.push(JSON.parse(o.body)); return Promise.resolve(new Response("{\"ok\":true}", {status: 200, headers: {"Content-Type": "application/json"}})); }
      if (url.endsWith("/cp/api/room") && !(o && o.method)) return Promise.resolve(new Response(JSON.stringify(fresco), {status: 200, headers: {"Content-Type": "application/json"}}));
      return f0(u, o);
    };
    try {
      await escribir(nombre, "Carpa 3");
      await clic(guardarPantalla());
      await until(() => posts.length === 1, "POST room");
      assert(posts[0].on_lux === 450 && posts[0].off_lux === 120, "no mandó la lectura fresca: " + JSON.stringify(posts[0]));
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("ajustes: si la lectura fresca de la sala falla, no guarda y muestra el error", async () => {
    await abrir("ajustes");
    const cuarto = cuartoAbierto(), nombre = campo(cuarto, "Nombre"), f0 = window.fetch, posts = [];
    window.fetch = (u, o) => {
      const url = String(u);
      if (url.endsWith("/cp/api/room") && o && o.method && o.method !== "GET") { posts.push(o.body); return Promise.resolve(new Response("{\"ok\":true}", {status: 200, headers: {"Content-Type": "application/json"}})); }
      if (url.endsWith("/cp/api/room") && !(o && o.method)) return Promise.resolve(new Response('{"error":"sin lectura de prueba"}', {status: 500, headers: {"Content-Type": "application/json"}}));
      return f0(u, o);
    };
    try {
      await escribir(nombre, "Carpa 4");
      await clic(guardarPantalla());
      await until(() => $("#app .barra-guardar .error-guardar"), "el error en la barra de guardar");
      const caja = $("#app .barra-guardar .error-guardar");
      assert(/sin lectura de prueba/.test(caja.textContent), "no muestra el error de la lectura: " + caja.textContent);
      assert(posts.length === 0, "guardó la sala sin lectura fresca: " + posts.length + " POST");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("ajustes: el resumen de Sala dice el nombre y quién manda las luces, y sigue lo que se edita", async () => {
    const room = await get("room");
    await abrir("ajustes");
    const cuarto = await until(() => tarjeta("Sala"), "la sección Sala");
    const resumen = () => $(".fila-sub", $(":scope > summary", cuarto))?.textContent;
    assert(resumen() === room.id + " · " + (room.light_mode === "sensor" ? "Luces por sensor" : "Luces por horario"), "resumen inicial: " + resumen());
    const nombre = campo(cuarto, "Nombre"), luces = room.light_mode === "sensor" ? "Luces por sensor" : "Luces por horario";
    nombre.value = "Carpa 2"; nombre.dispatchEvent(new Event("input"));
    assert(resumen() === "Carpa 2 · " + luces, "con nombre: " + resumen());
    nombre.value = " "; nombre.dispatchEvent(new Event("input"));
    assert(resumen() === "Sin nombre · " + luces, "sin nombre: " + resumen());
    pendiente = null;
    await conCuartoSensor(async (c) => {
      assert($(".fila-sub", $(":scope > summary", c))?.textContent === room.id + " · Luces por sensor", "con sensor guardado: " + $(".fila-sub", $(":scope > summary", c))?.textContent);
    });
    await abrir("estado"); await abrir("ajustes");
  });

  await test("ajustes: el WiFi del master sólo figura si este master lo maneja (state.wifi)", async () => {
    await conEstado((fx) => { fx.wifi = false; }, async () => {
      assert(!tarjeta("WiFi del master"), "figura el WiFi en un master que no lo maneja");
    }, "ajustes");
    await conEstado((fx) => { fx.wifi = true; }, async () => {
      assert(tarjeta("WiFi del master"), "falta el WiFi en un master que lo maneja");
    }, "ajustes");
  });

  await test("ajustes: el master de la PC no maneja el WiFi (el estado real dice wifi: false)", async () => {
    assert((await get("state")).wifi === false, "state.wifi = " + (await get("state")).wifi);
  });

  await test("ajustes: el Guardar del WiFi se deshabilita mientras va el pedido: un segundo toque no manda otro", async () => {
    await conEstado((fx) => { fx.wifi = true; }, async () => {
      const f1 = window.fetch;
      let pedidos = 0;
      window.fetch = (u, o) => String(u).endsWith("/cp/api/wifi")
        ? (pedidos++, new Promise((r) => setTimeout(() => r(new Response(JSON.stringify({ok: true, message: "WiFi cargado"}), {status: 200, headers: {"Content-Type": "application/json"}})), 400)))
        : f1(u, o);
      try {
        await escribir(campo(tarjeta("WiFi del master"), "Red"), "red-de-prueba");
        await escribir(campo(tarjeta("WiFi del master"), "Clave"), "clave123");
        const boton = guardarPantalla();
        boton.click(); boton.click();
        assert(pedidos === 1, "dos toques mandaron " + pedidos + " pedidos de WiFi");
        assert(boton.disabled, "el Guardar del WiFi queda habilitado mientras va el pedido");
        await until(() => !boton.disabled, "que el Guardar del WiFi vuelva a habilitarse");
      } finally { window.fetch = f1; }
    }, "ajustes");
  });

  await test("ajustes: la clave WiFi de 1 a 7 o de más de 63 bloquea Guardar; sin clave se confirma y va con open", async () => {
    await conEstado((fx) => { fx.wifi = true; }, async () => {
      const f1 = window.fetch;
      const enviados = [];
      window.fetch = (u, o) => String(u).endsWith("/cp/api/wifi")
        ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response(JSON.stringify({ok: true, message: "WiFi cargado"}), {status: 200, headers: {"Content-Type": "application/json"}})))
        : f1(u, o);
      const clave = () => campo(tarjeta("WiFi del master"), "Clave");
      try {
        await escribir(campo(tarjeta("WiFi del master"), "Red"), "casa");
        for (const corta of ["corta", "1234567", "x".repeat(64)]) {
          await escribir(clave(), corta);
          await until(() => guardarPantalla().disabled, "que Guardar se bloquee con una clave de " + corta.length + " caracteres");
        }
        assert(/entre 8 y 63/.test(tarjeta("WiFi del master").textContent), "no se ve el aviso del largo de la clave");
        await escribir(clave(), "x".repeat(63));
        await until(() => !guardarPantalla().disabled, "que Guardar se habilite con 63 caracteres");
        await escribir(clave(), "");
        await until(() => !guardarPantalla().disabled, "que Guardar se habilite con la clave vacía");
        await clic(guardarPantalla());
        const panel = $("[data-wifi-sin-clave]");
        assert(panel && !panel.hidden && enviados.length === 0, "red sin clave: no aparece el panel o mandó " + enviados.length);
        await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
        assert(panel.hidden && enviados.length === 0, "Cancelar no cierra el panel o mandó la red");
        await clic(guardarPantalla());
        await clic($$("button", panel).find((b) => b.textContent === "Guardar sin clave"));
        await until(() => enviados.length === 1, "que salga el pedido de la red sin clave");
        assert(enviados[0].open === true && enviados[0].password === "" && enviados[0].ssid === "casa", "pedido sin clave: " + JSON.stringify(enviados[0]));
        await escribir(clave(), "clave123");
        await until(() => !guardarPantalla().disabled, "que Guardar se habilite con una clave de 8");
        await clic(guardarPantalla());
        await until(() => enviados.length === 2, "que salga el pedido con clave");
        assert(enviados[1].password === "clave123" && !("open" in enviados[1]), "pedido con clave: " + JSON.stringify(enviados[1]));
      } finally { window.fetch = f1; }
    }, "ajustes");
  });

  await test("Telegram: un aviso reciente no contesta la prueba", async () => {
    await conTelegram([{configured: true, pending: false, last: {ok: true, age_s: 0}, test: null}], {status: 200, body: {ok: true}}, async () => {
      await clic(probar());
      await until(() => /no contestó/.test(tarjeta("Avisos").innerText), "prueba sin respuesta");
    });
  });

  await test("Telegram: error de sondeo se muestra y permite reintentar", async () => {
    await conTelegram([{configured: true, pending: false, last: null, test: null}, {status: 503, body: {error: "lectura fallida"}}], {status: 200, body: {ok: true}}, async () => {
      await clic(probar());
      await until(() => /No se pudo leer.*lectura fallida/.test(tarjeta("Avisos").innerText), "error de lectura");
      assert(!probar().disabled, "Probar quedó bloqueado");
    });
  });

  await test("navegación: un state tardío no pisa Ajustes ni instala timer", async () => {
    const f0 = window.fetch;
    const fx = await get("state");
    let responder;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/state") ? new Promise((r) => { responder = r; }) : f0(u, o);
    try {
      location.hash = "#estado"; go();
      await until(() => responder, "state pendiente");
      const liberar = responder;
      window.fetch = f0;
      await abrir("ajustes");
      liberar(new Response(JSON.stringify(fx)));
      await sleep(100);
      assert(tarjeta("Avisos") && timer === null, "state tardío pisó navegación");
    } finally { window.fetch = f0; }
  });

  await test("diseño: todos los botones usan las clases del sistema (primario, secundario .ghost, peligro .danger, sólo ícono .icon-btn) y miden lo mismo", async () => {
    for (const p of PANTALLAS) {
      await abrir(p);
      for (const b of $$("#app button")) {
        // chip-u, medida-u y comparar-u son los botones de alternar de Gráficos (medida-u: el chip de una medición; comparar-u: la opción «Comparar»); s0…s3, e0…e3 y luz sólo le dan su color.
        const t = b.textContent.trim(), c = [...b.classList].filter((x) => x !== "added" && !/^[se]\d$|^luz$|^chico$|^icono-orden$|^quitar-bloque$|^atajo-(icono|solo-nombre|tarea|pulsando|agregar)$/.test(x)).join(" ");
        // co2-cal: el ⚠ tocable dentro del rótulo de una tarjeta (abre el motivo); va en línea, como el «?» de ayuda.
        const alerta = /^co2-cal( |$)/.test(c);
        assert(alerta || ["", "ghost", "danger", "agregar", "enlace", "help", "flecha", "chip-u", "medida-u", "comparar-u", "icon-btn"].includes(c), p + ": el botón «" + t + "» tiene la clase «" + c + "», fuera del sistema");
        if (!visible(b)) continue;
        if (c !== "help" && c !== "enlace" && !alerta) assert(Math.round(b.getBoundingClientRect().height) >= 44, p + ": «" + t + "» mide " + b.getBoundingClientRect().height + " px");
        assert(!(t === "Agregar" && p !== "dispositivos") && t !== "Quitar", p + ": el botón dice sólo «" + t + "»: tiene que decir qué agrega o quita");
        if (/^Quitar/.test(t)) assert(c === "danger", p + ": «" + t + "» tiene que ser de peligro");
        if (/^Agregar|^Probar/.test(t)) assert(c === "ghost" || c === "agregar", p + ": «" + t + "» tiene que ser secundario o «agregar»");
        if (/^Guardar|^Dar de alta|^Registrar/.test(t)) assert(c === "", p + ": «" + t + "» tiene que ser primario");
      }
    }
  });

  await test("ajustes: Avanzado va cerrado, agrupado, y los number no aparecen como filas de vínculos", async () => {
    await abrir("dispositivos");
    const riego = tarjeta("riego");
    const av = $("details.avanzado", riego);
    assert(av && !av.open, "el Avanzado del riego tendría que estar cerrado");
    const titulos = $$("h3", av).map((x) => x.textContent);
    for (const t of ["Zonas", "Bomba"]) assert(titulos.includes(t), "falta el grupo " + t + ": " + titulos);
    assert(!titulos.includes("Cebado por zona"), "Avanzado todavía tiene Cebado por zona: " + titulos);
    const pot = $("details.avanzado", tarjeta("potencia"));
    // Con un único deshumidificador alcanza el rol; el canal sólo desambigua roles repetidos.
    assert(pot && $$("h3", pot).some((x) => x.textContent === "CH1 · Deshumidificador"), "falta la salida 1 con su borne y su nombre humano: " + $$("h3", pot).map((x) => x.textContent));
    assert(!$$("h3", pot).some((x) => x.textContent.includes("/")), "aparece una clave cruda");
    assert(!riego.innerText.includes("number/"), "hay entidades number/ como filas de vínculos");
    const clima = $("details.avanzado", tarjeta("clima1"));
    assert(clima && !$(".protecciones input", clima), "un clima sin ajustes ni zonas no tiene campos de protección");
  });

  await test("botón de configuración genérico: pide confirmación y manda el press; cancelar no manda nada", async () => {
    const reiniciar = {entity: "button/Reiniciar", name: "Reiniciar", value: null, unit: null, min: null, max: null, step: null, config: true, kind: "button"};
    await conLamparas(async (card, enviados) => {
      const av = $("details.avanzado", card); av.open = true;
      await clic(botonAjuste(av, "Reiniciar")); await sleep(30);
      await clic($("[data-confirmar] button.ghost", av)); await sleep(30);
      assert(enviados.length === 0, "cancelar no manda nada: " + JSON.stringify(enviados));
      await clic(botonAjuste(av, "Reiniciar")); await sleep(30);
      await clic($("[data-confirmar] button.danger", av)); await sleep(100);
      assert(JSON.stringify(enviados) === JSON.stringify([{device: "lamparas1", entity: "button/Reiniciar", value: 1}]), "confirmar manda el press: " + JSON.stringify(enviados));
    }, [reiniciar]);
  });

  await test("ajustes: zona max abierta 0 o menor que el mínimo da error rojo y desactiva Guardar", async () => {
    await conProteccionesRiego(async (card) => {
      const max = ajuste(card, "Zona max abierta (s)");
      await max.poner(0);
      assert(max.err() && max.msg.textContent.includes("bloquea"), "sin error con 0: " + max.msg.textContent);
      assert(max.btn.disabled && max.input.getAttribute("aria-invalid") === "true", "Guardar tendría que estar desactivado con 0");
      await max.poner(20);
      assert(max.err() && max.btn.disabled, "20 es menor que el mínimo abierta (30)");
      await max.poner(120);
      assert(!max.err() && !max.btn.disabled, "120\u00a0s es válido: " + max.msg.textContent);
      const min = ajuste(card, "Zona min abierta (s)");
      await min.poner(121);
      assert(min.err() && max.btn.disabled, "el mínimo no puede quedar por encima del máximo");
    });
  });

  await test("ajustes: un valor válido se guarda en el nodo y uno fuera de límites no se manda", async () => {
    await conAvanzado("riego", async (card) => {
      const bomba = ajuste(card, "Bomba max (s)");
      const antes = await valorNodo("riego", "number/Bomba max");
      try {
        await bomba.poner(5000);
        assert(bomba.btn.disabled && bomba.err(), "5000 pasa del máximo del nodo (3600)");
        await bomba.poner(0);
        assert(bomba.btn.disabled, "0 está debajo del mínimo del nodo (1)");
        await bomba.poner(777);
        assert(!bomba.btn.disabled, "777 es válido");
        await clic(bomba.btn);
        for (let i = 0; i < 50 && (await valorNodo("riego", "number/Bomba max")) !== 777; i++) await sleep(100);
        assert((await valorNodo("riego", "number/Bomba max")) === 777, "no llegó al nodo");
      } finally { await post("devices/setting", {device: "riego", entity: "number/Bomba max", value: antes}); }
    });
  });

  await test("ajustes: una salida con rol deshumidificador no admite apagado menos de 180 s; el duty máximo se calcula y avisa arriba de 95 %", async () => {
    await conAvanzado("potencia", async (card) => {
      const sal = $("#salida-1", card);
      sal.open = true;
      const apagado = ajuste(sal, "Mínimo apagado (s)");
      await apagado.poner(100);
      assert(apagado.btn.disabled && apagado.err() && apagado.msg.textContent.includes("180"), "100\u00a0s de apagado tendría que dar error");
      await apagado.poner(300);
      assert(!apagado.btn.disabled, "300\u00a0s es válido");
      const prendido = ajuste(sal, "Marcha acumulada (s)");
      const descanso = ajuste(sal, "Descanso (s)");
      const nota = $("#duty-salida-1", card);
      await prendido.poner(0);
      assert(nota.textContent.includes("Sin tope"), "sin tope de marcha: " + nota.textContent);
      await prendido.poner(2700);
      await descanso.poner(300);
      assert(nota.textContent.includes("≈ 90\u00a0%") && nota.textContent.includes("45\u00a0min prendido") && nota.textContent.includes("5\u00a0min de descanso"), "duty: " + nota.textContent);
      assert(!nota.classList.contains("warn"), "90\u00a0% no es para avisar");
      await prendido.poner(7200);
      assert(nota.classList.contains("warn") && nota.textContent.includes("95"), "96\u00a0% tendría que avisar: " + nota.textContent);
      assert(!prendido.btn.disabled, "el aviso ámbar deja guardar");
    });
  });

  await test("ajustes sala conserva prime_s al guardar solo la sala", async () => {
    const original = await get("room");
    const prime = original.prime_s.map((_, i) => [17, 23][i] ?? 0);
    try {
      const seeded = await post("room", {...original, prime_s: prime});
      assert(seeded.ok, "no se pudo preparar prime_s: " + JSON.stringify(seeded));
      assert(JSON.stringify((await get("room")).prime_s) === JSON.stringify(prime), "el setup no guardó prime_s");
      let body = null;
      const f0 = window.fetch;
      window.fetch = async (url, options) => {
        if (String(url).endsWith("/cp/api/room") && options?.method === "POST") body = JSON.parse(options.body);
        return f0(url, options);
      };
      try {
        await abrir("ajustes");
        const cuarto = tarjeta("Sala");
        assert(cuarto, "no se encontró la tarjeta Sala");
        await escribir(campo(cuarto, "Nombre"), original.id + " prueba");
        const guardar = guardarPantalla();
        assert(guardar && !guardar.disabled, "no se encontró Guardar cambios habilitado");
        await clic(guardar);
        await until(() => body !== null, "POST de Guardar Sala");
        assert(body.prime_s === undefined, "Guardar Sala no debe mandar prime_s (el API conserva el guardado): " + JSON.stringify(body));
        await until(async () => JSON.stringify((await get("room")).prime_s) === JSON.stringify(prime), "prime_s conservado por el API");
      } finally { window.fetch = f0; }
    } finally {
      const current = await get("room");
      await post("room", {...current, id: original.id, light_mode: original.light_mode, prime_s: original.prime_s || [0, 0, 0, 0]});
    }
  });

  // ---- rediseño fase 1 (feat/web-diseno-2): sistema visual, tema, jerarquía por pantalla, cargando/fallas, cambios sin guardar ----
  // Cualquier color CSS (rgb, oklch, #hex) a [r, g, b]: lo pinta un canvas y se lee el píxel.
  const lienzo = document.createElement("canvas").getContext("2d", {willReadFrequently: true});
  const rgbDe = (s) => { lienzo.clearRect(0, 0, 1, 1); lienzo.fillStyle = s; lienzo.fillRect(0, 0, 1, 1); return [...lienzo.getImageData(0, 0, 1, 1).data.slice(0, 3)]; };

  const luminancia = ([r, g, b]) => { const f = (v) => { v /= 255; return v <= 0.03928 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; }; return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b); };

  const contraste = (a, b) => { const [x, y] = [luminancia(rgbDe(a)), luminancia(rgbDe(b))].sort((p, q) => q - p); return (x + 0.05) / (y + 0.05); };

  const enTema = async (tema, fn) => {
    const raiz = document.documentElement, antes = raiz.dataset.theme;
    raiz.dataset.theme = tema; await sleep(30);
    try { await fn(); } finally { if (antes === undefined) delete raiz.dataset.theme; else raiz.dataset.theme = antes; }
  };

  await test("diseño: el texto del botón primario es un token propio (--on-primary) y cumple contraste en claro y en oscuro", async () => {
    for (const tema of ["light", "dark"]) await enTema(tema, async () => {
      const b = document.createElement("button"); b.textContent = "x"; document.body.append(b);
      const cs = getComputedStyle(b), ink = getComputedStyle(document.documentElement).getPropertyValue("--ink").trim(), on = getComputedStyle(document.documentElement).getPropertyValue("--on-primary").trim();
      const c = contraste(cs.color, cs.backgroundColor);
      b.remove();
      assert(on && on.toLowerCase() !== ink.toLowerCase() || tema === "light", "--on-primary tiene que ser propio, no --ink");
      assert(c >= 4.5, "el botón primario en " + tema + " tiene contraste " + c.toFixed(2) + ":1 (mínimo 4,5)");
    });
  });

  await test("diseño: tipografía y espacios salen de tokens (16 px de texto, 13 de ayuda, 34 de métrica, escala 4-32)", async () => {
    const cs = getComputedStyle(document.documentElement);
    for (const [k, v] of Object.entries({"--t-texto": "16px", "--t-etiqueta": "14px", "--t-ayuda": "13px", "--t-titulo": "18px", "--t-metrica": "34px", "--s1": "4px", "--s2": "8px", "--s3": "12px", "--s4": "16px", "--s5": "24px", "--s6": "32px"}))
      assert(cs.getPropertyValue(k).trim() === v, k + " = " + cs.getPropertyValue(k));
    assert(getComputedStyle(document.body).fontSize === "16px", "el texto base es de " + getComputedStyle(document.body).fontSize);
    await abrir("estado");
    assert(/tabular/.test(getComputedStyle($(".metric .big")).fontVariantNumeric), "las métricas llevan números tabulares");
    const big = $$(".metric .big");
    assert(big.length === ($(".metric.co2") ? 4 : 3) && big.every((e) => e.getBoundingClientRect().right <= innerWidth && e.scrollWidth <= e.clientWidth + 1), "las cuatro métricas no entran en el ancho: " + big.map((e) => e.scrollWidth + "/" + e.clientWidth));
    assert(big.every((e) => e.getBoundingClientRect().bottom < innerHeight), "las cuatro métricas tienen que entrar en la primera pantalla");
  });

  await test("tema: Ajustes ofrece Sistema / Claro / Oscuro, se aplica al tocar y queda guardado en el celular", async () => {
    localStorage.removeItem("cp-tema"); aplicarTema();  // dispositivo sin elección guardada: lo que otros tests dejaron no cuenta
    await abrir("ajustes");
    try {
      const card = tarjeta("Apariencia");
      assert(card, "falta la tarjeta Apariencia");
      const boton = (t) => $$("button", card).find((b) => b.textContent === t);
      assert(["Sistema", "Claro", "Oscuro"].every((t) => boton(t)), "botones: " + $$("button", card).map((b) => b.textContent));
      assert(boton("Oscuro").getAttribute("aria-pressed") === "true" && document.documentElement.dataset.theme === "dark" && localStorage.getItem("cp-tema") === null, "arranca en Oscuro");
      await clic(boton("Oscuro"));
      const raiz = document.documentElement;
      assert(raiz.dataset.theme === "dark" && localStorage.getItem("cp-tema") === "oscuro" && getComputedStyle(raiz).colorScheme === "dark", "oscuro: " + raiz.dataset.theme + " " + localStorage.getItem("cp-tema") + " " + getComputedStyle(raiz).colorScheme);
      const meta = document.querySelector('meta[name="theme-color"]').content;
      assert(meta.toLowerCase() === getComputedStyle(raiz).getPropertyValue("--head").trim().toLowerCase() && boton("Oscuro").getAttribute("aria-pressed") === "true", "theme-color no acompaña al tema: " + meta);
      const fondoOscuro = getComputedStyle(document.body).backgroundColor;
      await clic(boton("Claro"));
      assert(raiz.dataset.theme === "light" && getComputedStyle(raiz).colorScheme === "light" && getComputedStyle(document.body).backgroundColor !== fondoOscuro, "claro no cambió los colores");
      await clic(boton("Sistema"));
      assert(raiz.dataset.theme === undefined && localStorage.getItem("cp-tema") === "sistema" && boton("Sistema").getAttribute("aria-pressed") === "true", "Sistema tiene que volver a seguir al dispositivo");
    } finally { localStorage.removeItem("cp-tema"); aplicarTema(); }
  });

  await test("tema: el color de acento se elige con una muestra o libre, queda guardado y un color libre se lee en los dos temas", async () => {
    localStorage.removeItem("cp-tema"); localStorage.removeItem("cp-acento"); aplicarTema(); aplicarAcento();
    await abrir("ajustes");
    const raiz = document.documentElement, acento = () => getComputedStyle(raiz).getPropertyValue("--accent").trim().toUpperCase();
    try {
      const card = tarjeta("Apariencia"), muestra = (k) => $('button[data-acento="' + k + '"]', card);
      const claves = $$("button[data-acento]", card).map((b) => b.dataset.acento);
      assert(claves[0] === "verde" && claves.at(-1) === "amarillo" && muestra("verde").getAttribute("aria-pressed") === "true" && acento() === "#86C29E", "arranque: " + claves + " " + acento());
      // Congruencia: «Otro» mide lo mismo que las muestras, y las muestras forman columna (no siguen al largo del nombre).
      const celdas = [...$(".acentos", card).children], altos = new Set(celdas.map((c) => Math.round(c.getBoundingClientRect().height)));
      const xs = new Set($$(".acentos .muestra-acento, .acentos input.color-libre", card).map((e) => Math.round(e.getBoundingClientRect().left - e.parentElement.getBoundingClientRect().left)));
      assert(celdas.length === 8 && altos.size === 1 && xs.size === 1, "alturas " + [...altos] + " · muestras a " + [...xs] + " px del borde");
      await clic(muestra("azul"));
      assert(localStorage.getItem("cp-acento") === "azul" && acento() === "#86B3E0" && muestra("azul").getAttribute("aria-pressed") === "true", "azul en oscuro: " + acento());
      await clic($$("button[data-tema]", card).find((b) => b.dataset.tema === "claro"));
      assert(acento() === "#1F5FBF", "azul en claro: " + acento());
      // Un amarillo puro no se lee sobre blanco: se oscurece hasta 4,5:1, y en oscuro queda como está.
      const libre = $("input.color-libre", card);
      libre.value = "#ffee00"; libre.dispatchEvent(new Event("change"));
      await sleep(50);
      assert(localStorage.getItem("cp-acento") === "#ffee00" && contraste(getComputedStyle(muestra("verde")).color, "rgb(255, 255, 255)") >= 4.5 && acento() !== "#FFEE00", "libre en claro: " + acento());
      await clic($$("button[data-tema]", tarjeta("Apariencia")).find((b) => b.dataset.tema === "oscuro"));
      assert(acento() === "#FFEE00" && getComputedStyle(raiz).getPropertyValue("--on-accent").trim() === "#000000", "libre en oscuro: " + acento());
    } finally { localStorage.removeItem("cp-tema"); localStorage.removeItem("cp-acento"); aplicarTema(); aplicarAcento(); }
  });

  await test("ajustes: las secciones van dentro de .lista y la versión queda fuera", async () => {
    await abrir("ajustes", true);
    const lista = $("#app > .lista");
    assert(lista, "falta #app > .lista");
    const secciones = $$("#app details.ajustes-seccion");
    assert(secciones.length > 0 && secciones.every((d) => d.parentElement === lista), "alguna sección quedó fuera de .lista");
    const version = $("#app > .ajustes-version");
    assert(version && !version.closest(".lista") && /^Versión /.test(version.textContent), "la versión no quedó fuera de .lista: " + (version && version.textContent));
  });

  await test("tema: el acento cambia el acento; fondo y tarjetas quedan los del sistema visual", async () => {
    const color = (token) => { const p = document.createElement("i"); p.style.color = "var(" + token + ")"; document.body.append(p);
      const c = getComputedStyle(p).color; p.remove(); return c; };
    try {
      localStorage.removeItem("cp-acento"); aplicarAcento();
      const acento = color("--accent"), fondo = color("--surface-soft");
      localStorage.setItem("cp-acento", "violeta"); aplicarAcento();
      assert(color("--accent") !== acento, "violeta no cambió el acento: " + color("--accent"));
      assert(color("--surface-soft") === fondo, "el acento tiñó el fondo: " + color("--surface-soft") + " / " + fondo);
    } finally { localStorage.removeItem("cp-acento"); aplicarTema(); aplicarAcento(); }
  });

  await test("ajustes: el resumen de Apariencia dice tema y acento, y el de Avisos dice si Telegram está activo", async () => {
    const resumenDe = (titulo) => $(".fila-sub", $(":scope > summary", tarjeta(titulo)));
    localStorage.setItem("cp-tema", "claro"); localStorage.setItem("cp-acento", "azul"); aplicarTema(); aplicarAcento();
    try {
      await conTelegram([{configured: true, pending: false, last: null, test: null}], {status: 200, body: {}}, async () => {
        assert(resumenDe("Apariencia")?.textContent === "Claro · Azul · Español", "resumen de Apariencia: " + resumenDe("Apariencia")?.textContent);
        assert(resumenDe("Avisos")?.textContent === "Telegram activo", "resumen de Avisos: " + resumenDe("Avisos")?.textContent);
      });
      await conTelegram([{configured: false, pending: false, last: null, test: null}], {status: 200, body: {}}, async () => {
        assert(resumenDe("Avisos")?.textContent === "Sin Telegram", "resumen de Avisos sin Telegram: " + resumenDe("Avisos")?.textContent);
      });
    } finally { localStorage.removeItem("cp-tema"); localStorage.removeItem("cp-acento"); aplicarTema(); aplicarAcento(); }
  });

  await test("tema: los botones de tema van en un .seg y marcan el elegido con aria-pressed", async () => {
    localStorage.removeItem("cp-tema"); aplicarTema();
    try {
      await abrir("ajustes", true);
      const temas = () => $$("button[data-tema]", tarjeta("Apariencia"));
      const grupo = temas()[0].parentElement;
      assert(temas().length === 3 && temas().every((b) => b.parentElement === grupo) && grupo.classList.contains("seg"), "los temas no están en un contenedor .seg: " + grupo.className);
      await clic(temas().find((b) => b.dataset.tema === "claro"));
      assert(temas().every((b) => b.getAttribute("aria-pressed") === String(b.dataset.tema === "claro")), "aria-pressed tras elegir Claro: " + temas().map((b) => b.dataset.tema + "=" + b.getAttribute("aria-pressed")).join(" "));
    } finally { localStorage.removeItem("cp-tema"); aplicarTema(); }
  });

  await test("ajustes: cada contraseña (Acceso, WiFi, MQTT) tiene Ver, que muestra u oculta el campo y cambia su texto y aria-pressed", async () => {
    const alternar = async (card, etiqueta) => {
      const input = campo(card, etiqueta);
      assert(input && input.type === "password", etiqueta + ": no es un campo de clave");
      const ver = input.nextElementSibling;
      assert(ver && ver.tagName === "BUTTON" && ver.textContent === "Ver" && ver.getAttribute("aria-pressed") === "false", etiqueta + ": falta el botón Ver al lado del campo");
      await clic(ver);
      assert(input.type === "text" && ver.textContent === "Ocultar" && ver.getAttribute("aria-pressed") === "true", etiqueta + ": Ver no mostró la clave");
      await clic(ver);
      assert(input.type === "password" && ver.textContent === "Ver" && ver.getAttribute("aria-pressed") === "false", etiqueta + ": Ocultar no volvió a ocultarla");
    };
    await abrir("ajustes", true);
    const acceso = tarjeta("Acceso");
    await clic($(":scope > summary", acceso));
    const activo = $("input[type=checkbox]", acceso);
    if (!activo.checked) await clic(activo);
    await alternar(acceso, "Contraseña");
    const integraciones = tarjeta("Integraciones");
    await clic($(":scope > summary", integraciones));
    await habilitarMqttParaTest(integraciones);
    await alternar(integraciones, "Clave (*** = sin cambios)");
    await conEstado((fx) => { fx.wifi = true; }, async () => {
      await alternar(tarjeta("WiFi del master"), "Clave");
    }, "ajustes");
  });

  await test("ajustes: secciones Sala, Apariencia, Avisos, Historial, Integraciones, Respaldo y Acceso; el historial sólo avisa si falla", async () => {
    const lista = ["Sala", "Apariencia", "Avisos", "Historial", "Integraciones", "Respaldo", "Acceso"];
    const marcaHistorial = () => $(":scope > summary .marca-problema", tarjeta("Historial"));
    await conEstado((fx) => { fx.storage = {kind: "disk", ok: true, last_error: null}; }, async () => {
      const t = $$("#app > .lista > .card h2").map((x) => x.textContent).filter((x) => lista.includes(x));
      assert(t.join() === lista.join(), "secciones: " + t);
      assert(/Los datos se guardan en el disco del master/.test(tarjeta("Historial").innerText) && !tarjeta("Historial").querySelector(".notice"), "disco sano: " + tarjeta("Historial").innerText);
      assert(!$$("button, input", tarjeta("Historial")).length, "Historial conserva la exportación");
      assert(marcaHistorial().hidden, "triángulo con el disco sano");
    }, "ajustes");
    await conEstado((fx) => { fx.storage = {kind: "sd", ok: false, last_error: "SD no disponible"}; }, async () => {
      assert(/No se pudo guardar el historial en la tarjeta SD del master: SD no disponible/.test(tarjeta("Historial").innerText) && tarjeta("Historial").querySelector(".notice") && !tarjeta("Historial").querySelector(".notice.error"), "SD con falla: " + tarjeta("Historial").innerText);
      assert(!marcaHistorial().hidden && marcaHistorial().getAttribute("aria-label") === "No se pudo guardar el historial", "sin triángulo con la SD fallando");
    }, "ajustes");
    await conEstado((fx) => { fx.storage = {kind: "none", ok: false, last_error: null}; }, async () => {
      assert(/No hay dónde guardar el historial/.test(tarjeta("Historial").innerText), "sin destino: " + tarjeta("Historial").innerText);
      assert(marcaHistorial().hidden, "triángulo sin destino, que no es una falla");
    }, "ajustes");
  });

  await test("ajustes: Zigbee2MQTT guarda broker, puerto, usuario y clave («***» no pisa la que hay) y el tema base", async () => {
    const antes = await get("settings");
    try {
      await abrir("ajustes");
      const card = tarjeta("Integraciones");
      await habilitarMqttParaTest(card);
      assert(card, "falta Integraciones en un master que soporta MQTT");
      const guardar = () => guardarPantalla();
      await escribir(campo(card, "Broker (host o IP)"), "broker.local");
      await escribir(campo(card, "Puerto"), "0");
      await sleep(50);
      assert(guardar().disabled, "un puerto 0 tendría que bloquear Guardar");
      await escribir(campo(card, "Puerto"), "1884");
      await escribir(campo(card, "Usuario"), "cp");
      await escribir(campo(card, "Clave (*** = sin cambios)"), "secreta1");
      await escribir(campo(card, "Tema base"), "z2m/cuarto");
      await clic(guardar());
      await until(async () => (await get("settings")).mqtt_host === "broker.local", "que guarde el broker");
      let s = await get("settings");
      assert(s.mqtt_port === 1884 && s.mqtt_user === "cp" && s.mqtt_base_topic === "z2m/cuarto" && s.mqtt_password === "***", "ajustes: " + JSON.stringify(s));
      await abrir("ajustes");
      const card2 = tarjeta("Integraciones");
      assert(campo(card2, "Clave (*** = sin cambios)").value === "***" && /Sin conexión con el broker/.test(card2.innerText), "recarga: " + card2.innerText);
      const marcaMq = $(":scope > summary .marca-problema", card2);
      assert(marcaMq && !marcaMq.hidden && marcaMq.getAttribute("aria-label") === "Sin conexión con el broker", "Integraciones sin broker no lleva el triángulo");
      await escribir(campo(card2, "Usuario"), "cp2");
      await clic(guardarPantalla());
      await until(async () => (await get("settings")).mqtt_user === "cp2", "que guarde el usuario");
      s = await post("settings", {mqtt_host: "", mqtt_password: "", mqtt_user: ""});
    } finally { await post("settings", {mqtt_host: antes.mqtt_host, mqtt_user: antes.mqtt_user, mqtt_password: "", mqtt_port: antes.mqtt_port, mqtt_base_topic: antes.mqtt_base_topic}); }
  });

  await test("ajustes: Avisos muestra los tiempos del master y Guardar los manda (30, 7, 20 y 300)", async () => {
    const antes = await get("settings");
    try {
      await post("settings", {alert_repeat_min: 10, device_silent_min: 5, sensor_no_reading_min: 10, door_open_min: 10, signal_max_age_s: 180});
      await abrir("ajustes");
      let card = tarjeta("Avisos");
      assert(card, "falta Avisos en Ajustes");
      const campos = () => [campo(card, "Repetir el mismo aviso cada (min, 0 = una vez)"), campo(card, "Equipo sin señal, avisar tras (min)"),
        campo(card, "Sensor sin lectura, avisar tras (min)"), campo(card, "Puerta abierta, avisar tras (min)"), campo(card, "Edad máxima de una señal (s)")];
      const valores = () => campos().map((c) => c.value).join("|");
      assert(valores() === "10|5|10|10|180", "defaults en pantalla: " + valores());
      const [repetir, silencio, sinLectura, puerta, edad] = campos();
      await escribir(repetir, "30");
      await escribir(silencio, "7");
      await escribir(sinLectura, "20");
      await escribir(puerta, "25");
      await escribir(edad, "300");
      await clic(guardarPantalla());
      await until(async () => (await get("settings")).signal_max_age_s === 300, "que guarde los tiempos de Avisos");
      const s = await get("settings");
      assert(s.alert_repeat_min === 30 && s.device_silent_min === 7 && s.sensor_no_reading_min === 20 && s.door_open_min === 25, "ajustes: " + JSON.stringify(s));
      await abrir("ajustes");
      card = tarjeta("Avisos");
      assert(valores() === "30|7|20|25|300", "recarga: " + valores());
    } finally {
      await post("settings", {alert_repeat_min: antes.alert_repeat_min, device_silent_min: antes.device_silent_min,
        sensor_no_reading_min: antes.sensor_no_reading_min, door_open_min: antes.door_open_min, signal_max_age_s: antes.signal_max_age_s});
    }
  });

  await test("ajustes avisos: temperatura alta y baja vienen en 0 (no avisan), se guardan y la baja no puede pasar a la alta", async () => {
    const antes = await get("settings");
    try {
      assert(antes.temp_high_c === 0 && antes.temp_low_c === 0, "de fábrica tendrían que venir en 0: " + JSON.stringify(antes));
      await abrir("ajustes");
      const card = $('#app [data-seccion-ajustes="avisos"]');
      assert(card, "Ajustes no tiene la sección Avisos");
      card.open = true;
      const alta = campo(card, "Temperatura alta, avisar desde (°C)"), baja = campo(card, "Temperatura baja, avisar por debajo de (°C)");
      assert(alta.value === "0" && baja.value === "0", "en pantalla: " + alta.value + "|" + baja.value);
      await escribir(alta, "30");
      await escribir(baja, "31");
      await sleep(50);
      assert(guardarPantalla().disabled && /menor que la alta/.test(card.innerText), "la baja sobre la alta tendría que bloquear Guardar");
      await escribir(baja, "17.5");
      await sleep(50);
      await clic(guardarPantalla());
      await until(async () => (await get("settings")).temp_low_c === 17.5, "que guarde la temperatura");
      assert((await get("settings")).temp_high_c === 30, "alta: " + JSON.stringify(await get("settings")));
    } finally {
      await post("settings", {temp_high_c: antes.temp_high_c ?? 0, temp_low_c: antes.temp_low_c ?? 0});
    }
  });

  await test("ajustes avisos: vaciar un aviso que dice «Apagado» lo apaga en el master", async () => {
    const antes = await get("settings"), claves = ["temp_high_c", "temp_low_c", "duty_high_pct"];
    try {
      await post("settings", {temp_high_c: 31, temp_low_c: 12, duty_high_pct: 90});
      await abrir("ajustes");
      const card = tarjeta("Avisos");
      card.open = true;
      for (const k of claves) {
        await escribir($("[data-campo=" + k + "]", card), "");
        assert(/Apagado: no avisa/.test($('[data-aviso-estado="' + k + '"]', card).textContent), k + " vacío no dice que queda apagado");
      }
      await clic(guardarPantalla());
      await until(() => $(".barra-guardar").hidden, "que guarde los avisos");
      const s = await get("settings");
      assert(claves.every((k) => s[k] === 0), "el master sigue avisando: " + claves.map((k) => k + "=" + s[k]).join(" "));
    } finally {
      await post("settings", Object.fromEntries(claves.map((k) => [k, antes[k]])));
    }
  });

  // Ajustes queda abierta un rato en un celular mientras otro cambia algo: guardar manda sólo lo que se tocó acá.
  await test("ajustes avisos: guardar un aviso no pisa el tope de CO2 que otro cambió con la pantalla abierta", async () => {
    const antes = await get("settings"), tope = antes.co2_max_ppm === 1100 ? 1000 : 1100, puerta = antes.door_open_min === 7 ? 8 : 7;
    try {
      await abrir("ajustes");
      const card = tarjeta("Avisos");
      const r = await post("settings", {co2_max_ppm: tope});
      assert(r.ok, "el otro celular no pudo guardar: " + r.error);
      await escribir(campo(card, "Puerta abierta, avisar tras (min)"), puerta);
      await clic(guardarPantalla());
      await until(() => $(".barra-guardar").hidden, "que guarde los avisos");
      const s = await get("settings");
      assert(s.door_open_min === puerta, "no guardó lo suyo: " + s.door_open_min);
      assert(s.co2_max_ppm === tope, "volvió atrás el tope de CO2: " + s.co2_max_ppm);
    } finally {
      await post("settings", {co2_max_ppm: antes.co2_max_ppm, door_open_min: antes.door_open_min});
    }
  });

  await test("ajustes: cambiar el nombre de la sala no vuelve atrás el modo de luces que otro cambió con la pantalla abierta", async () => {
    const antes = await get("room"), {id, on_lux, off_lux} = antes, modo = antes.light_mode === "sensor" ? "schedule" : "sensor";
    try {
      await abrir("ajustes");
      const r = await post("room", {id, on_lux, off_lux, light_mode: modo});
      assert(r.ok, "el otro celular no pudo guardar: " + r.error);
      await escribir(campo(tarjeta("Sala"), "Nombre"), id + " nueva");
      await clic(guardarPantalla());
      await until(() => $(".barra-guardar").hidden, "que guarde el nombre");
      const ahora = await get("room");
      assert(ahora.id === id + " nueva", "no guardó el nombre: " + ahora.id);
      assert(ahora.light_mode === modo, "volvió atrás el modo de luces: " + ahora.light_mode);
    } finally {
      await post("room", antes);
    }
  });

  await test("ajustes: un tiempo de Avisos fuera de rango, con decimales o vacío bloquea Guardar y Probar sin tocar el master", async () => {
    const antes = await get("settings");
    await abrir("ajustes");
    const card = tarjeta("Avisos");
    assert(card, "falta Avisos en Ajustes");
    const repetir = campo(card, "Repetir el mismo aviso cada (min, 0 = una vez)"), edad = campo(card, "Edad máxima de una señal (s)");
    const probar = [...card.querySelectorAll("button")].find((b) => b.textContent === "Guardar y probar");
    assert(probar, "falta el botón Guardar y probar en Avisos");
    await escribir(repetir, "121");
    await sleep(50);
    assert(guardarPantalla().disabled && probar.disabled, "121 min tendría que bloquear Guardar y Probar");
    assert(/entre 0 y 120/.test(card.innerText), "el error no dice el rango: " + card.innerText);
    await escribir(repetir, "10.5");
    await sleep(50);
    assert(guardarPantalla().disabled, "un tiempo con decimales tendría que bloquear Guardar");
    assert(/entero/.test(card.innerText), "el error no dice que tiene que ser entero: " + card.innerText);
    await escribir(repetir, "");
    await sleep(50);
    assert(guardarPantalla().disabled, "un tiempo vacío tendría que bloquear Guardar");
    await escribir(repetir, "10");
    await escribir(edad, "59");
    await sleep(50);
    assert(guardarPantalla().disabled && probar.disabled, "59 s tendría que bloquear Guardar y Probar");
    await escribir(edad, "180");
    await sleep(50);
    const s = await get("settings");
    assert(s.alert_repeat_min === antes.alert_repeat_min && s.signal_max_age_s === antes.signal_max_age_s, "un valor inválido cambió el master: " + JSON.stringify(s));
  });

  await test("ajustes: la barra guarda Sala e Integraciones y refresca MQTT sin reemplazar los campos", async () => {
    const antes = await get("settings"), cuartoAntes = await get("room");
    try {
      await abrir("ajustes");
      const cuarto = tarjeta("Sala"), zb = tarjeta("Integraciones");
      await habilitarMqttParaTest(zb);
      const nombre = campo(cuarto, "Nombre"), original = nombre.value;
      await escribir(nombre, "cuarto_editado");
      await escribir(campo(zb, "Broker (host o IP)"), "broker.local");
      await escribir(campo(zb, "Usuario"), "cp_zb");
      await clic(guardarPantalla());
      await until(async () => (await get("settings")).mqtt_host === "broker.local", "que guarde el broker");
      await until(() => /Sin conexión con el broker/.test(tarjeta("Integraciones").innerText), "que Integraciones muestre el estado nuevo sin recargar");
      assert(nombre.isConnected && nombre.value === "cuarto_editado", "Guardar de Zigbee2MQTT borró la edición de Sala: " + (nombre.isConnected ? nombre.value : "(se redibujó la pantalla)"));
      assert($(".sin-guardar", cuarto).hidden && (await get("room")).id === "cuarto_editado", "la barra no guardó Sala");
      assert($(".sin-guardar", tarjeta("Integraciones")).hidden, "el aviso de Integraciones sigue encendido después de guardarla");
      await escribir(nombre, original);
      pendiente = null;
    } finally { await post("room", cuartoAntes); await post("settings", {mqtt_host: antes.mqtt_host, mqtt_user: antes.mqtt_user, mqtt_password: "***", mqtt_port: antes.mqtt_port, mqtt_base_topic: antes.mqtt_base_topic}); pendiente = null; }
  });

  await test("integracion portada: el orden conserva la pausa pendiente y el borrador de una tarea rechazada", async () => {
    const st = await get("state"), room = st.room || "cuarto";
    const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(room);
    const anterior = localStorage.getItem(prefsKey), f0 = window.fetch, calls = [];
    const orden = ["riego", "tareas", "pendientes", "atajos", "fase", "mediciones", "salidas", "sensores", "notas"];
    localStorage.setItem(prefsKey, JSON.stringify({vistas: [], portada: {visibles: orden, orden}}));
    window.fetch = (u, o = {}) => {
      const path = String(u).split("/cp/api/")[1];
      if (path === "tasks") {
        calls.push(o.method === "POST" ? "post" : "get");
        return Promise.resolve(o.method === "POST"
          ? new Response('{"error":"resultado incierto"}', {status: 503})
          : new Response('{"tasks":[]}'));
      }
      if (o.method === "POST" && (path === "manual" || path?.startsWith("irrigate"))) calls.push("orden");
      return f0(u, o);
    };
    try {
      await conEstado((fx) => {
        fx.irrigation = {...fx.irrigation, running: true, zone: 1, stage: "pause_requested", remaining_s: 120, minutes: 5, queue: []};
      }, async () => {
        const ids = $$("#app [data-portada]").map((el) => el.dataset.portada);
        assert(ids[0] === "riego" && !ids.includes("tareas"), "no aplicó el orden combinado: " + ids);
        await abrir("control/tareas");  // el editor de tareas vive en Control › Tareas; Estado tiene la tarjeta chica
        await until(() => $("[data-saved-tasks]"), "la tarjeta de tareas");
        await nuevaTarea();
        const field = (name) => $("[data-draft='tarea:nueva:" + name + "']");
        const set = (name, value) => { const el = field(name); assert(el, "falta " + name); el.value = value; el.dispatchEvent(new Event("input", {bubbles: true})); };
        set("nombre", "Borrador sin confirmar"); set("minutos", "7");
        await clic($$("button", $("[data-saved-tasks]")).find((b) => b.textContent === "Guardar tarea"));
        await until(() => calls.includes("post") && calls.slice(calls.indexOf("post") + 1).includes("get")
          && $$("button", $("[data-saved-tasks]")).some((b) => b.textContent === "Guardar tarea" && !b.disabled), "relectura y fin del guardado rechazado");
        assert(calls.filter((c) => c === "post").length === 1 && !calls.includes("orden"), "el guardado se reenvió o ejecutó una orden: " + calls);
        assert(field("nombre").value === "Borrador sin confirmar" && field("minutos").value === "7", "el rechazo borró los campos de la tarea");
        assert(!$(".task-row") && !$$(".toast").some((t) => /Tarea guardada/.test(t.textContent)), "el rechazo anunció o mostró una tarea guardada");
        await abrir("riego", true);
        const riego = await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora de Riego");
        const pausando = $$("button", riego).find((b) => b.textContent === "Pausando…");
        assert(pausando?.disabled && /confirmar bomba apagada/.test(riego.textContent), "perdió la espera de confirmación al ordenar la tarjeta");
        assert(!/Riego pausado/.test(riego.textContent), "la petición de pausa se presentó como confirmada");
        const pref = JSON.parse(localStorage.getItem(prefsKey));
        assert(JSON.stringify(pref.portada.orden) === JSON.stringify(orden), "la interacción alteró preferencias de portada");
      });
    } finally {
      window.fetch = f0;
      for (const k of Object.keys(drafts)) if (k.startsWith("tarea:nueva:")) delete drafts[k];
      $$(".toast").forEach((t) => t.remove());
      if (anterior === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, anterior);
    }
  });

  await test("validación: puerto MQTT decimal bloquea guardar sin enviar y entero valido habilita", async () => {
    await abrir("ajustes");const card=tarjeta("Integraciones");await habilitarMqttParaTest(card);const port=campo(card,"Puerto"),button=guardarPantalla(),before=port.value,f0=window.fetch;let posts=0;
    window.fetch=(u,o)=>{if(String(u).includes("/cp/api/settings")&&o?.method==="POST")posts++;return f0(u,o);};
    try {await escribir(port,1883.5);assert(button.disabled,"puerto decimal permite guardar");button.click();assert(posts===0,"puerto decimal enviado");await escribir(port,1883);assert(!button.disabled,"puerto entero bloqueado");}
    finally {window.fetch=f0;await escribir(port,before);pendiente=null;}
  });

  await test("ajustes: cada tarjeta con Guardar avisa sus cambios sin guardar (lux, token, WiFi, Integraciones, acceso)", async () => {
    await conEstado((fx) => { fx.wifi = true; }, async () => {
      const cu = tarjeta("Sala"), av = tarjeta("Avisos"), wf = tarjeta("WiFi del master"), ac = tarjeta("Acceso"), ig = tarjeta("Integraciones");
      for (const [nombre, card] of [["Sala", cu], ["Avisos", av], ["WiFi del master", wf], ["Acceso", ac]]) assert(card, "no está la tarjeta " + nombre);
      const campoDe = (card, etiqueta) => { const el = campo(card, etiqueta); assert(el, "no está el campo «" + etiqueta + "»"); return el; };
      const ida = async (card, nombre, el, nuevo) => {
        assert(card && $(".sin-guardar", card) && $(".sin-guardar", card).hidden, nombre + ": falta el aviso o arranca encendido");
        const orig = el.value;
        await escribir(el, nuevo);
        assert(!$(".sin-guardar", card).hidden, nombre + ": no avisa el cambio");
        await escribir(el, orig);
        assert($(".sin-guardar", card).hidden, nombre + ": volver a lo guardado no limpia el aviso");
      };
      const nombreCu = campoDe(cu, "Nombre"), nombreOriginal = nombreCu.value;
      await escribir(nombreCu, "Carpa 9");
      assert(!$(".sin-guardar", cu).hidden, "la sala no avisa el nombre");
      await escribir(nombreCu, nombreOriginal);
      assert($(".sin-guardar", cu).hidden, "volver al nombre guardado no limpia el aviso de la sala");
      await ida(av, "token", campoDe(av, "Token del bot"), "123456:XYZ");
      await ida(wf, "WiFi", campoDe(wf, "Red"), "red-prueba");
      await ida(ac, "acceso", campoDe(ac, "Contraseña"), "clave-prueba");
      if (ig) await ida(ig, "Integraciones", campoDe(ig, "Tema base"), "zigbee-prueba");
      pendiente = null;
    }, "ajustes");
  });

  await test("ajustes: guardar la tarjeta de la sala limpia su aviso sin guardar y conserva lo escrito", async () => {
    await abrir("ajustes");
    const cu = tarjeta("Sala");
    assert(cu, "no está la tarjeta Sala");
    const nombre = campo(cu, "Nombre");
    assert(nombre, "no está el campo Nombre de la sala");
    const orig = nombre.value, nuevo = orig + " prueba";
    await escribir(nombre, nuevo);
    assert($(".sin-guardar", cu) && !$(".sin-guardar", cu).hidden, "la sala no avisa el cambio");
    await clic(guardarPantalla());
    await sleep(500);
    assert(nombre.isConnected && nombre.value === nuevo, "guardar la sala perdió lo escrito");
    assert($(".sin-guardar", cu).hidden, "guardado la sala, el aviso sigue encendido");
    await escribir(nombre, orig);
    await clic(guardarPantalla());
    await sleep(500);
    pendiente = null;
  });

  await test("ajustes-flight-red: POST con A responde después de editar B y mantiene borrador y aviso de salida", async () => {
    await abrir("ajustes");
    const roomOriginal = await get("room"), cu = tarjeta("Sala"), nombre = campo(cu, "Nombre");
    assert(cu && nombre, "no está el campo Nombre de la sala");
    const A = roomOriginal.id + "_A", B = roomOriginal.id + "_B";
    const f0 = window.fetch;
    let liberar, bodyAntesRespuesta = null, respuestaRealizada = false;
    window.fetch = (u, o = {}) => {
      if (String(u).endsWith("/cp/api/room") && o.method === "POST") {
        bodyAntesRespuesta = o.body;
        return new Promise((resolve, reject) => {
          liberar = async () => {
            try { const r = await f0(u, o); respuestaRealizada = true; resolve(r); return r; }
            catch (e) { reject(e); throw e; }
          };
        });
      }
      return f0(u, o);
    };
    try {
      await escribir(nombre, A);
      const boton = guardarPantalla();
      assert(boton, "no está Guardar en Sala");
      // El «Guardado» de la cabecera reemplaza al anterior: se espera un globo nuevo, no uno más.
      const toastsAntes = new Set($$(".toast"));
      boton.click();
      await until(() => liberar, "POST room pendiente");
      await escribir(nombre, B);
      const antesRespuesta = {body: bodyAntesRespuesta, dom: nombre.value,
        dirty: !$(".sin-guardar", cu).hidden, pending: !respuestaRealizada};
      await liberar();
      await until(() => $$(".toast").some((t) => !toastsAntes.has(t)), "confirmación de guardado");
      const backend = await get("room");
      const despuesRespuesta = {backend: backend.id, dom: nombre.value,
        dirty: !$(".sin-guardar", cu).hidden, pending: !respuestaRealizada};
      location.hash = "#fases";
      await sleep(180);
      const salida = {hash: location.hash, aviso: !!$(".aviso-salida")};
      const pedido = JSON.parse(bodyAntesRespuesta);
      assert(pedido.id === A && antesRespuesta.dom === B && antesRespuesta.dirty && antesRespuesta.pending &&
        backend.id === A && despuesRespuesta.dom === B && despuesRespuesta.dirty && salida.hash === "#ajustes" && salida.aviso,
        "snapshot antes/después de responder: " + JSON.stringify({fixtureOriginal: roomOriginal, antesRespuesta, despuesRespuesta, salida, requestBodyRaw: bodyAntesRespuesta}));
    } finally {
      if (liberar && !respuestaRealizada) { try { await liberar(); } catch (_) {} }
      window.fetch = f0;
      pendiente = null;
      try { await post("room", roomOriginal); } finally { await abrir("ajustes"); }
    }
  });

  await test("ajustes-flight-reject: POST rechazado mantiene el borrador y el aviso", async () => {
    await abrir("ajustes");
    const cu = tarjeta("Sala"), nombre = campo(cu, "Nombre"), f0 = window.fetch;
    assert(cu && nombre, "no está el campo Nombre de la sala");
    window.fetch = (u, o = {}) => String(u).endsWith("/cp/api/room") && o.method === "POST"
      ? Promise.resolve(new Response('{"error":"rechazo de prueba"}', {status: 400, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      const borrador = nombre.value + "_rechazo";
      await escribir(nombre, borrador);
      const boton = guardarPantalla();
      assert(boton, "no está Guardar en Sala");
      boton.click();
      await until(() => $$(".toast").some((t) => t.textContent === "rechazo de prueba"), "el error de POST");
      assert(nombre.value === borrador && !$(".sin-guardar", cu).hidden,
        "POST rechazado marcó el formulario como guardado: " + JSON.stringify({dom: nombre.value, dirty: !$(".sin-guardar", cu).hidden}));
    } finally { window.fetch = f0; pendiente = null; await abrir("ajustes"); }
  });

  await test("ajustes: con un cambio sin guardar, salir pregunta y Seguir editando se queda", async () => {
    await abrir("ajustes");
    const avisos = tarjeta("Avisos");
    assert(avisos, "no está la tarjeta Avisos");
    const tok = campo(avisos, "Token del bot");
    assert(tok, "no está el campo Token del bot");
    const orig = tok.value;
    await escribir(tok, "123456:XYZ");
    location.hash = "#fases"; await sleep(150);
    assert(location.hash === "#ajustes" && $(".aviso-salida") && /Hay cambios sin guardar en Ajustes/.test($(".aviso-salida").innerText), "no frenó la salida de Ajustes: " + location.hash);
    await clic($$(".aviso-salida button").find((b) => b.textContent === "Seguir editando"));
    await escribir(tok, orig);
    pendiente = null;
  });

  await test("ajustes: Historial queda sin CSV ni selector de fecha", async () => {
    assert(graficosApp.utilidades.fechaLocal(new Date(2026, 8, 30, 21, 30)) === "2026-09-30" && graficosApp.utilidades.fechaLocal(new Date(2026, 0, 5, 0, 10)) === "2026-01-05", "fechaLocal: " + graficosApp.utilidades.fechaLocal(new Date(2026, 8, 30, 21, 30)));
    await abrir("ajustes");
    assert(!$("input[type=date]", tarjeta("Historial")) && !$$("button", tarjeta("Historial")).length, "quedó exportación en Historial");
  });

  const respuestaAjustes = (data, status = 200) => new Response(JSON.stringify(data), {status, headers: {"Content-Type": "application/json"}});

  const valorSintetico = (etiqueta) => etiqueta + "-" + Math.random().toString(36).slice(2);

  const ajustesMock = async (hooks = {}) => {
    const state = await get("state"), room = await get("room");
    state.wifi = true;
    const controls = {
      state, room, settings: {telegram_token: "", telegram_chat: "", alert_repeat_min: 10, device_silent_min: 5,
        sensor_no_reading_min: 10, door_open_min: 10, light_night_min: 0, signal_max_age_s: 180, co2_rise_ppm_min: 30, co2_max_ppm: 1500, co2_door_min: 0,
        web_password_enabled: false, web_password: "***",
        mqtt: {supported: true, connected: false, devices_seen: 0}, mqtt_host: "broker-base",
        mqtt_port: 1883, mqtt_user: "user-base", mqtt_password: "***", mqtt_base_topic: "topic-base"},
      telegram: {configured: true, pending: false, last: null, test: {ok: true, status: 200}},
      settingsPosts: [], wifiPosts: [], telegramTests: 0, settingsAcked: false,
      releaseSettingsPost: null, releaseWifiPost: null, releaseSettingsGet: null, releaseSettingsGets: []
    };
    const json = (value, status = 200) => respuestaAjustes(value, status);
    const f0 = window.fetch;
    window.fetch = (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/state" && !o.method) return Promise.resolve(json(controls.state));
      if (path === "/cp/api/room" && !o.method) return Promise.resolve(json(controls.room));
      if (path === "/cp/api/settings" && !o.method) {
        if (hooks.settingsGet) return hooks.settingsGet(controls, json);
        return Promise.resolve(json(controls.settings));
      }
      if (path === "/cp/api/settings" && o.method === "POST") {
        const body = JSON.parse(o.body); controls.settingsPosts.push(body);
        if (hooks.settingsPost) return hooks.settingsPost(body, controls, json);
        return Promise.resolve(json({ok: true}));
      }
      if (path === "/cp/api/wifi" && o.method === "POST") {
        const body = JSON.parse(o.body); controls.wifiPosts.push(body);
        if (hooks.wifiPost) return hooks.wifiPost(body, controls, json);
        return Promise.resolve(json({message: "Guardado"}));
      }
      if (path === "/cp/api/telegram" && !o.method) return Promise.resolve(json(controls.telegram));
      if (path === "/cp/api/telegram/test" && o.method === "POST") {
        controls.telegramTests++;
        return Promise.resolve(json({ok: true}));
      }
      return Promise.resolve(json({error: "ruta no prevista en el mock"}, 404));
    };
    const restore = () => { window.fetch = f0; pendiente = null; };
    try {
      await abrir("ajustes");
      return {controls, restore};
    } catch (e) { restore(); throw e; }
  };

  const esperarToastNuevo = (previos, texto) => until(() => $$(".toast").find((t) => !previos.has(t) && t.textContent === texto), "toast nuevo de " + texto);

  const runAjusteFlight = async ({cardName, fields, buttonText = "Guardar cambios", endpoint, checkA, prepare, reject = false, toastOk = "Guardado"}) => {
    const hook = (body, c, json) => new Promise((resolve) => {
      c.releaseSettingsPost = (status = 200) => {
        if (status < 400) c.settings = {...c.settings, ...body};
        resolve(status < 400 ? json({ok: true, message: "Guardado"}) : json({error: "Rechazo simulado"}, status));
      };
    });
    const mock = await ajustesMock(endpoint === "wifi" ? {wifiPost: hook} : {settingsPost: hook});
    let liberar = null;
    try {
      const card = tarjeta(cardName);
      assert(card, "no se encontró la tarjeta " + cardName);
      if (prepare) await prepare(card);
      const inputs = fields.map((f) => campo(card, f.label));
      assert(inputs.every(Boolean), "faltan campos del formulario " + cardName);
      for (let i = 0; i < inputs.length; i++) await escribir(inputs[i], fields[i].a);
      const button = buttonText === "Guardar cambios" ? guardarPantalla() : $$('button', card).find((b) => b.textContent === buttonText);
      assert(button, "no se encontró el botón del formulario " + cardName);
      const toastAntes = new Set($$(".toast"));
      button.click();
      await until(() => mock.controls.releaseSettingsPost, "POST A pendiente de " + cardName);
      liberar = mock.controls.releaseSettingsPost;
      const bodyA = endpoint === "wifi" ? mock.controls.wifiPosts[0] : mock.controls.settingsPosts[0];
      for (let i = 0; i < inputs.length; i++) await escribir(inputs[i], fields[i].b);
      assert(checkA(bodyA), cardName + ": el request no conservó A");
      assert(inputs.every((input, i) => input.value === fields[i].b), cardName + ": no se pudo editar B durante el POST");
      assert(!$(".sin-guardar", card).hidden, cardName + ": B no quedó pendiente antes del ACK");
      liberar(reject ? 503 : 200); liberar = null;
      await esperarToastNuevo(toastAntes, reject ? "Rechazo simulado" : toastOk);
      const actual = tarjeta(cardName), actualInputs = fields.map((f) => campo(actual, f.label));
      assert(actualInputs.every((input, i) => input.value === fields[i].b), cardName + ": el ACK reemplazó el DOM B");
      assert(!$(".sin-guardar", actual).hidden, cardName + ": el ACK de A limpió B");
      if (reject) {
        for (let i = 0; i < actualInputs.length; i++) await escribir(actualInputs[i], fields[i].original);
        assert($(".sin-guardar", actual).hidden, cardName + ": el rechazo cambió la base previa");
        assert(!button.disabled, cardName + ": el rechazo no habilitó reintento");
      } else {
        location.hash = "#estado";
        await until(() => $(".aviso-salida"), cardName + ": aviso de salida con B sucio");
        assert(location.hash === "#ajustes", cardName + ": la edición B no protegió la navegación");
        await clic($$(".aviso-salida button").find((b) => b.textContent === "Seguir editando"));
      }
    } finally {
      if (liberar) liberar();
      mock.restore();
    }
  };

  await test("ajustes-flight-avisos: Guardar A deja B dirty después del ACK", async () => {
    const tokenA = valorSintetico("token-A"), tokenB = valorSintetico("token-B");
    const chatA = valorSintetico("chat-A"), chatB = valorSintetico("chat-B");
    await runAjusteFlight({cardName: "Avisos", endpoint: "settings",
      fields: [{label: "Token del bot", a: tokenA, b: tokenB, original: ""},
        {label: "Chat", a: chatA, b: chatB, original: ""}],
      checkA: (b) => b?.telegram_token === tokenA && b?.telegram_chat === chatA});
  });

  await test("ajustes-flight-wifi: Guardar A deja B dirty después del ACK", async () => {
    const ssidA = valorSintetico("ssid-A"), ssidB = valorSintetico("ssid-B");
    const claveA = valorSintetico("wifi-A"), claveB = valorSintetico("wifi-B");
    await runAjusteFlight({cardName: "WiFi del master", endpoint: "wifi",
      fields: [{label: "Red", a: ssidA, b: ssidB, original: ""},
        {label: "Clave", a: claveA, b: claveB, original: ""}],
      checkA: (b) => b?.ssid === ssidA && b?.password === claveA});
  });

  await test("ajustes-flight-integraciones: Guardar A deja B dirty después del ACK", async () => {
    await runAjusteFlight({cardName: "Integraciones", endpoint: "settings",
      fields: [{label: "Broker (host o IP)", a: "broker-A.example.invalid", b: "broker-B.example.invalid", original: "broker-base"}],
      checkA: (b) => b?.mqtt_host === "broker-A.example.invalid" && b?.mqtt_password === "***"});
  });

  // Con la clave A guardada, la página se recarga para entrar con ella; B sigue sin guardar, así que salir pregunta antes.
  await test("ajustes-flight-acceso: Guardar A deja la contraseña B dirty después del ACK", async () => {
    const passA = valorSintetico("auth-A"), passB = valorSintetico("auth-B"), recargas = window.__recargasParaEntrar;
    await runAjusteFlight({cardName: "Acceso", endpoint: "settings", toastOk: "Listo. El navegador va a pedir la clave nueva",
      prepare: async (card) => { const enabled = $("input[type=checkbox]", card); assert(enabled, "no se encontró el toggle de Acceso"); if (!enabled.checked) enabled.click(); },
      fields: [{label: "Contraseña", a: passA, b: passB, original: "***"}, {label: "Repetir contraseña", a: passA, b: passB, original: ""}],
      checkA: (b) => b?.web_password_enabled === true && b?.web_password === passA});
    assert(window.__recargasParaEntrar === recargas + 1, "no recargó una vez para entrar con A");
    assert(window.__sinGuardarAlRecargar === true, "B no frena la recarga");
  });

  await test("ajustes-flight-rechazo: WiFi conserva B y la base previa si el POST A falla", async () => {
    const ssidA = valorSintetico("ssid-A"), ssidB = valorSintetico("ssid-B");
    const claveA = valorSintetico("wifi-A"), claveB = valorSintetico("wifi-B");
    await runAjusteFlight({cardName: "WiFi del master", endpoint: "wifi", reject: true,
      fields: [{label: "Red", a: ssidA, b: ssidB, original: ""},
        {label: "Clave", a: claveA, b: claveB, original: ""}],
      checkA: (b) => b?.ssid === ssidA && b?.password === claveA});
  });

  await test("ajustes-flight-avisos-prueba: Guardar y probar guarda el request A sin limpiar B", async () => {
    const tokenA = valorSintetico("test-token-A"), tokenB = valorSintetico("test-token-B");
    const chatA = valorSintetico("test-chat-A"), chatB = valorSintetico("test-chat-B");
    const anteriorTG = TG_MS; TG_MS = 2;
    const hook = (body, c, json) => new Promise((resolve) => {
      c.releaseSettingsPost = () => { c.settings = {...c.settings, ...body}; resolve(json({ok: true})); };
    });
    const mock = await ajustesMock({settingsPost: hook});
    let liberar = null;
    try {
      const card = tarjeta("Avisos"), token = campo(card, "Token del bot"), chat = campo(card, "Chat");
      assert(card && token && chat, "faltan campos de Avisos");
      await escribir(token, tokenA); await escribir(chat, chatA);
      $$('button', card).find((b) => b.textContent === "Guardar y probar").click();
      await until(() => mock.controls.releaseSettingsPost, "POST A de prueba Telegram pendiente");
      liberar = mock.controls.releaseSettingsPost;
      await escribir(token, tokenB); await escribir(chat, chatB);
      const bodyA = mock.controls.settingsPosts[0];
      assert(bodyA?.telegram_token === tokenA && bodyA?.telegram_chat === chatA, "la prueba Telegram no capturó A");
      assert(!$(".sin-guardar", card).hidden, "B no quedó pendiente antes del ACK de prueba");
      liberar(); liberar = null;
      await until(() => mock.controls.telegramTests === 1, "POST de prueba Telegram simulado");
      await until(() => /Prueba: llegó/.test($$("p", card).map((p) => p.textContent).join(" ")), "respuesta de prueba Telegram simulada");
      assert(token.value === tokenB && chat.value === chatB && !$(".sin-guardar", card).hidden,
        "el ACK de la prueba Telegram limpió o reemplazó B");
    } finally { if (liberar) liberar(); TG_MS = anteriorTG; mock.restore(); }
  });

  const mqttVuelo = async (afterAck, afterGet, options = {}) => {
    let acknowledged = false;
    const post = (body, c, json) => new Promise((resolve) => {
      c.releaseSettingsPost = () => { c.settings = {...c.settings, ...body}; acknowledged = true; resolve(json({ok: true})); };
    });
    const settingsGet = options.settingsGet || ((c, json) => {
      if (!acknowledged) return Promise.resolve(json(c.settings));
      const snapshot = {...c.settings, mqtt: {...c.settings.mqtt}, mqtt_password: "***"};
      return new Promise((resolve, reject) => {
        const release = () => options.rejectGet ? reject(new Error("GET simulado fallido")) : resolve(json(snapshot));
        c.releaseSettingsGets.push(release); c.releaseSettingsGet = release;
      });
    });
    const mock = await ajustesMock({settingsPost: post, settingsGet});
    try { const handoff = await afterAck(mock.controls); await afterGet(handoff); } finally { mock.restore(); }
  };

  await test("ajustes-flight-mqtt-mascara: GET del ACK normaliza sólo password A y conserva los otros campos B", async () => {
    const passA = valorSintetico("mqtt-A");
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), pass = campo(card, "Clave (*** = sin cambios)");
      await escribir(host, "broker-mqtt-A.example.invalid"); await escribir(pass, passA);
      const toasts = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST MQTT A");
      await escribir(host, "broker-mqtt-B.example.invalid");
      const bodyA = c.settingsPosts[0];
      assert(bodyA?.mqtt_host === "broker-mqtt-A.example.invalid" && bodyA?.mqtt_password === passA, "POST MQTT no capturó A");
      c.releaseSettingsPost(); await esperarToastNuevo(toasts, "Guardado");
      await until(() => c.releaseSettingsGet, "GET de settings tras ACK MQTT");
      assert(!$(".sin-guardar", card).hidden, "el host B dejó de estar pendiente durante GET");
      return c.releaseSettingsGet;
    }, async (releaseGet) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), pass = campo(card, "Clave (*** = sin cambios)");
      releaseGet(); await until(() => pass.value === "***", "normalización de la clave A a máscara");
      assert(host.value === "broker-mqtt-B.example.invalid" && !$(".sin-guardar", card).hidden, "GET A marcó también el host B como guardado");
      await escribir(host, "broker-mqtt-A.example.invalid");
      assert($(".sin-guardar", card).hidden, "baseline A no se normalizó a máscara sin absorber otros B");
    });
  });

  await test("ajustes-flight-mqtt-snapshot-crudo: puerto y clave A conservan baseline exacto tras GET", async () => {
    const passA = " " + valorSintetico("mqtt-espacios") + " ";
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), port = campo(card, "Puerto"), pass = campo(card, "Clave (*** = sin cambios)");
      await escribir(host, "broker-crudo.example.invalid"); await escribir(port, "01883"); await escribir(pass, passA);
      const toasts = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST MQTT con puerto crudo");
      const bodyA = c.settingsPosts[0];
      assert(bodyA?.mqtt_port === 1883 && bodyA?.mqtt_password === passA, "el mock no recibió la normalización de API esperada");
      c.releaseSettingsPost(); await esperarToastNuevo(toasts, "Guardado");
      await until(() => c.releaseSettingsGet, "GET de settings con puerto crudo");
      assert($(".sin-guardar", card).hidden, "el snapshot A confundió el puerto API normalizado con el DOM crudo");
      return c.releaseSettingsGet;
    }, async (releaseGet) => {
      const card = tarjeta("Integraciones"), port = campo(card, "Puerto"), pass = campo(card, "Clave (*** = sin cambios)");
      releaseGet(); await until(() => pass.value === "***", "normalización de clave sintética a máscara");
      pass.dispatchEvent(new Event("input", {bubbles: true})); await sleep(30);
      assert(port.value === "01883" && $(".sin-guardar", card).hidden, "la máscara dejó dirty el snapshot A sin edición B");
    });
  });

  await test("ajustes-flight-mqtt-password-B: GET del ACK no pisa una clave B escrita durante GET", async () => {
    const passA = valorSintetico("mqtt-A"), passB = valorSintetico("mqtt-B");
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), pass = campo(card, "Clave (*** = sin cambios)");
      await escribir(host, "broker-mqtt-A.example.invalid"); await escribir(pass, passA);
      const toasts = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST MQTT A");
      const bodyA = c.settingsPosts[0];
      assert(bodyA?.mqtt_password === passA, "POST MQTT no capturó clave A");
      c.releaseSettingsPost(); await esperarToastNuevo(toasts, "Guardado");
      await until(() => c.releaseSettingsGet, "GET de settings tras ACK MQTT");
      await escribir(pass, passB);
      return c.releaseSettingsGet;
    }, async (releaseGet) => {
      const card = tarjeta("Integraciones"), pass = campo(card, "Clave (*** = sin cambios)");
      releaseGet(); await sleep(30);
      assert(pass.value === passB && !$(".sin-guardar", card).hidden, "GET settings pisó o limpió la clave B");
    });
  });

  await test("ajustes-flight-mqtt-get-falla: confirma A y conserva B dirty si falla el refresh", async () => {
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), estado = $("p.mute", card);
      const hostA = "broker-post-confirmado.example.invalid", hostB = "broker-b-durante-get.example.invalid";
      await escribir(host, hostA);
      const toasts = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST MQTT A antes del GET fallido");
      assert(c.settingsPosts[0]?.mqtt_host === hostA, "POST A no capturó el host enviado");
      await escribir(host, hostB);
      c.releaseSettingsPost(); await esperarToastNuevo(toasts, "Guardado");
      await until(() => c.releaseSettingsGet, "GET MQTT pendiente para rechazo");
      return {release: c.releaseSettingsGet, card, host, hostA, hostB, estado};
    }, async ({release, card, host, hostA, hostB, estado}) => {
      release();
      await until(() => estado.textContent.includes("GET simulado fallido"), "estado de refresh fallido");
      assert(host.value === hostB && !$(".sin-guardar", card).hidden, "el GET fallido borró B o limpió su aviso");
      await escribir(host, hostA);
      assert($(".sin-guardar", card).hidden, "el GET fallido anuló el ACK confirmado del POST A");
    }, {rejectGet: true});
  });

  await test("ajustes-flight-mqtt-get-fuera-de-orden: GET A tardío no pisa GET B confirmado", async () => {
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), pass = campo(card, "Clave (*** = sin cambios)"), estado = $("p.mute", card);
      const hostA = "broker-refresh-A.example.invalid", hostB = "broker-refresh-B.example.invalid";
      c.settings.mqtt = {supported: true, connected: true, devices_seen: 1};
      await escribir(host, hostA);
      const toastsA = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST A MQTT");
      const bodyA = c.settingsPosts[0];
      assert(bodyA?.mqtt_host === hostA && bodyA?.mqtt_password === "***", "POST A MQTT no conservó snapshot/máscara");
      c.releaseSettingsPost(); await esperarToastNuevo(toastsA, "Guardado");
      await until(() => c.releaseSettingsGets.length === 1, "GET A retenido");
      const releaseA = c.releaseSettingsGets[0];

      c.settings.mqtt = {supported: true, connected: false, devices_seen: 0, last_error: "estado B simulado"};
      await escribir(host, hostB);
      const toastsB = new Set($$(".toast")); guardarPantalla().click();
      await until(() => c.settingsPosts.length === 2 && c.releaseSettingsPost, "POST B MQTT");
      const bodyB = c.settingsPosts[1];
      assert(bodyB?.mqtt_host === hostB && bodyB?.mqtt_password === "***", "POST B MQTT no capturó B con password máscara");
      c.releaseSettingsPost(); await esperarToastNuevo(toastsB, "Guardado");
      await until(() => c.releaseSettingsGets.length === 2, "GET B retenido");
      return {releaseA, releaseB: c.releaseSettingsGets[1], card, host, pass, estado, hostB};
    }, async ({releaseA, releaseB, card, host, pass, estado, hostB}) => {
      releaseB();
      await until(() => pass.value === "***" && estado.textContent.includes("estado B simulado"), "GET B confirma estado y máscara");
      assert(host.value === hostB && $(".sin-guardar", card).hidden, "B no quedó limpio después de su GET");
      const estadoB = estado.textContent;
      releaseA(); await sleep(50);
      assert(host.value === hostB && $(".sin-guardar", card).hidden, "GET A tardío restauró baseline A o dejó B dirty");
      assert(estado.textContent === estadoB, "GET A tardío reemplazó el estado de B");
    });
  });

  await test("ajustes-flight-mqtt-generacion: GET viejo no toca Ajustes tras cambiar de pantalla", async () => {
    const passAvalue = valorSintetico("generation-mqtt-A");
    await mqttVuelo(async (c) => {
      const card = tarjeta("Integraciones"), host = campo(card, "Broker (host o IP)"), pass = campo(card, "Clave (*** = sin cambios)"), estado = $("p.mute", card);
      await escribir(host, "broker-generacion-A.example.invalid"); await escribir(pass, passAvalue);
      const passA = pass.value, estadoA = estado.textContent, toasts = new Set($$(".toast"));
      guardarPantalla().click();
      await until(() => c.releaseSettingsPost, "POST MQTT A de generación");
      c.releaseSettingsPost(); await esperarToastNuevo(toasts, "Guardado");
      await until(() => c.releaseSettingsGet, "GET MQTT pendiente de generación");
      location.hash = "#estado";
      await until(() => $("#seccion").textContent === "Estado" && !$(".cargando"), "pantalla nueva");
      return {release: c.releaseSettingsGet, pass, estado, passA, estadoA};
    }, async ({release, pass, estado, passA, estadoA}) => {
      release(); await sleep(30);
      assert(pass.value === passA && estado.textContent === estadoA, "GET MQTT viejo escribió sobre la generación anterior");
      assert($("#seccion").textContent === "Estado", "GET MQTT viejo alteró la pantalla actual");
    });
  });

  await test("diseño C: barra de Ajustes captura sólo secciones sucias y conserva el lote A aunque se edite B", () => conDiseno(async (fx) => {
    await abrir("ajustes");
    const nombre = campo(tarjeta("Sala"), "Nombre"), token = campo(tarjeta("Avisos"), "Token del bot");
    await escribir(nombre, "cuarto A"); await escribir(token, "token A");
    let liberar;
    fx.interceptar = (path) => path === "room" ? new Promise((r) => { liberar = () => r(fx.json({ok: true})); }) : null;
    guardarPantalla().click(); await until(() => liberar, "primer POST del lote");
    await escribir(token, "token B"); liberar();
    await until(() => fx.llamadas.length === 2 && !guardarPantalla().disabled, "fin del lote");
    assert(fx.llamadas[0].path === "room" && fx.llamadas[1].body.telegram_token === "token A", "el lote incorporó B o cambió de orden");
    assert(!fx.llamadas.some((p) => Object.hasOwn(p.body, "mqtt_host") || Object.hasOwn(p.body, "web_password")), "guardó secciones limpias");
    assert(token.value === "token B" && !$(".sin-guardar", tarjeta("Avisos")).hidden && !$(".barra-guardar").hidden, "el lote limpió B");
    assert($(".sin-guardar", tarjeta("Sala")).hidden, "Sala no quedó aceptado");
  }));

  await test("diseño C: un rechazo conserva cambios y permite reintentar desde la barra", () => conDiseno(async (fx) => {
    await abrir("ajustes");
    const input = campo(tarjeta("Sala"), "Nombre"); await escribir(input, "pendiente");
    fx.interceptar = () => fx.json({error: "Rechazo de diseño"}, 400);
    await clic(guardarPantalla());
    assert(!$(".barra-guardar").hidden && !guardarPantalla().disabled && input.value === "pendiente", "el rechazo limpió o bloqueó el borrador");
    assert($$(".toast").some((t) => /Rechazo de diseño/.test(t.textContent)), "ocultó el error de API");
    fx.interceptar = null; await clic(guardarPantalla());
    await until(() => $(".barra-guardar").hidden, "barra oculta tras reintento aceptado");
  }));

  await test("diseño C: Ajustes es una lista de un nivel; MQTT, Contraseña y Restaurar se muestran al habilitar o abrir", () => conDiseno(async () => {
    await abrir("ajustes", true);
    const secciones = $$("#app > .lista > details.ajustes-seccion");
    const titulos = secciones.map((d) => $("h2", d).textContent);
    assert(titulos.join("|") === "Sala|Apariencia|Avisos|Historial|Integraciones|Respaldo|Diagnóstico|Acceso", "secciones incorrectas: " + titulos.join("|"));
    assert(secciones.every((d) => !d.open && !$("details.ajustes-seccion", d)), "hay secciones abiertas o anidadas");
    const integraciones = tarjeta("Integraciones"); await clic($(":scope > summary", integraciones));
    assert(integraciones.open && !visible(campo(integraciones, "Broker (host o IP)")), "MQTT muestra los campos apagado");
    await clic($("input[type=checkbox]", integraciones));
    assert(visible(campo(integraciones, "Broker (host o IP)")), "MQTT no mostró sus campos");
    const acceso = tarjeta("Acceso"); await clic($(":scope > summary", acceso));
    assert(!visible(campo(acceso, "Contraseña")), "contraseña visible al estar deshabilitada");
    await clic($("input[type=checkbox]", acceso)); assert(visible(campo(acceso, "Contraseña")), "no mostró la contraseña");
    const respaldo = tarjeta("Respaldo"); await clic($(":scope > summary", respaldo));
    const restaurar = $("details.restaurar-respaldo", respaldo);
    assert(!restaurar.open && !visible($$("button", restaurar).find((b) => b.textContent === "Elegir archivo")), "restauración abierta");
    const historial = tarjeta("Historial"); await clic($(":scope > summary", historial));
    assert(!$$("input, button, a", historial).length && /Los datos se guardan/.test(historial.textContent), "Historial conserva exportación u ocultó almacenamiento");
  }));

  await test("diseño C: Guardar y probar Telegram guarda una vez y manda la prueba existente", () => conDiseno(async (fx) => {
    const previo = TG_MS; TG_MS = 2;
    try {
      await abrir("ajustes");
      const avisos = tarjeta("Avisos");
      await escribir(campo(avisos, "Token del bot"), "token-de-prueba");
      await escribir(campo(avisos, "Chat"), "chat-de-prueba");
      const boton = $$("button", avisos).find((b) => b.textContent === "Guardar y probar");
      assert(boton, "falta Guardar y probar");
      await clic(boton);
      await until(() => /Prueba: llegó/.test(avisos.textContent), "respuesta de Telegram");
      assert(fx.llamadas.map((p) => p.path).join("|") === "settings|telegram/test", "cambió o duplicó el flujo");
      assert($(".sin-guardar", avisos).hidden && $(".barra-guardar").hidden, "la prueba no limpió la foto enviada");
    } finally { TG_MS = previo; }
  }));

  // ---- Telegram sin el JSON, el diagnóstico, el resumen del respaldo y los errores junto al formulario ----
  const TOKEN_PRUEBA = "123456789:AAHfakeTokenParaLasPruebasDeCanopilot01";
  const tg = (busqueda, extra = {}) => ({configured: false, pending: false, last: null, test: null, busqueda: {chats: [], ...busqueda}, ...extra});
  const botonTexto = (raiz, texto) => $$("button", raiz).find((b) => b.textContent === texto);
  await test("ajustes Telegram: pegás el token, busca el chat, lo elegís y sale la prueba, sin mostrar el token", async () => {
    const chats = [{id: "111", nombre: "Agus", tipo: "private"}, {id: "-100223", nombre: "Sala 1", tipo: "supergroup"}];
    await conTelegram([tg({estado: "nada"}), tg({estado: "buscando"}), tg({estado: "listo", chats}),
      tg({estado: "nada"}, {configured: true, pending: true}), tg({estado: "nada"}, {configured: true, test: {ok: true, status: 200, detail: "", age_s: 0}})],
      {status: 200, body: {ok: true}}, async (llamadas) => {
        const t = tarjeta("Avisos"); t.open = true;
        const token = $("input[data-campo=telegram_token]", t);
        assert(token && token.type === "password", "el token no va en un campo de clave: " + (token && token.type));
        await escribir(token, TOKEN_PRUEBA);
        await clic(botonTexto(t, "Buscar el chat"));
        await until(() => $$("[data-chat]", t).length === 2, "los dos chats para elegir");
        assert(llamadas["telegram/buscar"][0].token === TOKEN_PRUEBA, "no mandó el token pegado");
        assert(/Sala 1/.test(t.innerText) && /grupo/.test(t.innerText), "no muestra el nombre y el tipo del chat: " + t.innerText);
        await clic($$("[data-chat]", t).find((b) => b.dataset.chat === "-100223"));
        await until(() => /llegó/.test(t.innerText), "que diga que la prueba llegó");
        assert(llamadas["telegram/elegir"][0].chat === "-100223", "eligió otro chat: " + JSON.stringify(llamadas["telegram/elegir"]));
        assert(token.value === "***" && $("input[data-campo=telegram_chat]", t).value === "-100223", "los campos no muestran lo guardado");
        assert(!t.innerText.includes("AAHfake") && !$$("input", t).some((i) => i.type !== "password" && i.value.includes("AAHfake")), "el token se ve");
        assert($(".barra-guardar").hidden, "quedó como cambio sin guardar lo que el master ya guardó");
      }, "ajustes", {"telegram/buscar": {status: 200, body: {ok: true}}, "telegram/elegir": {status: 200, body: {ok: true}}});
  });

  await test("ajustes Telegram: un token con otra forma deja el error junto al botón, con el foco en el token, hasta descartarlo", async () => {
    await conTelegram([tg({estado: "nada"})], {status: 200, body: {ok: true}}, async () => {
      const t = tarjeta("Avisos"); t.open = true;
      await escribir($("input[data-campo=telegram_token]", t), "123456 AAH");
      await clic(botonTexto(t, "Buscar el chat"));
      await until(() => $(".error-guardar", t), "el error junto al botón");
      assert(/forma de los de @BotFather/.test($(".error-guardar", t).textContent), $(".error-guardar", t).textContent);
      assert(document.activeElement === $("input[data-campo=telegram_token]", t), "el foco no fue al token");
      await sleep(2600);  // más que un toast
      assert($(".error-guardar", t), "el error se fue solo");
      await clic(botonTexto($(".error-guardar", t), "Descartar"));
      assert(!$(".error-guardar", t), "Descartar no lo sacó");
    }, "ajustes", {"telegram/buscar": {status: 400, body: {ok: false, error: "ese token no tiene la forma de los de @BotFather: números, dos puntos y unas 35 letras", campo: "telegram_token"}}});
  });

  await test("ajustes Telegram: sin mensajes pide escribirle al bot; con webhook ofrece quitarlo con dos toques; sin conexión lo dice", async () => {
    await conTelegram([tg({estado: "nada"}), tg({estado: "error", error: "sin_mensajes"}), tg({estado: "error", error: "webhook"}),
      tg({estado: "listo", chats: [{id: "7", nombre: "Agus", tipo: "private"}]}), tg({estado: "error", error: "sin_conexion"})],
      {status: 200, body: {ok: true}}, async (llamadas) => {
        const t = tarjeta("Avisos"); t.open = true;
        await escribir($("input[data-campo=telegram_token]", t), TOKEN_PRUEBA);
        await clic(botonTexto(t, "Buscar el chat"));
        await until(() => /nadie le escribió al bot/.test(t.innerText), "que diga que nadie le escribió al bot");
        assert($(".tg-busqueda a.ayuda-sitio", t), "el error no enlaza a la guía");
        await clic(botonTexto(t, "Buscar de nuevo"));
        await until(() => /tiene un webhook/.test(t.innerText), "que diga que el bot tiene un webhook");
        const quitar = botonTexto(t, "Quitar el webhook y buscar");
        assert(quitar, "no ofrece quitar el webhook");
        await clic(quitar);
        assert(!llamadas["telegram/webhook"], "quitó el webhook con un solo toque");
        await clic($$("button", t).find((b) => /^Confirmar/.test(b.textContent)));
        await until(() => $$("[data-chat]", t).length === 1, "el chat después de quitar el webhook");
        assert(llamadas["telegram/webhook"].length === 1, "no pidió quitar el webhook");
        await clic(botonTexto(t, "Buscar el chat"));
        await until(() => /no llegó a Telegram/.test(t.innerText), "que diga que el master no llegó a Telegram");
      }, "ajustes", {"telegram/buscar": {status: 200, body: {ok: true}}, "telegram/webhook": {status: 200, body: {ok: true}}});
  });

  await test("ajustes: «Copiar diagnóstico» lleva versión, equipos, sensores y avisos, sin claves ni datos de la red", async () => {
    const real = await get("devices"), st = await get("state");
    const falso = {id: "cp-clima-a1b2c3", name: "Clima sala", driver: "esphome", host: "192.168.1.77", ip: "192.168.1.77", port: 6053, user: "usuario-del-equipo",
      password: "secreto-del-equipo", status: "confirmed", silent: false, last_seen_age_s: 4, rssi_dbm: -61, firmware: {project: "canopilot.clima", version: "2026.10.1"},
      diagnostics: [{entity: "ip", name: "WiFi IP", value: "192.168.1.77"}, {entity: "ssid", name: "SSID", value: "MiRedDeCasa"}]};
    await conGets({devices: {...real, devices: [...real.devices, falso]}, alerts: {active: [{key: "x", text: "Sin señal de Clima sala", age_s: 60}], history: [], capacity: 128}}, async () => {
      await abrir("ajustes");
      const t = tarjeta("Diagnóstico"); t.open = true;
      assert(tarjeta("Respaldo") !== t, "el diagnóstico tiene que ir aparte del respaldo");
      await clic(botonTexto(t, "Copiar diagnóstico"));
      await until(() => $(".diagnostico-texto", t).textContent.length > 0, "el texto del diagnóstico");
      const txt = $(".diagnostico-texto", t).textContent;
      for (const bien of ["Versión: " + st.version, "Clima sala", "canopilot.clima", "2026.10.1", "-61 dBm", "Sin señal de Clima sala", ...st.sensors.map((x) => x.key)])
        assert(txt.includes(bien), "falta «" + bien + "»: " + txt);
      const prohibido = ["192.168.", "secreto-del-equipo", "usuario-del-equipo", "MiRedDeCasa", "cp-clima-a1b2c3", "6053",
        ...real.devices.flatMap((d) => [d.host, d.ip, d.user, d.password]).filter((x) => typeof x === "string" && x.length > 3)];
      for (const mal of prohibido) assert(!txt.includes(mal), "copió «" + mal + "»");
    });
  });

  await test("ajustes: antes de restaurar muestra qué trae el respaldo y ofrece bajar la configuración actual", async () => {
    await abrir("ajustes");
    const t = tarjeta("Respaldo"); t.open = true;
    $("details.restaurar-respaldo", t).open = true;
    const input = $("input[type=file]", t), restaurar = botonTexto(t, "Restaurar respaldo");
    const poner = (texto) => { const dt = new DataTransfer(); dt.items.add(new File([texto], "r.json", {type: "application/json"})); input.files = dt.files; input.dispatchEvent(new Event("change")); };
    poner("esto no es json");
    await until(() => /no es un respaldo de Canopilot/.test($(".resumen-respaldo", t).textContent), "el aviso de archivo inválido");
    assert(restaurar.disabled, "deja restaurar un archivo que no es respaldo");
    poner(JSON.stringify({format: "canopilot-config", version: 1, config: {devices: {devices: [{id: "a", name: "Clima 1"}, {id: "b", name: "Potencia"}]},
      controllers: {controllers: [{id: "hr"}]}, phases: {active: "flora", phases: [{name: "vege"}, {name: "flora"}]}, rules: {rules: []}, room: {id: "sala"}}}));
    await until(() => /Equipos \(2\)/.test($(".resumen-respaldo", t).textContent), "el resumen del respaldo");
    const txt = $(".resumen-respaldo", t).textContent;
    assert(/Clima 1, Potencia/.test(txt) && /Ambientes \(1\)/.test(txt) && /Fases \(2\)/.test(txt) && /activa: flora/.test(txt) && /sala/.test(txt), txt);
    assert($(".resumen-respaldo a[href='/cp/api/backup']", t), "no ofrece bajar la configuración actual");
    assert(!restaurar.disabled, "no deja restaurar un respaldo válido");
  });

  await test("ajustes: un error al guardar queda junto al formulario, abre el plegable y va al campo, sin perder lo escrito", async () => {
    await abrir("ajustes");
    const t = tarjeta("Avisos"); t.open = true;
    const rep = $("input[data-campo=alert_repeat_min]", t);
    await escribir(rep, "7");
    t.open = false;
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/settings") && o && o.method === "POST"
      ? Promise.resolve(new Response(JSON.stringify({ok: false, error: "alert_repeat_min fuera de rango", campo: "alert_repeat_min"}), {status: 400, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      await guardar();
      await until(() => $("#app .barra-guardar .error-guardar"), "el error en la barra de guardar");
      const caja = $("#app .barra-guardar .error-guardar");
      assert(/fuera de rango/.test(caja.textContent), caja.textContent);
      assert(t.open, "no abrió Avisos");
      assert(document.activeElement === rep, "el foco no fue al campo");
      assert(rep.value === "7", "se perdió lo escrito: " + rep.value);
      await sleep(2600);
      assert($("#app .barra-guardar .error-guardar"), "el error se fue solo");
      await clic(botonTexto(caja, "Descartar"));
      assert(!$("#app .barra-guardar .error-guardar"), "Descartar no lo sacó");
    } finally { window.fetch = f0; $$(".toast").forEach((x) => x.remove()); }
    await abrir("ajustes");
  });
