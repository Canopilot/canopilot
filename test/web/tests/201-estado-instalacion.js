  // Estado se arma a medida que hay instalación.
  // «Sólo monitorear» se guarda por cuarto, para todos los navegadores, y es reversible.
  // Cada caso arma un master aislado (API simulada, /views con memoria propia): nada de esto toca el master del arnés.
  const pw2Texto = (el) => (el?.innerText || el?.textContent || "").replace(/\s+/g, " ").trim();
  const pw2Clima = (puntos = ["sht3x_44"], extra = {}) => {
    const units = {}, links = [];
    for (const p of puntos) {
      units["sensor/Temperatura clima_" + p] = "°C"; units["sensor/Humedad clima_" + p] = "%";
      links.push({entity: "sensor/Temperatura clima_" + p, key: "clima-amigo/" + p + "/temp", role: ""}, {entity: "sensor/Humedad clima_" + p, key: "clima-amigo/" + p + "/rh", role: ""});
    }
    return {id: "clima-amigo", label: "Clima del cuarto", status: "confirmed", room: "cuarto", driver: "esphome", kind: "clima", host: "127.0.0.1", port: 9310,
      units, seen: Object.keys(units), links, settings: [], silent: false, alive: true, last_seen_age_s: 3, ...extra};
  };
  const pw2Potencia = (extra = {}) => ({id: "pot-amigo", status: "confirmed", room: "cuarto", driver: "esphome", kind: "potencia", host: "127.0.0.1", port: 9312,
    seen: ["switch/Salida 2"], links: [{entity: "switch/Salida 2", key: "pot-amigo/salida_2", role: "extractor"}], settings: [], silent: false, last_seen_age_s: 2, ...extra});
  const pw2Cuarto = async (opciones, fn) => {
    const {pantalla = {}, alertas = {active: [], history: []}, mod = () => {}} = opciones;
    localStorage.removeItem("cp-web:hitos-arranque");
    const state = JSON.parse(JSON.stringify(await get("state")));
    Object.assign(state, {room: "cuarto", sensors: [], outputs: [], controllers: [], devices: {silent: []}, shortcut: null});
    const datos = {state, devices: {devices: []}, controllers: {controllers: []}, virtuals: {virtuals: []}, shortcuts: {shortcuts: []}, rules: {rules: []}, alerts: alertas};
    const guardado = {views: [], pantalla: JSON.parse(JSON.stringify(pantalla))};
    const enviados = [], f0 = window.fetch;
    const responder = (body, status = 200) => Promise.resolve(new Response(JSON.stringify(body), {status}));
    window.fetch = (url, o) => {
      const ruta = new URL(url, location.href).pathname.replace(/^\/cp\/api\//, "");
      if (ruta === "views") {
        if (o?.method === "POST") {
          const body = JSON.parse(o.body);
          enviados.push({ruta, body});
          if (body.pantalla !== undefined) guardado.pantalla = body.pantalla;
          if (body.views !== undefined) guardado.views = body.views;
          return responder({});
        }
        return responder({views: guardado.views, ...(guardado.pantalla ? {pantalla: guardado.pantalla} : {})});
      }
      if (o?.method === "POST") { enviados.push({ruta, body: JSON.parse(o.body || "{}")}); return responder({}); }
      if (Object.hasOwn(datos, ruta)) return responder(datos[ruta]);
      return f0(url, o);
    };
    mod(datos);
    try { await fn(datos, enviados, guardado); } finally { window.fetch = f0; }
  };
  // «Otro navegador»: sin nada local, se vuelve a leer lo que guardó el master.
  const pw2OtroNavegador = async () => { localStorage.clear(); preferenciasSinStorage.clear(); await sincronizarPreferencias(); };
  const pw2Control = (re) => $$("#app button, #app a").find((x) => re.test(x.textContent.trim()) && visible(x));

  await test("un cuarto sin equipos tiene un solo paso, el plan de fábrica queda de referencia y no hay «sin avisos» sin lecturas", async () => {
    // Lo que no puede esconderse aunque no haya lectura: un aviso activo, la falla de guardado y la contraseña de fábrica.
    const alerta = {key: "nombre-repetido:127.0.0.9:x", text: "Nombre repetido: x en 127.0.0.9, ya está en 127.0.0.8", age_s: 1};
    await pw2Cuarto({alertas: {active: [alerta], history: []}, mod: ({state}) => {
      state.storage = {kind: "disk", ok: false, last_error: "disco lleno"}; state.factory_password = true;
    }}, async () => {
      await abrir("estado", true);
      const t = pw2Texto($("#app"));
      assert(/Nombre repetido: x en 127\.0\.0\.9/.test(t), "el aviso activo desapareció");
      assert(/No se pudo guardar el historial en el disco del master: disco lleno/.test(t), "la falla de disco configurada desapareció");
      assert(/Conectá tu primer Clima/.test(t), "no hay un paso único para conectar el primer Clima");
      assert(/Usás contraseña de fábrica/.test(pw2Texto(document.body)), "desapareció el aviso de contraseña de fábrica");
    });
    await pw2Cuarto({}, async () => {
      await abrir("estado", true);
      const t = pw2Texto($("#app"));
      assert(/Conectá tu primer Clima/.test(t) && pw2Control(/^Abrir Equipos$/), "falta el paso único para conectar el primer Clima");
      assert(!/Sin avisos activos/.test(t), "afirma «Sin avisos activos» en un cuarto que todavía no vigila nada");
      assert(!$(".phase-card"), "la fase, el horario y las metas ocupan la portada como si hubiera datos");
      // El rótulo es «Plan · Fase …», sin «de fábrica», porque un cuarto restaurado trae su propio plan.
      const plan = $$("#app details").find((x) => /^plan · fase /i.test(pw2Texto($("summary", x))));
      assert(plan && !plan.open, "el plan de fábrica no queda como referencia compacta (un plegable cerrado)");
      assert(/Fase/.test(pw2Texto(plan)) || /vege|crec|veget/i.test(pw2Texto(plan)), "el plegable no trae el plan de fábrica");
      assert(document.documentElement.scrollWidth <= innerWidth, "desborda el ancho del celular");
    });
  });

  await test("la primera lectura dice de qué equipo viene y qué edad tiene, y ofrece «Sólo monitorear» o seguir instalando", async () => {
    await pw2Cuarto({mod: ({state, devices}) => {
      devices.devices = [pw2Clima(), pw2Potencia({links: [], status: "new"})];
      state.sensors = [{key: "clima-amigo/sht3x_44/temp", value: 24, age_s: 7}, {key: "clima-amigo/sht3x_44/rh", value: 61, age_s: 7}];
    }}, async () => {
      await abrir("estado", true);
      const paso = $$("#app section.card, #app .card").find((c) => /Primera lectura/i.test(pw2Texto(c)) && $$("button, a", c).some((x) => /Sólo monitorear/.test(x.textContent)));
      assert(paso, "la primera lectura no ofrece «Sólo monitorear»: " + pw2Texto($("#app")).slice(0, 400));
      const t = pw2Texto(paso);
      assert(/Clima del cuarto/.test(t) && /24\s*°C/.test(t) && /hace\s*7\s*s/.test(t), "no dice fuente, valor y edad de la primera lectura: " + t);
      const principal = $$("a.btn, button", paso).filter((x) => visible(x) && !/Sólo monitorear/.test(x.textContent));
      assert(principal.length >= 1 && /instalaci|salida|recorrido|Configurar/i.test(principal.map((x) => x.textContent).join(" ")), "no ofrece seguir con la instalación como acción principal");
      assert(document.documentElement.scrollWidth <= innerWidth, "desborda el ancho del celular");
    });
  });

  await test("«Sólo monitorear» se guarda en /views para todos los navegadores, no toca la configuración y se retoma desde Estado", async () => {
    const previa = {salidas: ["clima1/x"]};
    await pw2Cuarto({pantalla: previa, mod: ({state, devices}) => {
      devices.devices = [pw2Clima()];
      state.sensors = [{key: "clima-amigo/sht3x_44/temp", value: 24, age_s: 3}, {key: "clima-amigo/sht3x_44/rh", value: 61, age_s: 3}];
    }}, async (datos, enviados, guardado) => {
      await abrir("estado", true);
      assert(/Asigná un equipo a una salida/.test(pw2Texto($("#app"))), "el recorrido no arranca en asignar una salida");
      assert(pw2Control(/Sólo monitorear/), "falta «Sólo monitorear» en el recorrido");
      await clic(pw2Control(/Sólo monitorear/));
      await enviarPreferencias();
      await until(() => enviados.some((r) => r.ruta === "views" && r.body.pantalla), "el POST de /views con la pantalla");
      const pantalla = enviados.filter((r) => r.ruta === "views").pop().body.pantalla;
      assert(JSON.stringify(pantalla.salidas) === JSON.stringify(previa.salidas), "perdió lo que ya guardaba la pantalla: " + JSON.stringify(pantalla));
      assert(JSON.stringify(pantalla) !== JSON.stringify(previa), "no guardó la elección en la pantalla del cuarto");
      assert(!enviados.some((r) => r.ruta !== "views"), "elegir monitorear tocó la configuración: " + enviados.map((r) => r.ruta).join(","));
      const monitoreando = () => !/Asigná un equipo a una salida/.test(pw2Texto($("#app"))) && !pw2Control(/Sólo monitorear/);
      await until(monitoreando, "que Estado pase a monitoreo");
      assert(pw2Control(/Retomar|Seguir con la puesta en marcha|Continuar la instalación|Volver a la puesta en marcha/i), "no se puede retomar la guía desde Estado");
      const estadoGuardado = JSON.stringify(guardado.pantalla);
      await pw2OtroNavegador();
      await abrir("estado", true);
      assert(monitoreando(), "otro navegador no ve la elección compartida");
      await clic(pw2Control(/Retomar|Seguir con la puesta en marcha|Continuar la instalación|Volver a la puesta en marcha/i));
      await enviarPreferencias();
      await until(() => /Asigná un equipo a una salida/.test(pw2Texto($("#app"))), "que vuelva la guía");
      assert(JSON.stringify(guardado.pantalla) !== estadoGuardado, "retomar no deshizo la elección guardada");
      await pw2OtroNavegador();
      await abrir("estado", true);
      assert(/Asigná un equipo a una salida/.test(pw2Texto($("#app"))), "otro navegador sigue monitoreando después de retomar");
    });
  });

  await test("una pérdida de señal después de verificar la primera salida no vuelve a elegir un paso de arranque", async () => {
    const sensores = (valor) => [{key: "clima-amigo/sht3x_44/temp", value: valor, last_value: 24, last_value_age_s: 900, age_s: 900}, {key: "clima-amigo/sht3x_44/rh", value: valor, age_s: 900}];
    await pw2Cuarto({mod: ({state, devices}) => {
      devices.devices = [pw2Clima(), pw2Potencia()];
      state.sensors = [{key: "clima-amigo/sht3x_44/temp", value: 24, age_s: 2}, {key: "clima-amigo/sht3x_44/rh", value: 61, age_s: 2}];
      state.outputs = [{key: "pot-amigo/salida_2", on: true, observed: true, manual: true, owner: "manual", command: {cause: "manual"}, effective_command: {on: true}}];
    }}, async (datos) => {
      await abrir("estado", true);
      assert(!pw2Control(/Revisar Clima|Sólo monitorear/) && !/Asigná un equipo|Verificá una orden/.test(pw2Texto($("#app"))), "con la primera orden verificada todavía muestra la guía");
      datos.devices.devices[0].silent = true; datos.devices.devices[0].alive = false; datos.devices.devices[0].last_seen_age_s = 900;
      datos.state.devices.silent = ["clima-amigo"];
      datos.state.sensors = sensores(null);
      await abrir("estado", true);
      const t = pw2Texto($("#app"));
      assert(!pw2Control(/Revisar Clima/) && !/Esperá la primera lectura|Conectá tu primer Clima|Confirmá tu primer Clima/.test(t), "la pérdida de señal volvió a elegir un paso de arranque: " + t.slice(0, 300));
      assert(/Clima del cuarto/.test(t) && /sin (señal|contacto|respuesta)/i.test(t), "la falla de contacto dejó de verse");
    });
  });
