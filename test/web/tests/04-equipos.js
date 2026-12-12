// Equipos: dispositivos, sensores virtuales, roles, lámparas y calibración.

  const TXT_SIN_CALIBRAR = "Sensor de CO₂ sin calibrar: Avanzado del equipo → Calibrar CO2";

  const TXT_NO_TOMO = "La última calibración no tomó: la lectura no fue a ~400 ppm";

  // La calibración va a los avisos de arriba de Estado (cerrables), no a la tarjeta de CO₂.
  const avisosCo2 = (m) => (m && $$(".co2-cal", m).length ? ["triángulo en la tarjeta"] : []).concat(
    $$(".salud .notice").map((n) => $(":scope > div", n)?.textContent || "").filter((t) => /calibr/i.test(t)));

  const diagCo2 = (value) => [{entity: "sensor/CO2", name: "Calibracion CO2", value}];

  const dispositivoCo2 = (id, diagnostics) => ({id, status: "online", links: [{key: "clima/co2", role: "co2_sensor", entity: "sensor/CO2"}], ...(diagnostics === undefined ? {} : {diagnostics})});

  const conSensorCo2 = (fn, dispositivos, {controlador = false} = {}) => conEstado((fx) => {
    sinCo2(fx);
    fx.sensors.push({key: "clima/co2", value: 650, age_s: 2});
    if (controlador) fx.controllers.push(co2Vivo({value: 812.4, target: 1000}));
  }, async () => fn($(".metric.co2")), "estado", {devices: {devices: dispositivos}, phases: {phases: []}, controllers: {controllers: [{id: "gas", variable: "co2", enabled: true, band: 100}]}});

  await test("CO2 calibración: sin calibrar va a los avisos y se cierra", async () => {
    await conSensorCo2(async (m) => {
      const avisos = avisosCo2(m);
      assert(avisos.length === 1 && avisos[0] === TXT_SIN_CALIBRAR, "aviso: " + JSON.stringify(avisos));
      const n = $$(".salud .notice").find((x) => x.textContent.includes(TXT_SIN_CALIBRAR));
      try {
        await clic($("[data-cerrar-aviso]", n));
        await until(() => !avisosCo2($(".metric.co2")).length, "que se cierre el aviso de calibración");
      } finally { localStorage.removeItem("cp:avisos-cerrados"); }
    }, [dispositivoCo2("sensor_co2", diagCo2("sin calibrar"))]);
  });

  await test("CO2 calibración: no tomó muestra su propio texto", async () => {
    await conSensorCo2((m) => {
      const avisos = avisosCo2(m);
      assert(avisos.length === 1 && avisos[0] === TXT_NO_TOMO, "aviso: " + JSON.stringify(avisos));
    }, [dispositivoCo2("sensor_co2", diagCo2("no tomo"))]);
  });

  await test("CO2 calibración: con controlador activo el aviso también aparece", async () => {
    await conSensorCo2((m) => {
      const avisos = avisosCo2(m);
      assert(avisos.length === 1 && avisos[0] === TXT_SIN_CALIBRAR, "con controlador no hay aviso: " + JSON.stringify(avisos));
    }, [dispositivoCo2("sensor_co2", diagCo2("sin calibrar"))], {controlador: true});
  });

  await test("CO2 calibración: el diagnóstico cuenta aunque el equipo no enlace la lectura de CO2", async () => {
    await conSensorCo2((m) => {
      const avisos = avisosCo2(m);
      assert(avisos.length === 1 && avisos[0] === TXT_SIN_CALIBRAR, "sin aviso: " + JSON.stringify(avisos));
    }, [{...dispositivoCo2("otro_equipo", diagCo2("sin calibrar")), links: [{key: "otro/co2", role: "co2_sensor", entity: "sensor/CO2"}]}]);
  });

  await test("CO2 calibración: con varios equipos con problema va un aviso por equipo con su texto", async () => {
    await conSensorCo2((m) => {
      const avisos = avisosCo2(m);
      assert(avisos.length === 2 && avisos.includes("sensor_a: " + TXT_SIN_CALIBRAR) && avisos.includes("sensor_b: " + TXT_NO_TOMO), "sin cada equipo: " + JSON.stringify(avisos));
    }, [dispositivoCo2("sensor_a", diagCo2("sin calibrar")), dispositivoCo2("sensor_b", diagCo2("no tomo"))]);
  });

  await test("CO2 calibración: sin diagnóstico, con ok o con equipos sin el diagnóstico no hay triángulo", async () => {
    for (const dispositivos of [
      [dispositivoCo2("sensor_co2", undefined)],
      [dispositivoCo2("sensor_co2", diagCo2("ok"))],
      [dispositivoCo2("sensor_co2", [])],
      [dispositivoCo2("sensor_a", diagCo2("ok")), dispositivoCo2("sensor_b", undefined)]
    ]) await conSensorCo2((m) => assert(avisosCo2(m).length === 0, "triángulo sin causa: " + JSON.stringify(avisosCo2(m))), dispositivos);
  });

  // ---- UI49: referencias de configuración e historial abierto desde el equipo ----
  const conFixtureReferencias49 = async (fn, {senales = ["clima/temp"], salidas = ["potencia/deshumidificador"], links, rules, controllers} = {}) => {
    const f0 = window.fetch, st = JSON.parse(JSON.stringify(await get("state"))), room = await get("room");
    if (!Number.isFinite(st.time?.epoch)) st.time = {...st.time, valid: true, epoch: Math.floor(Date.now() / 1000), local: new Date().toISOString().replace("T", " ").slice(0, 16)};
    st.sensors = senales.map((key) => ({key, value: key.endsWith("/temp") ? 24 : 50, age_s: 2}));
    st.outputs = salidas.map((key) => ({key, climate: false, on: false, observed: false, owner: "", cause: "", duty_24h: {}}));
    const device = {id: "potencia", driver: "esphome", host: "192.0.2.9", status: "ok", kind: "Potencia", seen: ["sensor/Temperatura", "switch/Deshumidificador"],
      settings: [], links: links || [{entity: "sensor/Temperatura", key: "clima/temp", role: "luz_sensor"}, {entity: "switch/Deshumidificador", key: "potencia/deshumidificador", role: "deshumidificador"}]};
    const devices = [device], keys = [...senales];
    const cs = controllers || [{id: "control-humedad", name: "Control de humedad", variable: "rh", source: {op: "single", points: ["clima"]}, outputs: [{role: "deshumidificador", direction: "lowers"}]}];
    const rs = rules || [{id: "temperatura-alta", name: "Temperatura alta", enabled: true,
      when: {kind: "sensor", key: "clima/temp", compare: "above", value: 28}, if: [], do: [{kind: "switch", output: "potencia/deshumidificador", on: true}]}];
    const muestras = [[st.time.epoch - 300, 23, 22, 24, 3], [st.time.epoch - 60, 24, 23, 25, 2]];
    window.fetch = (u, o = {}) => {
      const url = String(u);
      const body = url.endsWith("/cp/api/state") ? st : url.endsWith("/cp/api/devices") ? {devices}
        : url.endsWith("/cp/api/room") ? room : url.endsWith("/cp/api/controllers") ? {controllers: cs}
          : url.endsWith("/cp/api/rules") ? {rules: rs}
            : url.endsWith("/cp/api/data") ? {keys}
              : url.includes("/cp/api/data?key=") ? {samples: muestras}
                : url.includes("/cp/api/history?") ? {events: [], contexts: [], series: Object.fromEntries(keys.map((k) => [k, muestras])),
                  from: st.time.epoch - 21600, to: st.time.epoch, bucket_s: 60, cycle_stats: {}}
                  : null;
      return body ? Promise.resolve(new Response(JSON.stringify(body), {status: 200, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    };
    try { await abrir("dispositivos"); await fn({device, st, keys}); } finally { window.fetch = f0; }
  };

  await test("dispositivo: muestra reglas y controles que referencian claves configuradas", async () => {
    await conFixtureReferencias49(async () => {
      const refs = $(`#app [data-device-references="potencia"]`);
      assert(refs, "no aparece la sección de referencias");
      assert($('[data-referencia-control="control-humedad"]', refs), "no aparece el controlador ligado al punto/rol");
      assert($('[data-referencia-regla="temperatura-alta"]', refs), "no aparece la regla ligada a la señal/salida");
      const controlHref = $('[data-referencia-control="control-humedad"] a', refs);
      const reglaHref = $('[data-referencia-regla="temperatura-alta"] a', refs);
      assert(controlHref && controlHref.getAttribute("href") === "#control/ambiente/control-humedad", "el ambiente no abre su id: " + (controlHref && controlHref.getAttribute("href")));
      assert(reglaHref && reglaHref.getAttribute("href") === "#control/reglas/temperatura-alta", "la regla no abre su id: " + (reglaHref && reglaHref.getAttribute("href")));
      assert(/No indican que una regla esté activa/.test(refs.textContent), "no distingue referencias configuradas de ejecución/efecto");
    });
  });

  await test("dispositivo: la salida enlaza su detalle en Gráficos", async () => {
    await conFixtureReferencias49(async () => {
      const salida = $('[data-device-output="potencia/deshumidificador"] a');
      assert(salida && salida.getAttribute("href") === "#graficos?salida=potencia%2Fdeshumidificador", "no enlaza el detalle existente de la salida: " + (salida && salida.getAttribute("href")));
      await abrir("dispositivos");
      await clic($('[data-device-output="potencia/deshumidificador"] a'));
      // En Gráficos, la salida enlazada queda elegida y proyectada sobre las franjas.
      const c = await until(() => $('svg.grafico-u g.carril-u[data-evento="potencia/deshumidificador"]'), "el carril de la salida enlazada");
      assert(c.classList.contains("proyectada") && $('button.chip-u[data-evento="potencia/deshumidificador"]').getAttribute("aria-pressed") === "true", "Gráficos no eligió ni proyectó la salida enlazada");
      assert(/Deshumidificador/.test($(".gu-titulo", c).textContent), "el carril no es el de la salida: " + $(".gu-titulo", c).textContent);
    });
  });

  await test("equipos: un equipo que no responde lleva el triángulo rojo junto al nombre; uno conectado, no", async () => {
    const {devices} = await get("devices");
    assert(devices.length >= 2, "hacen falta dos equipos en el simulador");
    const fijos = devices.map((d, i) => ({...d, silent: i === 0}));
    await conEstado(() => {}, async () => {
      const marca = (d) => $('details.equipo[data-device-id="' + d.id + '"] .equipo-nombre .marca-problema');
      await until(() => marca(fijos[0]), "la tarjeta del equipo");
      assert(!marca(fijos[0]).hidden && marca(fijos[0]).getAttribute("aria-label") === "El equipo no responde", "sin triángulo el que no responde");
      assert(marca(fijos[1]) && marca(fijos[1]).hidden, "triángulo en uno conectado");
    }, "dispositivos", {devices: {devices: fijos}});
  });

  await test("dispositivo: no inventa referencias ni historial para claves inexistentes", async () => {
    await conFixtureReferencias49(async () => {
      const refs = $(`#app [data-device-references="potencia"]`);
      assert(refs, "no aparece la sección de referencias");
      assert(!$('[data-referencia-control="control-fantasma"]', refs), "atribuyó un control cuyo punto no pertenece al equipo");
      assert(!$('[data-referencia-regla="regla-fantasma"]', refs), "atribuyó una regla con claves inexistentes");
      const senal = $('[data-device-signal="fantasma/temp"]');
      assert(senal && !$('a', senal) && /Sin lectura ni historial publicado/.test(senal.textContent), "la señal ausente se convirtió en enlace o perdió su aviso");
      const salidaAusente = $('[data-device-output="fantasma/rele"]');
      assert(salidaAusente && !$('a', salidaAusente) && /Sin detalle binario publicado/.test(salidaAusente.textContent), "la salida inexistente se convirtió en enlace o perdió su aviso");
    }, {senales: ["clima/temp"], links: [
      {entity: "sensor/Temperatura", key: "clima/temp", role: "luz_sensor"}, {entity: "sensor/Fantasma", key: "fantasma/temp", role: ""},
      {entity: "switch/Deshumidificador", key: "potencia/deshumidificador", role: "deshumidificador"}, {entity: "switch/Fantasma", key: "fantasma/rele", role: ""}], controllers: [
      {id: "control-fantasma", name: "Control fantasma", variable: "rh", source: {op: "single", points: ["punto-ajeno"]}, outputs: [{role: "otro", direction: "lowers"}]}],
    rules: [{id: "regla-fantasma", name: "Regla fantasma", enabled: true, when: {kind: "sensor", key: "punto-ajeno/temp"}, if: [], do: [{kind: "switch", output: "equipo-ajeno/rele", on: true}]}]});
    // La clave ausente queda configurada en el equipo del fixture, pero el master no publica lectura ni historia.
    // El render debe conservar la referencia explícita y dejarla sin link.
  });

  await test("flujo equipos: crear un sensor virtual con dos puntos", async () => {
    const antes = await get("virtuals");
    try {
      await abrir("dispositivos");
      const card = tarjeta("Sensores virtuales");
      $$("button", card).find((b) => b.textContent === "Agregar sensor virtual").click();
      await sleep(100);
      const forma = $$("details.virtual", card).pop();
      const nombre = $("input[type=text]", forma);
      nombre.value = "cama2"; nombre.dispatchEvent(new Event("input"));
      marcar(forma, "clima1/clima", true); marcar(forma, "clima2/clima", true);
      await guardar(1);
      const v = (await get("virtuals")).virtuals.find((x) => x.id === "cama2");
      assert(v && JSON.stringify(v.points) === JSON.stringify(["clima1/clima", "clima2/clima"]), "virtual guardado: " + JSON.stringify(v));
    } finally { await post("virtuals", antes); }
  });

  await test("flujo equipos: nombre visible conserva identidad y referencias del virtual", async () => {
    const antes = (await get("devices")).devices.find((d) => d.id === "clima2");
    const virtualAntes = JSON.stringify((await get("virtuals")).virtuals);
    await abrir("dispositivos");
    const card = tarjeta("clima2"), nombre = campo(card, "Nombre visible");
    try {
      await escribir(nombre, "Clima de prueba");
      await clic($$("button", card).find((b) => /^(Dar de alta|Guardar equipo)$/.test(b.textContent)));
      const limite = Date.now() + 6000;
      let guardado = false;
      while (Date.now() < limite && !guardado) {
        guardado = (await get("devices")).devices.find((d) => d.id === "clima2")?.label === "Clima de prueba";
        if (!guardado) await sleep(40);
      }
      assert(guardado, "no se guardó el nombre visible");
      const despues = (await get("devices")).devices.find((d) => d.id === "clima2");
      assert(JSON.stringify(despues.links.map((l) => l.key)) === JSON.stringify(antes.links.map((l) => l.key)), "cambiaron claves");
      assert(JSON.stringify((await get("virtuals")).virtuals) === virtualAntes, "cambiaron referencias del virtual");
    } finally { await post("devices/confirm", {id: antes.id, label: antes.label || "", kind: antes.kind, links: antes.links.map((l) => ({...l, label: l.label || ""}))}); }
  });

  const renombrarVirtual = async (de, a) => {
    await abrir("dispositivos");
    const card = tarjeta("Sensores virtuales");
    const nombre = $$("input", card).find((i) => i.value === de);
    assert(nombre, "no aparece el virtual " + de);
    nombre.value = a; nombre.dispatchEvent(new Event("input"));
    await clic(guardarVirtuales());
  };

  await test("virtuales: renombrar uno arrastra al controlador que lo usa, y volver al nombre también", async () => {
    const puntos = async () => (await get("controllers")).controllers.find((c) => c.id === "hr").source.points;
    assert(JSON.stringify(await puntos()) === '["clima"]', "el controlador hr debería mirar clima: " + JSON.stringify(await puntos()));
    try {
      await renombrarVirtual("clima", "clima_x");
      for (let i = 0; i < 50 && (await puntos())[0] === "clima"; i++) await sleep(100);
      assert(JSON.stringify(await puntos()) === '["clima_x"]', "el controlador quedó colgado de: " + JSON.stringify(await puntos()));
      assert((await get("virtuals")).virtuals.some((v) => v.id === "clima_x"), "no quedó el virtual nuevo");
    } finally {
      const v = (await get("virtuals")).virtuals;
      if (v.some((x) => x.id === "clima_x")) { await renombrarVirtual("clima_x", "clima"); await sleep(400); }
    }
    assert(JSON.stringify(await puntos()) === '["clima"]', "no volvió a clima: " + JSON.stringify(await puntos()));
  });

  await test("virtuales: un error del servidor se muestra con su texto, no uno genérico", async () => {
    const existentes = (await get("virtuals")).virtuals;
    const esperado = (await post("virtuals", {virtuals: [...existentes, {id: "clima1", op: "average", points: ["clima2/clima"]}]})).error;
    assert(esperado, "el servidor debería rechazar un virtual con el nombre de un equipo");
    await abrir("dispositivos");
    const card = tarjeta("Sensores virtuales");
    await clic($$("button", card).find((b) => b.textContent === "Agregar sensor virtual"));
    const nuevo = $$("input", card).find((i) => i.value === "" && i.placeholder === "sobre-canopy");
    nuevo.value = "clima1"; nuevo.dispatchEvent(new Event("input"));
    await clic($$("label.chk", card).find((l) => l.dataset.punto === "clima2/clima").querySelector("input"));
    await clic(guardarVirtuales());
    await until(() => $$(".toast").some((t) => t.textContent === esperado), "el texto del error del servidor: " + esperado);
    assert((await get("virtuals")).virtuals.length === existentes.length, "se guardó el virtual rechazado");
  });

  await test("historial: sensor retirado sin sensores actuales sigue graficable incluido CO2", async () => {
    const cache = graficosApp.sesion.catalogo;
    graficosApp.sesion.catalogo = null;
    try {
      await conHistoria(p => ({body:{...base(p),events:[],series:{"retirado/temp":[[p.to-1000,24]],"retirado/rh":[[p.to-1000,55]],"retirado/vpd":[[p.to-1000,1.2]],"retirado/co2":[[p.to-1000,900]]}}}), async pedidos => {
        const consultar=$$("#app button").find(b => b.textContent === "Consultar sensores históricos");
        assert(consultar,"falta consultar sensores historicos");await clic(consultar);
        await until(() => $('button.chip-u[data-punto="retirado"]'), "el punto retirado en el selector");
        await elegirPuntos(["retirado"]);
        await until(() => franjas().length === 4, "las cuatro franjas del sensor retirado");
        assert(franjas().map((g) => g.dataset.variable).join() === "temp,rh,vpd,co2", "franjas: " + franjas().map((g) => g.dataset.variable));
        // Cada chip es una curva: la consulta que vale es la última, con todas las del punto prendidas.
        const pedidoRetirado = pedidos.findLast(p => p.keys && p.keys.includes("retirado/temp"));
        assert(pedidoRetirado && pedidoRetirado.keys.split(",").includes("retirado/co2"), "la consulta de clima histórica omitió CO2: " + JSON.stringify(pedidos));
        const cuando = $$("svg.grafico-u [data-cuando]").map((e) => e.textContent.trim());
        assert(cuando.length === 4 && cuando.every((t) => /^\d\d:\d\d$/.test(t)), "se muestra la lectura histórica como actual: " + cuando);
      }, "graficos", {state:s => ({...s,sensors:[]}),"data?hours=168":() => ({keys:["retirado/temp","retirado/rh","retirado/vpd","retirado/co2"]})});
    } finally { graficosApp.sesion.catalogo = cache; }
  });

  const tildeDe = (av, nombre) => { const l = $$("label.chk", av).find((x) => [...x.childNodes].filter((n) => n.nodeType === Node.TEXT_NODE).map((n) => n.textContent).join("").trim() === nombre); return l && $("input", l); };

  const conProteccionesUi = async (fn) => {
    const d = {id: "pot-ui", name: "pot-ui", label: "", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "potencia", user: "", auth: false,
      seen: ["switch/Salida 1", "light/Luces dim"], units: {},
      links: [{entity: "switch/Salida 1", key: "pot-ui/salida_1", role: "ventilador"}, {entity: "light/Luces dim", key: "pot-ui/luz", role: "luz"}],
      settings: [
        ...[["min prendido", 0], ["min apagado", 0], ["max prendido", 0], ["descanso", 900], ["piso apagado", 0]].map(([nombre, value]) =>
          ({entity: "number/Salida 1 " + nombre, name: "Salida 1 " + nombre, kind: "number", value, unit: "s", min: 0, max: 86400, step: 1})),
        {entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120, unit: "s", min: 1, max: 3600},
        {entity: "number/Rampa luces", name: "Rampa luces", kind: "number", value: 5, unit: "s", min: 0, max: 60},
        ...["Puerta corta CO2", "Invertir puerta", "Escalonar lámparas", "Salida 1 en Lámparas", "Salida 1 NC"].map((name) =>
          ({entity: "switch/" + name, name, kind: "switch", value: 0}))]};
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o = {}) => {
      if (o.method === "POST") { pedidos.push({path: new URL(String(u), location.origin).pathname, body: JSON.parse(o.body)}); return Promise.resolve(new Response('{"ok":true}', {status: 200})); }
      return f0(u, o);
    };
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    document.body.append(card); card.open = true;
    $("details.avanzado", card)._refresh();
    try { await fn(card, pedidos, d); }
    finally { card.remove(); window.fetch = f0; $$(".toast").forEach((t) => t.remove()); pendiente = null; }
  };

  await test("equipos: Configurar salidas es visible sin abrir Editar equipo y conserva la revisión", () => conProteccionesUi(async (card, pedidos) => {
    const editar = $(".editar-equipo", card), cabecera = $("[data-configurar-equipo]", card), configurar = $("[data-configurar-salidas]", card);
    assert(!editar.open && cabecera.checkVisibility() && !editar.contains(cabecera) && configurar.hidden, "Configurar salidas quedó dentro de Editar equipo");
    await clic(configurar);
    const editor = $("[data-editor-salidas]", card);
    assert(!editor.hidden && !editar.open && !$("[data-guardar-salidas]", editor), "no abrió el paso 1 fuera de Editar");
    await clic($("[data-revisar]", editor));
    const aviso = $$('p', editor).find((p) => /alguna salida puede prenderse enseguida/.test(p.textContent));
    assert(aviso?.classList.contains("notice") && !aviso.classList.contains("error-guardar"), "el aviso de revisar no es ámbar: " + (aviso && aviso.className));
    assert($("[data-guardar-salidas]", editor).checkVisibility() && pedidos.length === 0, "revisar guardó o no habilitó el paso 2");
  }));

  await test("equipos: abrir y cerrar los ? de protecciones y Regulable no cambia ajustes ni manda POST", () => conProteccionesUi(async (card, pedidos) => {
    await clic($("[data-configurar-salidas]", card));
    for (const nombre of ["CO2 tope por hora (s)", "Rampa luces (s)", "Tope de marcha", "Puerta corta CO2", "Invertir puerta", "Escalonar lámparas", "Salida 1 en Lámparas", "Regulable"]) {
      const b = $$('button.help', card).find((b) => b.getAttribute("aria-label") === "Ayuda: " + nombre);
      assert(b, "falta el ? de " + nombre);
      // clic() es sintético: abrir y mostrar el control antes evita que el scroll
      // pendiente del foco anterior cierre la ayuda que se está probando.
      for (let p = b.parentElement; p && card.contains(p); p = p.parentElement) {
        if (p.tagName === "DETAILS") p.open = true;
      }
      b.scrollIntoView({block: "center", behavior: "instant"});
      await sleep(80);
      assert(b.checkVisibility(), "el ? está plegado: " + nombre);
      const antes = JSON.stringify(card._collect()), tildes = $$('input[type=checkbox]', card).map((i) => i.checked);
      await clic(b);
      assert(b.getAttribute("aria-expanded") === "true" && document.getElementById(b.getAttribute("aria-controls")).checkVisibility(), "no abrió " + nombre);
      await clic(b);
      assert(b.getAttribute("aria-expanded") === "false", "otro toque no cerró " + nombre);
      await clic(b);
      document.dispatchEvent(new KeyboardEvent("keydown", {key: "Escape", bubbles: true}));
      assert(b.getAttribute("aria-expanded") === "false", "Escape no cerró " + nombre);
      b.blur(); b.focus();
      if (b.getAttribute("aria-expanded") !== "true") b.dispatchEvent(new FocusEvent("focus"));
      assert(b.getAttribute("aria-expanded") === "true", "el foco no abrió " + nombre);
      b.blur();
      assert(JSON.stringify(card._collect()) === antes && JSON.stringify($$('input[type=checkbox]', card).map((i) => i.checked)) === JSON.stringify(tildes), "la ayuda modificó " + nombre);
    }
    assert(pedidos.length === 0, "las ayudas enviaron POST: " + JSON.stringify(pedidos));
  }));

  await test("equipos: guardar tiempos no ofrece ni escribe piso apagado y conserva su valor del nodo", () => conProteccionesUi(async (card, pedidos, d) => {
    const av = $("details.avanzado", card), sal = $("#salida-1", av); av.open = sal.open = true;
    assert(!$("[data-campo='number/Salida 1 piso apagado']", av), "piso apagado sigue editable");
    assert(/se suma entre encendidos/.test($("#duty-salida-1", sal).textContent) && !$("#duty-salida-1", sal).hidden, "falta marcha acumulada en una salida sin compresor");
    await escribir(campo(sal, "Mínimo apagado (s)"), 30);
    await escribir(campo(sal, "Marcha acumulada (s)"), 600);
    await clic($$("button", sal).find((b) => b.textContent === "Guardar"));
    await until(() => pedidos.length === 2, "el guardado de los dos tiempos");
    assert(pedidos.every((p) => p.path === "/cp/api/devices/setting") && JSON.stringify(pedidos.map((p) => [p.body.entity, p.body.value])) === JSON.stringify([["number/Salida 1 min apagado", 30], ["number/Salida 1 max prendido", 600]]), "escrituras: " + JSON.stringify(pedidos));
    assert(d.settings.find((s) => s.entity === "number/Salida 1 piso apagado").value === 0, "se alteró el valor recibido del nodo");
    assert(!av._pendientes().length, "el grupo guardado sigue sucio");
  }));

  // El contacto de una Potencia se elige en «Configurar CHN» (radios); Avanzado no muestra las tildes NC.
  await test("equipos: Avanzado de una Potencia ya no muestra la tilde NC; el contacto vive en Configurar salidas", () => conProteccionesUi(async (card, pedidos) => {
    assert(!$("details.avanzado [data-campo='switch/Salida 1 NC']", card), "Avanzado sigue mostrando la tilde Salida 1 NC");
    await clic($("[data-configurar-salidas]", card));
    const fila = $$("[data-editor-fila]", card).find((x) => x.dataset.editorFila === "switch/Salida 1");
    assert(fila && $("[data-contacto-radios]", fila) && $("[data-contacto]", fila), "la fila CH1 no trae el contacto");
    assert(pedidos.length === 0, "abrir el editor mandó pedidos");
  }));

  await test("lámparas: «Escalonar lámparas» es un tilde y la espera un número de a 0,5 s, en un grupo Lámparas con un solo Guardar", async () => {
    await conLamparas(async (card) => {
      const av = $("details.avanzado", card);
      assert(av, "el equipo con ajustes tiene que tener Avanzado"); av.open = true;
      const grupo = $$("h3", av).find((x) => x.textContent === "Lámparas");
      assert(grupo, "falta el grupo Lámparas: " + $$("h3", av).map((x) => x.textContent));
      const caja = grupo.parentElement, tilde = tildeDe(caja, "Escalonar lámparas"), espera = campo(caja, "Espera entre lámparas (s)");
      assert(tilde && tilde.type === "checkbox" && tilde.checked, "el tilde tiene que venir tildado (valor 1)");
      assert(tilde.compareDocumentPosition(espera) & Node.DOCUMENT_POSITION_FOLLOWING, "el tilde va arriba de la espera");
      assert(espera && espera.type === "number" && espera.step === "0.5" && espera.min === "0.5" && espera.max === "30" && espera.value === "2" && !espera.disabled, "la espera: " + (espera && [espera.step, espera.min, espera.max, espera.value]));
      assert($$("button", caja).filter((b) => b.textContent === "Guardar").length === 1, "un solo Guardar para el grupo");
      assert(!$$("h3", av).some((x) => x.textContent === "Otros"), "no hay nada que vaya en Otros");
    });
  });

  await test("lámparas: un switch de configuración nunca se ofrece para atar como salida, ni aunque venga en lo visto", async () => {
    await conLamparas(async (card) => {
      // Las salidas se atan en el editor. Lámparas no tiene familia (kind "lamparas"): hay que elegir Potencia.
      await clic($("[data-configurar-salidas]", card));
      if (!$("[data-pregunta-familia]", card).hidden) await clic($("[data-familia='potencia']", card));
      const entidades = $$("[data-salida]", card).map((s) => s.dataset.salida);
      assert(entidades.includes("switch/Lámparas") && entidades.includes("switch/Valvula CO2"), "las salidas comunes se ofrecen: " + entidades);
      assert(!entidades.some((e) => /Escalonar|Espera/.test(e)), "un ajuste aparece como entidad para atar: " + entidades);
      assert(!card.innerText.includes("switch/Escalonar"), "hay una clave cruda en el equipo");
    });
  });

  await test("lámparas: destildar deshabilita la espera (y no se manda); tildar y cambiar la espera manda sólo la espera", async () => {
    await conLamparas(async (card, enviados) => {
      const av = $("details.avanzado", card); av.open = true;
      const caja = $$("h3", av).find((x) => x.textContent === "Lámparas").parentElement;
      const tilde = tildeDe(caja, "Escalonar lámparas"), espera = campo(caja, "Espera entre lámparas (s)");
      const guardarBtn = $$("button", caja).find((b) => b.textContent === "Guardar");
      tilde.checked = false; tilde.dispatchEvent(new Event("change", {bubbles: true}));
      assert(espera.disabled, "destildado, la espera tendría que quedar deshabilitada");
      espera.disabled = false; espera.value = "9"; espera.dispatchEvent(new Event("input")); espera.disabled = true;  // un borrador viejo de la espera no viaja
      await clic(guardarBtn); await sleep(100);
      assert(JSON.stringify(enviados) === JSON.stringify([{device: "lamparas1", entity: "switch/Escalonar lámparas", value: 0}]), "se manda sólo el tilde en 0: " + JSON.stringify(enviados));
      enviados.length = 0;
      tilde.checked = true; tilde.dispatchEvent(new Event("change", {bubbles: true}));
      assert(!espera.disabled && espera.value === "9", "tildado, la espera vuelve a estar habilitada");
      espera.value = "3.5"; espera.dispatchEvent(new Event("input"));
      await clic(guardarBtn); await sleep(100);
      assert(JSON.stringify(enviados) === JSON.stringify([{device: "lamparas1", entity: "switch/Escalonar lámparas", value: 1}, {device: "lamparas1", entity: "number/Espera entre lámparas", value: 3.5}]),
        "el tilde (que cambió) y la espera, en ese orden: " + JSON.stringify(enviados));
      enviados.length = 0;
      await clic(guardarBtn); await sleep(100);
      assert(enviados.length === 0, "sin cambios no se manda nada: " + JSON.stringify(enviados));
    });
  });

  await test("lámparas: la espera fuera de 0,5 a 30 s es error rojo y bloquea el Guardar del grupo", async () => {
    await conLamparas(async (card) => {
      const av = $("details.avanzado", card); av.open = true;
      const caja = $$("h3", av).find((x) => x.textContent === "Lámparas").parentElement;
      const espera = campo(caja, "Espera entre lámparas (s)"), guardarBtn = $$("button", caja).find((b) => b.textContent === "Guardar");
      for (const v of ["0.2", "31", ""]) {
        espera.value = v; espera.dispatchEvent(new Event("input")); await sleep(30);
        assert(guardarBtn.disabled && espera._nota && !espera._nota.hidden, "«" + v + "» tendría que dar error y bloquear Guardar");
      }
      espera.value = "0.5"; espera.dispatchEvent(new Event("input")); await sleep(30);
      assert(!guardarBtn.disabled, "0,5 es el mínimo y vale");
    });
  });

  await test("lámparas: cualquier otro switch de configuración es un tilde en Otros", async () => {
    const otro = {entity: "switch/Modo silencioso", name: "Modo silencioso", value: 0, unit: null, min: null, max: null, step: null, config: true, kind: "switch"};
    await conLamparas(async (card, enviados) => {
      const av = $("details.avanzado", card); av.open = true;
      const titulo = $$("h3", av).find((x) => x.textContent === "Otros");
      assert(titulo, "falta Otros: " + $$("h3", av).map((x) => x.textContent));
      const tilde = tildeDe(titulo.parentElement, "Modo silencioso");
      assert(tilde && tilde.type === "checkbox" && !tilde.checked, "falta el tilde genérico, destildado (valor 0)");
      tilde.checked = true; tilde.dispatchEvent(new Event("change", {bubbles: true}));
      await clic($$("button", titulo.parentElement).find((b) => b.textContent === "Guardar")); await sleep(100);
      assert(JSON.stringify(enviados) === JSON.stringify([{device: "lamparas1", entity: "switch/Modo silencioso", value: 1}]), "se manda el tilde en 1: " + JSON.stringify(enviados));
    }, [otro]);
  });

  const preguntaAire = (av) => $$("p", av).find((p) => p.textContent === "¿El sensor está al aire libre?");

  await test("Calibrar CO2: el botón pregunta si el sensor está al aire libre; Sí manda el press y avisa el rango", async () => {
    await conLamparas(async (card, enviados) => {
      const av = $("details.avanzado", card); av.open = true;
      const boton = botonAjuste(av, "Calibrar CO2");
      assert(boton, "falta el botón Calibrar CO2: " + $$("button", av).map((b) => b.textContent));
      await clic(boton);
      assert(preguntaAire(av), "al tocarlo tiene que preguntar si el sensor está al aire libre");
      const si = $$("button", av).find((b) => b.textContent === "Sí");
      assert(si, "falta el Sí de la pregunta");
      await clic(si); await sleep(100);
      assert(JSON.stringify(enviados) === JSON.stringify([{device: "lamparas1", entity: "button/Calibrar CO2", value: 1}]), "Sí manda el press: " + JSON.stringify(enviados));
      const aviso = "Pedido enviado. Si la lectura no baja a ~400 ppm en un minuto, el nodo la rechazó: tiene que estar entre 350 y 550 ppm y estable 3 min (20 con MH-Z19).";
      assert($$("p", av).some((p) => p.textContent === aviso), "falta el aviso del pedido enviado");
      assert(!preguntaAire(av), "la pregunta sigue después de contestar");
    }, [calibrar]);
  });

  await test("Calibrar CO2: No no manda nada y dice cómo dejar la lectura quieta", async () => {
    await conLamparas(async (card, enviados) => {
      const av = $("details.avanzado", card); av.open = true;
      await clic(botonAjuste(av, "Calibrar CO2"));
      const no = $$("button", av).find((b) => b.textContent === "No");
      assert(no, "falta el No de la pregunta");
      await clic(no); await sleep(60);
      assert(enviados.length === 0, "No no manda nada: " + JSON.stringify(enviados));
      const consejo = "Sacalo afuera o ventilá la sala a fondo, esperá que la lectura se quede quieta y volvé a apretar.";
      assert($$("p", av).some((p) => p.textContent === consejo), "falta el consejo para el No");
      assert(!preguntaAire(av), "la pregunta sigue después de contestar");
    }, [calibrar]);
  });

  await test("roles: nombres humanos, label conserva la clave y deshumidificador propone sus protecciones", async () => {
    await abrir("dispositivos");
    // Las salidas se eligen en «Configurar salidas» (editor). Abre el panel si está cerrado; no lo cierra.
    const conSalidas = async (card) => {
      assert(card, "no está la tarjeta del equipo");
      assert($("[data-editor-salidas]", card), "el equipo no tiene el panel de salidas");
      if ($("[data-editor-salidas]", card).hidden) await clic($("[data-configurar-salidas]", card));
      return card;
    };
    const selSalida = (card) => $("[data-salida='switch/Salida 2']", card);
    const opciones2 = [...selSalida(await conSalidas(tarjeta("potencia"))).options].map((o) => o.textContent);
    for (const t of ["Deshumidificador", "Humidificador", "Ventilador"]) assert(opciones2.includes(t), "falta el rol " + t + ": " + opciones2);
    assert(!opciones2.includes("co2_valvula") && !opciones2.includes("ventilador") && !opciones2.includes("deshumidificador"), "hay un rol crudo: " + opciones2);
    // Zona 1 es rol de riego: sus nombres humanos se miran en el editor del riego (con su fixture).
    await conAvanzado("riego", async (card) => {
      const zonas = [...$("[data-salida='switch/Zona 1']", await conSalidas(card)).options].map((o) => o.textContent);
      assert(zonas.includes("Zona 1"), "falta el rol Zona 1 en el riego: " + zonas);
    });
    const antes = (await get("devices")).devices.find((d) => d.id === "potencia");
    const original = antes.links.map((l) => ({...l, label: l.label || ""}));
    const numero = (d, nombre) => d.settings.find((x) => x.entity === "number/" + nombre).value;
    // Elige el rol de Salida 2 en el editor, Revisar y Guardar salidas.
    const guardarRol = async (rol) => {
      const sel = selSalida(await conSalidas(tarjeta("potencia")));
      sel.value = rol;
      sel.dispatchEvent(new Event("change", {bubbles: true}));
      // Revisar no avanza con una fila sin rol. El fixture de potencia deja light/Luces dim sin rol: se marca «Sin función»
      // para que Revisar avance. No es lo que mira este test (sólo Salida 2), y el finally restaura los links originales.
      for (const s of $$("[data-salida]", tarjeta("potencia"))) {
        if (s.value) continue;
        s.value = "@sin_funcion";
        assert(s.value === "@sin_funcion", "no se ofrece Sin función en " + s.dataset.salida);
        s.dispatchEvent(new Event("change", {bubbles: true}));
      }
      await clic($("[data-revisar]", tarjeta("potencia")));
      assert($("[data-guardar-salidas]", tarjeta("potencia")), "Revisar no mostró Guardar salidas");
      for (const cb of $$("[data-confirma-conexion]", tarjeta("potencia"))) if (!cb.checked) await clic(cb);  // la válvula de CO₂ de la sala pide su tilde
      await clic($("[data-guardar-salidas]", tarjeta("potencia")));
      await sleep(400);
      // Potencia ya tiene «Salida 1» con deshumidificador: se pide confirmar el rol repetido antes de guardar. El ventilador no repite.
      const igual = $$("button").find((b) => b.textContent.trim() === "Guardar igual");
      assert(!!igual === (rol === "deshumidificador"), "el aviso de rol repetido no coincide con " + rol + ": " + (igual ? "salió" : "no salió"));
      if (igual) { await clic(igual); await sleep(400); }
    };
    try {
      await guardarRol("ventilador");
      let d = (await get("devices")).devices.find((x) => x.id === "potencia");
      // El nombre de una salida no se edita en el editor: el label guardado tiene que quedar como estaba.
      // En la sala del sim la Salida 2 arranca libre; si tuviera enlace, su clave y su label se conservan.
      const previa = original.find((x) => x.entity === "switch/Salida 2");
      assert(d.links.some((l) => l.entity === "switch/Salida 2" && l.role === "ventilador" && (!previa || (l.key === previa.key && (l.label || "") === previa.label))), "el label o la clave existente cambiaron inesperadamente: " + JSON.stringify(d.links));
      assert(numero(d, "Salida 2 min apagado") === 0, "un rol sin protecciones no tendría que proponer nada");
      await guardarRol("deshumidificador");
      d = (await get("devices")).devices.find((x) => x.id === "potencia");
      assert(numero(d, "Salida 2 min apagado") === 300 && numero(d, "Salida 2 min prendido") === 300 && numero(d, "Salida 2 descanso") === 900,
        "el master no propuso las protecciones del deshumidificador: " + JSON.stringify(d.settings.filter((x) => x.entity.includes("Salida 2")).map((x) => x.value)));
      await abrir("dispositivos");
      // Avanzado no muestra claves de salidas (el título con el nombre de una salida ya no existe).
      const av = $("details.avanzado", tarjeta("potencia"));
      assert(av && !av.innerText.includes("switch/Salida 2"), "Avanzado muestra la clave de una salida: " + (av && av.innerText.slice(0, 200)));
    } finally {
      await post("devices/confirm", {id: "potencia", label: antes.label || "", kind: "potencia", links: original});
      for (const [n, v] of [["min apagado", 0], ["min prendido", 0], ["max prendido", 0], ["descanso", 0]])
        await post("devices/setting", {device: "potencia", entity: "number/Salida 2 " + n, value: v});
    }
  });

  // ---- Cohesión de Equipos: un Guardar por grupo, nombres humanos, textos que caben ----
  const guardares = (raiz) => $$("button", raiz).filter((b) => b.textContent === "Guardar");

  await test("equipos: hay un Guardar por salida y por grupo de ajustes, no uno por campo", async () => {
    await conAvanzado("potencia", async (card) => {
      for (const sal of $$("details.avanzado-salida", card)) {
        sal.open = true;
        assert($$("input", sal).length >= 4, "la salida tendría que tener sus campos");
        assert(guardares(sal).length === 1, "la salida " + sal.id + " tiene " + guardares(sal).length + " Guardar");
      }
    });
    await conAvanzado("riego", async (card) => {
      const av = $("details.avanzado", card);
      const grupo = (titulo) => $$("h3", av).find((x) => x.textContent === titulo).parentElement;
      // El máximo se edita en Riego → Zonas de riego; en la ficha queda como lectura con su enlace.
      assert(guardares(grupo("Zonas")).length === 1 && $$("input", grupo("Zonas")).length === 1 && /Cambiar máximo/.test(grupo("Zonas").textContent),
        "Zonas: un Guardar para el mínimo y el máximo como lectura con enlace");
      assert(guardares(grupo("Bomba")).length === 1 && $$("input", grupo("Bomba")).length >= 2, "Bomba: un Guardar para sus campos");
    });
  });

  await test("equipos: un valor en rojo bloquea sólo el Guardar de su grupo", async () => {
    await conAvanzado("potencia", async (card) => {
      const [s1, s2] = $$("details.avanzado-salida", card);
      s1.open = s2.open = true;
      const apagado = ajuste(s1, "Mínimo apagado (s)");
      await apagado.poner(100);
      assert(guardares(s1)[0].disabled, "la salida 1 tiene un rojo y Guardar sigue activo");
      assert(!guardares(s2)[0].disabled, "el rojo de la salida 1 bloqueó la salida 2");
      await apagado.poner(300);
      assert(!guardares(s1)[0].disabled, "al corregir, la salida 1 no se destrabó");
    });
    await conProteccionesRiego(async (card) => {
      const max = ajuste(card, "Zona max abierta (s)");
      await max.poner(0);
      const bomba = ajuste(card, "Bomba max (s)");
      assert(max.btn.disabled && !bomba.btn.disabled, "el rojo de Zonas tiene que dejar libre a Bomba");
    });
  });

  await test("equipos: un Guardar manda todos los cambios de su grupo y sólo los que cambiaron", async () => {
    const antes = {min: await valorNodo("riego", "number/Zona min abierta"), max: await valorNodo("riego", "number/Zona max abierta"),
      bomba: await valorNodo("riego", "number/Bomba max")};
    try {
      await conProteccionesRiego(async (card) => {
        const min = ajuste(card, "Zona min abierta (s)"), max = ajuste(card, "Zona max abierta (s)");
        await min.poner(40);
        await max.poner(150);
        assert(min.btn === max.btn && !max.btn.disabled, "los dos campos tendrían que compartir Guardar");
        await clic(max.btn);
        // Los dos valores llegan uno detrás del otro y el master los publica al releer el equipo: se espera a los dos, no sólo al último.
        await until(async () => (await valorNodo("riego", "number/Zona min abierta")) === 40 && (await valorNodo("riego", "number/Zona max abierta")) === 150,
          "que lleguen los dos valores del grupo", 10000);
        assert((await valorNodo("riego", "number/Bomba max")) === antes.bomba, "tocó un ajuste de otro grupo");
      });
    } finally {
      await post("devices/setting", {device: "riego", entity: "number/Zona min abierta", value: antes.min});
      await post("devices/setting", {device: "riego", entity: "number/Zona max abierta", value: antes.max});
    }
  });

  await test("equipos: las entidades se llaman por su nombre, sin ids crudos ni jerga, y 'Sin función' va con mayúscula", async () => {
    await abrir("dispositivos");
    const todo = $("#app").innerText;
    assert(!/Nombre de entidad/.test(todo), "sigue diciendo 'Nombre de entidad'");
    for (const crudo of ["switch/", "climate/", "light/", "sensor/", "binary_sensor/"]) assert(!todo.includes(crudo), "aparece el id crudo " + crudo);
    const card = tarjeta("potencia");
    if ($("[data-editor-salidas]", card).hidden) await clic($("[data-configurar-salidas]", card));
    const aire = $("[data-editor-fila='climate/Aire']", card);
    assert(aire && $("label", aire).firstChild.textContent === "Aire", "el título de la fila tendría que ser el nombre: " + (aire && aire.innerText));
    // La potencia del simulador no tiene sensores: las filas de sensor (Nombre visible, Rol) se miran en Clima 1.
    const clima = tarjeta("Clima 1");
    const sensor = $$(".sub[data-entidad]", clima).find((f) => f.dataset.entidad.startsWith("sensor/"));
    assert(sensor && $$("label", sensor).some((l) => l.firstChild.textContent === "Nombre visible"), "falta el campo Nombre visible");
    const opciones = $$("option", campo(sensor, "Función")).map((o) => o.textContent);
    assert(opciones.includes("Sin función") && !opciones.includes("sin función"), "opciones: " + opciones);
    const opcionesSalida = $$("option", $("[data-salida='light/Luces dim']", card)).map((o) => o.textContent);
    assert(opcionesSalida.includes("Elegí…") && !opcionesSalida.some((t) => /^[a-záéíóúñ]/.test(t)), "opciones de salida: " + opcionesSalida);
  });

  await test("equipos: ningún placeholder queda cortado y el ? de la ayuda no pisa su etiqueta", async () => {
    await abrir("dispositivos");
    for (const d of $$("#app details")) d.open = true;
    const ctx = document.createElement("canvas").getContext("2d");
    for (const i of $$("#app input[placeholder]")) {
      const cs = getComputedStyle(i);
      ctx.font = cs.fontWeight + " " + cs.fontSize + " " + cs.fontFamily;
      const disponible = i.clientWidth - parseFloat(cs.paddingLeft) - parseFloat(cs.paddingRight);
      assert(ctx.measureText(i.placeholder).width <= disponible, "el placeholder '" + i.placeholder + "' no entra (" + Math.round(ctx.measureText(i.placeholder).width) + " > " + Math.round(disponible) + " px)");
    }
    const conAyuda = $$("#app label").filter((l) => $(".help-wrap", l));
    assert(conAyuda.length >= 3, "no encontré etiquetas con ayuda");
    for (const l of conAyuda) {
      const rango = document.createRange();
      const texto = [...l.childNodes].find((n) => n.nodeType === Node.TEXT_NODE && n.textContent.trim());
      assert(texto, "la ayuda no tiene un rótulo visible");
      rango.selectNodeContents(texto);
      const t = rango.getBoundingClientRect(), b = $("button.help", l).getBoundingClientRect();
      assert(b.left >= t.right - 0.5, "el ? pisa el texto '" + texto.textContent + "'");
      assert(Math.abs((b.top + b.bottom) / 2 - (t.top + t.bottom) / 2) <= 4, "el ? de '" + texto.textContent + "' no está a la altura de su texto");
    }
  });

  await test("equipos: toda etiqueta, título, botón y resumen empieza con mayúscula, como en el resto de la web", async () => {
    await abrir("dispositivos");
    for (const d of $$("#app details")) d.open = true;
    const textos = [...$$("#app h2"), ...$$("#app h3"), ...$$("#app summary"), ...$$("#app button:not(.help)"), ...$$("#app .pill"), ...$$("#app select option")]
      .filter((e) => !e.matches(".equipo > summary, .equipo > summary h2"))
      .map((e) => e.textContent.trim()).concat($$("#app label").map((l) => l.firstChild.textContent.trim()), $$("#app .card > .mute").map((e) => e.textContent.trim()));
    const minusculas = textos.filter((t) => t && /^[a-záéíóúñ]/.test(t));
    assert(!minusculas.length, "empiezan con minúscula: " + [...new Set(minusculas)].join(" | "));
  });

  await test("equipos: el tope por tiempo no muestra los campos de duty, y al revés", async () => {
    await conAvanzado("potencia", async (card) => {
      const sal = $("#salida-1", card);
      sal.open = true;
      const modo = campo(sal, "Tope de marcha");
      await elegir(modo, "tiempo");
      assert(campo(sal, "Marcha acumulada (s)").checkVisibility() && !campo(sal, "Duty máximo (%)").checkVisibility(), "en tiempo se ven los de duty");
      await elegir(modo, "duty");
      assert(!campo(sal, "Marcha acumulada (s)").checkVisibility() && campo(sal, "Duty máximo (%)").checkVisibility(), "en duty se ven los de tiempo");
    });
  });

  await test("equipos: si el mínimo apagado sube el descanso, la nota lo dice", async () => {
    await conAvanzado("potencia", async (card) => {
      const sal = $("#salida-1", card);
      sal.open = true;
      await elegir(campo(sal, "Tope de marcha"), "duty");
      await ajuste(sal, "Mínimo apagado (s)").poner(300);
      await ajuste(sal, "Duty máximo (%)").poner(97);
      await ajuste(sal, "Ventana (min)").poner(60);
      const nota = $("#duty-salida-1", card);
      assert(/El descanso sube a 300\u00a0s por el mínimo apagado/.test(nota.textContent) && /≈ 92\u00a0%/.test(nota.textContent), "la nota dice: " + nota.textContent);
      await ajuste(sal, "Duty máximo (%)").poner(90);
      assert(!/sube a/.test(nota.textContent) && /≈ 90\u00a0%/.test(nota.textContent), "con 90\u00a0% el descanso no sube: " + nota.textContent);
    });
  });

  await test("SHT: cambiar el nombre visible conserva las claves de temperatura y humedad", async () => {
    const f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices")
      ? Promise.resolve(new Response(JSON.stringify({devices: [{id: "clima1", status: "confirmed", room: "Sala", links: [
        {key: "sht-a/temp"}, {key: "sht-a/rh"}, {key: "sht-b/temp"}, {key: "sht-b/rh"}]}]}))) : f0(u, o);
    try {
      await conEstado((fx) => {
        fx.sensors = [{key: "sht-a/temp", value: 24.5, age_s: 2}, {key: "sht-a/rh", value: 55.2, age_s: 2},
          {key: "sht-b/temp", value: 23.5, age_s: 2}, {key: "sht-b/rh", value: 57.2, age_s: 2}];
        fx.point_names = {};
        fx.point_slots = {"sht-a": {device: "clima1", slot: "A"}, "sht-b": {device: "clima1", slot: "B"}};
      }, async (fx) => {
        const f1 = window.fetch; let pedido = null;
        window.fetch = (u, o) => {
          if (String(u).endsWith("/cp/api/point-name")) {
            pedido = JSON.parse(o.body); fx.point_names[pedido.point] = pedido.name;
            return Promise.resolve(new Response(JSON.stringify({ok: true, point: pedido.point, name: pedido.name}), {status: 200}));
          }
          return f1(u, o);
        };
        try {
          let grupo = $$(".grupo", sensoresAbiertos()).find((g) => g.dataset.punto === "sht-a");
          assert(grupo, "no aparece el punto SHT A");
          assert($("h3", grupo).textContent === "Sensor A", "rótulo genérico inicial: " + $("h3", grupo).textContent);
          const grupoB = $$(".grupo", sensoresAbiertos()).find((g) => g.dataset.punto === "sht-b");
          assert(grupoB && $("h3", grupoB).textContent === "Sensor B", "rótulo genérico B: " + (grupoB && $("h3", grupoB).textContent));
          const lapiz = $('button[aria-label^="Renombrar"]', grupo);
          assert(lapiz && lapiz.getAttribute("aria-label") === "Renombrar Sensor A" && !lapiz.textContent.trim() && $("svg.icon", lapiz), "Renombrar no es un lápiz con nombre accesible");
          await clic(lapiz);
          const nombre = $("input", grupo); nombre.value = "Clima arriba"; nombre.dispatchEvent(new Event("input"));
          await clic($$("button", grupo).find((b) => b.textContent === "Guardar nombre"));
          await until(() => $$(".grupo", sensoresAbiertos()).find((g) => g.dataset.punto === "sht-a")?.querySelector("h3")?.textContent === "Clima arriba", "nombre actualizado");
          grupo = $$(".grupo", sensoresAbiertos()).find((g) => g.dataset.punto === "sht-a");
          assert(JSON.stringify(pedido) === JSON.stringify({point: "sht-a", name: "Clima arriba"}), "pedido: " + JSON.stringify(pedido));
          assert(fx.sensors.map((s) => s.key).join(",") === "sht-a/temp,sht-a/rh,sht-b/temp,sht-b/rh" && /24,5\u00a0°C/.test(grupo.innerText) && /55,2\u00a0%/.test(grupo.innerText), "cambiaron claves o lecturas: " + grupo.innerText);
        } finally { window.fetch = f1; }
      });
    } finally { window.fetch = f0; }
  });

  await test("equipos: los sensores virtuales van plegados con su cálculo, entran en los cambios sin guardar y Quitar queda dentro", async () => {
    await abrir("dispositivos");
    const card = tarjeta("Sensores virtuales"), dets = $$("details.virtual", card);
    assert(dets.length && dets.every((d) => !d.open), "los virtuales existentes tienen que venir plegados");
    assert(dets.every((d) => /^[A-ZÁÉÍÓÚÑ].* (Promedio|Mínimo|Máximo|Diferencia|Un sensor|Principal con respaldo) de /.test($("summary", d).textContent) || /Sin puntos/.test($("summary", d).textContent)), "el resumen dice el cálculo: " + dets.map((d) => $("summary", d).textContent));
    const quitar = $$("button", dets[0]).find((b) => /^Quitar/.test(b.textContent));
    assert(quitar && !quitar.checkVisibility(), "Quitar no tiene que verse con el virtual plegado");
    assert(!pendiente(), "sin tocar nada no hay cambios pendientes");
    const avisos = $$(".sin-guardar", $("#app"));
    assert(avisos.length >= 2 && avisos.every((a) => a.hidden), "los avisos arrancan ocultos");
    dets[0].open = true;
    await escribir($("input[type=text]", dets[0]), "otro_nombre");
    assert(pendiente() === true, "renombrar un virtual es un cambio sin guardar");
    const deVirtuales = $(".sin-guardar", card), deEquipos = avisos.find((a) => a !== deVirtuales && !card.contains(a));
    assert(!deVirtuales.hidden && deEquipos.hidden, "el aviso va en la sección que cambió: virtuales " + deVirtuales.hidden + ", equipos " + deEquipos.hidden);
    pendiente = null;
  });

  await test("equipos: Quitar equipo pide un segundo toque antes de borrar el equipo", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/devices/remove") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const quitar = $$("#app button").find((b) => b.textContent === "Quitar equipo");
      assert(quitar, "no hay ningún Quitar equipo");
      await clic(quitar);
      assert(pedidos.length === 0, "el primer toque ya mandó devices/remove");
      assert(/^Confirmar: quitar ./.test(quitar.textContent) && $("[data-quitar-panel]", quitar.closest("details.equipo")).checkVisibility(), "el primer toque no pidió confirmar con el impacto a la vista: " + quitar.textContent);
      const panelQ = $("[data-quitar-panel]", quitar.closest("details.equipo")), impactoQ = $("[data-remove-impact]", panelQ), cancelarQ = $$("button", panelQ).find((b) => b.textContent === "Cancelar");
      assert(impactoQ.getBoundingClientRect().width > panelQ.getBoundingClientRect().width * 0.8 && cancelarQ.getBoundingClientRect().height < 60, "el impacto de quitar no va a lo ancho o Cancelar quedó aplastado");
      await clic(quitar);
      await until(() => pedidos.length === 1, "el pedido de devices/remove");
      assert(pedidos[0].id, "devices/remove sin id: " + JSON.stringify(pedidos[0]));
      await sleep(200);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos: Dados de baja lista los nombres y Volver a agregar pide devices/restore con ese nombre", async () => {
    const f0 = window.fetch, pedidos = [];
    const json = (body) => new Response(JSON.stringify(body), {status: 200, headers: {"Content-Type": "application/json"}});
    window.fetch = async (u, o) => {
      const ruta = String(u);
      if (ruta.endsWith("/cp/api/devices/restore") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return json({ok: true});
      }
      if (ruta.endsWith("/cp/api/devices") && (o?.method ?? "GET") === "GET") {
        const datos = await (await f0(u, o)).json();
        return json({...datos, dados_de_baja: ["cp-clima"]});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      await until(() => tarjeta("Dados de baja"), "la sección Dados de baja");
      const card = tarjeta("Dados de baja");
      assert($$("span", card).some((s) => s.textContent === "cp-clima"), "no lista el nombre dado de baja");
      assert(card.textContent.includes("Equipo sin nombre") && $(".id-baja", card)?.textContent === "cp-clima", "el id interno debe quedar como dato secundario");
      const volver = $$("button", card).find((b) => b.textContent === "Volver a agregar");
      assert(volver, "no hay Volver a agregar");
      await clic(volver);
      await until(() => pedidos.length === 1, "el pedido de devices/restore");
      assert(pedidos[0].name === "cp-clima", "devices/restore sin el nombre: " + JSON.stringify(pedidos[0]));
      await sleep(200);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos: Guardar de un equipo no borra la edición sin guardar de otro", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/devices/confirm") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otro = tarjeta("clima2"), nombre = campo(otro, "Nombre visible"), original = nombre.value;
      await escribir(nombre, "clima2_editado");
      await clic($$("button", tarjeta("potencia")).find((b) => /^(Dar de alta|Guardar equipo)$/.test(b.textContent)));
      await until(() => pedidos.length === 1, "el pedido de devices/confirm");
      await sleep(300);
      assert(nombre.isConnected && nombre.value === "clima2_editado", "guardar un equipo borró la edición de Clima2: " + (nombre.isConnected ? nombre.value : "(se redibujó la pantalla)"));
      assert(!$(".sin-guardar", otro).hidden, "el aviso de Clima2 se apagó sin guardarlo");
      assert($(".sin-guardar", tarjeta("potencia")).hidden, "el aviso de Potencia sigue encendido después de guardarla");
      await escribir(nombre, original);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos: Host y Puerto de la Conexión de un confirmado viajan al Guardar por la sonda (devices/probe con replace), no por confirm", async () => {
    const f0 = window.fetch, pedidos = [], sondas = [], espera0 = ALTA_ESPERA_MS;
    const json = (cuerpo) => Promise.resolve(new Response(JSON.stringify(cuerpo), {status: 200, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices/confirm" && o?.method === "POST") { pedidos.push(JSON.parse(o.body)); return json({ok: true}); }
      if (path === "/cp/api/devices/probe" && o?.method === "POST") { sondas.push(JSON.parse(o.body)); return json({ok: true}); }
      if (path === "/cp/api/devices" && !o?.method && sondas.length)
        return json({devices: [], probes: sondas.map((s) => ({host: s.host, port: s.port, driver: s.driver, state: "ok", age_s: 0}))});
      return f0(u, o);
    };
    ALTA_ESPERA_MS = 6000;
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const card = tarjeta("potencia"), host = campo(card, "IP"), puerto = campo(card, "Puerto");
      assert(host && puerto, "faltan los campos Host y Puerto en la Conexión de Potencia");
      const guardar = $$("button", card).find((b) => /^(Dar de alta|Guardar equipo)$/.test(b.textContent));
      for (const valor of ["", "0", "65536", "1.5"]) {
        await escribir(puerto, valor);
        puerto.closest("details.conexion-equipo").open = false;
        await clic(guardar);
        assert(!pedidos.length && puerto.closest("details.conexion-equipo").open && puerto.getAttribute("aria-invalid") === "true",
          "Puerto inválido «" + valor + "» se envió o no abrió Conexión para corregirlo");
      }
      await escribir(host, "192.0.2.77");
      await escribir(puerto, 8081);
      await clic(guardar);
      await until(() => pedidos.length === 1, "el pedido de devices/confirm", 9000);
      assert(sondas.length === 1 && sondas[0].host === "192.0.2.77" && sondas[0].port === 8081 && sondas[0].replace === "potencia", "la sonda: " + JSON.stringify(sondas));
      assert(!("host" in pedidos[0]) && !("port" in pedidos[0]), "confirm llevó la dirección: " + JSON.stringify(pedidos[0]));
      await sleep(300);
    } finally { window.fetch = f0; ALTA_ESPERA_MS = espera0; pendiente = null; }
  });

  await test("equipos: Reiniciar de la tarjeta pide un segundo toque, manda devices/restart y dice Orden enviada", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/devices/restart") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const boton = $$("button", tarjeta("potencia")).find((b) => b.textContent === "Reiniciar");
      assert(boton, "la tarjeta de Potencia no tiene el botón Reiniciar");
      await clic(boton);
      assert(pedidos.length === 0 && boton.textContent === "Confirmar: reiniciar potencia", "el primer toque no pidió confirmación: " + boton.textContent);
      await clic(boton);
      await until(() => pedidos.length === 1, "el pedido de devices/restart");
      assert(pedidos[0].id === "potencia", "el pedido no nombró el equipo: " + JSON.stringify(pedidos[0]));
      await until(() => [...document.querySelectorAll(".toast")].some((t) => t.textContent === "Orden enviada"), "el aviso Orden enviada");
      assert(boton.textContent === "Reiniciar" && !boton.disabled && boton.dataset.listo === "", "Reiniciar no restableció su texto y confirmación");
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: las tarjetas de equipo van dentro de un .lista; Agregar equipo queda arriba, fuera de la lista", async () => {
    await abrir("dispositivos");
    const enLista = $$("#app > .lista > details.equipo"), todas = $$("#app details.equipo");
    assert(enLista.length >= 1 && enLista.length === todas.length, "equipos dentro de .lista: " + enLista.length + " de " + todas.length);
    assert(!$$("#app .lista details.card").some((d) => /Agregar equipo/.test($("summary", d).textContent)), "Agregar equipo quedó dentro de la lista");
    const alta = $("#app > details.card");
    assert(alta && /Agregar equipo/.test($("summary", alta).textContent), "Agregar equipo no quedó arriba, fuera de la lista");
  });

  await test("equipos: tarjeta cerrada a 358 px: nombre y pill en una línea, chevron en esa línea, resumen debajo", async () => {
    await abrir("dispositivos");
    const card = tarjeta("potencia");
    card.open = false;
    const app = $("#app"), anchoPrevio = app.style.width;
    app.style.width = "358px";
    try {
      const r = (el) => el.getBoundingClientRect();
      const mitad = (el) => r(el).top + r(el).height / 2;
      const titulo = $("h2", card), pill = $(".equipo-nombre .pill", card), flecha = $("summary .flecha", card), resumen = $(".resumen-equipo", card);
      assert(titulo && pill && flecha && resumen, "faltan piezas de la tarjeta");
      assert(pill.hidden || Math.abs(mitad(titulo) - mitad(pill)) < 8, "el chip visible no está alineado con el nombre");
      assert(Math.abs(mitad(flecha) - mitad(titulo)) < 12, "el chevron no está en la línea del nombre");
      assert(r(resumen).top >= r(titulo).bottom - 1, "el resumen no queda debajo del nombre");
    } finally {
      app.style.width = anchoPrevio;
    }
  });

  await test("equipos: la tarjeta confirmada tiene un solo Guardar equipo (el de Conexión se quitó)", async () => {
    await abrir("dispositivos");
    const n = $$("button", tarjeta("potencia")).filter((b) => b.textContent === "Guardar equipo").length;
    assert(n === 1, "Guardar equipo aparece " + n + " veces");
  });

  await test("equipos: si el master acepta y /state falla, la confirmación sigue pendiente", async () => {
    const f0 = window.fetch;
    let ordenEnviada = false;
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (o.method === "POST") { ordenEnviada = true; return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}); }
      if (path === "/cp/api/state" && ordenEnviada) return new Response('{"error":"caido"}', {status: 500, headers: {"Content-Type": "application/json"}});
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const boton = $$("button[data-order]", tarjeta("potencia")).find((b) => !b.disabled);
      assert(boton, "Potencia no tiene una salida con botón de orden");
      await clic(boton);
      await until(() => [...document.querySelectorAll(".toast")].some((t) => t.textContent === "No se pudo consultar la confirmación del equipo"), "el aviso de estado no actualizado");
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: señal menor a -75 dBm va en senal-debil con (débil); -75 y -70 no", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room");
    const base = {driver: "esphome", host: "192.168.1.80", port: 80, status: "confirmed", kind: "clima", user: "", auth: false,
      seen: [], links: [], settings: [], last_seen_age_s: 2};
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    const devices = [{...base, id: "debil", rssi_dbm: -80}, {...base, id: "justo", rssi_dbm: -75}, {...base, id: "buena", rssi_dbm: -70}];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const tarjetaDe = (id) => $(`details[data-device-id="${id}"]`);
      const debil = $(".senal-debil", tarjetaDe("debil"));
      assert(debil && debil.textContent === "señal -80 dBm (débil)", "senal-debil de -80: " + (debil && debil.textContent));
      assert(!$(".senal-debil", tarjetaDe("justo")) && /señal -75 dBm/.test($(".conexion-equipo", tarjetaDe("justo")).textContent) && !/dBm/.test($(".resumen-equipo", tarjetaDe("justo")).textContent), "-75 no debe marcarse débil");
      assert(!$(".senal-debil", tarjetaDe("buena")) && /señal -70 dBm/.test($(".conexion-equipo", tarjetaDe("buena")).textContent) && !/dBm/.test($(".resumen-equipo", tarjetaDe("buena")).textContent), "-70 no debe marcarse débil");
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: el firmware de cada nodo; el más viejo de un mismo proyecto va marcado", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room");
    const base = {driver: "esphome", host: "192.168.1.80", port: 80, status: "confirmed", kind: "clima", user: "", auth: false,
      seen: [], links: [], settings: [], last_seen_age_s: 2, cp_node: true};
    const fw = (built, project = "canopilot.clima") => ({project, version: "1.0.0", esphome: "2026.8.2", built});
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    const devices = [{...base, id: "clima1", firmware: fw(1793052012)}, {...base, id: "clima2", firmware: fw(1792000000)},
      {...base, id: "riego1", kind: "riego", firmware: fw(1700000000, "canopilot.riego")}, {...base, id: "viejo", firmware: null}];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const tarjetaDe = (id) => $(`details[data-device-id="${id}"]`);
      const resumen = (id) => $(".conexion-equipo", tarjetaDe(id)).textContent;
      assert(!/firmware/i.test($(".resumen-equipo", tarjetaDe("clima1")).textContent), "la tarjeta cerrada muestra el firmware");
      assert(/firmware \d\d\/\d\d \d\d:\d\d/.test(resumen("clima1")) && !$(".firmware-viejo", tarjetaDe("clima1")), "clima1: " + resumen("clima1"));
      assert($(".firmware-viejo", tarjetaDe("clima2")) && /hay uno más nuevo/.test(resumen("clima2")), "clima2 no quedó marcado: " + resumen("clima2"));
      assert(!$(".firmware-viejo", tarjetaDe("riego1")), "riego1 se compara con otro proyecto: " + resumen("riego1"));
      assert(!/firmware/.test(resumen("viejo")) && !$(".firmware-equipo", tarjetaDe("viejo")), "sin dato inventa firmware: " + resumen("viejo"));
      const detalle = $(".firmware-equipo", tarjetaDe("clima1")).textContent;
      assert(/canopilot\.clima 1\.0\.0 · ESPHome 2026\.8\.2 · compilado \d\d\/\d\d\/\d{4}/.test(detalle), "detalle: " + detalle);
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: un nodo con la entidad update ofrece «Actualizar a X», confirma, manda devices/update y dice Actualizando…", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room"), pedidos = [];
    const base = {driver: "esphome", host: "192.168.1.80", port: 80, status: "confirmed", kind: "potencia", user: "", auth: false,
      seen: [], links: [], settings: [], last_seen_age_s: 2, cp_node: true, silent: false};
    const fw = (built) => ({project: "canopilot.potencia", version: "0.10.0", esphome: "2026.8.2", built});
    const up = (available, installing = null) => ({available, installing, current: "0.10.0"});
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    const devices = [{...base, id: "aldia", firmware: fw(1793052012), update: up(null)},
      {...base, id: "vieja", firmware: fw(1792000000), update: up("0.11.0")},
      {...base, id: "muda", firmware: fw(1792000000), update: up("0.11.0"), silent: true},
      {...base, id: "subiendo", firmware: fw(1792000000), update: up(null, "0.11.0"), silent: true}];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices/update" && o.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return respuesta({ok: true});
      }
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const tarjetaDe = (id) => $(`details[data-device-id="${id}"]`);
      const boton = (id) => $("[data-actualizar-firmware]", tarjetaDe(id));
      assert(!boton("aldia") && !boton("muda") && !boton("subiendo"), "botón donde no va");
      assert(boton("vieja")?.textContent === "Actualizar a 0.11.0", "vieja: " + boton("vieja")?.textContent);
      // Con la entidad, el nodo dice él mismo si hay uno más nuevo: sin el aviso por comparación.
      assert(!$(".firmware-viejo", tarjetaDe("vieja")), "vieja sigue con «hay uno más nuevo»");
      // Actualizándose no responde, y no es un problema.
      const subiendo = tarjetaDe("subiendo");
      assert($("[data-actualizacion]", subiendo).textContent === "Actualizando…" && /^Actualizando…/.test($(".resumen-equipo", subiendo).textContent), "subiendo: " + $(".resumen-equipo", subiendo).textContent);
      assert($(".marca-problema", subiendo).hidden && !$("[data-corregir]", subiendo), "subiendo quedó marcado como que no responde");
      assert(!$(".marca-problema", tarjetaDe("muda")).hidden, "muda no quedó marcada");
      // Cancelar no manda nada; Actualizar sí, con el aviso del reinicio y de las salidas.
      tarjetaDe("vieja").open = true;
      await clic(boton("vieja"));
      let panel = $("[data-confirmar]", tarjetaDe("vieja"));
      assert(panel && panel.textContent.includes("El nodo se reinicia. Apaga sus salidas mientras tanto."), "confirmación: " + panel?.textContent);
      await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
      assert(!$("[data-confirmar]", tarjetaDe("vieja")) && pedidos.length === 0, "Cancelar mandó la orden");
      await clic(boton("vieja"));
      panel = $("[data-confirmar]", tarjetaDe("vieja"));
      devices[1] = {...devices[1], update: up(null, "0.11.0")};
      await clic($$("button", panel).find((b) => b.textContent === "Actualizar"));
      await until(() => pedidos.length === 1, "el pedido de devices/update");
      assert(pedidos[0].id === "vieja", "el pedido no nombró el equipo: " + JSON.stringify(pedidos[0]));
      await until(() => $("[data-actualizacion]", tarjetaDe("vieja"))?.textContent === "Actualizando…" && !boton("vieja"), "Actualizando… en la tarjeta");
    } finally {
      window.fetch = f0;
    }
  });

  // Visto en una VM: con el foco en un summary o un botón de la tarjeta, el sondeo la conservaba entera y seguía en
  // «Actualizando…» con el nodo ya de vuelta. Sólo un control editable enfocado la conserva, y el foco vuelve al summary.
  await test("equipos: con el foco en el summary de la tarjeta, la vuelta de la actualización se ve y el foco sigue ahí", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room");
    const fw = (version) => ({project: "canopilot.potencia", version, esphome: "2026.8.2", built: 1792000000});
    const devices = [{driver: "esphome", host: "192.168.1.82", port: 80, status: "confirmed", kind: "potencia", user: "", auth: false,
      seen: [], links: [], settings: [], last_seen_age_s: 40, cp_node: true, silent: true, id: "subiendo",
      firmware: fw("0.10.0"), update: {available: null, installing: "0.11.0", current: "0.10.0"}}];
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      return f0(u, o);
    };
    try {
      await abrir("dispositivos", true);
      const tarjeta = () => $('details[data-device-id="subiendo"]');
      assert($("[data-actualizacion]", tarjeta()).textContent === "Actualizando…", "no arranca actualizándose: " + tarjeta().textContent);
      $(":scope > summary", tarjeta()).focus();
      assert(document.activeElement === $(":scope > summary", tarjeta()), "el summary no tomó el foco");
      assert(sondeoPuedeRepintar(), "algo de la pantalla frena el sondeo");
      devices[0] = {...devices[0], firmware: fw("0.11.0"), update: {available: null, installing: null, current: "0.11.0"}, silent: false, last_seen_age_s: 2};
      await until(() => !tarjeta().textContent.includes("Actualizando…"), "que la tarjeta deje «Actualizando…»", 8000);
      assert(/^Conectado/.test($(".resumen-equipo", tarjeta())?.textContent || ""), "resumen: " + $(".resumen-equipo", tarjeta())?.textContent);
      assert(document.activeElement === $(":scope > summary", tarjeta()), "el repintado le sacó el foco al summary: " + document.activeElement?.outerHTML.slice(0, 80));
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: una actualización que falló lo dice y deja el botón; la confirmación dice qué corta cada tipo de nodo", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room");
    const base = {driver: "esphome", host: "192.168.1.81", port: 80, status: "confirmed", user: "", auth: false,
      seen: [], links: [], settings: [], last_seen_age_s: 2, cp_node: true, silent: false};
    const fw = (tipo) => ({project: "canopilot." + tipo, version: "0.10.0", esphome: "2026.8.2", built: 1792000000});
    const up = (failed = false) => ({available: "0.11.0", installing: null, current: "0.10.0", failed});
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    const devices = [{...base, id: "fallo", kind: "potencia", firmware: fw("potencia"), update: up(true)},
      {...base, id: "riego", kind: "riego", firmware: fw("riego"), update: up()},
      {...base, id: "clima", kind: "clima", firmware: fw("clima"), update: up()}];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const tarjetaDe = (id) => $(`details[data-device-id="${id}"]`);
      const fila = (id) => $("[data-actualizacion]", tarjetaDe(id));
      assert($("[data-actualizacion-fallo]", fila("fallo"))?.textContent === "No se pudo actualizar. Probá de nuevo." &&
        $("[data-actualizar-firmware]", fila("fallo"))?.textContent === "Actualizar a 0.11.0", "fallo: " + fila("fallo").textContent);
      assert(!$("[data-actualizacion-fallo]", fila("riego")), "riego dice que falló");
      const confirmacion = async (id) => {
        tarjetaDe(id).open = true;
        await clic($("[data-actualizar-firmware]", fila(id)));
        const panel = $("[data-confirmar]", tarjetaDe(id));
        const texto = panel?.textContent || "";
        await clic($$("button", panel).find((b) => b.textContent === "Cancelar"));
        return texto;
      };
      for (const [id, aviso] of [["fallo", "El nodo se reinicia. Apaga sus salidas mientras tanto."],
        ["riego", "El nodo se reinicia. Corta la bomba y las zonas mientras tanto."], ["clima", "El nodo se reinicia."]]) {
        const texto = await confirmacion(id);
        assert(texto.startsWith(aviso) && !texto.includes("WROOM") && (id !== "clima" || !texto.includes("mientras tanto")),
          id + ": " + texto);
      }
    } finally {
      window.fetch = f0;
    }
  });

  await test("roles admitidos: un binary_sensor de la sala ofrece Puerta, Falla y Flujo, y el que elegís viaja en el Guardar", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = async (u, o) => {
      const ruta = String(u), metodo = o?.method ?? "GET";
      if (ruta.endsWith("/cp/api/devices/confirm") && metodo === "POST") {
        pedidos.push(JSON.parse(o.body));
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      const r = await f0(u, o);
      if (!ruta.endsWith("/cp/api/devices") || metodo !== "GET") return r;
      // El simulador no trae binary_sensor: se agrega uno al equipo potencia sólo para probar el selector.
      const body = await r.json();
      body.devices = body.devices.map((d) => d.id === "potencia"
        ? {...d, links: [...d.links, {entity: "binary_sensor/Puerta clima", key: "potencia/puerta", role: ""}],
           admitted_roles: {...(d.admitted_roles || {}), "binary_sensor/Puerta clima": {"": ["puerta", "falla", "flujo"]}}} : d);
      return new Response(JSON.stringify(body), {status: 200, headers: {"Content-Type": "application/json"}});
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const fila = $$(".sub", tarjeta("potencia")).find((f) => f.dataset.entidad === "binary_sensor/Puerta clima");
      assert(fila, "no aparece la fila del binary_sensor");
      const rol = $("select", fila), opciones = $$("option", rol).map((o) => o.textContent);
      assert(opciones.includes("Sin función") && opciones.includes("Puerta") && opciones.includes("Falla") && opciones.includes("Flujo") && !opciones.includes("Luz"), "opciones: " + opciones);
      await elegir(rol, "puerta");
      await clic($$("button", tarjeta("potencia")).find((b) => /^(Dar de alta|Guardar equipo)$/.test(b.textContent)));
      await until(() => pedidos.length === 1, "el pedido de devices/confirm");
      const enviado = pedidos[0].links.find((l) => l.entity === "binary_sensor/Puerta clima");
      assert(enviado && enviado.role === "puerta", "el rol no viajó: " + JSON.stringify(enviado));
    } finally {
      window.fetch = f0;
    }
  });

  await test("equipos: la tilde Regulable va en el editor de salidas, sólo en una light con rol Luz, y viaja en el Guardar", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/devices/confirm") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const card = tarjeta("potencia");
      if ($("[data-editor-salidas]", card).hidden) await clic($("[data-configurar-salidas]", card));
      const tildes = $$("[data-regulable]", card);
      assert(tildes.length >= 1, "ninguna light tiene la tilde Regulable en el editor");
      assert(tildes.every((t) => t.closest("[data-editor-fila]").dataset.editorFila.startsWith("light/")), "una entidad que no es light tiene la tilde");
      const rol = $("[data-salida='light/Luces dim']", card), tilde = $("[data-regulable]", $("[data-editor-fila='light/Luces dim']", card));
      assert(tilde, "la light no tiene la tilde Regulable");
      await elegir(rol, "");
      assert(tilde.closest("div").hidden, "sin rol Luz la tilde se ve");
      await elegir(rol, "luz");
      assert(!tilde.closest("div").hidden && tilde.checked, "con rol Luz la tilde no se ve o no viene puesta");
      await clic(tilde);
      assert(!tilde.checked, "la tilde no se destildó");
      // Revisar no avanza con una fila sin rol: las vacías que no son esta light van con «Sin función» (o el primer rol si no lo ofrecen).
      for (const s of $$("[data-salida]", card)) {
        if (s.value) continue;
        const ops = [...s.options].map((o) => o.value);
        await elegir(s, ops.includes("@sin_funcion") ? "@sin_funcion" : ops.find((v) => v && !v.startsWith("@")));
      }
      await clic($("[data-revisar]", card));
      for (const cb of $$("[data-confirma-conexion]", card)) if (!cb.checked) await clic(cb);  // la válvula de CO₂ de la sala pide su tilde
      await clic($("[data-guardar-salidas]", card));
      await until(() => pedidos.length === 1, "el pedido de devices/confirm");
      const enviado = pedidos[0].links.find((l) => l.entity === "light/Luces dim");
      assert(enviado && enviado.dimmable === false && enviado.role === "luz", "la light no viajó sin regulable: " + JSON.stringify(enviado));
      // Un switch no se regula, pero el enlace conserva el regulable que ya tenía (enlaceSalida, comun-base.js).
      assert(pedidos[0].links.find((l) => l.entity === "switch/Salida 1")?.dimmable === true, "un switch perdió el regulable guardado: " + JSON.stringify(pedidos[0].links));
      await sleep(200);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos: «@no_uso» manda apagar_sin_dueno true, «@sin_funcion» false y un rol nuevo true; la válvula de CO₂ no ofrece «Sin función»", async () => {
    // La válvula de CO₂ es la fila gas (entidad switch/Valvula CO2): sólo ofrece co2_valvula y No usar. Ese equipo la trae en lo visto (conLamparas).
    await conLamparas(async (card) => {
      await clic($("[data-configurar-salidas]", card));
      if (!$("[data-pregunta-familia]", card).hidden) await clic($("[data-familia='potencia']", card));
      const valvula = $("[data-salida='switch/Valvula CO2']", card), ops = valvula ? [...valvula.options].map((o) => o.value) : [];
      assert(ops.includes("co2_valvula"), "la válvula de CO₂ no ofrece co2_valvula: " + ops);
      assert(ops.includes("@no_uso") && !ops.includes("@sin_funcion"), "la válvula de CO₂ ofrece mal sus opciones: " + ops);
    });
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/devices/confirm") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const card = tarjeta("potencia");
      if ($("[data-editor-salidas]", card).hidden) await clic($("[data-configurar-salidas]", card));
      const sel = (e) => $(`[data-salida='${e}']`, card), ofrece = (e) => [...sel(e).options].map((o) => o.value);
      assert(ofrece("switch/Salida 1").includes("@no_uso") && ofrece("switch/Salida 1").includes("@sin_funcion"), "una salida no ofrece No usar y Sin función: " + ofrece("switch/Salida 1"));
      await elegir(sel("switch/Salida 1"), "@no_uso");
      await elegir(sel("switch/Salida 2"), "@sin_funcion");
      await elegir(sel("light/Luces dim"), "luz");
      for (const s of $$("[data-salida]", card)) {
        if (s.value) continue;
        const ops = [...s.options].map((o) => o.value);
        await elegir(s, ops.includes("@sin_funcion") ? "@sin_funcion" : ops.find((v) => v && !v.startsWith("@")));
      }
      assert(!$("[data-revisar]", card).disabled, "con todas las filas con rol, Revisar no queda habilitado");
      await clic($("[data-revisar]", card));
      for (const cb of $$("[data-confirma-conexion]", card)) if (!cb.checked) await clic(cb);  // la válvula de CO₂ de la sala pide su tilde
      await clic($("[data-guardar-salidas]", card));
      await until(() => pedidos.length === 1, "el pedido de devices/confirm");
      const de = (e) => pedidos[0].links.find((l) => l.entity === e);
      assert(de("switch/Salida 1")?.apagar_sin_dueno === true, "@no_uso no mandó apagar_sin_dueno true: " + JSON.stringify(de("switch/Salida 1")));
      assert(de("switch/Salida 2")?.apagar_sin_dueno === false, "@sin_funcion no mandó apagar_sin_dueno false: " + JSON.stringify(de("switch/Salida 2")));
      assert(de("light/Luces dim")?.apagar_sin_dueno === true, "un rol nuevo no mandó apagar_sin_dueno true: " + JSON.stringify(de("light/Luces dim")));
      assert(pedidos[0].links.every((l) => /^(switch|light|fan|climate)\//.test(l.entity) || !("apagar_sin_dueno" in l)), "algo que no es salida lleva apagar_sin_dueno: " + JSON.stringify(pedidos[0].links));
      await sleep(200);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos: «Flotantes instalados» del riego va en Avanzado como tilde, apagada de fábrica", async () => {
    await abrir("dispositivos");
    $$("#app details").forEach((d) => { d.open = true; });
    const tilde = $$("label.chk", tarjeta("riego")).find((l) => l.textContent.trim() === "Flotantes instalados");
    assert(tilde, "falta la tilde Flotantes instalados en el Avanzado del riego");
    assert(!$("input", tilde).checked, "Flotantes instalados viene tildada");
    assert(!$$(".sub", tarjeta("riego")).some((f) => f.dataset.entidad === "switch/Flotantes instalados"), "Flotantes instalados aparece como salida para enlazar");
  });

  await test("equipos: Rampa luces va en Avanzado → Luces con los límites del nodo (5-3600 s)", async () => {
    await abrir("dispositivos");
    $$("#app details").forEach((d) => { d.open = true; });
    const titulo = $$("h3", tarjeta("potencia")).find((t) => t.textContent === "Luces");
    assert(titulo, "falta el grupo Luces en Avanzado");
    const rampa = campo(titulo.parentElement, "Rampa luces (s)");
    assert(rampa && Number(rampa.value) === 60, "falta Rampa luces o no arranca en 60: " + (rampa && rampa.value));
    for (const malo of [4, 3601]) { await escribir(rampa, malo); assert(rampa.getAttribute("aria-invalid") === "true", "acepta " + malo + " s"); }
    await escribir(rampa, 60);
    assert(rampa.getAttribute("aria-invalid") !== "true", "rechaza 60 s");
  });

  await test("equipos: CO2 tope por hora va en Avanzado con los límites del nodo (1-3600 s, 120 de fábrica)", async () => {
    await abrir("dispositivos");
    $$("#app details").forEach((d) => { d.open = true; });
    const tope = campo(tarjeta("potencia"), "CO2 tope por hora (s)");
    assert(tope && Number(tope.value) === 120, "falta CO2 tope por hora o no arranca en 120: " + (tope && tope.value));
    for (const malo of [0, 3601]) { await escribir(tope, malo); assert(tope.getAttribute("aria-invalid") === "true", "acepta " + malo + " s"); }
    await escribir(tope, 120);
    assert(tope.getAttribute("aria-invalid") !== "true", "rechaza 120 s");
  });

  // Agregar prueba la dirección (devices/probe); la sonda contesta y el equipo entra con el repintado.
  await test("equipos: Agregar equipo no borra la edición sin guardar de otro", async () => {
    const f0 = window.fetch, pedidos = [];
    window.fetch = async (u, o) => {
      if (String(u).endsWith("/cp/api/devices/probe") && o?.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      if (new URL(String(u), location.origin).pathname === "/cp/api/devices" && !o?.method) {
        const real = await (await f0(u, o)).json();
        const nuevos = pedidos.map((p) => ({id: p.id, label: p.label, host: p.host, port: p.port, driver: p.driver, status: "new", kind: "", user: "", auth: false,
          seen: [], units: {}, links: [], settings: [], last_seen_age_s: 1, silent: false, contact: "responding"}));
        const probes = pedidos.map((p) => ({id: p.id, host: p.host, port: p.port, driver: p.driver, state: "ok", age_s: 0}));
        return new Response(JSON.stringify({...real, devices: [...real.devices, ...nuevos], probes}), {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otro = tarjeta("clima2"), nombre = campo(otro, "Nombre visible"), original = nombre.value;
      await escribir(nombre, "clima2_editado");
      const alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
      assert(alta, "no está el alta por IP");
      await escribir(campo(alta, "IP"), "192.168.1.77");
      await clic($$("button", alta).find((b) => b.textContent === "Agregar"));
      await until(() => pedidos.length === 1, "el pedido de devices/probe");
      assert(pedidos[0].host === "192.168.1.77", "devices/probe sin la IP: " + JSON.stringify(pedidos[0]));
      await until(() => tarjeta(pedidos[0].id), "la ficha del equipo que contestó", 6000);
      await sleep(300);
      assert(nombre.isConnected && nombre.value === "clima2_editado", "agregar un equipo borró la edición de Clima2: " + (nombre.isConnected ? nombre.value : "(se redibujó la pantalla)"));
      assert(!$(".sin-guardar", otro).hidden, "el aviso de Clima2 se apagó sin guardarlo");
      await escribir(nombre, original);
    } finally { window.fetch = f0; pendiente = null; }
  });

  const equipoUnidades = (extra = {}) => ({id: "clima-units", host: "192.0.2.1", driver: "esphome",
    status: "new", kind: "clima", user: "", auth: false, seen: [], links: [], settings: [], ...extra});

  const nombresUnidades = (d) => {
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    return Object.fromEntries($$(".tecnico-equipo .sub", card).filter((row) => $("code", row) && (campo(row, "Nombre de la señal") || $$("code", row).length > 1)).map((row) => {
      const codes = $$("code", row), input = campo(row, "Nombre de la señal");
      return [codes[0].textContent, input ? input.value : codes[1].textContent.slice(d.id.length + 1)];
    }));
  };

  await test("alta: un equipo nuevo elige su ID en Avanzado y sus claves salen de ese ID; confirmado, el ID queda fijo", async () => {
    const d = equipoUnidades({id: "cp-clima-6a1f60", name: "cp-clima-6a1f60", seen: ["sensor/Temperatura"], units: {"sensor/Temperatura": "\u00b0C"}});
    const card = deviceCard(d, {prime_s: []}, () => {}, null), id = campo($(".tecnico-equipo", card), "ID");
    assert(id?.value === "cp-clima-6a1f60", "un equipo nuevo no ofrece elegir su ID");
    const f0 = window.fetch, pedidos = [];
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices/confirm") && o?.method === "POST"
      ? (pedidos.push(JSON.parse(o.body)), Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}))) : f0(u, o);
    try {
      await escribir(id, "clima4");
      $$("button", card).find((b) => /^(Dar de alta|Registrar)/.test(b.textContent)).click();
      await until(() => pedidos.length === 1, "el pedido de devices/confirm");
      const p = pedidos[0];
      assert(p.id === "cp-clima-6a1f60" && p.new_id === "clima4", "no mandó el ID elegido: " + JSON.stringify({id: p.id, new_id: p.new_id}));
      assert(p.links.length === 1 && p.links[0].key === "clima4/temp", "las claves no salen del ID elegido: " + JSON.stringify(p.links.map((l) => l.key)));
    } finally { window.fetch = f0; pendiente = null; }
    // Con otro borrador en vuelo, el ACK conserva la misma tarjeta en lugar de recrearla.
    card._aceptar({...d, id: "clima4", status: "confirmed", links: [{entity: "sensor/Temperatura", key: "clima4/temp", role: ""}]},
      {state: {sensors: [], outputs: []}, controllers: [], rules: [], keys: [], virtuals: []});
    assert(!campo($(".tecnico-equipo", card), "ID") && /ID: clima4/.test($(".tecnico-equipo", card).textContent), "el ACK conserva el ID editable en la tarjeta retenida");
    id.value = "otro-id";
    assert(card._collect()[1] === "clima4", "el borrador conserva un ID distinto del aceptado");
    const fijo = deviceCard({...d, id: "clima4", status: "confirmed", links: [{entity: "sensor/Temperatura", key: "clima4/temp", role: ""}]}, {prime_s: []}, () => {}, null);
    assert(!campo($(".tecnico-equipo", fijo), "ID") && /ID: clima4/.test($(".tecnico-equipo", fijo).textContent), "un equipo confirmado deja cambiar su ID");
  });

  const clasificacionDe = (device) => clasificarAlta(device);
  const codigos = (r, code) => r.ambiguities.filter((a) => a.code === code);
  const sinReconocer = (r, code) => r.unrecognized.filter((a) => a.code === code).map((a) => a.entity);

  await test("clasificador de alta: propone por unidad y punto estructural, sin nombre, rotulo ni rele", async () => {
    const base = {id: "nodo-1", driver: "esphome", status: "new", links: [],
      seen: ["sensor/sht3x_45/HR", "sensor/sht3x_44/Humedad", "sensor/sht3x_44/Temperatura", "sensor/sht3x_45/Temperatura", "sensor/CO2 ambiente", "sensor/Luz techo"],
      units: {"sensor/sht3x_44/Temperatura": "\u00b0C", "sensor/sht3x_44/Humedad": "%", "sensor/sht3x_45/Temperatura": "\u00b0F",
        "sensor/sht3x_45/HR": "%", "sensor/CO2 ambiente": "ppm", "sensor/Luz techo": "lx"}};
    const conNombre = clasificacionDe({...base, name: "cp-clima", label: "Sala norte", kind: "clima",
      firmware: {project: "canopilot.clima", version: "9"}});
    const sinNombre = clasificacionDe({...base, name: "enchufe-raro", label: "Bomba", kind: "", firmware: null});
    assert(JSON.stringify(conNombre) === JSON.stringify(sinNombre), "nombre, rotulo o firmware cambiaron la propuesta");
    assert(JSON.stringify(conNombre.proposals) === JSON.stringify([
      {entity: "sensor/CO2 ambiente", variable: "co2", point: "", key: "co2"},
      {entity: "sensor/Luz techo", variable: "lux", point: "", key: "lux"},
      {entity: "sensor/sht3x_44/Humedad", variable: "rh", point: "sht3x_44", key: "sht3x_44/rh"},
      {entity: "sensor/sht3x_44/Temperatura", variable: "temp", point: "sht3x_44", key: "sht3x_44/temp"},
      {entity: "sensor/sht3x_45/HR", variable: "rh", point: "sht3x_45", key: "sht3x_45/rh"},
      {entity: "sensor/sht3x_45/Temperatura", variable: "temp", point: "sht3x_45", key: "sht3x_45/temp"}
    ]), "propuestas: " + JSON.stringify(conNombre.proposals));
    const raiz = clasificacionDe({id: "nodo-1", driver: "esphome", seen: ["sensor/Humedad SHT30", "sensor/Temperatura SHT30"],
      units: {"sensor/Temperatura SHT30": "\u00b0C", "sensor/Humedad SHT30": "%"}, links: []});
    assert(raiz.proposals.length === 1 && raiz.proposals[0].key === "temp" && raiz.proposals[0].entity === "sensor/Temperatura SHT30", "junto temp y humedad por el texto del nombre");
    assert(codigos(raiz, "porcentaje_sin_punto").some((a) => a.entities.includes("sensor/Humedad SHT30")), "un % suelto quedo como humedad");
    const perfil = clasificacionDe({id: "cp-clima", driver: "esphome", name: "cp-clima",
      firmware: {project: "canopilot.clima"}, links: [],
      seen: ["sensor/Temperatura clima_sht3x_44", "sensor/Humedad clima_sht3x_44"],
      units: {"sensor/Temperatura clima_sht3x_44": "\u00b0C", "sensor/Humedad clima_sht3x_44": "%"}});
    assert(perfil.proposals.length === 1 && perfil.proposals[0].key === "temp" && !JSON.stringify(perfil).includes("sht3x_44/"), "aplico un perfil de firmware por el nombre anunciado");
    const salidas = clasificacionDe({id: "pot", driver: "esphome", links: [],
      seen: ["switch/Salida 1", "switch/Bomba", "light/Luces"], units: {}});
    assert(salidas.proposals.length === 0 && JSON.stringify(sinReconocer(salidas, "salida_generica")) === JSON.stringify(["light/Luces", "switch/Bomba", "switch/Salida 1"]), "reconocio una salida por posicion o por el texto del nombre");
    assert(salidas.unrecognized.every((e) => !e.role && e.entity === "switch/Salida 1" || e.entity === "switch/Bomba" || e.entity === "light/Luces"), "la salida generica perdio su identidad");
    const card = deviceCard(equipoUnidades({seen: base.seen, units: base.units}), {prime_s: []}, () => {}, null);
    const clave = (e) => campo($$(".tecnico-equipo .sub", card).find((row) => $("code", row)?.textContent === e), "Nombre de la señal").value;
    const rol = (e) => campo($$(".editar-equipo .sub", card).find((row) => row.dataset.entidad === e), "Función").value;
    assert(clave("sensor/sht3x_44/Temperatura") === "sht3x_44/temp" && clave("sensor/sht3x_44/Humedad") === "sht3x_44/rh", "el alta no mostro la propuesta del mismo punto");
    assert(rol("sensor/sht3x_44/Temperatura") === "" && rol("sensor/sht3x_44/Humedad") === "", "la propuesta cargo un rol");
  });

  await test("clasificador de alta: repetidos, unidades contradictorias, desconocidas, metadata incompleta y salidas genericas", async () => {
    const repetidos = clasificacionDe({id: "nodo", driver: "esphome", links: [],
      seen: ["sensor/T2", "sensor/T1", "sensor/a/Temp", "sensor/a/H1", "sensor/a/H2"],
      units: {"sensor/T1": "\u00b0C", "sensor/T2": "\u00b0F", "sensor/a/Temp": "\u00b0C", "sensor/a/H1": "%", "sensor/a/H2": "%"}});
    assert(repetidos.proposals.length === 1 && repetidos.proposals[0].entity === "sensor/a/Temp" && repetidos.proposals[0].key === "a/temp", "un sensor repetido recibio clave: " + JSON.stringify(repetidos.proposals));
    const grupos = codigos(repetidos, "sensores_repetidos").map((a) => a.entities.join(",")).sort();
    assert(JSON.stringify(grupos) === JSON.stringify(["sensor/T1,sensor/T2", "sensor/a/H1,sensor/a/H2"]), "repetidos: " + JSON.stringify(repetidos.ambiguities));
    const cruce = clasificacionDe({id: "zb", driver: "zigbee2mqtt", links: [], seen: ["temperature"],
      units: {temperature: "\u00b0C"},
      exposes: [{property: "temperature", type: "numeric", output: false, unit: "ppm"}]});
    assert(cruce.proposals.length === 0 && codigos(cruce, "unidades_contradictorias").some((a) => a.entities[0] === "temperature" && JSON.stringify(a.units) === JSON.stringify(["ppm", "\u00b0C"])), "no marco unidades contradictorias");
    const enlace = clasificacionDe({id: "nodo", driver: "esphome", seen: ["sensor/CO2"], units: {"sensor/CO2": "\u00b0C"},
      links: [{entity: "sensor/CO2", key: "nodo/co2", role: ""}]});
    assert(enlace.proposals.length === 0 && codigos(enlace, "unidades_contradictorias").some((a) => a.entities[0] === "sensor/CO2"), "un enlace temp con unidad de CO2 paso por valido");
    const raro = clasificacionDe({id: "nodo", driver: "esphome", links: [],
      seen: ["sensor/Presion", "binary_sensor/Puerta", "text_sensor/Nota"],
      units: {"sensor/Presion": "hPa"}});
    assert(JSON.stringify(sinReconocer(raro, "desconocida")) === JSON.stringify(["binary_sensor/Puerta", "sensor/Presion", "text_sensor/Nota"]), "reconocio una entidad desconocida: " + JSON.stringify(raro));
    const incompleto = clasificacionDe({id: "nodo", driver: "esphome", links: [], seen: ["sensor/Temperatura"], units: {}});
    assert(incompleto.proposals.length === 0 && sinReconocer(incompleto, "metadata_incompleta").includes("sensor/Temperatura"), "propuso sin unidad");
    assert(clasificacionDe({driver: "esphome", links: []}).ambiguities.some((a) => a.code === "metadata_incompleta"), "falta seen y no avisa");
    assert(clasificacionDe(null).ambiguities.some((a) => a.code === "metadata_incompleta"), "un dispositivo vacio no avisa metadata incompleta");
    const tasmota = clasificacionDe({id: "tas", driver: "tasmota", links: [],
      seen: ["POWER2", "POWER", "SHT3X.Humidity", "SHT3X.Temperature"],
      units: {"SHT3X.Temperature": "\u00b0C", "SHT3X.Humidity": "%"}});
    assert(JSON.stringify(tasmota.proposals) === JSON.stringify([
      {entity: "SHT3X.Humidity", variable: "rh", point: "SHT3X", key: "SHT3X/rh"},
      {entity: "SHT3X.Temperature", variable: "temp", point: "SHT3X", key: "SHT3X/temp"}
    ]), "tasmota: " + JSON.stringify(tasmota.proposals));
    assert(JSON.stringify(sinReconocer(tasmota, "salida_generica")) === JSON.stringify(["POWER", "POWER2"]), "un rele de Tasmota recibio funcion");
    const shelly = clasificacionDe({id: "sh", driver: "shelly", links: [], seen: ["switch:0", "switch:1", "switch:0/apower"], units: {}});
    assert(shelly.proposals.length === 0 && JSON.stringify(sinReconocer(shelly, "salida_generica")) === JSON.stringify(["switch:0", "switch:1"]), "la posicion del rele de Shelly asigno funcion");
    assert(sinReconocer(shelly, "metadata_incompleta").includes("switch:0/apower"), "apower sin unidad se invento");
    const zigbee = clasificacionDe({id: "zb", driver: "zigbee2mqtt", links: [],
      seen: ["th.humidity", "th.temperature", "battery", "state"], units: {},
      exposes: [
        {property: "th.temperature", type: "numeric", output: false, unit: "\u00b0C"},
        {property: "th.humidity", type: "numeric", output: false, unit: "%"},
        {property: "battery", type: "numeric", output: false, unit: "%"},
        {property: "state", type: "binary", output: true, unit: ""}
      ]});
    assert(JSON.stringify(zigbee.proposals.map((p) => p.key)) === JSON.stringify(["th/rh", "th/temp"]), "zigbee: " + JSON.stringify(zigbee.proposals));
    assert(codigos(zigbee, "porcentaje_sin_punto").some((a) => a.entities[0] === "battery"), "la bateria % quedo como humedad");
    assert(sinReconocer(zigbee, "salida_generica").includes("state"), "la salida zigbee recibio rol");
    const plano = clasificacionDe({id: "zb", driver: "zigbee2mqtt", links: [], seen: ["temperature", "humidity"], units: {},
      exposes: [{property: "temperature", type: "numeric", output: false, unit: "\u00b0C"}, {property: "humidity", type: "numeric", output: false, unit: "%"}]});
    assert(plano.proposals.length === 1 && plano.proposals[0].key === "temp" && codigos(plano, "porcentaje_sin_punto").length === 1, "junto temperatura y humedad zigbee por el nombre de la propiedad");
    const ocupada = clasificacionDe({id: "nodo", driver: "esphome",
      seen: ["sensor/sht/Temperatura", "sensor/ya/Temperatura"],
      units: {"sensor/sht/Temperatura": "\u00b0C", "sensor/ya/Temperatura": "\u00b0C"},
      links: [{entity: "sensor/ya/Temperatura", key: "nodo/sht/temp", role: ""}]});
    assert(!ocupada.proposals.some((p) => p.entity === "sensor/sht/Temperatura") && codigos(ocupada, "clave_ocupada").some((a) => a.key === "sht/temp" && a.entities[0] === "sensor/sht/Temperatura"), "pisa una clave ya enlazada: " + JSON.stringify(ocupada));
  });

  await test("clasificador de alta: es determinista y conserva las identidades sin mutar", async () => {
    const device = {id: "nodo", driver: "esphome", name: "cp-clima", label: "CO\u2082", links: [{entity: "sensor/Luz", key: "ajeno/lux", label: "Techo", role: ""}],
      seen: ["sensor/Luz", "sensor/sht/Humedad", "sensor/sht/Temperatura"],
      units: {"sensor/Luz": "lx", "sensor/sht/Temperatura": "\u00b0C", "sensor/sht/Humedad": "%"}};
    const antes = JSON.stringify(device);
    const a = clasificacionDe(device);
    const b = clasificacionDe({...device, seen: [...device.seen].reverse(),
      units: {"sensor/sht/Humedad": "%", "sensor/Luz": "lx", "sensor/sht/Temperatura": "\u00b0C"}});
    assert(JSON.stringify(device) === antes, "el clasificador muto el equipo");
    assert(JSON.stringify(a) === JSON.stringify(b), "el orden de seen o units cambio el resultado");
    assert(a.proposals.every((p) => device.seen.includes(p.entity)) && a.unrecognized.every((p) => device.seen.includes(p.entity) || p.entity === "sensor/Luz"), "reescribio una identidad");
    assert(a.proposals.some((p) => p.entity === "sensor/sht/Temperatura" && p.point === "sht" && p.key === "sht/temp"), "no conservo el punto tecnico");
    assert(!a.proposals.some((p) => p.entity === "sensor/Luz"), "volvio a proponer una entidad ya enlazada");
    const otra = clasificacionDe({id: "otro", driver: "esphome", links: [], seen: ["sensor/sht/Temperatura"], units: {"sensor/sht/Temperatura": "\u00b0C"}});
    assert(otra.proposals[0].key === "sht/temp" && otra.proposals[0].entity === "sensor/sht/Temperatura", "el contador de otro equipo cambio la identidad");
  });

  await test("entity units: propone temp, co2 y lux por unidad; un % o un nombre no alcanzan para rh", async () => {
    const units = {"sensor/Temperatura": "\u00b0C", "sensor/CO2": "ppm", "sensor/Luz": "lx",
      "sensor/hUMedad": "%", "sensor/rH": "%", "sensor/Bateria": "%", "sensor/humidor/Bateria": "%", "sensor/Presion": "hPa",
      "sensor/Temperatura sin unidad": "", "sensor/CO2 sin unidad": "", "switch/Bomba": ""};
    const d = equipoUnidades({seen: Object.keys(units), units});
    const card = deviceCard(d, {prime_s: []}, () => {}, null), nombres = nombresUnidades(d);
    const esperados = {"sensor/Temperatura": "temp", "sensor/CO2": "co2", "sensor/Luz": "lux",
      "sensor/hUMedad": "", "sensor/rH": "", "sensor/Bateria": "", "sensor/humidor/Bateria": "", "sensor/Presion": "",
      "sensor/Temperatura sin unidad": "", "sensor/CO2 sin unidad": "", "switch/Bomba": ""};
    for (const [e, esperado] of Object.entries(esperados))
      // Las salidas no tienen fila en Editar: ausente en nombres = sin propuesta.
      assert((nombres[e] ?? "") === esperado, e + ": esperado " + esperado + ", recibido " + nombres[e]);
    assert($$(".editar-equipo .sub[data-entidad]", card).every((row) => campo(row, "Función").value === ""), "la propuesta cambio un Rol");
    const viejo = nombresUnidades(equipoUnidades({seen: ["sensor/Temperatura", "sensor/Humedad"]}));
    assert(Object.values(viejo).every((v) => v === ""), "infirio nombres sin units");
  });

  await test("entity units: el punto sale del subdispositivo; sensores repetidos no inventan sufijos", async () => {
    const units = {"sensor/Temperatura BME280": "\u00b0C", "sensor/Temperatura SHT30": "\u00b0F",
      "sensor/Temperatura": "\u00b0C", "sensor/T": "\u00b0C", "sensor/Temp SHT30": "\u00b0C",
      "sensor/Clima/Temperatura Camara norte": "\u00b0C", "sensor/Humedad BME280": "%",
      "sensor/Humedad SHT30": "%", "sensor/CO2": "ppm", "sensor/CO2 MHZ19": "ppm",
      "sensor/Luz": "lx", "sensor/Luz BH1750": "lx"};
    const nombres = nombresUnidades(equipoUnidades({seen: Object.keys(units), units}));
    const esperados = ["", "", "", "", "", "Clima/temp", "", "", "", "", "", ""];
    assert(JSON.stringify(Object.values(nombres)) === JSON.stringify(esperados), "sufijos incorrectos: " + JSON.stringify(nombres));
    const propuestos = Object.values(nombres).filter(Boolean);
    assert(new Set(propuestos).size === propuestos.length, "hay propuestas repetidas");
    const otro = nombresUnidades(equipoUnidades({id: "otro", seen: ["sensor/Temperature"], units: {"sensor/Temperature": "\u00b0F"}}));
    assert(otro["sensor/Temperature"] === "temp", "Fahrenheit o el contador de otro equipo altero el primer nombre");
  });

  await test("entity units: solo nuevos sin link; conserva nombres y roles y evita nombres ya enlazados", async () => {
    const units = {"sensor/Temperatura BME280": "\u00b0C", "sensor/Temperatura SHT30": "\u00b0C",
      "sensor/Humedad": "%", "sensor/Luz": "lx"};
    const links = [{entity: "sensor/Temperatura BME280", key: "clima-units/temp", role: ""},
      {entity: "sensor/Humedad", key: "clima-units/clima/rh", role: ""},
      {entity: "sensor/Luz", key: "", role: ""},
      {entity: "switch/Bomba", key: "clima-units/bomba", role: "bomba"}];
    const d = equipoUnidades({seen: Object.keys(units), units, links}), nombres = nombresUnidades(d);
    assert(nombres["sensor/Temperatura BME280"] === "temp" && nombres["sensor/Temperatura SHT30"] === "", "reemplazo o duplico un nombre enlazado");
    assert(nombres["sensor/Humedad"] === "clima/rh" && nombres["sensor/Luz"] === "", "precargo una entidad con link");
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    // Las salidas no tienen fila en Editar: el Rol guardado se reabre en «Configurar salidas» de un equipo confirmado.
    const confirmado = deviceCard({...d, status: "confirmed", kind: "riego"}, {prime_s: []}, () => {}, null);
    await clic($("[data-configurar-salidas]", confirmado));
    assert($("[data-salida='switch/Bomba']", confirmado).value === "bomba", "cambió el Rol existente de la salida");
    const confirmados = nombresUnidades({...d, status: "confirmed"});
    assert(confirmados["sensor/Temperatura SHT30"] === "" && confirmados["sensor/Humedad"] === "clima/rh", "precargo una entidad sin link de un confirmado");
    const sinStatus = nombresUnidades({...d, status: undefined, links: []});
    assert(Object.values(sinStatus).every((v) => v === ""), "precargo sin status new");
  });

  await test("entity units: nombres propuestos editables viajan como links al confirmar", async () => {
    const f0 = window.fetch, pedidos = [];
    const units = {"sensor/Temperatura": "\u00b0C", "sensor/Humedad": "%", "sensor/Luz": "lx"};
    const d = equipoUnidades({seen: Object.keys(units), units});
    window.fetch = async (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices") && !o.method)
        return new Response(JSON.stringify({devices: [d]}), {status: 200, headers: {"Content-Type": "application/json"}});
      if (url.endsWith("/cp/api/devices/confirm") && o.method === "POST") {
        const body = JSON.parse(o.body); pedidos.push(body);
        Object.assign(d, {status: "confirmed", links: body.links});
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const card = tarjeta(d.id);
      const row = (e) => $$(".tecnico-equipo .sub", card).find((r) => $("code", r)?.textContent === e);
      assert(campo(row("sensor/Temperatura"), "Nombre de la señal").value === "temp", "no precargo la propuesta");
      await escribir(campo(row("sensor/Humedad"), "Nombre de la señal"), "clima/rh");
      await escribir(campo(row("sensor/Luz"), "Nombre de la señal"), "");
      await clic($$("button", card).find((b) => /^(Dar de alta|Registrar)/.test(b.textContent)));
      await until(() => pedidos.length === 1, "confirmacion de nombres propuestos");
      assert(JSON.stringify(pedidos[0].links) === JSON.stringify([
        {entity: "sensor/Temperatura", key: d.id + "/temp", label: "", role: ""},
        {entity: "sensor/Humedad", key: d.id + "/clima/rh", label: "", role: ""}
      ]), "no respeto propuesta, edicion o nombre borrado: " + JSON.stringify(pedidos[0].links));
      await until(() => $$("button", tarjeta(d.id)).some((b) => b.textContent === "Guardar equipo"), "equipo confirmado");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("editar: la clave se guarda sin abrir Conexión ni Salidas, y confirm no lleva la dirección de un confirmado (R3 1: va por sonda)", async () => {
    const f0 = window.fetch, pedidos = [];
    const d = {id: "nodo-host", label: "Nodo", name: "mdns-nodo", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "u", auth: true,
      seen: ["sensor/Temperatura", "switch/Salida 1"],
      links: [
        {entity: "sensor/Temperatura", key: "nodo-host/temp", role: "", label: ""},
        {entity: "switch/Salida 1", key: "nodo-host/salida_1", role: "ventilador", label: "", apagar_sin_dueno: true}],
      settings: []};
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices/confirm" && o.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    document.body.append(card);
    try {
      const editar = $("details.editar-equipo", card);
      // Editar no repite lo que ya está a la vista: ni un título «Salidas» (el botón «Configurar salidas» está en la tarjeta)
      // ni un título «Nombre» arriba de «Nombre visible».
      const titulos = $$("h3", editar).map((h) => h.textContent);
      assert(editar && titulos.includes("Señales") && !titulos.includes("Salidas") && !titulos.includes("Nombre"), "títulos de Editar: " + titulos.join(", "));
      assert(!$("[data-aviso-salidas]", card), "volvió el aviso «Las salidas se configuran en…»");
      assert($("details.conexion-equipo", editar) && $("details.protecciones", editar) && $("details.tecnico-equipo", editar), "faltan Conexión, Protecciones o Técnico dentro de Editar");
      const host = campo(editar, "IP"), clave = campo($("details.conexion-equipo", editar), "Contraseña");
      assert(host && clave && !host.closest("details.conexion-equipo").open && $("[data-editor-salidas]", card).hidden, "había que abrir otro bloque para escribir el host");
      await escribir(clave, "secreta");
      await clic($$("button", editar).find((b) => b.textContent === "Guardar equipo"));
      await until(() => pedidos.length === 1, "el POST devices/confirm");
      assert(pedidos[0].password === "secreta" && !("host" in pedidos[0]) && !("port" in pedidos[0]), "no viajó la clave o viajó la dirección: " + JSON.stringify(pedidos[0]));
      const salida = pedidos[0].links.find((l) => l.entity === "switch/Salida 1");
      assert(salida && salida.role === "ventilador" && salida.key === "nodo-host/salida_1", "guardar el host tocó la salida: " + JSON.stringify(salida));
    } finally { card.remove(); window.fetch = f0; pendiente = null; }
  });

  await test("protecciones: un fallo a mitad deja aplicado lo anterior y marca el que falló", async () => {
    const f0 = window.fetch, pedidos = [];
    const d = {id: "nodo-prot", label: "", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
      seen: [], links: [], settings: [
        {entity: "number/Tope A", name: "Tope A", kind: "number", value: 10, min: 0, max: 100},
        {entity: "number/Tope B", name: "Tope B", kind: "number", value: 20, min: 0, max: 100},
        {entity: "number/Tope C", name: "Tope C", kind: "number", value: 30, min: 0, max: 100}]};
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices/setting" && o.method === "POST") {
        const body = JSON.parse(o.body);
        pedidos.push(body.entity);
        if (body.entity === "number/Tope B") return new Response(JSON.stringify({error: "rechazado"}), {status: 400, headers: {"Content-Type": "application/json"}});
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    const card = deviceCard(d, {prime_s: []}, () => {}, null);
    document.body.append(card);
    try {
      const prot = $("details.protecciones", card);
      const a = campo(prot, "Tope A"), b = campo(prot, "Tope B"), c = campo(prot, "Tope C");
      await escribir(a, 11); await escribir(b, 21); await escribir(c, 31);
      await clic($$("button", prot).find((x) => x.textContent === "Guardar"));
      await until(() => $$(".toast").some((t) => /No se aplicó: Tope B/.test(t.textContent)), "el aviso del fallo");
      assert(JSON.stringify(pedidos) === JSON.stringify(["number/Tope A", "number/Tope B"]), "siguió o no llegó: " + pedidos.join(","));
      assert(a.value === "11" && b.value === "21" && c.value === "31", "pisé un valor escrito");
      assert(!a.hasAttribute("data-ajuste-fallo") && b.hasAttribute("data-ajuste-fallo") && !c.hasAttribute("data-ajuste-fallo"), "no marcó sólo el que falló");
      assert(/No se aplicó: rechazado/.test(b.closest("div").textContent), "falta la nota en el ajuste");
      const aviso = $$(".toast").map((t) => t.textContent).join(" ");
      assert(/Se aplicaron: Tope A/.test(aviso) && /No se aplicó: Tope B/.test(aviso) && !/Tope C/.test(aviso), "el aviso: " + aviso);
      pedidos.length = 0;
      $$(".toast").forEach((t) => t.remove());
      await clic($$("button", prot).find((x) => x.textContent === "Guardar"));
      await until(() => $$(".toast").some((t) => /No se aplicó: Tope B/.test(t.textContent)), "el segundo aviso");
      assert(JSON.stringify(pedidos) === JSON.stringify(["number/Tope B"]), "reenvió lo aplicado o siguió: " + pedidos.join(","));
    } finally { card.remove(); $$(".toast").forEach((t) => t.remove()); window.fetch = f0; pendiente = null; }
  });

  await test("nombre visible Unicode de entidad conserva clave con prefijo ajeno", async () => {
    const f0 = window.fetch, pedidos = [];
    let lecturas = 0;
    const d = {id: "nodo", label: "Sala Ñ", name: "mdns-nodo", host: "192.0.2.1", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
      seen: ["sensor/Salida 1"], links: [{entity: "sensor/Salida 1", key: "ajeno/ventilador", label: "", role: "ventilador"}], settings: []};
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) { lecturas++; return new Response(JSON.stringify({devices: [d]}), {status: 200}); }
      if (path === "/cp/api/devices/confirm" && o.method === "POST") { const body = JSON.parse(o.body); pedidos.push(body); d.label = body.label; d.links = body.links; return new Response('{"ok":true}', {status: 200}); }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const card = tarjeta("nodo"), row = $(".editar-equipo [data-entidad]", card);
      assert($("h2", card).textContent === "Sala Ñ" && $(".entidad strong", row).textContent === "Salida 1", "títulos de equipo o entidad incorrectos");
      await escribir(campo(row, "Nombre visible"), "é".repeat(65));
      await clic($$("button", card).find((b) => b.textContent === "Guardar equipo"));
      assert(pedidos.length === 0 && campo(row, "Nombre visible").getAttribute("aria-invalid") === "true", "aceptó más de 128 bytes UTF-8");
      await escribir(campo(row, "Nombre visible"), "Extracción • habitación 🌱");
      await clic($$("button", card).find((b) => b.textContent === "Guardar equipo"));
      await until(() => pedidos.length === 1, "guardar label de entidad");
      assert(pedidos[0].id === "nodo" && !Object.hasOwn(pedidos[0], "new_id") && pedidos[0].links[0].key === "ajeno/ventilador" && pedidos[0].links[0].label === "Extracción • habitación 🌱", "payload alteró identidad: " + JSON.stringify(pedidos[0]));
      await until(() => lecturas >= 2 && tarjeta("nodo") && campo($(".editar-equipo [data-entidad]", tarjeta("nodo")), "Nombre visible").value === "Extracción • habitación 🌱", "GET aceptado");
      assert($("h2", tarjeta("nodo")).textContent === "Sala Ñ" && d.name === "mdns-nodo", "cambió título o mDNS");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("device names: confirma con label opcional sin cambiar ID", async () => {
    const f0 = window.fetch, pedidos = [], base = ["clima", "clima2", "clima3"].map((id) => ({id, name: "mdns-" + id, host: "192.0.2.1", driver: "esphome", status: "new", kind: "clima", seen: [], links: []}));
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return new Response(JSON.stringify({devices: base}), {status: 200});
      if (path === "/cp/api/devices/confirm" && o.method === "POST") { const body = JSON.parse(o.body); pedidos.push(body); Object.assign(base.find((d) => d.id === body.id), {status: "confirmed", label: body.label}); return new Response('{"ok":true}', {status: 200}); }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      for (const id of ["clima", "clima2", "clima3"]) assert(campo(tarjeta(id), "Nombre visible").value === "", "label debe arrancar vacío");
      await clic($$("button", tarjeta("clima2")).find((b) => /^(Dar de alta|Registrar)/.test(b.textContent)));
      await until(() => pedidos.length === 1, "confirmación");
      assert(pedidos[0].id === "clima2" && pedidos[0].label === "" && !Object.hasOwn(pedidos[0], "new_id"), "cambió identidad: " + JSON.stringify(pedidos[0]));
      await until(() => $$("button", tarjeta("clima2")).some((b) => b.textContent === "Guardar equipo"), "confirmado");
    } finally { window.fetch = f0; pendiente = null; }
  });

  for (const vacio of [false, true]) await test("equipos-flight-label: ACK de " + (vacio ? "label vacío" : "A") + " conserva B y referencias", async () => {
    const f0 = window.fetch, pedidos = [], estado = await get("state"), cuarto = await get("room");
    const id = "clima1", dispositivo = {id, label: "Inicial", name: "mdns-clima", host: "192.168.1.77", port: 80, driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
      seen: ["sensor/Temperatura"], links: [{entity: "sensor/Temperatura", key: id + "/temp", role: ""}], settings: [], last_seen_age_s: 2, rssi_dbm: -51};
    let liberarA = null, lecturas = 0;
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) { lecturas++; return respuesta({devices: [{...dispositivo}]}); }
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      if (path === "/cp/api/controllers" && !o.method) return respuesta({controllers: [{id: "temp-control", name: "Control", source: {points: [id]}, outputs: []}]});
      if (path === "/cp/api/rules" && !o.method) return respuesta({rules: [{id: "temp-rule", name: "Regla", when: {kind: "sensor", key: id + "/temp"}, do: [{kind: "notify", text: "aviso"}]}]});
      if (path === "/cp/api/data" && !o.method) return respuesta({keys: [id + "/temp"]});
      if (path === "/cp/api/devices/confirm" && o.method === "POST") {
        const body = JSON.parse(o.body); pedidos.push(body);
        const aceptar = () => { dispositivo.label = body.label; dispositivo.links = body.links; dispositivo.kind = body.kind; };
        if (pedidos.length === 1) return new Promise((resolve) => { liberarA = () => { aceptar(); liberarA = null; resolve(respuesta({ok: true})); }; });
        aceptar(); return respuesta({ok: true});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const card = tarjeta(id), nombre = campo(card, "Nombre visible"), a = vacio ? "" : "Clima A";
      await escribir(nombre, a);
      const avisosPrevios = new Set($$(".toast"));
      $$("button", card).find((b) => b.textContent === "Guardar equipo").click();
      await until(() => pedidos.length === 1 && liberarA, "POST A pendiente");
      assert(pedidos[0].id === id && pedidos[0].label === a && !Object.hasOwn(pedidos[0], "new_id") && pedidos[0].links[0].key === id + "/temp", "POST A: " + JSON.stringify(pedidos[0]));
      await escribir(nombre, "Clima B");
      assert(!$(".sin-guardar", card).hidden, "B debe quedar dirty durante A");
      liberarA();
      await until(() => lecturas >= 2 && $("h2", tarjeta(id))?.textContent === (a || id) && $$(".toast").some((x) => !avisosPrevios.has(x) && x.textContent === "Guardado"), "ACK y GET aceptado de A");
      const actual = tarjeta(id), despues = campo(actual, "Nombre visible");
      assert(actual && despues.value === "Clima B" && !$(".sin-guardar", actual).hidden && actual.querySelector('[data-referencia-control="temp-control"]') && actual.querySelector('[data-referencia-regla="temp-rule"]'), "ACK A perdió B o referencias");
      location.hash = "#controladores"; await sleep(120);
      const salida = $(".aviso-salida"); assert(location.hash === "#dispositivos" && salida && /Hay cambios sin guardar en Equipos/.test(salida.innerText), "B no protege navegación");
      await clic($$("button", salida).find((b) => b.textContent === "Seguir editando"));
      await clic($$("button", actual).find((b) => b.textContent === "Guardar equipo"));
      await until(() => pedidos.length === 2 && lecturas >= 3 && $("h2", tarjeta(id))?.textContent === "Clima B", "POST y GET aceptado de B");
      assert(pedidos[1].id === id && pedidos[1].label === "Clima B" && !Object.hasOwn(pedidos[1], "new_id") && pedidos[1].links[0].key === id + "/temp", "POST B: " + JSON.stringify(pedidos[1]));
      assert(campo(tarjeta(id), "Nombre visible").value === "Clima B", "B no quedó aceptado");
    } finally { if (liberarA) liberarA(); await sleep(120); window.fetch = f0; pendiente = null; }
  });

  await test("equipos-flight-dos-equipos: ACK de A conserva el borrador de B y refresca sus protecciones", async () => {
    const f0 = window.fetch, pedidos = [];
    const devices = ["vuelo-a", "vuelo-b"].map((id) => ({id, label: id, host: "192.0.2.20", port: 80,
      driver: "esphome", status: "confirmed", kind: "clima", user: "", auth: false,
      seen: ["sensor/Temperatura"], links: [{entity: "sensor/Temperatura", key: id + "/temp", role: ""}], settings: []}));
    devices[1].protection_updates = [{entity: "number/Tope", output: "vuelo-b/salida", value: 30, state: "pending"}];
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    let liberar = null;
    window.fetch = (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return Promise.resolve(respuesta({devices}));
      if (path === "/cp/api/devices/confirm" && o.method === "POST") {
        const body = JSON.parse(o.body); pedidos.push(body);
        return new Promise((resolve) => { liberar = () => {
          devices[0].label = body.label;
          devices[1].protection_updates[0].state = "failed";
          liberar = null;
          resolve(respuesta({ok: true}));
        }; });
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const a = tarjeta("vuelo-a"), b = tarjeta("vuelo-b"), nombreB = campo(b, "Nombre visible");
      assert($('[data-protection-state="pending"]', b), "no muestra la protección pendiente");
      b.open = false;  // abrir() las deja abiertas: el aviso tiene que verse también con la tarjeta plegada
      const marcaB = $("[data-protection-mark]", b);
      assert(marcaB && !marcaB.hidden && marcaB.getClientRects().length > 0 && /esperando|waiting/i.test(marcaB.getAttribute("aria-label")), "con la tarjeta cerrada no se ve el aviso de protección pendiente");      assert($("[data-protection-mark]", a).hidden, "la tarjeta sin protección pendiente muestra el aviso");
      await escribir(campo(a, "Nombre visible"), "Equipo A guardado");
      $$("button", a).find((x) => x.textContent === "Guardar equipo").click();
      await until(() => liberar && pedidos.length === 1, "POST de A pendiente");
      a.open = false; b.open = true;
      await escribir(nombreB, "Borrador del equipo B");
      liberar();
      await until(() => $("h2", tarjeta("vuelo-a"))?.textContent === "Equipo A guardado" && $('[data-protection-state="failed"]', b), "ACK de A y protección fallida de B");
      assert(/no confirmó|did not confirm/.test(marcaB.getAttribute("aria-label")) && !marcaB.hidden, "la protección fallida no cambió el aviso de la cabecera");
      assert(tarjeta("vuelo-b") === b && nombreB.isConnected && nombreB.value === "Borrador del equipo B" && !$(".sin-guardar", b).hidden,
        "el ACK de otro equipo reemplazó o limpió B");
      assert(pedidos[0].id === "vuelo-a" && pedidos[0].links[0].key === "vuelo-a/temp", "el formulario mezcló equipos");
      devices[1].protection_updates = [];
      await until(() => $("[data-protection-updates]", b).hidden, "confirmación de la protección en catálogo");
      assert(marcaB.hidden, "confirmada la protección, la cabecera sigue avisando");
      assert(nombreB.value === "Borrador del equipo B" && !$(".sin-guardar", b).hidden, "refrescar protecciones borró B");
    } finally { if (liberar) liberar(); await sleep(120); window.fetch = f0; pendiente = null; }
  });


  await test("equipos-flight-cuarto-ack: respuesta vieja de Ajustes no limpia el borrador de Equipos", async () => {
    const f0 = window.fetch;
    const deviceFixture = {id: "clima-vuelo", host: "192.168.1.78", port: 80, driver: "esphome", status: "confirmed", kind: "clima",
      user: "", auth: false,
      seen: [], links: [], settings: []};
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    let liberarCuarto = null, avisoViejo = null;
    window.fetch = (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return Promise.resolve(respuesta({devices: [deviceFixture]}));
      if (path === "/cp/api/room" && o.method === "POST") return new Promise((resolve) => {
        liberarCuarto = () => { const done = resolve; liberarCuarto = null; done(respuesta({ok: true})); };
      });
      return f0(u, o);
    };
    try {
      await abrir("ajustes");
      const cardCuarto = tarjeta("Sala"), nombreCuarto = campo(cardCuarto, "Nombre");
      assert(cardCuarto && nombreCuarto, "no se encontró el editor de Sala");
      $$(".toast").forEach((t) => t.remove());
      avisoViejo = h("div", {class: "toast"}, "Guardado");
      document.body.append(avisoViejo);
      const avisosPrevios = new Set($$(".toast"));
      assert(avisosPrevios.size === 1, "el control debe partir de un único toast DOM anterior");
      await escribir(nombreCuarto, nombreCuarto.value + "_ack_viejo");
      guardarPantalla().click();
      await until(() => liberarCuarto, "POST de Sala retenido");
      location.hash = "#dispositivos"; await sleep(120);
      const salidaCuarto = $(".aviso-salida");
      assert(location.hash === "#ajustes" && salidaCuarto && /Hay cambios sin guardar en Ajustes/.test(salidaCuarto.innerText),
        "la edición de Sala no pidió confirmación de salida");
      await clic($$("button", salidaCuarto).find((b) => b.textContent === "Descartar y salir"));
      await until(() => $("#app").dataset.pantalla === "dispositivos" && tarjeta("clima-vuelo"), "pantalla Equipos");
      const cardEquipo = tarjeta("clima-vuelo"), nombreEquipo = campo(cardEquipo, "Nombre visible");
      await escribir(nombreEquipo, "clima-b");
      assert(!$(".sin-guardar", cardEquipo).hidden, "el borrador B no está dirty antes del ACK viejo");
      avisoViejo.remove();
      liberarCuarto();
      await until(() => $$(".toast").some((t) => !avisosPrevios.has(t) && t.textContent === "Guardado"), "ACK de Sala");
      const despues = {dom: nombreEquipo.value, connected: nombreEquipo.isConnected, dirty: !$(".sin-guardar", cardEquipo).hidden};
      assert(despues.connected && despues.dom === "clima-b" && despues.dirty,
        "el ACK de Sala limpió o reemplazó B en Equipos: " + JSON.stringify(despues));
      location.hash = "#controladores"; await sleep(120);
      const salidaEquipo = $(".aviso-salida");
      assert(location.hash === "#dispositivos" && salidaEquipo && /Hay cambios sin guardar en Equipos/.test(salidaEquipo.innerText),
        "el ACK viejo apagó el aviso global de Equipos");
    } finally {
      if (liberarCuarto) liberarCuarto();
      if (avisoViejo?.isConnected) avisoViejo.remove();
      await sleep(100);
      window.fetch = f0; pendiente = null;
    }
  });

  await test("equipos: Quitar equipo no borra la edición sin guardar de otro y saca su tarjeta", async () => {
    const f0 = window.fetch;
    let quitado = false;
    window.fetch = async (u, o) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices/remove") && o?.method === "POST") {
        quitado = true;
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      if (url.endsWith("/cp/api/devices") && quitado) {
        const j = await (await f0(u, o)).json();
        return new Response(JSON.stringify({...j, devices: j.devices.filter((d) => d.id !== "riego")}), {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otro = tarjeta("clima2"), nombre = campo(otro, "Nombre visible"), original = nombre.value;
      await escribir(nombre, "clima2_editado");
      const quitar = $$("button", tarjeta("riego")).find((b) => b.textContent === "Quitar equipo");
      assert(quitar, "no hay Quitar equipo en Riego");
      await clic(quitar);
      await clic(quitar);
      await until(() => !tarjeta("riego"), "que se vaya la tarjeta de Riego");
      await sleep(200);
      assert(nombre.isConnected && nombre.value === "clima2_editado", "quitar un equipo borró la edición de Clima2: " + (nombre.isConnected ? nombre.value : "(se redibujó la pantalla)"));
      assert(!$(".sin-guardar", otro).hidden, "el aviso de Clima2 se apagó sin guardarlo");
      await escribir(nombre, original);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("virtuales: Quitar sensor virtual pide un segundo toque antes de quitarlo", async () => {
    await abrir("dispositivos");
    const n = $$("details.virtual", tarjeta("Sensores virtuales")).length;
    assert(n > 0, "no hay sensores virtuales de prueba");
    const det = $$("details.virtual", tarjeta("Sensores virtuales"))[0];
    det.open = true;
    const quitar = $$("button", det).find((b) => b.textContent === "Quitar sensor virtual");
    assert(quitar, "no hay Quitar sensor virtual");
    await clic(quitar);
    assert($$("details.virtual", tarjeta("Sensores virtuales")).length === n && quitar.textContent === "Confirmar: quitar sensor virtual", "el primer toque quitó el virtual: " + quitar.textContent);
    await clic(quitar);
    assert($$("details.virtual", tarjeta("Sensores virtuales")).length === n - 1, "el segundo toque no quitó el virtual");
    pendiente = null;
  });

  await test("equipos: guardar un equipo conserva la edición pendiente de virtuales", async () => {
    await abrir("dispositivos");
    const card = tarjeta("Sensores virtuales"), det = $("details.virtual", card);
    det.open = true;
    const nombre = $("input[type=text]", det), original = nombre.value;
    await escribir(nombre, "otro_nombre");
    const equipo = tarjeta("Clima 1");
    await clic($$("button", equipo).find((b) => b.textContent === "Guardar equipo"));
    await sleep(500);
    assert(nombre.isConnected && nombre.value === "otro_nombre", "guardar el equipo reemplazó el virtual pendiente");
    assert(!$(".sin-guardar", card).hidden, "el equipo limpió el aviso de virtuales");
    await escribir(nombre, original); pendiente = null;
  });

  await test("virtuales: guardar virtuales conserva la edición pendiente de un equipo", async () => {
    const antes = await get("virtuals");
    try {
      await abrir("dispositivos");
      const equipo = tarjeta("Clima 1"), tipo = campo(equipo, "Nombre visible"), original = tipo.value;
      await escribir(tipo, "equipo en edición");
      const virtual = $("details.virtual", tarjeta("Sensores virtuales")), op = $("select", virtual), nuevoOp = op.value === "max" ? "min" : "max";
      op.value = nuevoOp; op.dispatchEvent(new Event("change", {bubbles: true}));
      await clic(guardarVirtuales()); await until(() => $(".barra-guardar").hidden, "virtual guardado");
      assert((await get("virtuals")).virtuals[0].op === nuevoOp, "el guardado fue un no-op");
      assert(tipo.isConnected && tipo.value === "equipo en edición", "guardar virtuales borró el borrador del equipo");
      assert(!$(".sin-guardar", equipo).hidden, "guardar virtuales limpió el aviso del equipo");
      assert($(".sin-guardar", tarjeta("Sensores virtuales")).hidden, "virtuales no quedó guardado");
      await escribir(tipo, original); pendiente = null;
    } finally { await post("virtuals", antes); }
  });

  await test("virtuales: guardar virtuales conserva un número en blanco de Equipos", async () => {
    const antes = await get("virtuals");
    try {
      await abrir("dispositivos");
      const equipo = tarjeta("Potencia"), av = $("details.avanzado", equipo); av.open = true;
      const numero = $("input[type=number]", av); assert(numero, "falta un ajuste numérico del equipo");
      const original = numero.value;
      await escribir(numero, "");
      const virtual = $("details.virtual", tarjeta("Sensores virtuales")), op = $("select", virtual), nuevoOp = op.value === "max" ? "min" : "max";
      op.value = nuevoOp; op.dispatchEvent(new Event("change", {bubbles: true}));
      await clic(guardarVirtuales()); await until(() => $(".barra-guardar").hidden, "virtual guardado");
      assert((await get("virtuals")).virtuals[0].op === nuevoOp, "el guardado fue un no-op");
      assert(numero.isConnected && numero.value === "", "guardar virtuales normalizó o reemplazó el número en blanco");
      await escribir(numero, original); pendiente = null;
    } finally { await post("virtuals", antes); }
  });

  await test("dispositivos: cada equipo y el alta avisan sus cambios sin guardar, y salir pregunta", async () => {
    await abrir("dispositivos");
    const card = $$("#app .card").find((c) => $(".resumen-equipo", c));
    assert(card, "no hay tarjeta de equipo");
    $("details", card).open = true;
    assert($(".sin-guardar", card) && $(".sin-guardar", card).hidden, "el equipo limpio no tiene aviso sin guardar, o arranca encendido");
    const kind = campo(card, "Nombre visible"), original = kind.value;
    await escribir(kind, "prueba sin guardar");
    assert(!$(".sin-guardar", card).hidden, "el equipo no avisa su edición");
    await escribir(kind, original);
    assert($(".sin-guardar", card).hidden, "volver al valor guardado del equipo no limpia el aviso");
    const av = $("details.avanzado", card);
    if (av) {
      av.open = true;
      const num = $$("input[type=number]", av)[0];
      if (num) {
        const o = num.value;
        await escribir(num, Number(o || 0) + 1);
        assert(!$(".sin-guardar", card).hidden, "el ajuste avanzado del equipo no avisa su edición");
        await escribir(num, o);
        assert($(".sin-guardar", card).hidden, "volver al valor del avanzado no limpia el aviso");
      }
    }
    const alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
    alta.open = true;
    const ip = campo(alta, "IP"), ipOriginal = ip.value;
    assert($(".sin-guardar", alta) && $(".sin-guardar", alta).hidden, "el alta limpia no tiene aviso sin guardar, o arranca encendido");
    await escribir(ip, "192.168.1.99");
    assert(!$(".sin-guardar", alta).hidden, "el alta no avisa su edición");
    await escribir(ip, ipOriginal);
    await escribir(kind, "prueba sin guardar");
    location.hash = "#fases"; await sleep(150);
    assert(location.hash === "#dispositivos" && $(".aviso-salida") && /Hay cambios sin guardar en Equipos/.test($(".aviso-salida").innerText), "no frenó la salida de Dispositivos: " + location.hash);
    await clic($$(".aviso-salida button").find((b) => b.textContent === "Descartar y salir"));
    await until(() => $("#seccion").textContent === "Fases" && !$(".cargando"), "que llegue a Fases");
  });

  // ---- Alta por IP: puerto a la vista, «ip:puerto» partido, resultado dicho y tipo conservado ----
  const conAlta = async (devicesGet, fn) => {
    const f0 = window.fetch, pedidos = [], espera0 = ALTA_ESPERA_MS;
    window.fetch = async (u, o = {}) => {
      const url = String(u);
      // El alta normal es devices/probe; la sonda dice «ok» para lo que devicesGet ya devuelve y sigue
      // «probing» para lo demás (una IP muerta hasta que vence).
      if (url.endsWith("/cp/api/devices/probe") && o.method === "POST") {
        pedidos.push(JSON.parse(o.body));
        return new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}});
      }
      if (devicesGet && url.endsWith("/cp/api/devices") && !o.method) {
        const real = await (await f0(u, o)).json(), extra = devicesGet(pedidos);
        const probes = pedidos.map((p) => {
          const d = extra.find((x) => x.host === p.host && x.port === p.port);
          return {id: d ? d.id : p.id, host: p.host, port: p.port, driver: p.driver, state: d ? "ok" : "probing", age_s: 0};
        });
        return new Response(JSON.stringify({...real, devices: [...real.devices, ...extra], probes}), {status: 200, headers: {"Content-Type": "application/json"}});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const alta = $$("#app details").find((d) => $("summary", d)?.textContent === "Agregar equipo");
      alta.open = true;
      await fn(alta, pedidos);
    } finally { window.fetch = f0; ALTA_ESPERA_MS = espera0; pendiente = null; await abrir("dispositivos"); }
  };
  const elegirTipo = async (alta, tipo) => { const s = campo(alta, "Tipo"); s.value = tipo; s.dispatchEvent(new Event("change", {bubbles: true})); await sleep(30); };
  const agregar = (alta) => clic($$("button", alta).find((b) => b.textContent === "Agregar"));

  await test("alta: el campo Puerto está a la vista, con el puerto de fábrica del tipo", async () => {
    await conAlta(null, async (alta) => {
      const puerto = campo(alta, "Puerto");
      assert(puerto && puerto.checkVisibility() && puerto.value === "80", "falta Puerto a la vista con 80: " + (puerto && puerto.value));
      await elegirTipo(alta, "esphome");
      assert(puerto.value === "80", "cambiar el tipo rompió el puerto");
      assert($(".sin-guardar", alta).hidden, "tocar sólo el tipo marcó «Cambios sin guardar»");
      await escribir(puerto, "9412");
      await elegirTipo(alta, "shelly");
      assert(puerto.value === "9412", "cambiar el tipo pisó un puerto escrito a mano");
    });
  });

  await test("alta: «ip:puerto» en la IP se parte solo y nunca viaja un host con «:»", async () => {
    await conAlta(null, async (alta, pedidos) => {
      await elegirTipo(alta, "esphome");
      await escribir(campo(alta, "IP"), "127.0.0.1:9412");
      campo(alta, "IP").dispatchEvent(new Event("change", {bubbles: true}));
      assert(campo(alta, "IP").value === "127.0.0.1" && campo(alta, "Puerto").value === "9412", "no partió: " + campo(alta, "IP").value + " / " + campo(alta, "Puerto").value);
      await escribir(campo(alta, "IP"), "10.0.0.5:8081");   // pegado y clic sin salir del campo
      await agregar(alta);
      await until(() => pedidos.length === 1, "el pedido de devices/probe");
      assert(pedidos[0].host === "10.0.0.5" && pedidos[0].port === 8081 && pedidos[0].driver === "esphome", "devices/probe: " + JSON.stringify(pedidos[0]));
    });
  });

  await test("alta: dice «Conectado» cuando contesta y el formulario conserva el tipo", async () => {
    await conAlta((pedidos) => pedidos.map((p) => ({id: "nuevo9", host: p.host, port: p.port, driver: p.driver, status: "new", kind: "", user: "", auth: false, seen: [], links: [], settings: [], last_seen_age_s: 1, silent: false})), async (alta, pedidos) => {
      await elegirTipo(alta, "esphome");
      await escribir(campo(alta, "IP"), "127.0.0.9");
      await escribir(campo(alta, "Puerto"), "9417");
      await agregar(alta);
      await until(() => pedidos.length === 1, "el pedido de devices/probe");
      await until(() => /Conectado/.test($("[data-alta-estado]", alta).textContent), "el aviso Conectado: " + $("[data-alta-estado]", alta).textContent, 8000);
      assert(/127\.0\.0\.9:9417/.test($("[data-alta-estado]", alta).textContent), "no dice dónde conectó");
      assert(campo(alta, "Tipo").value === "esphome" && campo(alta, "IP").value === "", "el formulario volvió a Tasmota o conservó la IP: " + campo(alta, "Tipo").value);
      assert($(".nota-tasmota", alta).hidden, "volvió la nota de SetOption128 sin ser Tasmota");
    });
  });

  // Visto en la VM: mientras el master lee las señales del equipo nuevo (hasta 8 s), el formulario ya vacío seguía
  // con «Cambios sin guardar» y la lista sin el equipo.
  await test("alta: con «Conectado» el formulario vacío no dice «Cambios sin guardar» mientras lee las señales", async () => {
    await conAlta((pedidos) => pedidos.map((p) => ({id: "nuevo8", host: p.host, port: p.port, driver: p.driver, status: "new", kind: "", user: "", auth: false, seen: [], links: [], settings: [], last_seen_age_s: 1, silent: false, inventory: {known: false}})), async (alta, pedidos) => {
      await elegirTipo(alta, "esphome");
      await escribir(campo(alta, "IP"), "127.0.0.7");
      await escribir(campo(alta, "Puerto"), "9416");
      await agregar(alta);
      await until(() => pedidos.length === 1, "el pedido de devices/probe");
      await until(() => /Conectado/.test($("[data-alta-estado]", alta).textContent), "el aviso Conectado: " + $("[data-alta-estado]", alta).textContent, 8000);
      await new Promise((r) => setTimeout(r, 300));
      assert($(".sin-guardar", alta).hidden, "el alta ya vacía sigue con «Cambios sin guardar» mientras espera el catálogo");
      assert(/señales/.test($("[data-alta-estado]", alta).textContent), "no dice que está leyendo las señales: " + $("[data-alta-estado]", alta).textContent);
    });
  });

  await test("alta: dice «No contesta en ip:puerto» con la causa, no el error de tres causas", async () => {
    await conAlta(() => [], async (alta) => {
      ALTA_ESPERA_MS = 2500;
      await elegirTipo(alta, "esphome");
      await escribir(campo(alta, "IP"), "127.0.0.8");
      await escribir(campo(alta, "Puerto"), "9418");
      await agregar(alta);
      await until(() => /No responde en 127\.0\.0\.8:9418: revisá IP y puerto/.test($("[data-alta-estado]", alta).textContent), "el aviso No responde: " + $("[data-alta-estado]", alta).textContent, 9000);
      const texto = $("[data-alta-estado]", alta).textContent;
      assert(/prendido/.test(texto) && /puerto/.test(texto) && !/driver o host/.test(texto), "la causa no se entiende: " + texto);
      assert(campo(alta, "Tipo").value === "esphome", "el tipo volvió a Tasmota");
    });
  });

  await test("alta: un host repetido o vacío se dice con su causa", async () => {
    await abrir("dispositivos");
    const alta = $$("#app details").find((d) => $("summary", d)?.textContent === "Agregar equipo");
    alta.open = true;
    await escribir(campo(alta, "IP"), "");
    await agregar(alta);
    await until(() => /Falta la IP/.test($$(".toast").map((t) => t.textContent).join("|")), "el aviso Falta la IP");
    $$(".toast").forEach((t) => t.remove());
  });

  // ---- Configurar salidas: la familia que corresponde, y la revisión con equipo / borne ----
  const nodoAire = (extra = {}) => ({id: "aire9", host: "192.0.2.9", driver: "esphome", status: "new", kind: "", user: "", auth: false,
    seen: ["switch/Aire", "sensor/Salida del aire"], links: [], firmware: {project: "canopilot.aire"},
    settings: [{entity: "number/Consigna", name: "Consigna", value: 24, min: 18, max: 28, step: 1}], ...extra});

  await test("salidas: un nodo Aire no pregunta Potencia o Riego: ofrece Aire en su salida y apaga el «sin dueño»", async () => {
    assert(familiaDe(nodoAire()) === "aire" && familiaDe(nodoAire({firmware: undefined})) === "aire", "no reconoce al nodo Aire");
    assert(JSON.stringify(rolesSalida("aire", "comun")) === '["aire"]', "roles del Aire: " + JSON.stringify(rolesSalida("aire", "comun")));
    assert(enlaceSalida("aire9", "switch/Aire", "aire", undefined, undefined, "aire").apagar_sin_dueno === false, "el Aire nuevo quedó con «apagar sin dueño»");
    assert(enlaceSalida("p", "switch/Salida 1", "aire", undefined, undefined, "potencia").apagar_sin_dueno === true, "cambió el default de Potencia");
    const card = deviceCard(nodoAire(), {prime_s: []}, () => {}, null);
    await clic($("[data-configurar-salidas]", card));
    assert($("[data-pregunta-familia]", card).hidden && !$("[data-nota-aire]", card).hidden, "pregunta Potencia/Riego en un nodo Aire");
    const sel = $("[data-salida='switch/Aire']", card);
    assert([...sel.options].some((o) => o.value === "aire" && /Aire/.test(o.textContent)), "no ofrece Aire: " + [...sel.options].map((o) => o.value));
    sel.value = "aire"; sel.dispatchEvent(new Event("change", {bubbles: true}));
    await clic($("[data-revisar]", card));
    const fila = $("[data-revisar-salida='switch/Aire'] strong", card).textContent;
    assert(/\/ Aire → Aire$/.test(fila) && /^aire9 \/|^Aire9 \/|^[^/]+ \/ Aire/.test(fila), "la revisión no dice equipo / borne → función: " + fila);
  });

  await test("salidas: un enchufe de tercero pregunta para qué se usa, y la revisión dice equipo / borne", async () => {
    const card = deviceCard({id: "rele", host: "192.0.2.7", driver: "esphome", status: "new", kind: "", user: "", auth: false,
      seen: ["switch/Salida 1"], links: [], settings: []}, {prime_s: []}, () => {}, null);
    await clic($("[data-configurar-salidas]", card));
    const pregunta = $("[data-pregunta-familia]", card);
    assert(!pregunta.hidden && /Para qué usás/.test(pregunta.textContent) && /Enchufe o relé/.test($("[data-familia=potencia]", pregunta).textContent), "la pregunta: " + pregunta.textContent);
    await clic($("[data-familia=potencia]", pregunta));
    const sel = $("[data-salida='switch/Salida 1']", card);
    sel.value = "deshumidificador"; sel.dispatchEvent(new Event("change", {bubbles: true}));
    await clic($("[data-revisar]", card));
    const fila = $("[data-revisar-salida='switch/Salida 1'] strong", card).textContent;
    assert(/\/ Salida 1 → Deshumidificador$/.test(fila) && !/^Deshumidificador →/.test(fila), "la revisión: " + fila);
  });

  await test("aire: con la salida asignada pero el nodo sin contestar, el cartel dice que no contesta (no el camino)", async () => {
    const motivo = motivoAire({idle: "sin_contacto"});
    assert(/no contesta/.test(motivo) && /reinicialo/.test(motivo) && !/Configurar salidas/.test(motivo), "el cartel: " + motivo);
  });

  await test("aire: sin nodo asignado el cartel y el texto de Equipo dicen el camino (Configurar salidas → Aire)", async () => {
    const motivo = motivoAire({idle: "sin_aire"});
    assert(/Configurar salidas/.test(motivo) && /«Aire»/.test(motivo) && !/switch/i.test(motivo), "el cartel: " + motivo);
    const w = asistenteAire(generation, async () => {}, undefined);
    w.actualizar(null, [], false);
    assert(/Configurar salidas/.test(w.equipo.textContent), "Equipo no dice el camino: " + w.equipo.textContent);
    const buscar = $("[data-aire-ayuda=buscar]", w.equipo).textContent, probar = $("[data-aire-ayuda=probar]", w.equipo).textContent;
    for (const acc of ["Buscar", "¡Ese!", "Cancelar"]) assert(buscar.includes(acc), "falta explicar " + acc);
    for (const acc of ["Prender", "Apagar", "Mínima", "Máxima", "Calor"]) assert(probar.includes(acc), "falta explicar " + acc);
  });

  await test("equipos: la tarjeta cerrada dice la conexión, el último contacto y lo que ofrece; confirmado es «Guardar equipo» y el alta por IP no muestra la nota de otro driver", async () => {
    await abrir("dispositivos");
    const card = tarjeta("potencia");
    // La línea dice la conexión; lo que ofrece va en chips. El aire también es una salida del equipo.
    const resumen = $(".resumen-equipo", card), chips = $$(".chips-equipo .chip", resumen).map((c) => c.textContent);
    assert(/^Conectado · último contacto hace \d+\u00a0s$/.test(resumen.firstChild.textContent) && chips.includes("5 salidas"),  // Los 5 bornes del perfil potencia, no sólo los asignados
      "resumen: " + resumen.firstChild.textContent + " | chips: " + chips.join(", "));
    assert($$("button", card).some((b) => b.textContent === "Guardar equipo") && !$$("button", card).some((b) => /^(Dar de alta|Registrar)/.test(b.textContent)), "botón: " + $$("button", card).map((b) => b.textContent));
    const ip = $$("#app details").find((d) => $("summary", d).textContent === "Agregar equipo");
    assert(ip, "falta «Agregar equipo»");
    const tipo = $("select", ip), nota = $(".nota-tasmota", ip);
    assert(tipo.value === "esphome" && nota.hidden, "el alta no arranca en ESPHome");
    await elegir(tipo, "tasmota");
    assert(!nota.hidden, "con Tasmota se ve la nota");
    await elegir(tipo, "shelly");
    assert(nota.hidden, "con otro driver la nota de Tasmota sobra");
  });

  await test("cargando y fallas: «Cargando Equipos…» con la estructura estable; un pedido trabado se corta a los N s y queda un error con Reintentar", async () => {
    await abrir("ajustes");
    const f0 = window.fetch, ms0 = API_MS;
    API_MS = 120;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/devices") ? new Promise((_, rechazar) => o.signal.addEventListener("abort", () => rechazar(Object.assign(new Error("abort"), {name: "AbortError"})))) : f0(u, o);
    try {
      location.hash = "#dispositivos";
      await until(() => $(".cargando"), "el cartel de carga");
      assert(/Cargando Equipos…/.test($(".cargando").textContent) && $(".cargando").getAttribute("role") === "status", "cartel: " + $(".cargando").textContent);
      await until(() => $('.notice.error[role="alert"]'), "el error por tiempo");
      assert(/No responde el master/.test($('.notice.error[role="alert"]').innerText) && /no respondió en \d+\u00a0s/.test($('.notice.error[role="alert"]').innerText) && $('.notice.error[role="alert"]').getAttribute("role") === "alert", "error: " + $('.notice.error[role="alert"]').innerText);
      window.fetch = f0; API_MS = ms0;
      await clic($$('.notice.error[role="alert"] button').find((b) => b.textContent === "Reintentar"));
      await until(() => !$('.notice.error[role="alert"]') && !$(".cargando") && tarjeta("potencia"), "que Reintentar cargue Equipos");
    } finally { window.fetch = f0; API_MS = ms0; }
  });

  await test("pulido: respaldo usa Elegir archivo, muestra el nombre y habla de dispositivo", async () => {
    await abrir("ajustes"); const card = tarjeta("Respaldo"); $("details.restaurar-respaldo", card).open = true; const archivo = $("input[type=file]", card);
    assert(archivo.hidden && $$("button", card).some((b) => b.textContent === "Elegir archivo"), "selector nativo visible");
    const dt = new DataTransfer(); dt.items.add(new File(["{}"], "respaldo-prueba.json", {type: "application/json"}));
    archivo.files = dt.files; archivo.dispatchEvent(new Event("change"));
    assert(card.innerText.includes("respaldo-prueba.json"), "no muestra el nombre");
    assert(!/celular/.test(tarjeta("Apariencia").innerText) && /este dispositivo/.test(tarjeta("Apariencia").innerText), "texto de Apariencia");
  });

  await test("equipos retained: confirmar un equipo vuelve a leer las referencias actuales", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room");
    const device = {id: "potencia", host: "192.0.2.9", port: 80, driver: "esphome", status: "confirmed", kind: "Potencia",
      user: "", auth: false, seen: ["sensor/Temperatura"],
      links: [{entity: "sensor/Temperatura", key: "potencia/temp", role: ""}], settings: []};
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    let confirmado = false, posts = 0;
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return respuesta({devices: [device]});
      if (path === "/cp/api/room" && !o.method) return respuesta(cuarto);
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      if (path === "/cp/api/controllers" && !o.method) return respuesta({controllers: confirmado
        ? [{id: "control-posconfirm", name: "Control recién guardado", source: {points: ["potencia"]}, outputs: []}]
        : []});
      if (path === "/cp/api/rules" && !o.method) return respuesta({rules: []});
      if (path === "/cp/api/data" && !o.method) return respuesta({keys: ["potencia/temp"]});
      if (path === "/cp/api/devices/confirm" && o.method === "POST") {
        posts++; confirmado = true; return respuesta({ok: true});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const card = tarjeta("potencia");
      assert(card && !card.querySelector('[data-referencia-control="control-posconfirm"]'), "el fixture inicial ya tenía la referencia nueva");
      await clic($$('button', card).find((b) => b.textContent === "Guardar equipo"));
      await until(() => posts === 1 && tarjeta("potencia")?.querySelector('[data-referencia-control="control-posconfirm"]'),
        "confirmación y refresco del contexto de referencias");
      assert(tarjeta("potencia").querySelector('[data-referencia-control="control-posconfirm"]'),
        "la confirmación conservó referencias viejas en vez de leer el contexto actual");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: baja sólo catálogo conserva referencias actuales tras confirmar un conocido", async () => {
    const f0 = window.fetch, estado = await get("state"), cuarto = await get("room"), heldId = "fantasma_m5_refs";
    const device = {id: "potencia", host: "192.0.2.9", port: 80, driver: "esphome", status: "confirmed", kind: "Potencia",
      user: "", auth: false, seen: ["sensor/Temperatura"],
      links: [{entity: "sensor/Temperatura", key: "potencia/temp", role: ""}], settings: []};
    const respuesta = (data) => new Response(JSON.stringify(data), {status: 200, headers: {"Content-Type": "application/json"}});
    let retenido = true, confirmado = false, confirmPosts = 0, removePosts = 0;
    let deviceGets = 0, roomGets = 0, controllerGets = 0;
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) {
        deviceGets++;
        return respuesta({devices: [device], ...(retenido ? {retained: [{id: heldId, reason: "driver desconocido"}]} : {})});
      }
      if (path === "/cp/api/room" && !o.method) { roomGets++; return respuesta(cuarto); }
      if (path === "/cp/api/state" && !o.method) return respuesta(estado);
      if (path === "/cp/api/controllers" && !o.method) {
        controllerGets++;
        return respuesta({controllers: confirmado
          ? [{id: "control-posconfirm-retained", name: "Control recién guardado", source: {points: ["potencia"]}, outputs: []}]
          : []});
      }
      if (path === "/cp/api/rules" && !o.method) return respuesta({rules: []});
      if (path === "/cp/api/data" && !o.method) return respuesta({keys: ["potencia/temp"]});
      if (path === "/cp/api/devices/confirm" && o.method === "POST") { confirmPosts++; confirmado = true; return respuesta({ok: true}); }
      if (path === "/cp/api/devices/remove" && o.method === "POST") {
        removePosts++;
        assert(JSON.parse(o.body).id === heldId, "la baja de retenido no mandó el ID exacto");
        retenido = false; return respuesta({ok: true});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const card = tarjeta("potencia"), ref = '[data-referencia-control="control-posconfirm-retained"]';
      assert(card && !card.querySelector(ref), "el fixture inicial ya tenía la referencia posterior a confirmación");
      await clic($$('button', card).find((b) => b.textContent === "Guardar equipo"));
      await until(() => confirmPosts === 1 && tarjeta("potencia")?.querySelector(ref), "confirmación conocida y referencias nuevas");
      const contextReads = {room: roomGets, controllers: controllerGets};
      const fila = () => $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === heldId);
      const boton = $$('button', fila()).find((b) => b.textContent === "Quitar equipo no reconocido");
      assert(boton, "no está la fila retained del fixture causal");
      await clic(boton); assert(removePosts === 0, "el primer toque quitó el retenido");
      await clic(boton);
      await until(() => removePosts === 1 && !fila(), "baja retained y GET sólo de catálogo");
      assert(tarjeta("potencia")?.querySelector(ref), "la baja retained redibujó el conocido con referencias iniciales obsoletas");
      assert(roomGets === contextReads.room && controllerGets === contextReads.controllers,
        "la baja retained hizo GET extra de contexto: " + JSON.stringify({contextReads, after: {room: roomGets, controllers: controllerGets}}));
      assert(deviceGets === 3, "cantidad inesperada de GET devices: " + deviceGets);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: proyecta sólo id/reason, oculta IDs conocidos y no expone JSON retenido", async () => {
    const f0 = window.fetch, base = await get("devices"), conocido = base.devices[0].id, retenido = "fantasma_m5";
    const respuesta = {devices: base.devices, retained: [
      {id: retenido, reason: "driver desconocido", password: "NO-MOSTRAR-SECRETO", host: "192.0.2.99"},
      {id: conocido, reason: "driver desconocido", raw: "NO-MOSTRAR-RAW"}
    ]};
    window.fetch = (u, o = {}) => String(u).endsWith("/cp/api/devices") && !o.method
      ? Promise.resolve(new Response(JSON.stringify(respuesta), {status: 200, headers: {"Content-Type": "application/json"}})) : f0(u, o);
    try {
      await abrir("dispositivos");
      const card = $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === retenido);
      assert(card && card.textContent.includes(retenido) && card.textContent.includes("No se reconoce cómo comunicarse con este equipo"), "no muestra ID y motivo genérico del retenido");
      assert(!card.textContent.includes("NO-MOSTRAR") && !card.textContent.includes("192.0.2.99"), "la UI expuso campos ajenos al DTO id/reason");
      assert(!$$("#app [data-retained-id]").some((x) => x.dataset.retainedId === conocido), "duplicó un ID que también sigue en devices[]");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: doble confirmación exacta, rechazo reintentable y borradores sobreviven al ACK", async () => {
    const f0 = window.fetch, base = await get("devices"), heldId = "fantasma_m5_retry";
    const conocido = base.devices.find((d) => d.id === "clima2") || base.devices[0];
    let retained = true, intentos = 0, terminarAck = null;
    const respuestaDevices = () => ({devices: base.devices, ...(retained ? {retained: [{id: heldId, reason: "driver desconocido"}]} : {})});
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices") && !o.method)
        return Promise.resolve(new Response(JSON.stringify(respuestaDevices()), {status: 200, headers: {"Content-Type": "application/json"}}));
      if (url.endsWith("/cp/api/devices/remove") && o.method === "POST") {
        const body = JSON.parse(o.body); assert(body.id === heldId, "devices/remove no mandó el ID exacto: " + JSON.stringify(body));
        intentos++;
        if (intentos === 1) return Promise.resolve(new Response('{"error":"rechazo simulado"}', {status: 409, headers: {"Content-Type": "application/json"}}));
        return new Promise((resolve) => { terminarAck = () => { retained = false; resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}})); }; });
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otra = tarjeta(conocido.id), nombre = campo(otra, "Nombre visible");
      await escribir(nombre, "borrador_equipo_m5");
      const alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
      assert(alta, "no está el alta por IP");
      const ip = campo(alta, "IP"); await escribir(ip, "192.0.2.77");
      const fila = () => $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === heldId);
      const row = fila(), boton = row && $$("button", row).find((b) => b.textContent === "Quitar equipo no reconocido");
      assert(row && boton, "no está la fila o el botón de baja retenida");
      await clic(boton);
      assert(intentos === 0 && boton.textContent === "Confirmar: quitar " + heldId, "el primer toque envió el POST o no confirmó con el ID exacto");
      await clic(boton);
      await until(() => intentos === 1 && boton.textContent === "Quitar equipo no reconocido", "el rechazo y la opción de reintentar");
      assert(fila() && nombre.value === "borrador_equipo_m5" && ip.value === "192.0.2.77", "el rechazo ocultó la fila o perdió borradores");
      assert(!$(".sin-guardar", otra).hidden && !$(".sin-guardar", alta).hidden, "el rechazo limpió avisos de borrador");
      await clic(boton);
      assert(intentos === 1, "el reintento omitió la segunda confirmación");
      await clic(boton);
      await until(() => typeof terminarAck === "function", "el POST de reintento pendiente");
      assert(fila() && nombre.isConnected && nombre.value === "borrador_equipo_m5" && ip.value === "192.0.2.77", "se ocultó antes del ACK o perdió borradores mientras esperaba");
      terminarAck();
      await until(() => !fila(), "el GET confirmado que quita la fila");
      assert(nombre.isConnected && nombre.value === "borrador_equipo_m5", "la actualización borró el borrador del otro equipo");
      assert(!$(".sin-guardar", otra).hidden && ip.isConnected && ip.value === "192.0.2.77" && !$(".sin-guardar", alta).hidden,
        "la actualización borró el borrador del alta o sus avisos");
      assert(intentos === 2, "cantidad inesperada de POST remove: " + intentos);
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: quitar la última fila sin devices conserva el alta y tolera el API viejo", async () => {
    const f0 = window.fetch, heldId = "ultimo_retained_m5";
    let retained = true, removals = 0;
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices") && !o.method) {
        const body = retained ? {devices: [], retained: [{id: heldId, reason: "driver desconocido"}]} : {devices: []};
        return Promise.resolve(new Response(JSON.stringify(body), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      if (url.endsWith("/cp/api/devices/remove") && o.method === "POST") {
        removals++; retained = false;
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const fila = () => $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === heldId);
      const boton = $$("button", fila()).find((b) => b.textContent === "Quitar equipo no reconocido");
      assert(fila() && boton && $$("#app details").some((d) => /Agregar equipo/.test(d.textContent)), "sin devices no mostró retenido y alta juntos");
      await clic(boton); assert(removals === 0, "quitó la última fila con un solo toque");
      await clic(boton); await until(() => removals === 1 && !fila(), "baja confirmada de la última fila retenida");
      const app = $("#app"), alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
      assert(app.textContent.includes(T.sinEquipos) && alta, "al quitar la última fila no quedó estado vacío con alta");
      // El API antiguo responde sólo {devices:[...]}; una nueva carga no debe intentar iterar retained ausente.
      window.fetch = (u, o = {}) => String(u).endsWith("/cp/api/devices") && !o.method
        ? Promise.resolve(new Response('{"devices":[]}', {status: 200, headers: {"Content-Type": "application/json"}})) : f0(u, o);
      await abrir("dispositivos");
      assert(!$("#app [data-retained-id]") && $$("#app details").some((d) => /Agregar equipo/.test(d.textContent)), "el API viejo sin retained rompió la pantalla vacía");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: POST confirmado y GET fallido se reintenta sólo como GET, conservando ambos borradores", async () => {
    const f0 = window.fetch, base = await get("devices"), heldId = "fantasma_m5_get_retry";
    const conocido = base.devices.find((d) => d.id === "clima2") || base.devices[0];
    let retained = true, postCalls = 0, getCalls = 0;
    const respuestaDevices = () => ({devices: base.devices, ...(retained ? {retained: [{id: heldId, reason: "driver desconocido"}]} : {})});
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices") && !o.method) {
        getCalls++;
        if (postCalls === 1 && getCalls === 2)
          return Promise.resolve(new Response('{"error":"GET temporalmente caído"}', {status: 503, headers: {"Content-Type": "application/json"}}));
        return Promise.resolve(new Response(JSON.stringify(respuestaDevices()), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      if (url.endsWith("/cp/api/devices/remove") && o.method === "POST") {
        postCalls++;
        assert(JSON.parse(o.body).id === heldId, "POST con ID distinto al confirmado");
        retained = false;
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otra = tarjeta(conocido.id), nombre = campo(otra, "Nombre visible");
      await escribir(nombre, "borrador_equipo_get");
      const alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
      assert(alta, "no está el alta por IP");
      const ip = campo(alta, "IP"); await escribir(ip, "192.0.2.78");
      const fila = () => $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === heldId);
      let boton = $$("button", fila()).find((b) => b.textContent === "Quitar equipo no reconocido");
      await clic(boton);
      assert(postCalls === 0 && boton.textContent === "Confirmar: quitar " + heldId, "el primer toque no confirmó el ID");
      await clic(boton);
      await until(() => postCalls === 1 && boton.textContent === "Actualizar lista" && !boton.disabled, "ACK de baja y fallo del GET de refresco");
      assert(fila() && $("[data-retained-state]", fila()).textContent.includes("Baja confirmada"), "la fila no indica que la baja ya tuvo ACK");
      assert(nombre.isConnected && nombre.value === "borrador_equipo_get" && ip.isConnected && ip.value === "192.0.2.78", "el GET fallido perdió borradores");
      const getsAntes = getCalls;
      await clic(boton);
      await until(() => getCalls > getsAntes && !fila(), "el segundo GET exitoso que retira la fila");
      assert(postCalls === 1, "Actualizar lista repitió POST /devices/remove");
      assert(nombre.isConnected && nombre.value === "borrador_equipo_get" && !$(".sin-guardar", otra).hidden, "refrescar borró el borrador/aviso del otro equipo");
      assert(ip.isConnected && ip.value === "192.0.2.78" && !$(".sin-guardar", alta).hidden, "refrescar borró el borrador/aviso del alta");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: un GET exitoso restablece el catálogo y permite quitar de nuevo el mismo ID", async () => {
    const f0 = window.fetch, base = await get("devices"), heldId = "fantasma_m5_canonico";
    const conocido = base.devices.find((d) => d.id === "clima2") || base.devices[0];
    let getCalls = 0, postCalls = 0;
    const respuestaDevices = (mostrar) => ({devices: base.devices, ...(mostrar ? {retained: [{id: heldId, reason: "driver desconocido"}]} : {})});
    window.fetch = (u, o = {}) => {
      const url = String(u);
      if (url.endsWith("/cp/api/devices") && !o.method) {
        getCalls++;
        if (getCalls === 2)
          return Promise.resolve(new Response('{"error":"GET temporalmente caído"}', {status: 503, headers: {"Content-Type": "application/json"}}));
        return Promise.resolve(new Response(JSON.stringify(respuestaDevices(postCalls < 2)), {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      if (url.endsWith("/cp/api/devices/remove") && o.method === "POST") {
        postCalls++;
        assert(JSON.parse(o.body).id === heldId, "POST con ID distinto al confirmado");
        return Promise.resolve(new Response('{"ok":true}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      $$("#app details").forEach((d) => { d.open = true; });
      const otra = tarjeta(conocido.id), nombre = campo(otra, "Nombre visible");
      await escribir(nombre, "borrador_equipo_canonico");
      const alta = $$("#app details").find((d) => /Agregar equipo/.test(d.textContent));
      assert(alta, "no está el alta por IP");
      const ip = campo(alta, "IP"); await escribir(ip, "192.0.2.79");
      const fila = () => $$("#app [data-retained-id]").find((x) => x.dataset.retainedId === heldId);
      let boton = $$("button", fila()).find((b) => b.textContent === "Quitar equipo no reconocido");
      await clic(boton);
      await clic(boton);
      await until(() => postCalls === 1 && boton.textContent === "Actualizar lista" && !boton.disabled, "ACK y primer GET fallido");
      assert(fila() && $("[data-retained-state]", fila()).textContent.includes("Baja confirmada"), "no distinguió la baja confirmada local");
      const getsAntes = getCalls;
      await clic(boton);
      await until(() => getCalls > getsAntes && fila() && $$("button", fila()).some((b) => b.textContent === "Quitar equipo no reconocido"), "GET exitoso que restaura la fila activa");
      assert(postCalls === 1 && !$("[data-retained-state]", fila()).textContent.includes("Baja confirmada"), "el GET canónico repitió POST o dejó la fila bloqueada");
      assert(nombre.isConnected && nombre.value === "borrador_equipo_canonico" && ip.isConnected && ip.value === "192.0.2.79", "el GET canónico perdió borradores");
      boton = $$("button", fila()).find((b) => b.textContent === "Quitar equipo no reconocido");
      await clic(boton);
      assert(postCalls === 1 && boton.textContent === "Confirmar: quitar " + heldId, "el catálogo canónico no exigió confirmación nueva");
      await clic(boton);
      await until(() => postCalls === 2 && !fila(), "segunda baja y GET sin el ID");
      assert(getCalls === 4 && postCalls === 2, "retry GET o segunda baja tuvo cantidad inesperada: GET=" + getCalls + " POST=" + postCalls);
      assert(nombre.isConnected && nombre.value === "borrador_equipo_canonico" && !$(".sin-guardar", otra).hidden, "el segundo refresh borró el otro equipo");
      assert(ip.isConnected && ip.value === "192.0.2.79" && !$(".sin-guardar", alta).hidden, "el segundo refresh borró el alta");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("equipos retained: catálogo sin equipos conocidos no muestra vacío contradictorio", async () => {
    const f0 = window.fetch, heldId = "fantasma_m5_solo";
    window.fetch = (u, o = {}) => String(u).endsWith("/cp/api/devices") && !o.method
      ? Promise.resolve(new Response(JSON.stringify({devices: [], retained: [{id: heldId, reason: "driver desconocido"}]}), {status: 200, headers: {"Content-Type": "application/json"}}))
      : f0(u, o);
    try {
      await abrir("dispositivos");
      assert(!$("#app").textContent.includes(T.sinEquipos), "dijo que no hay equipos aunque hay configuración retenida");
      assert($("#app").textContent.includes("Hay configuraciones de equipos no reconocidos que podés quitar"), "falta la explicación de la configuración retenida");
      assert($$("#app [data-retained-id]").some((x) => x.dataset.retainedId === heldId), "no dibujó la configuración no reconocida");
    } finally { window.fetch = f0; pendiente = null; }
  });

  await test("diseño C: equipos entran plegados, con nombre humano, conexión y señales; fila completa abre", () => conDiseno(async () => {
    await abrir("dispositivos", true);
    const equipos = $$("#app > .lista > details.equipo");
    const altas = equipos.filter((d) => $$("button", d).some((b) => /^(Dar de alta|Registrar)/.test(b.textContent)));
    assert(equipos.length === 2 && altas.length === 1 && altas[0].open && equipos.filter((d) => d !== altas[0]).every((d) => !d.open), "configurados plegados, el nuevo abierto");
    const primero = equipos.find((d) => d.dataset.deviceId === "clima1");
    assert($("h2", primero).textContent === "clima1" && /Conectado.*salidas.*sensores/.test($(":scope > summary", primero).textContent), "falta el resumen del equipo");
    const alta = $("#app > details.card"); assert(alta && /Agregar equipo/.test($("summary", alta).textContent) && !alta.open, "alta fuera de lugar o abierta");
    await clic($(":scope > summary", primero));
    assert(primero.open && visible($(".selector-salida", primero)), "la fila no abre los mandos");
    const editar = $("details.editar-equipo", primero), refs = $("details.device-references", primero), conexion = $("details.conexion-equipo", primero);
    assert(!refs.open && editar.compareDocumentPosition(refs) & Node.DOCUMENT_POSITION_FOLLOWING, "referencias abiertas o antes de Editar");
    // La IP y el protocolo quedan en Conexión.
    const resumenFila = $(":scope > summary", primero).textContent;
    assert(!conexion.open && !resumenFila.includes("ESPHome") && !resumenFila.includes("192.0.2.1") && conexion.textContent.includes("ESPHome") && $("[data-equipo-ruta]", conexion)?.textContent.startsWith("192.0.2.1"), "IP y protocolo deben quedar en Conexión");
    await clic($(":scope > summary", primero)); assert(!primero.open, "la fila no cierra");
  }));

  await test("diseño C: virtuales sólo en Equipos, plegados y con fuentes físicas y virtuales en Control", () => conDiseno(async () => {
    await abrir("controladores");
    assert(!tarjeta("Sensores virtuales") && !/Agregar sensor virtual/.test($("#app").textContent), "quedó el editor en Control");
    assert($$('label[data-punto="promedio-diseno"]', control("control-diseno")).length === 1, "Control dejó de ofrecer la fuente virtual");
    await abrir("dispositivos", true);
    const card = tarjeta("Sensores virtuales"), dets = $$("details.virtual", card);
    assert(card && dets.length === 1 && !dets[0].open && /Promedio/.test($("summary", dets[0]).textContent), "virtual ausente o desplegado");
    const ayudaVirtuales = $('[aria-label="Ayuda: Sensores virtuales"]', card);
    const textoAyuda = ayudaVirtuales && document.getElementById(ayudaVirtuales.getAttribute("aria-controls"));
    assert(ayudaVirtuales && !visible(textoAyuda) && /Una cuenta entre sensores/.test(textoAyuda.textContent), "la explicación dejó la ayuda");
    assert(!$$(":scope > p", card).some((p) => /Una cuenta entre sensores/.test(p.textContent)), "sigue la introducción fuera de la ayuda");
    assert(!$$("button", card).some((b) => /^Guardar/.test(b.textContent)), "quedó el Guardar suelto");
  }));

  await test("pulido final: barra de virtuales ignora equipos, valida y conserva el borrador rechazado", () => conDiseno(async (fx) => {
    await abrir("dispositivos");
    const barra = $(".barra-guardar"), equipo = tarjeta("Clima 1"), tipo = campo(equipo, "Nombre visible");
    await escribir(tipo, "equipo en edición");
    assert(barra.hidden, "un equipo pendiente mostró Guardar virtuales");
    const det = $("details.virtual", tarjeta("Sensores virtuales")); det.open = true;
    const nombre = $("input[type=text]", det);
    await escribir(nombre, "");
    assert(!barra.hidden && guardarPantalla().disabled, "un nombre vacío no bloquea la barra");
    await escribir(nombre, "promedio-editado");
    fx.interceptar = (path) => path === "virtuals" ? fx.json({error: "Virtual rechazado"}, 400) : null;
    await clic(guardarPantalla());
    assert(!barra.hidden && !guardarPantalla().disabled && nombre.isConnected && nombre.value === "promedio-editado", "el rechazo perdió el borrador");
    assert($$(".toast").some((t) => t.textContent === "Virtual rechazado"), "ocultó el texto del rechazo");
    fx.interceptar = null;
    await clic(guardarPantalla()); await until(() => barra.hidden, "virtual aceptado");
    assert(fx.llamadas.every((p) => p.path === "virtuals") && tipo.isConnected && tipo.value === "equipo en edición" && !$(".sin-guardar", equipo).hidden,
      "guardar virtuales tocó el equipo pendiente");
  }));

  await test("virtuales: un ID duplicado bloquea el guardado", () => conDiseno(async (fx) => {
    await abrir("dispositivos");
    const card = tarjeta("Sensores virtuales");
    await clic($$("button", card).find((b) => b.textContent === "Agregar sensor virtual"));
    const nuevo = $$("details.virtual", card).at(-1);
    const id = $$("input[type=text]", nuevo)[0];
    await escribir(id, " promedio-diseno ");
    assert(id.getAttribute("aria-invalid") === "true" && nuevo.textContent.includes("Este ID ya está usado en otro sensor virtual"),
      "el ID duplicado no muestra un error junto al campo");
    const guardar = guardarPantalla(), envios = fx.llamadas.filter((p) => p.path === "virtuals").length;
    assert(guardar.disabled, "la barra permite guardar IDs duplicados");
    await clic(guardar);
    assert(fx.llamadas.filter((p) => p.path === "virtuals").length === envios, "envió al servidor una lista con IDs duplicados");
  }));
  await test("pulido final: virtuales conserva lo escrito durante el GET posterior al guardado", () => conDiseno(async () => {
    await abrir("dispositivos");
    const nombre = $("details.virtual input[type=text]", tarjeta("Sensores virtuales"));
    await escribir(nombre, "virtual-a");
    const f0 = window.fetch; let liberar;
    window.fetch = (u, opt) => !opt?.method && String(u).endsWith("/cp/api/virtuals")
      ? new Promise((r) => { liberar = async () => r(await f0(u, opt)); }) : f0(u, opt);
    try {
      guardarPantalla().click(); await until(() => liberar, "GET de virtuales pendiente");
      await escribir(nombre, "virtual-b");
      await liberar(); liberar = null;
      await until(() => !guardarPantalla().disabled, "fin del guardado");
      assert(nombre.isConnected && nombre.value === "virtual-b" && !$(".barra-guardar").hidden && pendiente(), "el GET de A reemplazó B");
    } finally { window.fetch = f0; if (liberar) await liberar(); }
  }));

  await test("diseño C: ON AUTO OFF en Equipos marca el manual aceptado, manda órdenes inmediatas y conserva Deshacer", () => conDiseno(async (fx) => {
    Object.assign(fx.data.state.outputs[0], {manual: true, manual_cmd: {on: true}, on: false, observed: false, manual_remaining_s: 120});
    await abrir("dispositivos");
    let row = salidaDeEquipo("clima1/rele");
    assert($$(".selector-salida button", row).map((b) => b.dataset.modo).join("|") === "ON|AUTO|OFF", "selector incompleto o desordenado");
    assert(selectorDe(row, "ON").getAttribute("aria-pressed") === "true", "marca el OFF efectivo en vez del manual ON aceptado");
    abrirDuracion(row); await escribir(campo(row, "Minutos"), "7");
    await clic(selectorDe(row, "OFF"));
    assert(fx.llamadas[0].path === "manual" && fx.llamadas[0].body.on === false && fx.llamadas[0].body.minutes === 7, "OFF no conserva duración/endpoint");
    row = salidaDeEquipo("clima1/rele"); assert(selectorDe(row, "OFF").getAttribute("aria-pressed") === "true", "OFF no se seleccionó tras consultar estado");
    await clic(selectorDe(row, "AUTO")); row = salidaDeEquipo("clima1/rele");
    assert(fx.llamadas[1].path === "auto" && selectorDe(row, "AUTO").getAttribute("aria-pressed") === "true", "AUTO no devolvió la salida");
    await clic(selectorDe(row, "ON"));
    assert(fx.llamadas[2].path === "manual" && fx.llamadas[2].body.on === true, "ON no mandó manual");
    const undo = $(".toast[data-order='clima1/rele'] button"); assert(undo?.textContent === "Deshacer", "perdió Deshacer");
    await clic(undo);
    assert(fx.llamadas[3].path === "auto" && !fx.data.state.outputs[0].manual, "Deshacer no volvió al estado previo");
    assert($(".barra-guardar").hidden && !pendiente(), "una orden inmediata dejó un cambio de configuración");
  }));

  await test("la tarjeta del equipo no lista la alimentación de una luz regulable (se corta desde Luces); sin luz regulable, sí", () => conDiseno(async (fx) => {
    const base = (key, extra = {}) => ({key: "clima1/" + key, climate: false, on: true, observed: true, manual: false, manual_cmd: null, manual_remaining_s: null, owner: "base", cause: "", since_s: 2, ...extra});
    const dev = fx.data.devices.devices[0];
    dev.seen.push("switch/Lámparas", "light/Luz");
    dev.links.push({entity: "switch/Lámparas", key: "clima1/lamparas", role: ""}, {entity: "light/Luz", key: "clima1/luz", role: ""});
    fx.data.state.light = {...fx.data.state.light, power: {key: "clima1/lamparas", maintenance: false}};
    fx.data.state.outputs.push(base("lamparas"), base("luz", {dimmable: true, reported: {on: true, level: 80}}));
    await abrir("dispositivos");
    assert(salidaDeEquipo("clima1/luz"), "falta la luz regulable");
    assert(!salidaDeEquipo("clima1/lamparas"), "la alimentación aparece junto a la luz");
    fx.data.state.outputs = fx.data.state.outputs.filter((o) => o.key !== "clima1/luz");
    await abrir("estado"); await abrir("dispositivos");
    assert(salidaDeEquipo("clima1/lamparas"), "sin luz regulable, la alimentación tiene que verse");
  }));

  await test("diseño C: CO₂ sin casilla ni campo Minutos en Equipos y Control; ON abre segundos, OFF queda sin plazo y AUTO sigue disponible", () => conDiseno(async (fx) => {
    for (const pantalla of ["dispositivos", "controladores"]) {
      const gas = fx.data.state.outputs.find((o) => o.key === "clima1/gas");
      Object.assign(gas, {manual: true, manual_cmd: {on: true}, manual_remaining_s: 120});
      await abrir(pantalla);
      let row = pantalla === "dispositivos" ? salidaDeEquipo(gas.key) : $(".manual-activa[data-key='clima1/gas']");
      abrirDuracion(row);
      assert(!$("input[type=checkbox]", row) && /Apagar no tiene plazo/.test(row.textContent), pantalla + ": ofrece manual sin fin o no explica que OFF no tiene plazo");
      assert(!campo(row, "Minutos"), pantalla + ": CO₂ muestra el campo Minutos");
      const cantidad = fx.llamadas.length;
      await clic(selectorDe(row, "ON"));
      // ON de CO₂ abre el plazo en segundos y no manda nada hasta el OK.
      assert(fx.llamadas.length === cantidad && !selectorDe(row, "ON").disabled && !selectorDe(row, "OFF").disabled, pantalla + ": CO₂ mandó orden antes del OK");
      assert($(".co2-plazo", row) && !$(".co2-plazo", row).hidden, pantalla + ": ON de CO₂ no abrió el plazo en segundos");
      assert(!selectorDe(row, "AUTO").disabled, pantalla + ": la validación bloquea AUTO");
      await clic(selectorDe(row, "OFF"));
      const orden = fx.llamadas.at(-1);
      assert(orden.path === "manual" && orden.body.output === gas.key && orden.body.minutes === 0 && orden.body.on === false, pantalla + ": OFF de CO₂ mandó plazo; debía ir sin plazo (minutes 0)");
      row = pantalla === "dispositivos" ? salidaDeEquipo(gas.key) : $(".manual-activa[data-key='clima1/gas']");
      await clic(selectorDe(row, "AUTO")); assert(fx.llamadas.at(-1).path === "auto", pantalla + ": no vuelve a automático");
    }
  }));

  // Pausar avisos desde la tarjeta: 1 h, 8 h, 24 h o hasta reactivar. Con pausa, la tarjeta dice hasta cuándo y ofrece Reactivar.
  const conEquipoPausa = async (pausa, fn) => {
    const real = (await get("devices")).devices.find((d) => d.id === "potencia");
    await conEstado(() => {}, fn, "dispositivos", {devices: {devices: [{...real, ...pausa}]}});
  };
  const capturarPost = (ruta) => {
    const enviados = [], f0 = window.fetch;
    window.fetch = (u, o) => String(u).endsWith("/cp/api/" + ruta) && o?.method === "POST"
      ? (enviados.push(JSON.parse(o.body)), Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}})))
      : f0(u, o);
    return {enviados, restaurar: () => { window.fetch = f0; }};
  };
  const hastaLas18 = () => { const d = new Date(); d.setHours(18, 0, 0, 0); return Math.floor(d.getTime() / 1000); };
  const botonPor = (el, texto) => $$("button", el).find((b) => b.textContent === texto);

  await test("pausa de avisos: el equipo ofrece 1 h, 8 h, 24 h y hasta reactivar; elegir una manda su POST y la tarjeta dice hasta cuándo", () =>
    conEquipoPausa({watch_paused: false, watch_pause_until: 0}, async () => {
      const card = $('#app [data-device-id="potencia"]'), pausa = $("[data-pausa]", card);
      assert(pausa, "la tarjeta no tiene los controles de pausa");
      const textos = $$("button", pausa).map((b) => b.textContent);
      assert(JSON.stringify(textos) === JSON.stringify(["1 h", "8 h", "24 h", "Hasta reactivar"]), "botones de pausa: " + JSON.stringify(textos));
      const cap = capturarPost("devices/watch");
      try {
        await clic(botonPor(pausa, "8 h"));
        await until(() => cap.enviados.length === 1, "el POST de pausa");
        assert(cap.enviados[0].id === "potencia" && cap.enviados[0].hours === 8, "POST: " + JSON.stringify(cap.enviados));
        await until(() => /avisos pausados hasta \d\d:\d\d/.test(card.textContent), "la tarjeta dice hasta cuándo");
      } finally { cap.restaurar(); }
    }));

  await test("pausa de avisos: pausado dice hasta las 18:00 en la tarjeta y en el resumen; Reactivar manda hours 0", () =>
    conEquipoPausa({watch_paused: true, watch_pause_until: hastaLas18()}, async () => {
      const card = $('#app [data-device-id="potencia"]'), pausa = $("[data-pausa]", card);
      assert(pausa && /avisos pausados hasta 18:00/.test(pausa.textContent), "la tarjeta no dice hasta cuándo: " + (pausa && pausa.textContent));
      assert(/avisos pausados hasta 18:00/.test($(".resumen-equipo", card).textContent), "el resumen no dice la pausa");
      assert(!botonPor(pausa, "1 h"), "ofrece pausar otra vez mientras está pausado");
      const cap = capturarPost("devices/watch");
      try {
        await clic(botonPor(pausa, "Reactivar"));
        await until(() => cap.enviados.length === 1, "el POST de reactivar");
        assert(cap.enviados[0].id === "potencia" && cap.enviados[0].hours === 0, "POST: " + JSON.stringify(cap.enviados));
        await until(() => !/avisos pausados/.test(card.textContent), "la tarjeta sigue pausada tras reactivar");
      } finally { cap.restaurar(); }
    }));

  await test("pausa de avisos: pausado sin fecha dice hasta reactivar", () =>
    conEquipoPausa({watch_paused: true, watch_pause_until: -1}, async () => {
      const card = $('#app [data-device-id="potencia"]');
      assert(/avisos pausados hasta reactivar/.test($("[data-pausa]", card).textContent), "no dice hasta reactivar");
    }));

  await test("alta de nodos: con Equipos vacío dice que conectes el nodo y la lista vuelve a mirar sola", async () => {
    const f0 = window.fetch;
    let pedidos = 0;
    window.fetch = (u, o = {}) => {
      if (String(u).endsWith("/cp/api/devices") && !o.method) {
        pedidos++;
        return Promise.resolve(new Response('{"devices":[],"retained":[]}', {status: 200, headers: {"Content-Type": "application/json"}}));
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const vacio = $("#app [data-equipos-vacio]");
      assert(vacio && vacio.textContent.includes(T.sinEquipos) && T.sinEquipos === "Conectá tu equipo; va a aparecer acá.", "no invita a conectar el nodo");
      assert(!$$("button", vacio).some((b) => b.textContent === "Buscar de nuevo"), "el vacío sigue ofreciendo Buscar de nuevo");
      assert($("#app [data-actualizar-lista]"), "falta «Actualizar lista» en el encabezado de Equipos (regla H: el botón existe siempre)");
      assert(timer, "el refresco de Equipos vacío no queda cancelable al salir");
      assert($$("#app details").some((d) => /Agregar equipo/.test(d.textContent)), "el alta por IP no quedó como alternativa");
      const antes = pedidos;
      await until(() => pedidos > antes, "con la pantalla abierta, la lista no se volvió a mirar sola", 7000);
    } finally { window.fetch = f0; await abrir("estado"); }
  });

  await test("alta: el equipo agregado por IP se resalta con su ID literal al redibujar", async () => {
    const f0 = window.fetch, lista = (await get("devices")).devices;
    let agregado = false;
    // El alta normal es devices/probe; la sonda contesta «ok» y el equipo entra nuevo.
    const probes = [];
    window.fetch = async (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return new Response(JSON.stringify({devices: lista, probes}), {status: 200});
      if (path === "/cp/api/devices/probe" && o.method === "POST") {
        const pedido = JSON.parse(o.body);
        assert(pedido.id === "clima4", "alteró el ID antes de enviarlo");
        lista.push({...pedido, status: "new", name: "anuncio-mdns", seen: [], links: [], settings: []});
        probes.push({id: pedido.id, host: pedido.host, port: pedido.port, driver: pedido.driver, state: "ok", age_s: 0});
        agregado = true;
        return new Response('{"ok":true}', {status: 200});
      }
      return f0(u, o);
    };
    try {
      await abrir("dispositivos");
      const alta = $(".alta-editor"); alta.open = true;
      await escribir(campo(alta, "IP"), "192.0.2.4");
      await escribir(campo(alta, "Nombre"), "clima4");
      await clic($$("button", alta).find((b) => b.textContent === "Agregar"));
      await until(() => agregado && tarjeta("clima4"), "el equipo nuevo tras el GET");
      assert(tarjeta("clima4").classList.contains("added") && $("h2", tarjeta("clima4")).textContent === "clima4", "no resaltó el ID literal del equipo agregado");
      assert(recien === null, "quedó pendiente el resaltado");
    } finally { window.fetch = f0; pendiente = null; recien = null; }
  });

  // A3: el descubrimiento sigue mientras Equipos está abierto. El alta manual no cambia; su borrador queda respaldado.
  const nodoA3 = (id) => ({
    id, status: "confirmed", name: "mdns-" + id, host: "192.0.2.40", port: 80, driver: "esphome", kind: "clima",
    label: "", user: "", auth: false, seen: ["sensor/Temperatura"], units: {"sensor/Temperatura": "°C"},
    links: [{entity: "sensor/Temperatura", key: id + "/temp", role: ""}], settings: [],
    last_seen_age_s: 4, silent: false
  });
  const conDescubrimientoA3 = async (fn) => {
    const f0 = window.fetch, devices = [nodoA3("nodo-a"), nodoA3("nodo-c")];
    const ctl = {modo: "ok", fallos: 0, gets: 0, pendientes: []};
    const json = (data, status = 200) => new Response(JSON.stringify(data), {status, headers: {"Content-Type": "application/json"}});
    const copiar = () => devices.map((d) => ({...d, seen: [...d.seen], links: d.links.map((l) => ({...l}))}));
    window.fetch = (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) {
        ctl.gets++;
        if (ctl.modo === "falla") { ctl.fallos++; return Promise.resolve(json({error: "sondeo caido"}, 503)); }
        if (ctl.modo === "espera" || ctl.modo === "tarde") {
          const foto = ctl.modo === "tarde" ? copiar() : null;
          return new Promise((resolve) => { ctl.pendientes.push(() => resolve(json({devices: foto || copiar()}))); });
        }
        return Promise.resolve(json({devices: copiar()}));
      }
      return f0(u, o);
    };
    try { await fn(devices, ctl); }
    finally {
      ctl.modo = "ok";
      await abrir("estado");
      while (ctl.pendientes.length) ctl.pendientes.shift()();
      window.fetch = f0;
      await sleep(40);
      pendiente = null;
    }
  };
  const cartasDe = (id) => $$(`#app [data-device-id="${id}"]`);

  await test("equipos: Editar pospone el repintado y conserva valor, posición y foco", () => conDescubrimientoA3(async (devices, ctl) => {
    await abrir("dispositivos", true);
    const card = tarjeta("nodo-a"), otra = tarjeta("nodo-c");
    await clic($(":scope > summary", card));
    await clic($("details.editar-equipo > summary", card));
    const correccion = $('[data-offset="sensor/Temperatura"]', card);
    assert(correccion, "falta Corrección en Editar equipo");
    const original = correccion.value;
    correccion.focus();
    await escribir(correccion, "3.3");
    // Testigos de los dos relojes globales, dentro y fuera de la tarjeta protegida.
    const cuentaPropia = cuenta(70, "Manual · "), edadPropia = edadLectura(1);
    const cuentaAjena = cuenta(70, "Manual · "), edadAjena = edadLectura(1);
    $(":scope > summary", card).append(cuentaPropia, edadPropia);
    $(":scope > summary", otra).append(cuentaAjena, edadAjena);
    const cuentaInicial = cuentaPropia.textContent, edadInicial = edadPropia.textContent;
    correccion.scrollIntoView({block: "center"});
    const antes = correccion.getBoundingClientRect(), gets = ctl.gets;
    devices[1].label = "Actualizado durante la edición";
    await sleep(5500);
    assert(ctl.gets > gets && tarjeta("nodo-c") === otra, "el sondeo dejó de consultar o repintó con un campo enfocado");
    assert(tarjeta("nodo-a") === card && correccion.isConnected && correccion.value === "3.3",
      "el sondeo borró Corrección o reconstruyó la tarjeta editada");
    assert(document.activeElement === correccion, "el sondeo perdió el foco");
    const despues = correccion.getBoundingClientRect();
    assert(Math.abs(despues.top - antes.top) <= 1 && Math.abs(despues.left - antes.left) <= 1,
      "el sondeo movió el campo: " + JSON.stringify({antes: {top: antes.top, left: antes.left}, despues: {top: despues.top, left: despues.left}}));
    assert(cuentaPropia.textContent === cuentaInicial && edadPropia.textContent === edadInicial,
      "el reloj de 1 s repintó la tarjeta en edición");
    assert(cuentaAjena.textContent !== cuentaInicial && edadAjena.textContent !== edadInicial,
      "se congelaron los relojes de otra tarjeta");
    correccion.blur();
    const editor = $("details.editar-equipo", card), getsBorrador = ctl.gets;
    await until(() => ctl.gets > getsBorrador, "el sondeo con el editor abierto sin foco");
    await sleep(120);
    assert(tarjeta("nodo-c") === otra && correccion.isConnected && correccion.value === "3.3" && !$(".sin-guardar", card).hidden,
      "el editor abierto sin foco no frenó el repintado o perdió el borrador");
    editor.open = false;
    await until(() => $("h2", tarjeta("nodo-c")).textContent === devices[1].label, "actualizar los equipos al cerrar el editor");
    assert(tarjeta("nodo-a") === card && correccion.value === "3.3", "el repintado pisó el borrador");
    editor.open = true;
    await escribir(correccion, original);
    const nombre = campo(card, "Nombre visible"), limpia = tarjeta("nodo-c"), getsLimpio = ctl.gets;
    nombre.focus();
    await until(() => ctl.gets > getsLimpio, "el sondeo con foco y sin cambios");
    await sleep(120);
    assert(tarjeta("nodo-c") === limpia && campo(card, "Nombre visible") === nombre && document.activeElement === nombre,
      "el sondeo repintó con el campo limpio enfocado");
  }));

  await test("a3: el descubrimiento espera que cierren los editores y conserva borradores, selección y pliegues", () => conDescubrimientoA3(async (devices, ctl) => {
    await abrir("dispositivos");
    assert($("#app [data-actualizar-lista]"), "falta «Actualizar lista» con nodos confirmados (regla H: el botón existe siempre)");
    assert(timer, "con nodos confirmados no hay refresco cancelable");
    const cardA = tarjeta("nodo-a"), nombre = campo(cardA, "Nombre visible");
    const conexionA = $("details.conexion-equipo", cardA);
    conexionA.open = true;
    const conexionC = $("details.conexion-equipo", tarjeta("nodo-c"));
    const avanzadoC = $("details.avanzado", tarjeta("nodo-c"));
    conexionC.open = true; avanzadoC.open = true;
    await escribir(nombre, "Borrador A3");
    assert(!$(".sin-guardar", cardA).hidden, "el borrador del nodo no quedó sucio");
    const alta = $(".alta-editor"); alta.open = true;
    const ip = campo(alta, "IP"), nombreAlta = campo(alta, "Nombre");
    await escribir(ip, "192.0.2.77");
    await escribir(nombreAlta, "manual-a3");
    assert(!$(".sin-guardar", alta).hidden, "el alta no quedó sucia");
    devices.push(nodoA3("nodo-b"), nodoA3("nodo-b"));
    ctl.modo = "espera";
    await until(() => ctl.pendientes.length === 1, "el sondeo no pidió el catálogo");
    nombre.focus();
    nombre.setSelectionRange(2, 8);
    ctl.pendientes.shift()();
    await sleep(120);
    assert(!tarjeta("nodo-b") && nombre.isConnected && document.activeElement === nombre,
      "el descubrimiento repintó con los editores abiertos");
    assert(nombre.selectionStart === 2 && nombre.selectionEnd === 8, "el sondeo movió la selección");
    nombre.blur();
    $$("#app details.editar-equipo").forEach((d) => { d.open = false; });
    alta.open = false;
    ctl.modo = "ok";
    await until(() => tarjeta("nodo-b"), "el segundo nodo no apareció al cerrar los editores");
    assert(cartasDe("nodo-b").length === 1, "el descubrimiento duplicó nodo-b: " + cartasDe("nodo-b").length);
    assert(cartasDe("nodo-a").length === 1 && cartasDe("nodo-c").length === 1, "duplicó un nodo que ya estaba");
    assert(nombre.isConnected && nombre.value === "Borrador A3", "reconstruyó el formulario sucio");
    assert(nombre.selectionStart === 2 && nombre.selectionEnd === 8, "perdió la selección: " + nombre.selectionStart + "," + nombre.selectionEnd);
    assert(cardA.open && !$("details.editar-equipo", cardA).open && conexionA.open, "perdió pliegues del nodo en edición");
    assert($("details.conexion-equipo", tarjeta("nodo-c")).open && $("details.avanzado", tarjeta("nodo-c")).open, "perdió pliegues del nodo limpio");
    assert(alta.isConnected && !alta.open && ip.isConnected && ip.value === "192.0.2.77" && nombreAlta.value === "manual-a3", "el alta a medio escribir no quedó respaldada");
    assert(!$(".sin-guardar", cardA).hidden && !$(".sin-guardar", alta).hidden, "el refresco apagó un aviso de borrador");
    assert($("select", alta).value === "esphome" && campo(alta, "IP") === ip, "el refresco cambió el alta");
  }));

  await test("a3: un sondeo fallido se reintenta solo, conserva la edición y no duplica el nodo", () => conDescubrimientoA3(async (devices, ctl) => {
    await abrir("dispositivos");
    const nombre = campo(tarjeta("nodo-a"), "Nombre visible");
    await escribir(nombre, "Sigue A3");
    nombre.focus();
    nombre.setSelectionRange(1, 5);
    const getsAlAbrir = ctl.gets;
    ctl.modo = "falla";
    await until(() => ctl.fallos >= 1, "no hubo sondeo automático");
    assert(!tarjeta("nodo-b"), "un sondeo fallido incorporó un nodo");
    assert(nombre.isConnected && nombre.value === "Sigue A3", "el fallo reconstruyó la edición");
    nombre.focus();
    nombre.setSelectionRange(1, 5);
    devices.push(nodoA3("nodo-b"), nodoA3("nodo-b"));
    ctl.modo = "ok";
    const fallos = ctl.fallos;
    await until(() => ctl.gets > getsAlAbrir + 1, "el reintento mientras está abierto el editor");
    await sleep(120);
    assert(!tarjeta("nodo-b") && document.activeElement === nombre, "el reintento repintó mientras se editaba");
    nombre.blur();
    $$("#app details.editar-equipo").forEach((d) => { d.open = false; });
    await until(() => tarjeta("nodo-b"), "el sondeo no incorporó el nodo al terminar la edición", 7000);
    assert(ctl.fallos === fallos, "el reintento volvió a fallar");
    assert(ctl.gets > getsAlAbrir + 1, "no hubo un GET nuevo después del fallo");
    assert(cartasDe("nodo-b").length === 1 && cartasDe("nodo-a").length === 1, "el reintento duplicó nodos");
    assert(nombre.selectionStart === 1 && nombre.selectionEnd === 5, "el reintento perdió la selección");
    assert(nombre.value === "Sigue A3" && !$(".sin-guardar", tarjeta("nodo-a")).hidden, "el reintento pisó el borrador");
  }));

  await test("a3: una respuesta tardía no pisa el descubrimiento ni dibuja después de salir", () => conDescubrimientoA3(async (devices, ctl) => {
    await abrir("dispositivos");
    const nombre = campo(tarjeta("nodo-a"), "Nombre visible");
    await escribir(nombre, "Tarde A3");
    $$("#app details.editar-equipo").forEach((d) => { d.open = false; });
    const id = timer;
    assert(id, "no hay refresco para cancelar");
    ctl.modo = "tarde";
    await until(() => ctl.pendientes.length === 1, "no quedó un sondeo colgado");
    const tarde = ctl.pendientes[0];
    devices.push(nodoA3("nodo-b"), nodoA3("nodo-b"));
    ctl.modo = "ok";
    await until(() => cartasDe("nodo-b").length === 1, "el sondeo nuevo no trajo un solo nodo-b");
    tarde();
    await sleep(200);
    assert(cartasDe("nodo-b").length === 1 && nombre.isConnected && nombre.value === "Tarde A3", "la respuesta tardía pisó la lista o el borrador");
    ctl.modo = "tarde";
    ctl.pendientes.length = 0;
    devices.push(nodoA3("nodo-z"));
    await until(() => ctl.pendientes.length === 1, "no quedó el sondeo de la salida");
    const alSalir = ctl.pendientes[0];
    ctl.modo = "ok";
    await abrir("estado");
    assert(timer !== id, "al salir sigue el temporizador de Equipos");
    alSalir();
    await sleep(200);
    assert($("#app").dataset.pantalla === "estado" && !tarjeta("nodo-z"), "la respuesta tardía dibujó Equipos después de salir");
  }));

  // Alta de sensores inequívocos: el resumen visible es el payload. El rótulo no entra en el id.
  const sensorNuevo = (extra = {}) => ({id: "cp-clima-a1b2c3", name: "cp-clima-a1b2c3", label: "", host: "192.0.2.10", port: 80,
    driver: "esphome", status: "new", kind: "clima", user: "", auth: false, cp_node: true, silent: true, last_seen_age_s: 400,
    seen: [], units: {}, links: [], settings: [], ...extra});
  const climaVisto = () => sensorNuevo({seen: [
    "sensor/Temperatura clima_sht3x_44", "sensor/Humedad clima_sht3x_44", "sensor/Temperatura clima_dht_1", "sensor/Humedad clima_dht_1",
    "sensor/Luz clima_bh1750_23", "sensor/Presion clima_bme280_77", "sensor/Riel 5V", "sensor/Temperatura clima_fake_44"],
    units: {"sensor/Temperatura clima_sht3x_44": "°C", "sensor/Humedad clima_sht3x_44": "%", "sensor/Temperatura clima_dht_1": "°C",
      "sensor/Humedad clima_dht_1": "%", "sensor/Luz clima_bh1750_23": "lx", "sensor/Presion clima_bme280_77": "hPa",
      "sensor/Riel 5V": "V", "sensor/Temperatura clima_fake_44": "°C"}});
  const co2Visto = () => sensorNuevo({seen: [
    "sensor/CO2 clima_scd4x_62", "binary_sensor/Alarma CO2", "text_sensor/Calibracion CO2"],
    units: {"sensor/CO2 clima_scd4x_62": "ppm"}});
  const firmaLinks = (links) => JSON.stringify((links || []).map((l) => [l.entity, l.key, l.role || "", l.label || ""]));
  const clavesResumen = (card) => $$("[data-capacidad]", card).filter((el) => el.dataset.clave).map((el) => [el.dataset.capacidad, el.dataset.clave]);
  const conCatalogo = async (dispositivo, fn) => {
    const f0 = window.fetch, posts = [], d = dispositivo;
    const json = (data, status = 200) => Promise.resolve(new Response(JSON.stringify(data), {status, headers: {"Content-Type": "application/json"}}));
    window.fetch = (u, o = {}) => {
      const path = new URL(String(u), location.origin).pathname;
      if (path === "/cp/api/devices" && !o.method) return json({devices: [JSON.parse(JSON.stringify(d))]});
      if (o.method === "POST") {
        posts.push(path);
        if (path === "/cp/api/devices/confirm") {
          const body = JSON.parse(o.body);
          posts.body = posts.body || [];
          posts.body.push(body);
          if (posts.fallar) return Promise.reject(new TypeError("network down"));
          d.id = body.new_id || body.id;
          d.label = body.label;
          d.kind = body.kind;
          d.status = "confirmed";
          d.links = body.links.map((l) => ({...l}));
          return json({ok: true});
        }
      }
      return f0(u, o);
    };
    try { await abrir("dispositivos"); await fn(d, posts); }
    finally { window.fetch = f0; pendiente = null; }
  };
  const darDeAlta = (card) => $("[data-resumen-capacidades] button", card);

  await test("alta sensor: Clima desconectado resume sus señales y el alta no mezcla rótulo, id, roles ni control", () => conCatalogo(climaVisto(), async (d, posts) => {
    const card = tarjeta(d.id);
    assert(/Sin respuesta/.test($(".resumen-equipo", card).textContent), "un nodo callado no se muestra desconectado");
    const resumen = $("[data-resumen-capacidades]", card);
    assert(resumen && darDeAlta(card), "el caso sólo sensor no ofrece el resumen para confirmar en un toque");
    const id = "clima1";
    await escribir(campo($(".tecnico-equipo", card), "ID"), id);
    await escribir(campo(card, "Nombre visible"), "Sala norte");
    const esperadas = [
      ["sensor/Temperatura clima_sht3x_44", id + "/sht3x_44/temp"],
      ["sensor/Humedad clima_sht3x_44", id + "/sht3x_44/rh"],
      ["sensor/Temperatura clima_dht_1", id + "/dht_1/temp"],
      ["sensor/Humedad clima_dht_1", id + "/dht_1/rh"],
      ["sensor/Luz clima_bh1750_23", id + "/bh1750_23/lux"],
      ["sensor/Presion clima_bme280_77", id + "/bme280_77/pressure"]];
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "resumen Clima: " + JSON.stringify(clavesResumen(card)));
    for (const entidad of ["sensor/Riel 5V", "sensor/Temperatura clima_fake_44"]) {
      const fila = $$("[data-capacidad]", card).find((el) => el.dataset.capacidad === entidad);
      assert(fila && !fila.dataset.clave && !fila.querySelector("[data-usar]").checked && /No usar/.test(fila.textContent), entidad + " no queda explícito como No usar");
    }
    assert(!resumen.textContent.includes("Sala norte") && !clavesResumen(card).some(([, clave]) => clave.includes("Sala")), "el rótulo se mezcló con la clave");
    card.open = false; card.open = true;
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "reabrir la tarjeta cambió el resumen");
    await clic(darDeAlta(card));
    await until(() => posts.body?.length === 1 && tarjeta(id), "el alta del Clima");
    const p = posts.body[0];
    assert(p.id === "cp-clima-a1b2c3" && p.new_id === id && p.label === "Sala norte" && p.kind === "clima" && p.host === "192.0.2.10" && p.port === 80, "contrato: " + JSON.stringify({id: p.id, new_id: p.new_id, label: p.label, kind: p.kind, host: p.host, port: p.port}));
    assert(firmaLinks(p.links) === JSON.stringify(esperadas.map(([entity, key]) => [entity, key, "", ""])), "payload distinto del resumen: " + firmaLinks(p.links));
    assert(posts.filter((x) => x !== "/cp/api/devices/confirm").length === 0, "el alta creó otra cosa: " + posts.filter((x) => x !== "/cp/api/devices/confirm").join(","));
    const siguiente = tarjeta(id);
    assert(!$("[data-resumen-capacidades]", siguiente) && $$("button", siguiente).filter((b) => /^(Dar de alta|Registrar)/.test(b.textContent)).length === 0, "confirmado sigue ofreciendo el alta en un toque");
    await clic($$("button", siguiente).find((b) => b.textContent === "Guardar equipo"));
    await until(() => posts.body.length === 2, "alta repetida");
    assert(firmaLinks(posts.body[1].links) === firmaLinks(posts.body[0].links) && new Set(d.links.map((l) => l.key)).size === d.links.length, "la segunda alta duplicó o cambió enlaces: " + firmaLinks(d.links));
  }));

  await test("alta sensor: los títulos usan nombres humanos y conservan rótulos y claves", () => conCatalogo(sensorNuevo({
    status: "confirmed",
    seen: ["sensor/Presion clima_bme280_77", "sensor/Temperatura clima_sht3x_44", "sensor/Canal raro"],
    links: [
      {entity: "sensor/Presion clima_bme280_77", key: "clima/bme280_77/pressure", label: "Mi presión", role: ""},
      {entity: "sensor/Temperatura clima_sht3x_44", key: "clima/sht3x_44/temp", label: "", role: ""},
      {entity: "sensor/Canal raro", key: "clima/variable_nueva", label: "", role: ""}]}), async (d) => {
    const card = tarjeta(d.id), titulo = (entidad) => $(`[data-entidad="${entidad}"] .entidad strong`, card)?.textContent;
    const linksAntes = firmaLinks(d.links);
    assert(titulo("sensor/Presion clima_bme280_77") === "Mi presión", "pisó el rótulo propio");
    assert(titulo("sensor/Temperatura clima_sht3x_44") === "Temperatura", "el título no usó el nombre humano");
    assert(titulo("sensor/Canal raro") === "Canal raro", "el desconocido no conserva un fallback legible");
    card.open = false; card.open = true;
    assert(firmaLinks(d.links) === linksAntes, "cambió claves o referencias al presentar los títulos");
    assert(titulo("sensor/Presion clima_bme280_77") === "Mi presión", "al reabrir pisó el rótulo propio");
  }));

  await test("alta sensor: Clima con CO₂ confirma lectura y alarma sin rol y deja explícito lo que no usa", () => conCatalogo(co2Visto(), async (d, posts) => {
    const card = tarjeta(d.id);
    const resumen = $("[data-resumen-capacidades]", card);
    assert(resumen && darDeAlta(card), "el Clima con CO₂ no ofrece confirmar sus lecturas en un toque");
    const esperadas = [
      ["sensor/CO2 clima_scd4x_62", d.id + "/scd4x_62/co2"],
      ["binary_sensor/Alarma CO2", d.id + "/alarma_co2"]];
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "resumen CO₂: " + JSON.stringify(clavesResumen(card)));
    for (const entidad of ["text_sensor/Calibracion CO2"]) {
      const fila = $$("[data-capacidad]", card).find((el) => el.dataset.capacidad === entidad);
      assert(fila && !fila.dataset.clave && !fila.querySelector("[data-usar]").checked, entidad + " se enlazó o no dice No usar");
    }
    assert($$("[data-capacidad] select, .editar-equipo select", card).every((s) => s.value === ""), "un rol de actuación vino elegido");
    await clic(darDeAlta(card));
    await until(() => posts.body?.length === 1, "el alta de CO₂");
    assert(firmaLinks(posts.body[0].links) === JSON.stringify(esperadas.map(([entity, key]) => [entity, key, "", ""])), "payload CO₂: " + firmaLinks(posts.body[0].links));
    assert(!posts.body[0].links.some((l) => l.role), "dio un rol de actuación");
    assert(posts.every((x) => x === "/cp/api/devices/confirm"), "creó controlador u otro recurso");
  }));

  await test("alta sensor: Clima con BMP280 da temperatura y presión, no humedad, y el CO₂ del SCD4x; el S8 con % queda No usar", () => conCatalogo(sensorNuevo({seen: [
    "sensor/CO2 clima_scd4x_62", "sensor/Temperatura clima_bmp280_76", "sensor/Presion clima_bmp280_77", "sensor/Humedad clima_bmp280_76", "sensor/CO2 clima_s8_uart"],
    units: {"sensor/CO2 clima_scd4x_62": "ppm", "sensor/Temperatura clima_bmp280_76": "°C", "sensor/Presion clima_bmp280_77": "hPa",
      "sensor/Humedad clima_bmp280_76": "%", "sensor/CO2 clima_s8_uart": "%"}}), async (d, posts) => {
    const card = tarjeta(d.id);
    assert(darDeAlta(card), "el Clima con BMP280 y SCD4x no ofrece el alta en un toque");
    const esperadas = [
      ["sensor/CO2 clima_scd4x_62", d.id + "/scd4x_62/co2"],
      ["sensor/Temperatura clima_bmp280_76", d.id + "/bmp280_76/temp"],
      ["sensor/Presion clima_bmp280_77", d.id + "/bmp280_77/pressure"]];
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "resumen Clima BMP280/SCD4x: " + JSON.stringify(clavesResumen(card)));
    for (const entidad of ["sensor/Humedad clima_bmp280_76", "sensor/CO2 clima_s8_uart"]) {
      const fila = $$("[data-capacidad]", card).find((el) => el.dataset.capacidad === entidad);
      assert(fila && !fila.dataset.clave && !fila.querySelector("[data-usar]").checked, entidad + " no queda explícito como No usar");
    }
    await clic(darDeAlta(card));
    await until(() => posts.body?.length === 1, "el alta del Clima BMP280");
    assert(firmaLinks(posts.body[0].links) === JSON.stringify(esperadas.map(([entity, key]) => [entity, key, "", ""])), "payload Clima BMP280/SCD4x: " + firmaLinks(posts.body[0].links));
  }));

  await test("alta sensor: Clima con SCD30 da el CO₂ en ppm", () => conCatalogo(sensorNuevo({seen: ["sensor/CO2 clima_scd30_61"], units: {"sensor/CO2 clima_scd30_61": "ppm"}}), async (d) => {
    const card = tarjeta(d.id);
    assert(darDeAlta(card), "el Clima con SCD30 no ofrece el alta en un toque");
    const esperadas = [["sensor/CO2 clima_scd30_61", d.id + "/scd30_61/co2"]];
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "resumen SCD30: " + JSON.stringify(clavesResumen(card)));
  }));

  await test("alta sensor: Clima con MH-Z19 por UART da el CO₂ en ppm", () => conCatalogo(sensorNuevo({seen: ["sensor/CO2 clima_mhz19_uart"], units: {"sensor/CO2 clima_mhz19_uart": "ppm"}}), async (d) => {
    const card = tarjeta(d.id);
    assert(darDeAlta(card), "el Clima con MH-Z19 no ofrece el alta en un toque");
    const esperadas = [["sensor/CO2 clima_mhz19_uart", d.id + "/mhz19_uart/co2"]];
    assert(JSON.stringify(clavesResumen(card)) === JSON.stringify(esperadas), "resumen MH-Z19: " + JSON.stringify(clavesResumen(card)));
  }));

  await test("alta sensor: No usar, reapertura y respuesta perdida no duplican ni vacían los enlaces", () => conCatalogo(climaVisto(), async (d, posts) => {
    const card = tarjeta(d.id);
    const luz = $$("[data-capacidad]", card).find((el) => el.dataset.capacidad === "sensor/Luz clima_bh1750_23");
    const tilde = luz.querySelector("[data-usar]");
    assert(luz.dataset.clave.endsWith("/bh1750_23/lux") && tilde.checked, "la luz no estaba propuesta");
    tilde.click();
    assert(!luz.dataset.clave && !tilde.checked, "No usar no sacó la luz del resumen");
    card.open = false; card.open = true;
    assert(!$$("[data-capacidad]", tarjeta(d.id)).find((el) => el.dataset.capacidad === "sensor/Luz clima_bh1750_23").dataset.clave, "reabrir restauró la luz");
    posts.fallar = true;
    await clic(darDeAlta(tarjeta(d.id)));
    await until(() => posts.body?.length === 1, "el alta sin respuesta");
    await sleep(200);
    const trasCaida = tarjeta(d.id);
    const luzCaida = $$("[data-capacidad]", trasCaida).find((el) => el.dataset.capacidad === "sensor/Luz clima_bh1750_23");
    assert(d.status === "new" && d.links.length === 0, "la respuesta perdida aplicó el alta en el fixture");
    assert(luzCaida && !luzCaida.querySelector("[data-usar]").checked && !luzCaida.dataset.clave, "la respuesta perdida reseteó No usar");
    assert(clavesResumen(trasCaida).length === 5 && clavesResumen(trasCaida).every(([entidad, clave]) => posts.body[0].links.some((l) => l.entity === entidad && l.key === clave)), "el resumen dejó de coincidir con lo enviado: " + JSON.stringify(clavesResumen(trasCaida)));
    posts.fallar = false;
    await clic(darDeAlta(trasCaida));
    await until(() => posts.body.length === 2 && d.status === "confirmed", "el reintento");
    assert(firmaLinks(posts.body[1].links) === firmaLinks(posts.body[0].links), "el reintento cambió los enlaces: " + firmaLinks(posts.body[1].links) + " vs " + firmaLinks(posts.body[0].links));
    assert(new Set(d.links.map((l) => l.entity)).size === d.links.length && !d.links.some((l) => l.entity === "sensor/Luz clima_bh1750_23" || l.role), "el reintento duplicó, restauró la luz o puso un rol");
  }));

  await test("alta sensor: un equipo con salidas no se confirma solo ni asigna roles", () => conCatalogo(sensorNuevo({id: "pot", name: "pot", kind: "potencia", silent: false, seen: ["sensor/CO2", "switch/Bomba"], units: {"sensor/CO2": "ppm"}}), async (d, posts) => {
    const card = tarjeta(d.id);
    assert(!$("[data-resumen-capacidades]", card), "un equipo con salidas ofrece el alta sólo sensor");
    await clic($$("button", card).find((b) => /^(Dar de alta|Registrar)/.test(b.textContent)));
    await until(() => posts.body?.length === 1, "el alta con salida");
    assert(firmaLinks(posts.body[0].links) === JSON.stringify([["sensor/CO2", d.id + "/co2", "", ""]]), "asignó la salida: " + firmaLinks(posts.body[0].links));
    assert(posts.every((x) => x === "/cp/api/devices/confirm"), "creó un controlador");
  }));

  const releGenerico = () => ({id: "tas", name: "enchufe", label: "", host: "192.0.2.8", port: 80, driver: "tasmota",
    status: "new", kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1,
    seen: ["POWER", "POWER2", "Puerta"], units: {}, links: [], settings: []});
  const contextoSalidas = {state: {outputs: [], sensors: []}, rules: [], keys: [], virtuals: [],
    programs: [{zone: 1, enabled: false}, {zone: 2, enabled: true}],
    controllers: [{id: "hr", name: "Humedad", enabled: true, variable: "rh", outputs: [{role: "extractor", direction: "lowers"}]}],
    devices: [{id: "clima", status: "confirmed", driver: "esphome", links: [], host: "192.0.2.10", port: 80}]};

  await test("alta salidas: se eligen funciones, se revisa y Guardar salidas manda todo", async () => {
    const posts = [];
    const f0 = window.fetch;
    window.fetch = (u, o = {}) => {
      if (!o.method || o.method === "GET") return f0(u, o);
      posts.push({path: String(u), method: o.method, body: o.body});
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    let card, editada;
    try {
      card = deviceCard(releGenerico(), {prime_s: []}, () => {}, contextoSalidas);
      document.body.append(card);
      const configurar = $("[data-configurar-salidas]", card);
      assert(configurar, "la tarjeta no ofrece Configurar salidas");
      await clic(configurar);
      const editor = $("[data-editor-salidas]", card);
      assert(editor && !editor.hidden, "Configurar salidas no abrió el editor");
      const pregunta = $("[data-pregunta-familia]", editor);
      assert(pregunta && !pregunta.hidden, "un equipo sin familia no pregunta cuál es");
      const antes = posts.length;
      await clic($('[data-familia="potencia"]', editor));
      assert(posts.length === antes, "elegir la familia hizo un pedido");
      const salidas = $$("[data-salida]", editor);
      assert(salidas.length === 2 && salidas.every((s) => s.value === ""), "una salida vino con función: " + salidas.map((s) => s.dataset.salida + "=" + s.value).join(","));
      assert(!salidas.some((s) => s.dataset.salida === "Puerta"), "lo desconocido entró al editor de salidas");
      const manual = $$("[data-key-entity]", card).find((el) => el.dataset.keyEntity === "Puerta");
      assert(manual && campo(manual, "Nombre de la señal"), "lo desconocido no conserva la clave manual");
      const power = salidas.find((s) => s.dataset.salida === "POWER"), power2 = salidas.find((s) => s.dataset.salida === "POWER2");
      assert(power && power2, "faltan las filas POWER o POWER2");
      await elegir(power, "extractor");
      await elegir(power2, "@sin_funcion");
      assert(power.value === "extractor" && power2.value === "@sin_funcion", "la elección no quedó en el select: " + power.value + " / " + power2.value);
      assert(posts.length === antes, "elegir las funciones hizo un pedido");
      const revisar = $("[data-revisar]", editor);
      assert(revisar && !revisar.disabled, "Revisar sigue apagado con todas las salidas elegidas");
      await clic(revisar);
      const bloque1 = $('[data-revisar-salida="POWER"]', editor), bloque2 = $('[data-revisar-salida="POWER2"]', editor);
      assert(bloque1 && bloque1.textContent.includes(power.options[power.selectedIndex].textContent), "la revisión no muestra la función de POWER: " + (bloque1 && bloque1.textContent));
      assert(bloque2 && bloque2.textContent.includes(power2.options[power2.selectedIndex].textContent), "la revisión no muestra la función de POWER2: " + (bloque2 && bloque2.textContent));
      const guardar = $("[data-guardar-salidas]", editor);
      assert(guardar && !guardar.disabled, "Guardar salidas arranca apagado sin casillas pendientes");
      await clic(guardar);
      await until(() => posts.some((p) => p.method === "POST"), "no confirmó");
      const body = JSON.parse(posts.find((p) => p.method === "POST").body);
      const porEntidad = Object.fromEntries(body.links.map((l) => [l.entity, l]));
      assert(body.kind === "potencia", "kind: " + body.kind);
      assert(body.links.length === 2, "el guardado manda " + body.links.length + " enlaces, no los 2 de salida: " + JSON.stringify(body.links));
      assert(porEntidad.POWER && porEntidad.POWER.role === "extractor" && porEntidad.POWER.funcion === "extractor" && porEntidad.POWER.apagar_sin_dueno === true,
        "POWER: " + JSON.stringify(porEntidad.POWER));
      assert(porEntidad.POWER2 && porEntidad.POWER2.role === "" && porEntidad.POWER2.apagar_sin_dueno === false,
        "POWER2: " + JSON.stringify(porEntidad.POWER2));
      assert(!porEntidad.Puerta, "lo desconocido se enlazó solo");

      const luz = {id: "luz1", name: "luz1", label: "", host: "192.0.2.9", port: 80, driver: "esphome", status: "confirmed",
        kind: "potencia", user: "admin", auth: true, cp_node: false, silent: false, last_seen_age_s: 2, seen: ["light/Lampara"],
        units: {}, settings: [], links: [{entity: "light/Lampara", key: "luz1/luz", role: "luz", dimmable: false, apagar_sin_dueno: false, label: ""}]};
      editada = deviceCard(luz, {prime_s: []}, () => {}, contextoSalidas);
      document.body.append(editada);
      const configurarLuz = $("[data-configurar-salidas]", editada);
      assert(configurarLuz, "el equipo confirmado no ofrece Configurar salidas");
      await clic(configurarLuz);
      const preguntaLuz = $("[data-pregunta-familia]", editada);
      assert(preguntaLuz && preguntaLuz.hidden, "un equipo confirmado vuelve a pedir la familia");
      const lampara = $('[data-salida="light/Lampara"]', editada);
      assert(lampara && lampara.value === "luz", "la función guardada no se reabre: " + (lampara && lampara.value));
      const regulable = $("[data-regulable]", editada);
      assert(regulable && !regulable.checked, "Regulable reabre marcado con dimmable false");
      posts.length = 0;
      await clic($$("button", editada).find((b) => b.textContent === "Guardar equipo"));
      await until(() => posts.some((p) => p.method === "POST"), "no guardó la reedición");
      const otra = JSON.parse(posts.find((p) => p.method === "POST").body);
      assert(otra.password === "***" && otra.links[0].dimmable === false && otra.links[0].apagar_sin_dueno === false && otra.links[0].role === "luz",
        "reedición: " + JSON.stringify({password: otra.password, link: otra.links[0]}));
    } finally {
      card?.remove(); editada?.remove(); window.fetch = f0;
    }
  });

  await test("alta salidas: la válvula de CO₂ depende de un sensor de CO₂ confirmado", async () => {
    const f0 = window.fetch;
    const pedidos = [];
    window.fetch = (u, o = {}) => {
      if (!o.method || o.method === "GET") return f0(u, o);
      pedidos.push(o.method + " " + String(u));
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    const valvula = () => ({id: "gas1", name: "gas1", label: "", host: "192.0.2.11", port: 80, driver: "esphome", status: "confirmed",
      kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["switch/Valvula CO2"],
      units: {}, links: [], settings: [{entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120, min: 1, max: 3600}]});
    const sensorCo2 = (status) => ({id: "sala", name: "sala", label: "", host: "192.0.2.12", port: 80, driver: "esphome", status,
      kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["sensor/CO2 sala"],
      units: {}, settings: [], links: [{entity: "sensor/CO2 sala", key: "sala/co2", role: "", label: ""}]});
    // El motivo «falta el sensor de CO₂» lo publica el master (role_reasons); acá va lo que publicaría.
    const abrirGas = async (devices) => {
      const confirmadoCo2 = devices.some((x) => x.status === "confirmed" && (x.links || []).some((l) => /\/co2$/.test(l.key)));
      const d = {...valvula(), ...(confirmadoCo2 ? {} : {role_reasons: {"switch/Valvula CO2": {co2_valvula: "co2_sensor"}}})};
      const card = deviceCard(d, {prime_s: []}, () => {}, {...contextoSalidas, devices});
      document.body.append(card);
      const configurar = $("[data-configurar-salidas]", card);
      assert(configurar, "la válvula no ofrece Configurar salidas");
      await clic(configurar);
      await clic($('[data-familia="potencia"]', card));
      return card;
    };
    const opcion = (card) => $('[data-salida="switch/Valvula CO2"] option[value="co2_valvula"]', card);
    const motivo = (card) => $('[data-editor-fila="switch/Valvula CO2"]', card).textContent;
    const falta = /Falta un sensor de CO₂ en la sala/;
    let sinSensor, propuesta, confirmado;
    try {
      sinSensor = await abrirGas(contextoSalidas.devices);
      assert(opcion(sinSensor) && opcion(sinSensor).disabled, "sin sensor de CO₂ confirmado la válvula se ofrece");
      assert(falta.test(motivo(sinSensor)), "sin sensor no dice por qué: " + motivo(sinSensor));

      propuesta = await abrirGas([...contextoSalidas.devices, sensorCo2("new")]);
      assert(opcion(propuesta) && opcion(propuesta).disabled, "una propuesta de sensor de CO₂ (status new) habilita la válvula");

      confirmado = await abrirGas([...contextoSalidas.devices, sensorCo2("confirmed")]);
      assert(opcion(confirmado) && !opcion(confirmado).disabled, "con un sensor de CO₂ confirmado la válvula no se ofrece");
      assert(!falta.test(motivo(confirmado)), "con sensor confirmado sigue diciendo que falta: " + motivo(confirmado));
      const sel = $('[data-salida="switch/Valvula CO2"]', confirmado);
      const antes = pedidos.length;
      await elegir(sel, "co2_valvula");
      assert(sel.value === "co2_valvula", "la válvula no quedó elegida: " + sel.value);
      assert(pedidos.length === antes, "elegir la válvula hizo un pedido: " + pedidos.slice(antes).join(", "));
    } finally {
      sinSensor?.remove(); propuesta?.remove(); confirmado?.remove(); window.fetch = f0;
    }
  });

  // ---- Salidas puras (comun-base.js): clasificación, roles, enlaces y reapertura. Sin DOM ni fetch. ----
  await test("salidas puras: tipoFilaSalida clasifica cada salida y deja fuera ajustes, números y no salidas", () => {
    const igual = (got, want, what) => assert(got === want, what + ": " + JSON.stringify(got));
    const ajustes = new Set(["switch/Ajuste"]);
    igual(tipoFilaSalida("switch/Valvula CO2", "esphome", ajustes), "gas", "Valvula CO2");
    igual(tipoFilaSalida("switch/Lámparas", "esphome", ajustes), "lamparas", "switch/Lámparas");
    igual(tipoFilaSalida("switch/Luces", "esphome", ajustes), "luz", "switch/Luces");
    igual(tipoFilaSalida("light/Luces dim", "esphome", ajustes), "luz", "light/ es luz");
    igual(tipoFilaSalida("light/Lámparas", "esphome", ajustes), "luz", "light/Lámparas sigue siendo luz");
    igual(tipoFilaSalida("switch/Salida 12", "esphome", ajustes), "comun", "switch comun");
    igual(tipoFilaSalida("fan/Extractor", "esphome", ajustes), "comun", "fan es comun");
    igual(tipoFilaSalida("climate/Aire", "esphome", ajustes), "comun", "climate es comun");
    igual(tipoFilaSalida("POWER1", "tasmota", ajustes), "comun", "POWER1 de tasmota es salida");
    igual(tipoFilaSalida("switch/Ajuste", "esphome", ajustes), null, "ajuste no es fila");
    igual(tipoFilaSalida("number/Umbral", "esphome", ajustes), null, "number/ no es fila");
    igual(tipoFilaSalida("sensor/CO2", "esphome", ajustes), null, "sensor no es salida");
    igual(tipoFilaSalida("switch/Salida 12", "tasmota", ajustes), null, "switch/ no es salida en tasmota");
  });

  await test("salidas puras: rolesSalida da los roles de cada familia y fila, y nunca luz_sensor, flujo ni co2", () => {
    const igual = (got, want, what) => assert(JSON.stringify(got) === JSON.stringify(want), what + ": " + JSON.stringify(got));
    // Aire ya no va en una salida del Potencia: va sólo en un equipo Aire por IR.
    igual(rolesSalida("potencia", "comun"), ["luz", "deshumidificador", "humidificador", "calefactor", "extractor", "ventilador", "otro"], "potencia comun");
    igual(rolesSalida("potencia", "luz"), ["luz", "otro"], "potencia luz");
    igual(rolesSalida("potencia", "gas"), ["co2_valvula"], "potencia gas");
    igual(rolesSalida("potencia", "lamparas"), [], "potencia lamparas");
    igual(rolesSalida("riego", "comun"), ["bomba", "zona1", "zona2", "zona3", "zona4", "zona5", "zona6", "zona7", "zona8", "otro"], "riego comun");
    igual(rolesSalida("riego", "luz"), [], "riego luz");
    igual(rolesSalida("riego", "gas"), [], "riego gas");
    igual(rolesSalida("riego", "lamparas"), [], "riego lamparas");
    igual(rolesSalida(null, "comun"), [], "familia null");
    igual(rolesSalida("sensor", "comun"), [], "familia ajena");
    rolesSalida("potencia", "luz").push("aire");
    igual(rolesSalida("potencia", "luz"), ["luz", "otro"], "devuelve una copia nueva");
  });

  await test("salidas puras: especialesFila da @no_uso, @sin_funcion y @alimentacion según la fila", () => {
    const igual = (got, want, what) => assert(JSON.stringify(got) === JSON.stringify(want), what + ": " + JSON.stringify(got));
    igual(especialesFila("comun"), ["@no_uso", "@sin_funcion"], "comun");
    igual(especialesFila("luz"), ["@no_uso", "@sin_funcion"], "luz");
    igual(especialesFila("gas"), ["@no_uso"], "gas");
    igual(especialesFila("lamparas"), ["@alimentacion", "@no_uso"], "lamparas");
    igual(especialesFila(null), [], "sin fila");
  });

  await test("salidas puras: slugEntidad saca lo de después del / en minúsculas, sin acentos ni separadores repetidos", () => {
    const igual = (got, want, what) => assert(got === want, what + ": " + JSON.stringify(got));
    igual(slugEntidad("switch/Lámparas"), "lamparas", "Lámparas");
    igual(slugEntidad("light/Luces dim"), "luces_dim", "Luces dim");
    igual(slugEntidad("switch/Salida 12"), "salida_12", "Salida 12");
    igual(slugEntidad("switch/Valvula CO2"), "valvula_co2", "Valvula CO2");
    igual(slugEntidad("switch/  Ñandú -- x  "), "nandu_x", "acentos, espacios y guiones");
    igual(slugEntidad("switch/__a//b__"), "a_b", "separadores repetidos y en los bordes");
    igual(slugEntidad("Sin barra"), "sin_barra", "sin barra usa todo el texto");
  });

  await test("salidas puras: enlaceSalida arma el enlace de cada función y conserva lo previo del mismo rol", () => {
    const canon = (o) => JSON.stringify(Object.fromEntries(Object.keys(o).sort().map((k) => [k, o[k]])));
    const igual = (got, want, what) => assert(canon(got) === canon(want), what + ": " + canon(got));
    igual(enlaceSalida("clima4", "switch/Salida 3", "extractor", null),
      {entity: "switch/Salida 3", key: "clima4/salida_3", role: "extractor", funcion: "extractor", apagar_sin_dueno: true}, "rol nuevo");
    igual(enlaceSalida("clima4", "switch/Salida 3", "@no_uso", null),
      {entity: "switch/Salida 3", key: "clima4/salida_3", role: "", apagar_sin_dueno: true, no_use: true}, "no uso");
    igual(enlaceSalida("clima4", "switch/Salida 3", "", null),
      {entity: "switch/Salida 3", key: "clima4/salida_3", role: "", apagar_sin_dueno: true}, "valor vacío es no uso");
    igual(enlaceSalida("clima4", "light/Luces dim", "@sin_funcion", {role: "luz", apagar_sin_dueno: true}),
      {entity: "light/Luces dim", key: "clima4/luces_dim", role: "", apagar_sin_dueno: false}, "sin función ignora el rol previo");
    igual(enlaceSalida("clima4", "switch/Lámparas", "@alimentacion", null),
      {entity: "switch/Lámparas", key: "clima4/lamparas", role: "", apagar_sin_dueno: false}, "alimentación");
    igual(enlaceSalida("otro", "switch/Salida 3", "extractor", {key: "clave/vieja", role: "extractor", apagar_sin_dueno: false, label: "Ventilador", dimmable: true}),
      {entity: "switch/Salida 3", key: "clave/vieja", role: "extractor", funcion: "extractor", apagar_sin_dueno: false, label: "Ventilador", dimmable: true}, "mismo rol conserva clave, apagar, rótulo y regulable");
    igual(enlaceSalida("c", "switch/Salida 3", "aire", {key: "k", role: "extractor", apagar_sin_dueno: false}),
      {entity: "switch/Salida 3", key: "k", role: "aire", funcion: "aire", apagar_sin_dueno: true}, "rol cambiado vuelve a apagar sin dueño");
    igual(enlaceSalida("c", "switch/Salida 3", "aire", {key: "k", role: "aire"}),
      {entity: "switch/Salida 3", key: "k", role: "aire", funcion: "aire", apagar_sin_dueno: true}, "apagar ausente cuenta como true");
    igual(enlaceSalida("c", "switch/Salida 3", "aire", {key: "", role: "aire", apagar_sin_dueno: false}),
      {entity: "switch/Salida 3", key: "c/salida_3", role: "aire", funcion: "aire", apagar_sin_dueno: false}, "clave vacía se arma de nuevo");
    igual(enlaceSalida("c", "light/Luces dim", "luz", null, true),
      {entity: "light/Luces dim", key: "c/luces_dim", role: "luz", funcion: "luz", apagar_sin_dueno: true, dimmable: true}, "regulable true");
    igual(enlaceSalida("c", "light/Luces dim", "luz", {key: "k", dimmable: true, label: "Luz"}, false),
      {entity: "light/Luces dim", key: "k", role: "luz", funcion: "luz", apagar_sin_dueno: true, label: "Luz", dimmable: false}, "regulable false pisa el dimmable previo");
    igual(enlaceSalida("c", "light/Luces dim", "luz", {key: "k", dimmable: true}, "si"),
      {entity: "light/Luces dim", key: "k", role: "luz", funcion: "luz", apagar_sin_dueno: true, dimmable: true}, "regulable no booleano no se aplica");
  });

  await test("salidas puras: valorReabrir devuelve la opción que la fila admite y deja vacío lo que no admite", () => {
    const canon = (o) => JSON.stringify(Object.fromEntries(Object.keys(o).sort().map((k) => [k, o[k]])));
    const igual = (got, want, what) => assert(canon(got) === canon(want), what + ": " + canon(got));
    igual(valorReabrir(null, "potencia", "comun"), {valor: ""}, "sin enlace");
    igual(valorReabrir(undefined, "potencia", "comun"), {valor: ""}, "sin enlace undefined");
    igual(valorReabrir({role: "extractor"}, "potencia", "comun"), {valor: "extractor"}, "rol permitido");
    igual(valorReabrir({role: "luz"}, "potencia", "luz"), {valor: "luz"}, "luz en fila luz");
    igual(valorReabrir({role: "zona3"}, "riego", "comun"), {valor: "zona3"}, "zona de riego");
    igual(valorReabrir({role: "co2"}, "potencia", "gas"), {valor: "co2_valvula"}, "alias co2 en gas");
    igual(valorReabrir({role: "co2_valvula"}, "potencia", "gas"), {valor: "co2_valvula"}, "co2_valvula en gas");
    igual(valorReabrir({role: "co2"}, "potencia", "comun"), {valor: "", antes: "co2"}, "co2 fuera de gas no es rol");
    igual(valorReabrir({role: "luz_sensor"}, "potencia", "comun"), {valor: "", antes: "luz_sensor"}, "luz_sensor no admitido");
    igual(valorReabrir({role: "zona1"}, "potencia", "comun"), {valor: "", antes: "zona1"}, "zona en potencia no admitida");
    igual(valorReabrir({role: "aire"}, "potencia", "lamparas"), {valor: "", antes: "aire"}, "rol en lamparas no admitido");
    igual(valorReabrir({role: "luz"}, "riego", "luz"), {valor: "", antes: "luz"}, "riego en fila luz no admite roles");
    igual(valorReabrir({role: "co2"}, "riego", "gas"), {valor: "", antes: "co2"}, "alias co2 no sale en riego");
    igual(valorReabrir({role: "", apagar_sin_dueno: true}, "potencia", "gas"), {valor: "@no_uso"}, "no uso en gas");
    igual(valorReabrir({role: ""}, "potencia", "lamparas"), {valor: "@no_uso"}, "apagar ausente cuenta como no uso");
    igual(valorReabrir({role: "", apagar_sin_dueno: false}, "potencia", "comun"), {valor: "@sin_funcion"}, "sin función en comun");
    igual(valorReabrir({role: "", apagar_sin_dueno: false}, "potencia", "luz"), {valor: "@sin_funcion"}, "sin función en luz");
    igual(valorReabrir({role: "", apagar_sin_dueno: false}, "potencia", "lamparas"), {valor: "@alimentacion"}, "alimentación en lamparas");
    const gas = valorReabrir({role: "", apagar_sin_dueno: false}, "potencia", "gas");
    assert(gas.valor === "" && typeof gas.motivo === "string" && gas.motivo.length > 0 && !("antes" in gas), "sin función en gas: " + JSON.stringify(gas));
  });

  // «Potencia» es un ESPHome con switch/Salida N NC; la línea del contacto reemplaza al aviso NC.
  await test("salidas puras: Potencia sale del ajuste NC, no del nombre; canalDe lee el borne", () => {
    const eq = (driver, settings, name = "x") => ({driver, name, settings});
    assert(esPotencia(eq("esphome", [{entity: "switch/Salida 8 NC", value: 0}])) === true, "ESPHome con NC");
    assert(esPotencia(eq("esphome", [], "potencia")) === false, "el nombre no la hace Potencia");
    assert(esPotencia(eq("tasmota", [{entity: "switch/Salida 8 NC", value: 1}])) === false, "sólo ESPHome");
    assert(canalDe("switch/Salida 12") === 12 && canalDe("switch/Salida 8 NC") === null && canalDe("switch/Lámparas") === null, "canalDe");
  });

  await test("salidas puras: familiaDe sale del firmware y, si no hay, del kind de un equipo ya confirmado", () => {
    const igual = (got, want, what) => assert(got === want, what + ": " + JSON.stringify(got));
    igual(familiaDe({firmware: {project: "canopilot.potencia"}, status: "confirmed", kind: "otra"}), "potencia", "firmware potencia gana al kind");
    igual(familiaDe({firmware: {project: "canopilot.riego"}, status: "new", kind: "potencia"}), "riego", "firmware riego en alta");
    igual(familiaDe({firmware: {project: "otro"}, status: "confirmed", kind: "riego"}), "riego", "proyecto ajeno cae al kind");
    igual(familiaDe({kind: "Riego", status: "confirmed"}), "riego", "kind en mayúscula");
    igual(familiaDe({kind: "Potencia", status: "confirmed"}), "potencia", "kind potencia");
    igual(familiaDe({kind: "riego", status: "new"}), null, "alta sin firmware no toma el kind");
    igual(familiaDe({kind: "sensor", status: "confirmed"}), null, "kind ajeno");
    igual(familiaDe({status: "confirmed"}), null, "sin kind");
    igual(familiaDe(null), null, "sin equipo");
  });

  // ---- alta v10 (W4b1): Configurar salidas con el inventario real de WROOM, S3 y Riego ----
  const v10Iguales = (a, b) => JSON.stringify([...a].sort()) === JSON.stringify([...b].sort());
  const v10Opciones = (sel) => [...sel.options].map((o) => o.value);
  const v10Visible = (el) => !!el && !el.hidden && getComputedStyle(el).display !== "none";
  // Llena las filas en blanco con roles que no se repitan (un rol repetido son duplicados y bloquean Revisar).
  const v10Llenar = async (editor) => {
    const filas = v10Filas(editor).map((f) => f.querySelector("select"));
    const usados = new Set(filas.map((s) => s.value).filter((v) => v && v[0] !== "@"));
    for (const s of filas) {
      if (s.value) continue;
      const op = [...s.options].find((o) => o.value && o.value !== "otro" && !o.disabled && (o.value[0] === "@" || !usados.has(o.value)));
      await elegir(s, op.value);
      if (op.value[0] !== "@") usados.add(op.value);
    }
  };
  const v10Filas = (editor) => $$("[data-editor-fila]", editor);
  const v10Sel = (card, entity) => $(`[data-salida="${entity}"]`, card);
  // Inventario WROOM anterior (compatibilidad): salidas 5,6,8,9,10,11,12; switch Luces (internal, el REST lo expone); Lámparas; Valvula CO2; light Luces dim.
  const v10SeenWroom = ["switch/Salida 5", "switch/Salida 6", "switch/Salida 8", "switch/Salida 9", "switch/Salida 10", "switch/Salida 11", "switch/Salida 12",
    "switch/Luces", "switch/Lámparas", "switch/Valvula CO2", "light/Luces dim", "switch/Escalonar lámparas",
    "switch/Invertir puerta", "switch/Puerta corta CO2", "binary_sensor/Puerta", "sensor/CO2 valvula ultima hora"];
  const v10SettingsWroom = [
    {entity: "switch/Salida 8 NC", name: "Salida 8 NC", kind: "switch", value: 1},
    {entity: "switch/Escalonar lámparas", name: "Escalonar lámparas", kind: "switch", value: false},
    {entity: "switch/Invertir puerta", name: "Invertir puerta", kind: "switch", value: false},
    {entity: "switch/Puerta corta CO2", name: "Puerta corta CO2", kind: "switch", value: false},
    {entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120, min: 1, max: 3600},
    {entity: "number/Rampa luces", name: "Rampa luces", kind: "number", value: 5, min: 0, max: 60},
    {entity: "number/Espera entre lámparas", name: "Espera entre lámparas", kind: "number", value: 2, min: 0, max: 60}];
  // Inventario S3 anterior (compatibilidad): salidas 6 y 8, sin Salida 12 ni light.
  const v10SeenS3 = ["switch/Luces", "switch/Lámparas", "switch/Valvula CO2", "switch/Salida 6", "switch/Salida 8", "switch/Escalonar lámparas", "sensor/CO2 valvula ultima hora"];
  const v10SettingsS3 = [
    {entity: "switch/Escalonar lámparas", name: "Escalonar lámparas", kind: "switch", value: false},
    {entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120, min: 1, max: 3600},
    {entity: "number/Espera entre lámparas", name: "Espera entre lámparas", kind: "number", value: 2, min: 0, max: 60}];
  const v10Potencia = (extra) => ({id: "potencia1", name: "potencia1", label: "", host: "192.0.2.20", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "admin", auth: true, cp_node: false, silent: false, last_seen_age_s: 2, seen: [], units: {}, settings: [], links: [], ...extra});
  const v10Riego = () => ({id: "riego1", name: "riego1", label: "", host: "192.0.2.21", port: 80, driver: "esphome", status: "confirmed",
    kind: "riego", user: "admin", auth: true, cp_node: false, silent: false, last_seen_age_s: 2,
    seen: ["switch/Bomba", "switch/Zona 1", "switch/Zona 2", "switch/Zona 3", "switch/Zona 4", "switch/Zona 5", "switch/Zona 6", "switch/Flotantes instalados"],
    units: {}, settings: [{entity: "switch/Flotantes instalados", name: "Flotantes instalados", kind: "switch", value: false}], links: []});
  const v10Sensor = (status) => ({id: "sala10", name: "sala10", label: "", host: "192.0.2.22", port: 80, driver: "esphome", status,
    kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["sensor/CO2 sala"], units: {}, settings: [],
    links: [{entity: "sensor/CO2 sala", key: "sala10/co2", role: "", label: ""}]});
  const v10Contexto = (...extra) => ({...contextoSalidas, devices: [...contextoSalidas.devices, ...extra]});
  const v10Lux = (extra = {}) => ({...v10Sensor("confirmed"), room: "Sala",
    seen: ["sensor/Luz BH1750"], links: [{entity: "sensor/Luz BH1750", key: "sala10/bh1750_23/lux", role: "", label: ""}], ...extra});
  const v10Abrir = async (d, contexto) => {
    const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, contexto);
    document.body.append(card);
    await clic($("[data-configurar-salidas]", card));
    const editor = $("[data-editor-salidas]", card);
    assert(editor, "Configurar salidas no encontró el editor de " + d.id);
    return {card, editor};
  };

  await test("alta salidas: alimentacion exige sensor lux confirmado y conserva la previa", async () => {
    const tarjetas = [];
    const falta = "Falta un sensor de luz en la sala";
    const casos = [
      [[], false, false],
      [[v10Lux({status: "new"})], false, false],
      [[v10Lux({room: "otro"})], false, false],
      [[v10Lux({room: ""})], false, false],
      [[v10Lux({links: [{entity: "switch/Luz", key: "sala10/lux"}]})], false, false],
      [[v10Lux({links: [{entity: "binary_sensor/Luz", key: "sala10/lux"}]})], false, false],
      [[v10Lux({links: [{entity: "sensor/BH1750", key: "sala10/temp"}]})], false, false],
      [[v10Lux()], true, false],
      [[v10Lux({links: [{entity: "sensor/Luz", key: "sala10/lux", role: ""}]})], true, false],
      [[v10Lux({driver: "zigbee2mqtt", links: [{entity: "illuminance", key: "sala10/lux"}],
        exposes: [{property: "illuminance", type: "numeric", output: false}]})], true, false],
      [[v10Lux({driver: "zigbee2mqtt", links: [{entity: "state", key: "sala10/lux"}],
        exposes: [{property: "state", type: "binary", output: false}]})], false, false],
      [[v10Lux({driver: "zigbee2mqtt", links: [{entity: "brightness", key: "sala10/lux"}],
        exposes: [{property: "brightness", type: "numeric", output: true}]})], false, false],
      [[], true, true]
    ];
    try {
      for (const [devices, habilitada, previa] of casos) {
        // Qué sensor cuenta lo decide el master (test_admitted_roles.cpp); la web sigue a role_reasons.
        const d = v10Potencia({seen: ["switch/Lámparas", "light/Luces dim"],
          links: previa ? [{entity: "switch/Lámparas", key: "potencia1/lamparas", role: "", apagar_sin_dueno: false}] : [],
          ...(habilitada ? {} : {role_reasons: {"switch/Lámparas": {"": "light_sensor"}}})});
        const card = deviceCard(d, {id: "Sala", prime_s: []}, () => {}, v10Contexto(...devices));
        document.body.append(card); tarjetas.push(card);
        await clic($('[data-configurar-salidas]', card));
        const sel = v10Sel(card, "switch/Lámparas");
        const op = [...sel.options].find((o) => o.value === "@alimentacion");
        const nota = $('[data-editor-fila="switch/Lámparas"]', card).textContent;
        assert(op && op.disabled === !habilitada, "opcion incorrecta: " + JSON.stringify([devices, previa]));
        assert(nota.includes(falta) === !habilitada, "motivo incorrecto: " + nota);
        if (previa) assert(sel.value === "@alimentacion", "no conserva la alimentacion previa");
        // El bloque Luz de la Potencia se prueba en 167-equipos-potencia.js.
      }
    } finally { tarjetas.forEach((t) => t.remove()); }
  });

  await test("alta: las filas comunes sólo ofrecen funciones de su familia", async () => {
    const tarjetas = [];
    try {
      const pot = await v10Abrir(v10Potencia({seen: v10SeenWroom, settings: v10SettingsWroom}), v10Contexto());
      tarjetas.push(pot.card);
      const comunes = v10Filas(pot.editor).map((f) => f.querySelector("select")).filter((s) => s.dataset.salida.startsWith("switch/Salida "));
      assert(comunes.length === 7, "las salidas comunes del WROOM no son 7: " + comunes.length);
      // Sin Aire: va sólo en un equipo Aire por IR.
      const esperadas = ["", "luz", "deshumidificador", "humidificador", "calefactor", "extractor", "ventilador", "otro", "@no_uso", "@sin_funcion"];
      for (const s of comunes) assert(v10Iguales(v10Opciones(s), esperadas), s.dataset.salida + " ofrece " + v10Opciones(s).join(","));

      const rie = await v10Abrir(v10Riego(), v10Contexto());
      tarjetas.push(rie.card);
      const filasR = v10Filas(rie.editor).map((f) => f.querySelector("select"));
      assert(filasR.length === 7, "las filas de Riego no son 7: " + filasR.map((s) => s.dataset.salida).join(", "));
      const clima = ["luz", "luz_sensor", "co2_valvula", "deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador", "flujo"];
      for (const s of filasR) {
        const malos = v10Opciones(s).filter((v) => clima.includes(v));
        assert(!malos.length, "Riego " + s.dataset.salida + " ofrece " + malos.join(","));
      }
      assert(v10Opciones(v10Sel(rie.card, "switch/Bomba")).includes("bomba"), "Bomba no ofrece el rol bomba");
      assert(v10Opciones(v10Sel(rie.card, "switch/Zona 6")).includes("zona6"), "Zona 6 no ofrece el rol zona6");
    } finally {
      tarjetas.forEach((t) => t.remove());
    }
  });

  await test("alta: WROOM y S3 listan sus salidas reales, sin config ni sensores", async () => {
    const tarjetas = [];
    try {
      const w = await v10Abrir(v10Potencia({seen: v10SeenWroom, settings: v10SettingsWroom}), v10Contexto());
      tarjetas.push(w.card);
      const esperadasW = ["light/Luces dim", "switch/Lámparas", "switch/Luces", "switch/Salida 5", "switch/Salida 6", "switch/Salida 8", "switch/Salida 9",
        "switch/Salida 10", "switch/Salida 11", "switch/Salida 12", "switch/Valvula CO2"];
      const listaW = v10Filas(w.editor).map((f) => f.dataset.editorFila);
      assert(v10Iguales(listaW, esperadasW), "filas del WROOM: " + listaW.length + " → " + listaW.join(", "));
      assert(v10Filas(w.editor).every((f) => f.querySelector("select").value === ""), "alguna fila del WROOM no arranca en Elegí…");
      const ops = (card, e) => v10Opciones(v10Sel(card, e));
      assert(v10Iguales(ops(w.card, "switch/Valvula CO2"), ["", "co2_valvula", "@no_uso"]), "Valvula CO2 ofrece " + ops(w.card, "switch/Valvula CO2").join(","));
      assert(v10Iguales(ops(w.card, "switch/Luces"), ["", "luz", "otro", "@no_uso", "@sin_funcion"]), "switch/Luces ofrece " + ops(w.card, "switch/Luces").join(","));
      assert(v10Iguales(ops(w.card, "switch/Lámparas"), ["", "@alimentacion", "@no_uso"]), "Lámparas ofrece " + ops(w.card, "switch/Lámparas").join(","));
      assert(v10Iguales(ops(w.card, "light/Luces dim"), ["", "luz", "otro", "@no_uso", "@sin_funcion"]), "light/Luces dim ofrece " + ops(w.card, "light/Luces dim").join(","));

      const s3 = await v10Abrir(v10Potencia({id: "potencia-s3", seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto());
      tarjetas.push(s3.card);
      const listaS = v10Filas(s3.editor).map((f) => f.dataset.editorFila);
      const esperadasS = ["switch/Lámparas", "switch/Luces", "switch/Salida 6", "switch/Salida 8", "switch/Valvula CO2"];
      assert(v10Iguales(listaS, esperadasS), "filas del S3: " + listaS.length + " → " + listaS.join(", "));
      assert(v10Iguales(v10Opciones(v10Sel(s3.card, "switch/Luces")), ["", "luz", "otro", "@no_uso", "@sin_funcion"]), "S3 switch/Luces ofrece " + v10Opciones(v10Sel(s3.card, "switch/Luces")).join(","));
    } finally {
      tarjetas.forEach((t) => t.remove());
    }
  });

  await test("alta: equipo nuevo sin firmware pide la familia; la válvula espera el tope y una llegada tardía no toca lo elegido", async () => {
    const tarjetas = [];
    try {
      const sinTope = v10SettingsWroom.filter((s) => s.entity !== "number/CO2 tope por hora");
      const n = await v10Abrir(v10Potencia({id: "nuevo10", name: "nuevo10", status: "new", kind: "", seen: v10SeenWroom, settings: sinTope}), v10Contexto(v10Sensor("confirmed")));
      tarjetas.push(n.card);
      const pregunta = $("[data-pregunta-familia]", n.editor);
      assert(v10Visible(pregunta), "un equipo nuevo sin firmware no pregunta ¿Qué equipo es?");
      assert(v10Filas(n.editor).length === 0, "un equipo sin familia muestra filas antes de elegirla");
      await clic($('[data-familia="potencia"]', n.editor));
      const valvula = v10Sel(n.card, "switch/Valvula CO2");
      const opV = () => [...valvula.options].find((o) => o.value === "co2_valvula");
      const motivo = () => $('[data-editor-fila="switch/Valvula CO2"]', n.card).textContent;
      assert(opV() && opV().disabled, "sin tope la válvula se ofrece");
      assert(/Esperando los ajustes de protección del equipo/.test(motivo()), "sin tope no dice por qué: " + motivo());
      assert(!v10Opciones(valvula).some((v) => v === "ventilador" || v === "calefactor"), "la fila de la válvula ofrece ventilador o calefactor: " + v10Opciones(valvula).join(","));
      const sel5 = v10Sel(n.card, "switch/Salida 5");
      await elegir(sel5, "extractor");
      const antesOps = v10Opciones(sel5);

      // Llegada tardía: el tope llega en un sondeo; pintarEquipos llama tarjeta._capacidades sobre el mismo nodo.
      n.card._capacidades({seen: v10SeenWroom, settings: v10SettingsWroom});
      assert(v10Sel(n.card, "switch/Valvula CO2") === valvula, "la llegada del tope reconstruyó el select de la válvula");
      assert(opV() && !opV().disabled, "con el tope la válvula sigue deshabilitada: " + motivo());
      assert(!/Esperando/.test(motivo()), "con el tope sigue diciendo Esperando: " + motivo());
      assert(v10Sel(n.card, "switch/Salida 5") === sel5 && sel5.value === "extractor", "la llegada del tope tocó Salida 5: " + sel5.value);
      assert(v10Iguales(v10Opciones(sel5), antesOps), "la llegada del tope cambió las opciones de Salida 5");
      assert(valvula.value === "", "la llegada del tope eligió la válvula sola: " + valvula.value);

      // Salida tardía: aparece en Elegí…; las demás conservan nodo y valor.
      n.card._capacidades({seen: [...v10SeenWroom, "switch/Salida 7"], settings: v10SettingsWroom});
      const sel7 = v10Sel(n.card, "switch/Salida 7");
      assert(sel7 && sel7.value === "", "la salida tardía no apareció en Elegí…");
      assert(v10Sel(n.card, "switch/Salida 5") === sel5 && sel5.value === "extractor", "la salida tardía tocó Salida 5");
      assert(v10Sel(n.card, "switch/Valvula CO2") === valvula, "la salida tardía reconstruyó la válvula");
    } finally {
      tarjetas.forEach((t) => t.remove());
    }
  });

  await test("alta: Ventilación en Salida 8 pasa a Salida 12 con «Quitarla de Salida 8» y el payload separa las dos", async () => {
    const posts = [];
    const f0 = window.fetch;
    window.fetch = (u, o = {}) => {
      if (!o.method || o.method === "GET") return f0(u, o);
      posts.push({path: String(u), method: o.method, body: o.body});
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    let card;
    try {
      const abierto = await v10Abrir(v10Potencia({seen: ["switch/Salida 8", "switch/Salida 12"], settings: [], links: [
        {entity: "switch/Salida 8", key: "potencia1/salida_8", role: "ventilador", label: "", dimmable: false, apagar_sin_dueno: true}]}), v10Contexto());
      card = abierto.card;
      const sel8 = v10Sel(card, "switch/Salida 8"), sel12 = v10Sel(card, "switch/Salida 12");
      assert(sel8.value === "ventilador", "Salida 8 no reabre Ventilación: " + sel8.value);
      await elegir(sel12, "ventilador");
      const fila12 = $('[data-editor-fila="switch/Salida 12"]', card);
      // El rol repetido se nombra igual que en Estado; el canal queda como desambiguador.
      const quitar = $$("button", card).find((b) => b.textContent === "Quitarla de Ventilador · Salida 8");
      assert(quitar, "Salida 12 no ofrece quitar el ventilador de Salida 8: " + fila12.textContent);
      await clic(quitar); await clic(quitar);
      assert(sel8.value === "@sin_funcion", "Quitarla no dejó Salida 8 en Sin función: " + sel8.value);
      assert(sel12.value === "ventilador", "Quitarla tocó Salida 12: " + sel12.value);
      await clic($("[data-revisar]", card));
      await clic($("[data-guardar-salidas]", card));
      await until(() => posts.some((p) => p.method === "POST"), "no confirmó");
      const body = JSON.parse(posts.find((p) => p.method === "POST").body);
      const por = Object.fromEntries(body.links.map((l) => [l.entity, l]));
      const s8 = por["switch/Salida 8"], s12 = por["switch/Salida 12"];
      assert(s8 && s8.role === "" && s8.apagar_sin_dueno === false && s8.key === "potencia1/salida_8", "Salida 8 en el payload: " + JSON.stringify(s8));
      assert(s12 && s12.role === "ventilador" && s12.apagar_sin_dueno === true && s12.key === "potencia1/salida_12", "Salida 12 en el payload: " + JSON.stringify(s12));
    } finally {
      card?.remove(); window.fetch = f0;
    }
  });

  await test("A3 quitar: Quitarla de una salida es danger y el primer toque no le saca el rol", async () => {
    let card;
    try {
      const abierto = await v10Abrir(v10Potencia({seen: ["switch/Salida 8", "switch/Salida 12"], settings: [], links: [
        {entity: "switch/Salida 8", key: "potencia1/salida_8", role: "ventilador", label: "", dimmable: false, apagar_sin_dueno: true}]}), v10Contexto());
      card = abierto.card;
      const sel8 = v10Sel(card, "switch/Salida 8"), sel12 = v10Sel(card, "switch/Salida 12");
      await elegir(sel12, "ventilador");
      const quitar = $$("button", card).find((b) => b.textContent === "Quitarla de Ventilador · Salida 8");
      assert(quitar && quitar.classList.contains("danger"), "Quitarla no es danger: " + (quitar && quitar.className));
      await clic(quitar);
      assert(sel8.value === "ventilador", "el primer toque ya le sacó el rol: " + sel8.value);
      assert(/^Confirmar: quitarla de ventilador · salida 8$/.test(quitar.textContent), "el primer toque no pide confirmación: " + quitar.textContent);
      await clic(quitar);
      assert(sel8.value === "@sin_funcion", "la confirmación no dejó Salida 8 en Sin función: " + sel8.value);
    } finally { card?.remove(); }
  });

  await test("alta: dos sondeos sin cambios dejan la misma tarjeta y el foco en Salida 5", async () => {
    const dev = v10Potencia({seen: v10SeenWroom, settings: v10SettingsWroom});
    await conCatalogo(dev, async () => {
      const tarjeta = () => $('details.card.equipo[data-device-id="potencia1"]');
      await until(tarjeta, "no apareció la tarjeta de potencia1 en la lista");
      const card0 = tarjeta();
      card0.open = true;
      await clic($("[data-configurar-salidas]", card0));
      const editor = $("[data-editor-salidas]", card0);
      assert(editor, "no encontró el editor");
      const sel = v10Sel(card0, "switch/Salida 5");
      sel.focus();
      assert(document.activeElement === sel, "no se pudo enfocar Salida 5");
      let sondeos = 0;
      const f1 = window.fetch;
      window.fetch = (u, o = {}) => {
        if ((!o.method || o.method === "GET") && new URL(String(u), location.origin).pathname === "/cp/api/devices") sondeos++;
        return f1(u, o);
      };
      await until(() => sondeos >= 2, "no hubo dos sondeos", 16000);
      assert(tarjeta() === card0, "el sondeo cambió el nodo de la tarjeta");
      assert(editor.isConnected && v10Visible(editor), "el sondeo cerró o quitó el editor");
      assert(v10Sel(card0, "switch/Salida 5") === sel, "el sondeo reconstruyó el select de Salida 5");
      assert(document.activeElement === sel, "el sondeo quitó el foco de Salida 5: " + (document.activeElement && document.activeElement.tagName));
    });
  });

  // La línea del contacto reemplaza al aviso NC: va bajo la función y sale del ajuste switch/Salida N NC.
  await test("alta: la línea del contacto sigue el ajuste NC y su llegada tardía conserva lo elegido", async () => {
    const tarjetas = [];
    const linea = (card, e) => { const x = $(`[data-editor-fila="${e}"] [data-contacto]`, card); return x && !x.hidden ? x.textContent : ""; };
    try {
      const w = await v10Abrir(v10Potencia({seen: v10SeenWroom, settings: v10SettingsWroom}), v10Contexto(v10Sensor("confirmed")));
      tarjetas.push(w.card);
      const sel8 = v10Sel(w.card, "switch/Salida 8");
      for (const o of [...sel8.options]) {
        await elegir(sel8, o.value);
        assert(/carga conectada \(NC\)/.test(linea(w.card, "switch/Salida 8")), "con «" + o.value + "» en Salida 8 no aparece el contacto NC");
      }
      const conLinea = $$("[data-contacto]", w.card).filter((x) => !x.hidden).map((x) => x.closest("[data-editor-fila]").dataset.editorFila);
      assert(v10Iguales(conLinea, ["switch/Salida 8"]), "la línea del contacto está en: " + conLinea.join(", "));
      await v10Llenar(w.editor);
      await clic($("[data-revisar]", w.editor));
      assert(!$("[data-revisar-contacto]", w.editor) && !$("[data-aviso-contacto]", w.editor), "Revisar lista un contacto que no cambió");

      const s3 = await v10Abrir(v10Potencia({id: "potencia-s3", seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")));
      tarjetas.push(s3.card);
      assert(!$$("[data-contacto]", s3.card).some((x) => !x.hidden), "el S3 sin ajuste NC muestra el contacto");
      const s6 = v10Sel(s3.card, "switch/Salida 6"), s8s3 = v10Sel(s3.card, "switch/Salida 8");
      await elegir(s6, "extractor");
      await elegir(s8s3, "ventilador");
      s3.card._capacidades({seen: [...v10SeenS3, "switch/Salida 12"], settings: [...v10SettingsS3, {entity: "switch/Salida 8 NC", kind: "switch", value: 1}]});
      assert(/carga conectada \(NC\)/.test(linea(s3.card, "switch/Salida 8")), "la llegada tardía del ajuste NC no mostró el contacto en Salida 8 (en edición)");
      assert(v10Sel(s3.card, "switch/Salida 8") === s8s3 && s8s3.value === "ventilador", "la llegada tardía reconstruyó o cambió Salida 8");
      assert(v10Sel(s3.card, "switch/Salida 6") === s6 && s6.value === "extractor", "la llegada tardía reconstruyó o cambió Salida 6");
      s3.card._capacidades({seen: [...v10SeenS3, "switch/Salida 12"], settings: [...v10SettingsS3, {entity: "switch/Salida 8 NC", kind: "switch", value: 0}]});
      assert(/carga desconectada \(NA\)/.test(linea(s3.card, "switch/Salida 8")), "con NC apagado la línea no pasó a NA");
      assert(v10Sel(s3.card, "switch/Salida 8") === s8s3 && s8s3.value === "ventilador", "cambiar NC reconstruyó la selección");

      // En Revisar: Salida 12 es una fila nueva sin elegir, así que vuelve al paso 1 con lo elegido intacto y el contacto bajo Salida 8.
      const s3b = await v10Abrir(v10Potencia({id: "potencia-s3b", seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")));
      tarjetas.push(s3b.card);
      await v10Llenar(s3b.editor);
      await clic($("[data-revisar]", s3b.editor));
      const antes = v10Filas(s3b.editor).map((f) => [f.querySelector("select"), f.querySelector("select").value]);
      s3b.card._capacidades({seen: [...v10SeenS3, "switch/Salida 12"], settings: [...v10SettingsS3, {entity: "switch/Salida 8 NC", kind: "switch", value: 1}]});
      assert(antes.every(([x, v]) => x.isConnected && x.value === v), "la llegada tardía en Revisar reconstruyó o cambió alguna selección");
      const revisar = $("[data-revisar]", s3b.editor);
      assert(revisar && !revisar.closest("[hidden]"), "la llegada tardía en Revisar no volvió al paso 1");
      assert(/carga conectada \(NC\)/.test(linea(s3b.editor, "switch/Salida 8")), "llegada tardía en Revisar: al volver al paso 1, Salida 8 no muestra el contacto");
      const sel12 = v10Sel(s3b.card, "switch/Salida 12");
      assert(sel12 && !sel12.value, "Salida 12 no apareció en blanco");
      await v10Llenar(s3b.editor);
      await clic(revisar);
      const bloque8b = $('[data-revisar-salida="switch/Salida 8"]', s3b.editor);
      assert(bloque8b && !bloque8b.closest("[hidden]"), "llegada tardía: tras elegir Salida 12, Revisar no muestra Salida 8");
    } finally {
      tarjetas.forEach((t) => t.remove());
    }
  });

  // W4b2: payload de devices/confirm del editor de salidas y de Editar, comparado por entity.
  const w4Campos4 = ["entity", "key", "role", "label", "dimmable"];
  const w4Campos6 = [...w4Campos4, "apagar_sin_dueno"];
  const w4Igual = (a, b, campos) => JSON.stringify(campos.map((c) => a?.[c])) === JSON.stringify(campos.map((c) => b?.[c]));
  const w4Pot = (seen, links) => v10Potencia({seen, settings: [], links});
  const w4Gas = (links) => ({id: "gas1", name: "gas1", label: "", host: "192.0.2.11", port: 80, driver: "esphome", status: "confirmed",
    kind: "potencia", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["switch/Valvula CO2"],
    units: {}, settings: [{entity: "number/CO2 tope por hora", name: "CO2 tope por hora", kind: "number", value: 120, min: 1, max: 3600}], links});
  const w4Espiar = () => {
    const espia = {posts: [], f0: window.fetch};
    window.fetch = (u, o = {}) => {
      if (!o.method || o.method === "GET") return espia.f0(u, o);
      espia.posts.push({path: String(u), method: o.method, body: o.body});
      return Promise.resolve(new Response(JSON.stringify({ok: true}), {status: 200, headers: {"Content-Type": "application/json"}}));
    };
    return espia;
  };
  const w4Enviado = async (espia) => {
    await until(() => espia.posts.some((p) => p.method === "POST"), "no confirmó");
    const body = JSON.parse(espia.posts.find((p) => p.method === "POST").body);
    return {body, por: Object.fromEntries(body.links.map((l) => [l.entity, l]))};
  };
  // Un flujo del editor de salidas: Configurar salidas, cambio, Revisar y Guardar salidas. Devuelve el payload.
  const w4Salidas = async (espia, tarjetas, d, contexto, cambiar) => {
    espia.posts.length = 0;
    const {card} = await v10Abrir(d, contexto);
    tarjetas.push(card);
    await cambiar(card);
    await clic($("[data-revisar]", card));
    await clic($("[data-guardar-salidas]", card));
    return w4Enviado(espia);
  };
  const w4Limpiar = (espia, tarjetas) => { tarjetas.forEach((t) => t.remove()); window.fetch = espia.f0; };

  await test("alta: Revisar avisa que una salida ventilador queda en automático, y no avisa sin ese rol", async () => {
    const tarjetas = [];
    try {
      const w = await v10Abrir(v10Potencia({seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")));
      tarjetas.push(w.card);
      await elegir(v10Sel(w.card, "switch/Salida 6"), "ventilador");
      await v10Llenar(w.editor);
      await clic($("[data-revisar]", w.editor));
      const bloque6 = $('[data-revisar-salida="switch/Salida 6"]', w.editor);
      assert(bloque6 && bloque6.querySelector("[data-aviso-ventilador]"), "con ventilador en Salida 6, Revisar no muestra el aviso de automático");
      assert(bloque6.textContent.includes("Al guardar, se habilita la ventilación automática; un manual o una regla con duración puede mantenerla apagada"), "el aviso de ventilador no trae el texto nuevo: " + bloque6.textContent);
      assert(!$$("[data-aviso-ventilador]", w.editor).some((p) => !p.closest('[data-revisar-salida="switch/Salida 6"]')), "el aviso de ventilador cayó en otra fila");
    } finally {
      tarjetas.forEach((c) => c.remove());
    }
    const sin = await v10Abrir(v10Potencia({id: "potencia-sin-vent", seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")));
    try {
      await elegir(v10Sel(sin.card, "switch/Salida 6"), "extractor");
      await elegir(v10Sel(sin.card, "switch/Salida 8"), "@sin_funcion");
      await clic($("[data-revisar]", sin.editor));
      assert($('[data-revisar-salida="switch/Salida 6"]', sin.editor), "Revisar sin ventilador no mostró la fila de Salida 6");
      assert(!$$("[data-aviso-ventilador]", sin.editor).length, "sin ventilador, Revisar muestra el aviso de automático");
    } finally {
      sin.card.remove();
    }
  });

  // Usa un iframe en inglés con la tarjeta construida en esa realm, como el patrón de 05.
  await test("alta: el aviso de ventilador en inglés dice que se habilita la ventilación automática", async () => {
    const idioma = localStorage.getItem("cp-web:idioma");
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:1400px;height:1000px;border:0;z-index:99";
    localStorage.setItem("cp-web:idioma", JSON.stringify("en"));
    marco.src = location.pathname + "#dispositivos"; document.body.append(marco);
    try {
      await until(() => marco.contentWindow?.deviceCard && marco.contentDocument?.body, "Equipos en inglés");
      const card = marco.contentWindow.deviceCard(v10Potencia({seen: v10SeenS3, settings: v10SettingsS3}), {id: "Sala", prime_s: []}, () => {}, v10Contexto(v10Sensor("confirmed")));
      marco.contentDocument.body.append(card);
      await clic($("[data-configurar-salidas]", card));
      const sel = v10Sel(card, "switch/Salida 6");
      sel.value = "ventilador"; sel.dispatchEvent(new marco.contentWindow.Event("change", {bubbles: true})); await sleep(30);
      await clic($("[data-revisar]", card));
      const aviso = await until(() => $("[data-aviso-ventilador]", card), "el aviso de ventilador en inglés");
      assert(aviso.textContent === "On save, automatic ventilation is enabled; a manual or a rule with a duration can keep it off.", "aviso en inglés: " + aviso.textContent);
    } finally {
      marco.remove();
      if (idioma === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idioma);
    }
  });

  await test("alta salidas: dos guardados seguidos dejan las dos salidas recién configuradas para la visita de Estado", async () => {
    const espia = w4Espiar(), tarjetas = [];
    salidasRecien = null;
    try {
      const a = await w4Salidas(espia, tarjetas, v10Potencia({seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")), async (card) => {
        await elegir(v10Sel(card, "switch/Salida 6"), "ventilador");
      });
      const kA = a.por["switch/Salida 6"].key;
      await until(() => salidasRecien?.includes(kA), "el primer guardado no dejó su salida para Estado");
      const b = await w4Salidas(espia, tarjetas, v10Potencia({id: "potencia-sin-vent", seen: v10SeenS3, settings: v10SettingsS3}), v10Contexto(v10Sensor("confirmed")), async (card) => {
        await elegir(v10Sel(card, "switch/Salida 6"), "extractor");
      });
      const kB = b.por["switch/Salida 6"].key;
      await until(() => salidasRecien?.includes(kB), "el segundo guardado no dejó su salida para Estado");
      assert(salidasRecien.includes(kA), "el segundo guardado pisó la salida del primero: quedó " + JSON.stringify(salidasRecien));
    } finally {
      w4Limpiar(espia, tarjetas);
      salidasRecien = null;
    }
  });

  await test("control: Quién maneja dice «Ventilación permanente» para la base de ventilación, y «Orden puntual» para el resto", async () => {
    const salida = (key, owner, cause, on = true) => ({key, on, observed: on, manual: false, owner, cause, since_s: 12});
    await conEstado((fx) => {
      fx.outputs = [salida("potencia/vent", "base", "ventilación"), salida("potencia/otra", "base", "")];
    }, async () => {
      await until(() => $('[data-salida="potencia/vent"]'), "la fila de la ventilación en Quién maneja");
      const texto = (k) => $('[data-salida="' + k + '"]').textContent;
      assert(texto("potencia/vent").includes("Ventilación permanente"), "la ventilación dice «" + texto("potencia/vent") + "», falta «Ventilación permanente»");
      assert(texto("potencia/otra").includes("Orden puntual"), "la orden puntual dice «" + texto("potencia/otra") + "»");
    }, "controladores", {});
  });

  await test("quién maneja: la base de ventilación se dice igual en Control y en Estado, en castellano y en inglés", async () => {
    const casos = [
      [{owner: "base", on: true, cause: "ventilación"}, "Permanent ventilation"],
      [{owner: "base", on: false, cause: "ventilación omitida: salida CO2 o riego"}, "Ventilation skipped: the output is CO₂ or irrigation"],
      [{owner: "base", on: false, cause: "fin de ventilación"}, "Ventilation removed"],
    ];
    for (const [o] of casos) {
      const control = quienDe(o, {controllers: []}).texto, estado = quienManda(o, []);
      assert(estado === control, "Estado dice «" + estado + "» y Control «" + control + "» para «" + o.cause + "»");
    }
    const idioma = localStorage.getItem("cp-web:idioma");
    const marco = document.createElement("iframe");
    marco.style.cssText = "position:fixed;left:0;top:0;width:1400px;height:1000px;border:0;z-index:99";
    localStorage.setItem("cp-web:idioma", JSON.stringify("en"));
    marco.src = location.pathname + "#dispositivos"; document.body.append(marco);
    try {
      await until(() => marco.contentWindow?.quienDe && marco.contentDocument?.body, "la app en inglés");
      const w = marco.contentWindow, manda = w.eval("quienManda");
      for (const [o, en] of casos) {
        const control = w.quienDe(o, {controllers: []}).texto, estado = manda(o, []);
        assert(control === en, "en inglés, Control dice «" + control + "» para «" + o.cause + "», falta «" + en + "»");
        assert(estado === en, "en inglés, Estado dice «" + estado + "» para «" + o.cause + "», falta «" + en + "»");
      }
    } finally {
      marco.remove();
      if (idioma === null) localStorage.removeItem("cp-web:idioma"); else localStorage.setItem("cp-web:idioma", idioma);
    }
  });

  // Fija salidasRecien directo: el guardado real necesita master; esto cubre la transición de Estado.
  await test("estado: la salida recién configurada queda a la vista en la primera visita, y la vecina sigue en Más salidas", async () => {
    const salida = (key) => ({key, on: false, observed: false, manual: false, owner: "", cause: "", since_s: 0});
    salidasRecien = ["potencia/nueva"];
    await conEstado((fx) => {
      fx.outputs = [salida("potencia/nueva"), salida("potencia/vieja")];
    }, async () => {
      await until(() => $('[data-salida-estado="potencia/nueva"]'), "la salida recién configurada en Estado");
      const enMas = (k) => !!$('[data-salida-estado="' + k + '"]').closest("details.salidas-normales");
      assert(!enMas("potencia/nueva"), "la salida recién configurada quedó en Más salidas");
      assert(enMas("potencia/vieja"), "la salida vieja salió de Más salidas sin estar recién configurada");
    }, "estado", {});
  });

  await test("alta: placeholder anticipa el rol sin escribir un label ni alterar Otro", async () => {
    const espia = w4Espiar();
    const {card, editor} = await v10Abrir(w4Pot(["switch/Salida 5", "switch/Salida 12"], [
      {entity: "switch/Salida 5", key: "ajeno/canal5", role: "deshumidificador", label: ""}]), v10Contexto());
    try {
      const nombre = $('[data-editor-fila="switch/Salida 5"] [data-salida-label]', editor);
      assert(nombre.placeholder === "Deshumidificador" && nombre.value === "", "no anticipa el rol guardado: " + nombre.placeholder);
      await elegir(v10Sel(card, "switch/Salida 5"), "ventilador");
      assert(nombre.placeholder === "Ventilador" && nombre.value === "", "el placeholder no sigue el rol");
      await elegir(v10Sel(card, "switch/Salida 12"), "ventilador");
      assert(nombre.placeholder === "Ventilador · Salida 5", "no anticipa la desambiguación: " + nombre.placeholder);
      await elegir(v10Sel(card, "switch/Salida 5"), "@sin_funcion");
      assert(nombre.placeholder === "Salida 5", "sin rol no vuelve a la entidad");
      await elegir(v10Sel(card, "switch/Salida 5"), "otro");
      assert(nombre.required && nombre.placeholder === "Título", "Otro perdió el título obligatorio");
      await elegir(v10Sel(card, "switch/Salida 5"), "deshumidificador");
      await clic($("[data-revisar]", editor));
      assert($('[data-revisar-salida="switch/Salida 5"] strong', editor).textContent.endsWith(" / Salida 5 → Deshumidificador"), "Revisar conserva equipo / borne → función");
      await clic($("[data-guardar-salidas]", editor));
      const {por} = await w4Enviado(espia);
      assert(por["switch/Salida 5"].key === "ajeno/canal5" && !por["switch/Salida 5"].label && !por["switch/Salida 12"].label, "el placeholder se convirtió en identidad o label: " + JSON.stringify(por));
    } finally { w4Limpiar(espia, [card]); }
  });

  await test("alta: nombre de salida guarda Far red sin función y lo muestra al reabrir", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const dim = {entity: "light/Luces dim", key: "potencia1/dim", role: "luz", label: "  Dim anterior  ", dimmable: false};
      const d = w4Pot(["switch/Salida 6", "light/Luces dim"], [dim]);
      const {card, editor} = await v10Abrir(d, v10Contexto());
      tarjetas.push(card);
      const nombre = $('[data-editor-fila="switch/Salida 6"] [data-salida-label]', editor);
      assert(nombre, "Salida 6 no ofrece Nombre (opcional)");
      assert(nombre.maxLength === 128, "el nombre no limita a 128 caracteres");
      await elegir(v10Sel(card, "switch/Salida 6"), "@sin_funcion");
      await escribir(nombre, "é".repeat(65));
      await clic($("[data-revisar]", editor));
      assert(nombre.getAttribute("aria-invalid") === "true" && !nombre.closest("[hidden]"), "Revisar aceptó más de 128 bytes UTF-8");
      assert(espia.posts.length === 0, "envió antes de Guardar salidas");
      await escribir(nombre, "Far red");
      await clic($("[data-revisar]", editor));
      assert($('[data-revisar-salida="switch/Salida 6"]', editor).textContent.includes("Far red"), "Revisar no muestra el nombre");
      await clic($("[data-guardar-salidas]", editor));
      const {body, por} = await w4Enviado(espia);
      assert(por["switch/Salida 6"]?.label === "Far red" && por["switch/Salida 6"].role === "", "no envió Far red sin función: " + JSON.stringify(por["switch/Salida 6"]));
      assert(por[dim.entity]?.label === dim.label, "alteró un nombre que no se tocó");
      // Simula la configuración aceptada que devuelve el refresco después del POST.
      card._aceptar({...d, links: body.links}, v10Contexto());
      await clic($("[data-configurar-salidas]", card));
      assert($('[data-editor-fila="switch/Salida 6"] [data-salida-label]', editor).value === "Far red", "al reabrir perdió Far red");
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: nombre de salida cuenta como cambio con Elegí… y conserva el enlace previo", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      for (const previo of [null, {entity: "switch/Salida 6", key: "ajeno/canal6", role: "bomba", label: "Anterior", apagar_sin_dueno: false, dimmable: false}]) {
        espia.posts.length = 0;
        const d = w4Pot(["switch/Salida 6"], previo ? [previo] : []);
        const {card, editor} = await v10Abrir(d, v10Contexto());
        tarjetas.push(card);
        assert(v10Sel(card, "switch/Salida 6").value === "", "la fila no arranca en Elegí…");
        const revisar = $("[data-revisar]", editor);
        assert(revisar.disabled, "Revisar se habilita sin cambios");
        const nombre = $('[data-editor-fila="switch/Salida 6"] [data-salida-label]', editor);
        assert(nombre, "la fila sin rol elegido no ofrece nombre");
        await escribir(nombre, "Far red");
        assert(!revisar.disabled, "escribir sólo el nombre no habilita Revisar");
        await clic(revisar);
        const bloque = $('[data-revisar-salida="switch/Salida 6"]', editor);
        assert(bloque.textContent.includes("Far red") && !bloque.textContent.includes("sin cambios"), "Revisar ignora el cambio de nombre");
        await clic($("[data-guardar-salidas]", editor));
        const {por} = await w4Enviado(espia);
        const esperado = {...(previo || {entity: "switch/Salida 6", key: "potencia1/salida_6", role: "", apagar_sin_dueno: false}), label: "Far red"};
        assert(w4Igual(por["switch/Salida 6"], esperado, w4Campos6), "cambiar sólo el nombre alteró el enlace: " + JSON.stringify(por["switch/Salida 6"]));
      }
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: elegir sólo Salida 5 permite guardar diez salidas y Elegí… conserva cada enlace o su ausencia", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      for (const status of ["confirmed", "new"]) {
        espia.posts.length = 0;
        const links = [
          {entity: "switch/Salida 6", key: "potencia1/bomba", role: "bomba", label: "Bomba previa", apagar_sin_dueno: false},
          {entity: "switch/Salida 7", key: "potencia1/calefactor", role: "calefactor", funcion: "calefactor", label: "Calor", dimmable: false, apagar_sin_dueno: false},
          {entity: "binary_sensor/Puerta", key: "potencia1/puerta", role: "puerta", label: "Puerta sala"}];
        const d = v10Potencia({status, kind: "", firmware: {project: "canopilot.potencia"},
          seen: [...Array.from({length: 10}, (_, i) => "switch/Salida " + (i + 1)), "binary_sensor/Puerta"], links});
        const {card, editor} = await v10Abrir(d, v10Contexto());
        tarjetas.push(card);
        assert(v10Filas(editor).length === 10, "no mostró las diez salidas (" + status + ")");
        // En el confirmado, volver a Elegí… también debe preservar el calefactor sin pedir confirmación.
        await elegir(v10Sel(card, "switch/Salida 7"), "");
        const revisar = $("[data-revisar]", editor);
        assert(revisar.disabled, "Revisar se habilita sin ninguna salida elegida (" + status + ")");
        await elegir(v10Sel(card, "switch/Salida 5"), "extractor");
        assert(!revisar.disabled, "Revisar exige completar las otras nueve salidas (" + status + ")");
        await clic(revisar);
        const bloques = $$("[data-revisar-salida]", editor);
        assert(bloques.length === 10, "la revisión no lista las diez salidas");
        for (const bloque of bloques.filter((b) => b.dataset.revisarSalida !== "switch/Salida 5")) {
          assert(bloque.textContent.includes("sin cambios"), "no dice sin cambios: " + bloque.textContent);
        }
        assert(!$$("[data-confirma-conexion]", editor).length, "pide confirmar una conexión sin cambios");
        const guardar = $("[data-guardar-salidas]", editor);
        assert(!guardar.disabled && espia.posts.length === 0, "no permite guardar o envió antes de Guardar salidas");
        await clic(guardar);
        const {body, por} = await w4Enviado(espia);
        assert(body.kind === "potencia", "no envió la familia del firmware");
        assert(body.links.length === links.length + 1, "creó enlaces para filas sin elegir: " + JSON.stringify(body.links));
        assert(por["switch/Salida 5"]?.role === "extractor", "no guardó Salida 5 como extractor");
        for (const previo of links) {
          assert(JSON.stringify(por[previo.entity]) === JSON.stringify(previo), "pisó el enlace previo: " + JSON.stringify(por[previo.entity]));
        }
        assert(body.links.every((l) => l.key), "mandó un enlace vacío");
      }
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: la tarjeta muestra la familia del firmware sin kind, al crearla y al aceptar una actualización", () => {
    const d = v10Potencia({kind: "", firmware: {project: "canopilot.potencia"}});
    const card = deviceCard(d, {prime_s: []}, () => {}, v10Contexto());
    document.body.append(card);
    try {
      const pill = $(".equipo-nombre .pill", card);
      assert(pill?.textContent === "Potencia", "la tarjeta no muestra Potencia: " + pill?.textContent);
      card._aceptar({...d, firmware: {project: "canopilot.riego"}}, v10Contexto());
      assert(pill.textContent === "Riego", "la tarjeta retenida no actualiza la familia: " + pill.textContent);
    } finally {
      card.remove();
    }
  });

  await test("alta: Configurar salidas cambia sólo Salida 6 y Puerta y Luces dim salen idénticos a d.links", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const enlaces = () => [
        {entity: "binary_sensor/Puerta", key: "potencia1/puerta", role: "puerta", label: "Puerta sala"},
        {entity: "light/Luces dim", key: "potencia1/dim", role: "luz", label: "Dim", dimmable: false, apagar_sin_dueno: true},
        {entity: "switch/Salida 6", key: "potencia1/salida_6", role: "ventilador", label: "", apagar_sin_dueno: true}];
      const d = w4Pot(["switch/Salida 6", "light/Luces dim", "binary_sensor/Puerta"], enlaces());
      const {por} = await w4Salidas(espia, tarjetas, d, v10Contexto(), (card) => elegir(v10Sel(card, "switch/Salida 6"), "deshumidificador"));
      assert(por["switch/Salida 6"]?.role === "deshumidificador", "Salida 6 no salió deshumidificador: " + JSON.stringify(por["switch/Salida 6"]));
      for (const previo of enlaces().filter((l) => l.entity !== "switch/Salida 6")) {
        assert(w4Igual(por[previo.entity], previo, w4Campos4), previo.entity + " no salió idéntico: " + JSON.stringify(por[previo.entity]) + " vs " + JSON.stringify(previo));
      }
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: Editar cambia sólo el label de Puerta, los links de salida salen idénticos a d.links y Editar no muestra filas de salida", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const enlaces = () => [
        {entity: "binary_sensor/Puerta", key: "potencia1/puerta", role: "puerta", label: "Puerta sala"},
        {entity: "light/Luces dim", key: "potencia1/dim", role: "luz", label: "Dim", dimmable: false, apagar_sin_dueno: true},
        {entity: "switch/Salida 6", key: "potencia1/salida_6", role: "ventilador", label: "", apagar_sin_dueno: true}];
      const d = w4Pot(["switch/Salida 6", "light/Luces dim", "binary_sensor/Puerta"], enlaces());
      const card = deviceCard(d, {prime_s: []}, () => {}, v10Contexto());
      document.body.append(card);
      tarjetas.push(card);
      const editar = $(".editar-equipo", card);
      assert(editar, "la tarjeta confirmada no tiene Editar");
      const filas = $$("[data-entity-label]", editar).map((x) => x.dataset.entityLabel);
      assert(v10Iguales(filas, ["binary_sensor/Puerta"]), "Editar muestra estas filas: " + filas.join(","));
      assert($$("[data-salida]", editar).length === 0, "Editar muestra filas de salida");
      await escribir($('[data-entity-label="binary_sensor/Puerta"]', editar), "Puerta sala nueva");
      espia.posts.length = 0;
      await clic($$("button", editar).find((b) => b.textContent === "Guardar equipo"));
      const {por} = await w4Enviado(espia);
      assert(por["binary_sensor/Puerta"]?.label === "Puerta sala nueva", "el label de Puerta no viajó: " + JSON.stringify(por["binary_sensor/Puerta"]));
      for (const previo of enlaces().filter((l) => l.entity !== "binary_sensor/Puerta")) {
        assert(w4Igual(por[previo.entity], previo, w4Campos6), previo.entity + " no salió idéntico: " + JSON.stringify(por[previo.entity]) + " vs " + JSON.stringify(previo));
      }
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("corrección de sensor: Editar la muestra sólo en un sensor numérico, con su unidad, la valida y la manda como offset", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const d = w4Pot(["sensor/Humedad", "binary_sensor/Puerta"], [
        {entity: "sensor/Humedad", key: "potencia1/rh", role: "", label: "", offset: -3.3},
        {entity: "binary_sensor/Puerta", key: "potencia1/puerta", role: "puerta", label: ""}]);
      d.units = {"sensor/Humedad": "%"};
      const card = deviceCard(d, {prime_s: []}, () => {}, v10Contexto());
      document.body.append(card);
      tarjetas.push(card);
      const editar = $(".editar-equipo", card);
      const campos = $$("[data-offset]", editar);
      assert(campos.length === 1 && campos[0].dataset.offset === "sensor/Humedad", "campos de corrección: " + campos.map((c) => c.dataset.offset).join(","));
      assert(Number(campos[0].value) === -3.3, "la corrección guardada reabre como «" + campos[0].value + "»");
      assert(/Corrección \(%\)/.test(campos[0].closest("div").textContent), "la corrección no muestra su unidad");
      const guardar = () => clic($$("button", editar).find((b) => b.textContent === "Guardar equipo"));
      await escribir(campos[0], "2000");
      espia.posts.length = 0;
      await guardar();
      assert(espia.posts.length === 0, "guardó una corrección fuera de rango");
      assert(/entre -1000 y 1000/.test(campos[0].closest("div").textContent), "no avisa el rango");
      await escribir(campos[0], "-2.5");
      await guardar();
      let {por} = await w4Enviado(espia);
      assert(por["sensor/Humedad"]?.offset === -2.5, "la corrección no viajó: " + JSON.stringify(por["sensor/Humedad"]));
      assert(!("offset" in por["binary_sensor/Puerta"]), "un binary_sensor mandó corrección");
      await escribir(campos[0], "");
      espia.posts.length = 0;
      await guardar();
      ({por} = await w4Enviado(espia));
      assert(por["sensor/Humedad"]?.offset === 0, "vacía, con una guardada, no mandó 0: " + JSON.stringify(por["sensor/Humedad"]));
      // Sin corrección guardada y con el campo vacío, el enlace sale sin offset.
      const sin = deviceCard(w4Pot(["sensor/Humedad"], [{entity: "sensor/Humedad", key: "potencia1/rh", role: "", label: ""}]), {prime_s: []}, () => {}, v10Contexto());
      document.body.append(sin);
      tarjetas.push(sin);
      espia.posts.length = 0;
      await clic($$("button", $(".editar-equipo", sin)).find((b) => b.textContent === "Guardar equipo"));
      ({por} = await w4Enviado(espia));
      assert(por["sensor/Humedad"] && !("offset" in por["sensor/Humedad"]), "sin corrección mandó offset: " + JSON.stringify(por["sensor/Humedad"]));
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: reabrir un rol que la fila no admite deja Elegí… con «Antes tenía» y Revisar apagado; el gas con sin función muestra el motivo y no ofrece Sin función", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const bomba = await v10Abrir(w4Pot(["switch/Salida 6"], [{entity: "switch/Salida 6", key: "potencia1/salida_6", role: "bomba", label: "", apagar_sin_dueno: true}]), v10Contexto());
      tarjetas.push(bomba.card);
      const selB = v10Sel(bomba.card, "switch/Salida 6");
      assert(selB.value === "", "un rol que la fila no admite reabre como «" + selB.value + "»");
      const filaB = $('[data-editor-fila="switch/Salida 6"]', bomba.card);
      assert(/Antes tenía: \S/.test(filaB.textContent), "no dice «Antes tenía»: " + filaB.textContent);
      assert($("[data-revisar]", bomba.card).disabled, "Revisar quedó encendido con la fila vacía (Potencia)");
      const gas = await v10Abrir(w4Gas([{entity: "switch/Valvula CO2", key: "gas1/valvula", role: "", label: "", apagar_sin_dueno: false}]), v10Contexto());
      tarjetas.push(gas.card);
      const selG = v10Sel(gas.card, "switch/Valvula CO2");
      assert(selG.value === "", "el gas con sin función reabre como «" + selG.value + "»");
      const filaG = $('[data-editor-fila="switch/Valvula CO2"]', gas.card);
      assert(filaG.textContent.includes("Configuración anterior no admitida en esta salida de gas"), "no se ve el motivo en el gas: " + filaG.textContent);
      assert(v10Opciones(selG).includes("@no_uso") && !v10Opciones(selG).includes("@sin_funcion"), "opciones del gas: " + v10Opciones(selG).join(","));
      assert($("[data-revisar]", gas.card).disabled, "Revisar quedó encendido con el gas vacío");
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: Regulable de Luces dim viaja como dimmable en el Guardar salidas, se reabre marcada y al destildarla vuelve a false; label y key no cambian", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const luz = () => [{entity: "light/Luces dim", key: "potencia1/dim", role: "luz", label: "Dim", dimmable: false, apagar_sin_dueno: true}];
      const marcar = async (card) => {
        const reg = $("[data-regulable]", card);
        assert(reg && !reg.checked, "Regulable no reabre destildada con dimmable false");
        await clic(reg);
        assert(reg.checked, "la tilde no se marcó");
      };
      const primero = await w4Salidas(espia, tarjetas, w4Pot(["light/Luces dim"], luz()), v10Contexto(), marcar);
      const l1 = primero.por["light/Luces dim"];
      assert(l1 && l1.dimmable === true, "Regulable marcado no manda dimmable true: " + JSON.stringify(l1));
      assert(l1.key === "potencia1/dim" && l1.label === "Dim", "key o label cambiaron al marcar: " + JSON.stringify(l1));
      const destildar = async (card) => {
        const reg = $("[data-regulable]", card);
        assert(reg && reg.checked, "al reabrir con dimmable true la tilde no sale marcada");
        await clic(reg);
        assert(!reg.checked, "la tilde no se destildó");
      };
      const segundo = await w4Salidas(espia, tarjetas, w4Pot(["light/Luces dim"], [{...l1}]), v10Contexto(), destildar);
      const l2 = segundo.por["light/Luces dim"];
      assert(l2 && l2.dimmable === false, "Regulable destildado no manda dimmable false: " + JSON.stringify(l2));
      assert(l2.key === "potencia1/dim" && l2.label === "Dim", "key o label cambiaron al destildar: " + JSON.stringify(l2));
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: cambiar sólo la Salida 6 deja la 5 en extractor con apagar false; cambiar la 5 a ventilador y una fila sin link previo con rol dan apagar true", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const links = () => [
        {entity: "switch/Salida 5", key: "potencia1/salida_5", role: "extractor", label: "", apagar_sin_dueno: false},
        {entity: "switch/Salida 6", key: "potencia1/salida_6", role: "aire", label: "", apagar_sin_dueno: true}];
      const solo6 = await w4Salidas(espia, tarjetas, w4Pot(["switch/Salida 5", "switch/Salida 6"], links()), v10Contexto(),
        (card) => elegir(v10Sel(card, "switch/Salida 6"), "deshumidificador"));
      assert(solo6.por["switch/Salida 5"]?.role === "extractor" && solo6.por["switch/Salida 5"].apagar_sin_dueno === false,
        "Salida 5 sin tocar no salió extractor + false: " + JSON.stringify(solo6.por["switch/Salida 5"]));
      const cambios = await w4Salidas(espia, tarjetas, w4Pot(["switch/Salida 5", "switch/Salida 6", "switch/Salida 9"], links()), v10Contexto(),
        async (card) => {
          await elegir(v10Sel(card, "switch/Salida 5"), "ventilador");
          await elegir(v10Sel(card, "switch/Salida 9"), "humidificador");
        });
      assert(cambios.por["switch/Salida 5"]?.role === "ventilador" && cambios.por["switch/Salida 5"].apagar_sin_dueno === true,
        "Salida 5 cambiada a ventilador no salió true: " + JSON.stringify(cambios.por["switch/Salida 5"]));
      assert(cambios.por["switch/Salida 9"]?.role === "humidificador" && cambios.por["switch/Salida 9"].apagar_sin_dueno === true,
        "fila sin link previo con rol no salió true: " + JSON.stringify(cambios.por["switch/Salida 9"]));
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: de un rol a Sin función apagar_sin_dueno queda false, a Alimentación de las lámparas false, a No usar true, y el gas a No usar true", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const elegirEn = (entity, valor) => (card) => elegir(v10Sel(card, entity), valor);
      const ventilador = (entity) => [{entity, key: "potencia1/salida_6", role: "ventilador", label: "", apagar_sin_dueno: true}];
      const sinFuncion = await w4Salidas(espia, tarjetas, w4Pot(["switch/Salida 6"], ventilador("switch/Salida 6")), v10Contexto(), elegirEn("switch/Salida 6", "@sin_funcion"));
      assert(sinFuncion.por["switch/Salida 6"]?.role === "" && sinFuncion.por["switch/Salida 6"].apagar_sin_dueno === false,
        "@sin_funcion no mandó role \"\" y false: " + JSON.stringify(sinFuncion.por["switch/Salida 6"]));
      const alimentacion = await w4Salidas(espia, tarjetas, w4Pot(["switch/Lámparas"], [{entity: "switch/Lámparas", key: "potencia1/lamparas", role: "", label: "", apagar_sin_dueno: true}]),
        v10Contexto(v10Lux()), elegirEn("switch/Lámparas", "@alimentacion"));
      assert(alimentacion.por["switch/Lámparas"]?.role === "" && alimentacion.por["switch/Lámparas"].apagar_sin_dueno === false,
        "@alimentacion no mandó role \"\" y false: " + JSON.stringify(alimentacion.por["switch/Lámparas"]));
      const noUso = await w4Salidas(espia, tarjetas, w4Pot(["switch/Salida 6"], ventilador("switch/Salida 6")), v10Contexto(), elegirEn("switch/Salida 6", "@no_uso"));
      assert(noUso.por["switch/Salida 6"]?.role === "" && noUso.por["switch/Salida 6"].apagar_sin_dueno === true,
        "@no_uso desde un rol no mandó role \"\" y true: " + JSON.stringify(noUso.por["switch/Salida 6"]));
      const gasNoUso = await w4Salidas(espia, tarjetas, w4Gas([{entity: "switch/Valvula CO2", key: "gas1/valvula", role: "co2_valvula", label: ""}]),
        v10Contexto(), elegirEn("switch/Valvula CO2", "@no_uso"));
      assert(gasNoUso.por["switch/Valvula CO2"]?.role === "" && gasNoUso.por["switch/Valvula CO2"].apagar_sin_dueno === true,
        "gas a @no_uso no mandó role \"\" y true: " + JSON.stringify(gasNoUso.por["switch/Valvula CO2"]));
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("alta: con calefactor o válvula de CO₂ elegidos, Guardar salidas espera cada confirmación; nada se envía antes y Cancelar no envía nada", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const pot = await v10Abrir(w4Pot(["switch/Salida 6", "switch/Salida 9"], []), v10Contexto());
      tarjetas.push(pot.card);
      await elegir(v10Sel(pot.card, "switch/Salida 6"), "calefactor");
      await elegir(v10Sel(pot.card, "switch/Salida 9"), "@sin_funcion");
      await clic($("[data-revisar]", pot.card));
      assert(espia.posts.length === 0, "Revisar envió un pedido");
      const guardar = $("[data-guardar-salidas]", pot.card), casillas = $$("[data-confirma-conexion]", pot.card);
      assert(casillas.length === 1, "el calefactor pide " + casillas.length + " confirmaciones");
      assert(guardar.disabled, "Guardar salidas se puede tocar sin tildar la confirmación del calefactor");
      await clic(guardar);
      assert(espia.posts.length === 0, "Guardar salidas sin tildar envió un pedido");
      await clic(casillas[0]);
      assert(!guardar.disabled, "Guardar salidas no se habilitó al tildar la confirmación");
      assert(espia.posts.length === 0, "tildar la confirmación envió un pedido");
      await clic(guardar);
      const calefactor = await w4Enviado(espia);
      assert(calefactor.por["switch/Salida 6"]?.role === "calefactor", "el calefactor no salió en el payload: " + JSON.stringify(calefactor.por["switch/Salida 6"]));

      const sensor = {id: "sala", name: "sala", label: "", host: "192.0.2.12", port: 80, driver: "esphome", status: "confirmed",
        kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1, seen: ["sensor/CO2 sala"], units: {},
        settings: [], links: [{entity: "sensor/CO2 sala", key: "sala/co2", role: "", label: ""}]};
      espia.posts.length = 0;
      const gas = await v10Abrir(w4Gas([]), v10Contexto(sensor));
      tarjetas.push(gas.card);
      await elegir(v10Sel(gas.card, "switch/Valvula CO2"), "co2_valvula");
      await clic($("[data-revisar]", gas.card));
      const guardarG = $("[data-guardar-salidas]", gas.card), casillasG = $$("[data-confirma-conexion]", gas.card);
      assert(casillasG.length === 1 && guardarG.disabled, "la válvula de CO₂ no pide confirmación o Guardar salidas está libre: " + casillasG.length);
      await clic(casillasG[0]);
      assert(!guardarG.disabled, "Guardar salidas no se habilitó al tildar la válvula de CO₂");
      await clic(guardarG);
      const valvula = await w4Enviado(espia);
      assert(valvula.por["switch/Valvula CO2"]?.role === "co2_valvula", "la válvula no salió en el payload: " + JSON.stringify(valvula.por["switch/Valvula CO2"]));

      espia.posts.length = 0;
      const cancelar = await v10Abrir(w4Pot(["switch/Salida 6"], []), v10Contexto());
      tarjetas.push(cancelar.card);
      await elegir(v10Sel(cancelar.card, "switch/Salida 6"), "deshumidificador");
      await clic($$("button", cancelar.editor).find((b) => b.textContent === "Cancelar"));
      assert(espia.posts.length === 0, "Cancelar envió " + espia.posts.length + " pedido(s)");
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("roles: medición, diagnóstico y riel 5 V; un rol o una corrección heredados se marcan y no se mandan en 0", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const seen = ["sensor/Temperatura", "sensor/Humedad", "sensor/Luz", "binary_sensor/Puerta clima", "sensor/WiFi señal", "sensor/Extractor duty", "sensor/Riel 5V", "sensor/Bus 12V"];
      const links = [
        {entity: "sensor/Temperatura", key: "potencia1/temp", role: "luz_sensor", label: "", offset: -1.5},
        {entity: "sensor/Humedad", key: "potencia1/rh", role: "", label: "", offset: -3.3},
        {entity: "sensor/Luz", key: "potencia1/lux", role: "", label: ""},
        {entity: "binary_sensor/Puerta clima", key: "potencia1/puerta", role: "puerta", label: ""},
        {entity: "sensor/WiFi señal", key: "potencia1/rssi", role: "", label: "", offset: -8},
        {entity: "sensor/Extractor duty", key: "potencia1/extractor_duty", role: "ventilador", label: "", offset: 4},
        {entity: "sensor/Riel 5V", key: "potencia1/riel", role: "", label: "", offset: 0.4},
        {entity: "sensor/Bus 12V", key: "potencia1/bus", role: "extractor", label: "", offset: 0.2}];
      const d = w4Pot(seen, links);
      d.units = {"sensor/Temperatura": "°C", "sensor/Humedad": "%", "sensor/Luz": "lx", "sensor/WiFi señal": "dBm", "sensor/Extractor duty": "%", "sensor/Riel 5V": "V", "sensor/Bus 12V": "V"};
      const card = deviceCard(d, {prime_s: []}, () => {}, v10Contexto());
      document.body.append(card);
      tarjetas.push(card);
      const editar = $(".editar-equipo", card);
      const fila = (e) => $('[data-entidad="' + e + '"]', editar);
      const textos = (e) => [...campo(fila(e), "Función").options].map((o) => o.textContent);
      assert(textos("sensor/Humedad").join() === "Sin función", "humedad ofrece: " + textos("sensor/Humedad").join("|"));
      assert($$("[data-offset]", fila("sensor/Humedad")).length === 1 && /Corrección \(%\)/.test(fila("sensor/Humedad").textContent), "la humedad no tiene corrección");
      const temp = campo(fila("sensor/Temperatura"), "Función");
      assert(temp.value === "luz_sensor" && /Sensor de luz \(no corresponde\)/.test(temp.selectedOptions[0].textContent) && !$("[data-rol-incompatible]", fila("sensor/Temperatura")).hidden, "el rol heredado no se marca: " + textos("sensor/Temperatura").join("|"));
      assert(textos("sensor/Temperatura").includes("Sin función") && !textos("sensor/Temperatura").includes("Luz"), "temperatura ofrece un actuador: " + textos("sensor/Temperatura").join("|"));
      await elegir(temp, "");
      assert($("[data-rol-incompatible]", fila("sensor/Temperatura")).hidden, "elegir Sin función dejó la marca");
      await elegir(temp, "luz_sensor");
      assert(textos("sensor/Luz").includes("Sin función") && textos("sensor/Luz").includes("Sensor de luz") && !textos("sensor/Luz").includes("Deshumidificador"), "luz ofrece: " + textos("sensor/Luz").join("|"));
      assert(textos("binary_sensor/Puerta clima").includes("Sin función") && textos("binary_sensor/Puerta clima").includes("Puerta") && textos("binary_sensor/Puerta clima").includes("Falla") && !textos("binary_sensor/Puerta clima").includes("Luz"), "puerta: " + textos("binary_sensor/Puerta clima").join("|"));
      for (const e of ["sensor/WiFi señal", "sensor/Extractor duty", "sensor/Riel 5V"]) {
        assert(textos(e).join() === "Sin función" || textos(e)[0] === "Sin función" && textos(e).some((t) => /no corresponde/.test(t)), e + " ofrece roles de medición: " + textos(e).join("|"));
        assert(!fila(e).querySelector("[data-offset]"), e + " tiene campo de corrección");
      }
      assert($("[data-correccion-incompatible]", fila("sensor/Riel 5V")) && /0\.4/.test($("[data-correccion-incompatible]", fila("sensor/Riel 5V")).textContent), "el riel no marca la corrección heredada");
      assert($("[data-correccion-incompatible]", fila("sensor/WiFi señal")), "el WiFi no marca la corrección heredada");
      assert($("[data-correccion-incompatible]", fila("sensor/Extractor duty")), "el duty no marca la corrección heredada");
      const bus = fila("sensor/Bus 12V");
      assert(bus.querySelector("[data-offset]") && /Corrección \(V\)/.test(bus.textContent), "otra tensión no se corrige");
      assert(campo(bus, "Función").value === "extractor" && /no corresponde/.test(campo(bus, "Función").selectedOptions[0].textContent), "el rol de la tensión no se marca");
      espia.posts.length = 0;
      await clic($$("button", editar).find((b) => b.textContent === "Guardar equipo"));
      const {por} = await w4Enviado(espia);
      assert(por["sensor/Temperatura"]?.role === "luz_sensor" && por["sensor/Temperatura"].key === "potencia1/temp" && por["sensor/Temperatura"].offset === -1.5, "la medición no conservó rol, clave y corrección: " + JSON.stringify(por["sensor/Temperatura"]));
      assert(por["sensor/Humedad"]?.offset === -3.3 && por["sensor/Humedad"].key === "potencia1/rh", "la humedad no mandó la corrección");
      for (const e of ["sensor/WiFi señal", "sensor/Extractor duty", "sensor/Riel 5V"]) {
        assert(por[e]?.offset === links.find((l) => l.entity === e).offset && por[e].key === links.find((l) => l.entity === e).key, e + " perdió la corrección heredada o cambió la clave: " + JSON.stringify(por[e]));
      }
      assert(por["sensor/Bus 12V"]?.offset === 0.2 && por["sensor/Bus 12V"].role === "extractor" && por["sensor/Bus 12V"].key === "potencia1/bus", "la otra tensión no viajó: " + JSON.stringify(por["sensor/Bus 12V"]));
      assert(por["binary_sensor/Puerta clima"]?.role === "puerta" && !("offset" in por["binary_sensor/Puerta clima"]), "la puerta cambió: " + JSON.stringify(por["binary_sensor/Puerta clima"]));
    } finally {
      w4Limpiar(espia, tarjetas);
    }
  });

  await test("roles admitidos: magnitudSensor conserva sus 15 respuestas", async () => {
    const casos = [
      ["binary_sensor", "binary_sensor/caudal flujo", "", false, ["", "puerta", "falla", "flujo"]],
      ["binary_sensor", "binary_sensor/Puerta", "", false, ["", "puerta", "falla"]],
      ["switch", "switch/Salida 1", "", null, null],
      ["sensor", "sensor/WiFi señal", "dBm", false, [""]],
      ["sensor", "sensor/Extractor duty", "%", false, [""]],
      ["sensor", "sensor/Riel 5V", "V", false, [""]],
      ["sensor", "sensor/Bus 12V", "V", true, [""]],
      ["sensor", "sensor/Luz ambiente", "lx", true, ["", "luz_sensor"]],
      ["sensor", "sensor/flujo de agua", "", true, ["", "flujo"]],
      ["sensor", "sensor/Temperatura", "°C", true, [""]],
      ["sensor", "sensor/Humedad", "%", true, [""]],
      ["sensor", "sensor/CO2", "ppm", true, [""]],
      ["sensor", "sensor/VPD hoja", "kPa", true, [""]],
      ["sensor", "sensor/Presion", "hPa", true, [""]],
      ["sensor", "sensor/Otro", "", true, [""]],
    ];
    assert(casos.length === 15, "no son 15 ramas");
    for (const [tipo, entidad, unidad, medicion, roles] of casos) {
      const m = magnitudSensor(tipo, entidad, unidad);
      if (medicion === null) assert(m === null, entidad + " no devolvió null: " + JSON.stringify(m));
      else assert(m && m.medicion === medicion && JSON.stringify(m.roles) === JSON.stringify(roles), entidad + ": " + JSON.stringify(m));
    }
  });

  await test("roles admitidos: la señal usa la lista del master aunque el nombre diga otra cosa", async () => {
    const d = w4Pot(
      ["binary_sensor/Contador", "sensor/Luz ambiente", "sensor/Medidor clima_bh1750_23", "sensor/flujo de agua"],
      [
        {entity: "binary_sensor/Contador", key: "potencia1/c", role: "falla", label: ""},
        {entity: "sensor/Luz ambiente", key: "potencia1/luz", role: "luz_sensor", label: ""},
        {entity: "sensor/Medidor clima_bh1750_23", key: "potencia1/med", role: "", label: ""},
        {entity: "sensor/flujo de agua", key: "potencia1/flow", role: "", label: ""},
      ]);
    d.units = {"sensor/Luz ambiente": "°C"};
    d.admitted_roles = {
      "binary_sensor/Contador": {"": ["puerta", "flujo"]},
      "sensor/Luz ambiente": {"": []},
      "sensor/Medidor clima_bh1750_23": {"": ["luz_sensor"]},
      "sensor/flujo de agua": {"": []},
    };
    const card = deviceCard(d, {prime_s: []}, () => {}, v10Contexto());
    document.body.append(card);
    try {
      const editar = $(".editar-equipo", card);
      const fila = (e) => $('[data-entidad="' + e + '"]', editar);
      const textos = (e) => [...campo(fila(e), "Función").options].map((o) => o.textContent);
      const valores = (e) => [...campo(fila(e), "Función").options].map((o) => o.value);
      assert(valores("binary_sensor/Contador").includes("flujo") && textos("binary_sensor/Contador").includes("Flujo"), "el binario renombrado no ofrece Flujo: " + textos("binary_sensor/Contador").join("|"));
      const bin = campo(fila("binary_sensor/Contador"), "Función");
      assert(bin.value === "falla" && /no corresponde/.test(bin.selectedOptions[0].textContent), "la Falla que el master no admite no se marca: " + bin.selectedOptions[0].textContent);
      const luz = campo(fila("sensor/Luz ambiente"), "Función");
      assert(luz.value === "luz_sensor" && /no corresponde/.test(luz.selectedOptions[0].textContent) && !textos("sensor/Luz ambiente").includes("Sensor de luz"), "una Luz en °C ofrece Sensor de luz: " + textos("sensor/Luz ambiente").join("|"));
      assert(textos("sensor/Medidor clima_bh1750_23").includes("Sensor de luz"), "sin unidad, el descubrimiento no ofrece Sensor de luz: " + textos("sensor/Medidor clima_bh1750_23").join("|"));
      assert(!valores("sensor/flujo de agua").includes("flujo"), "un sensor numérico llamado flujo ofrece Flujo: " + textos("sensor/flujo de agua").join("|"));
      const clima = canalClima("sensor/Luz clima_bh1750_23", undefined);
      assert(clima && clima.key === "bh1750_23/lux" && !("role" in clima), "canalClima no propone bh1750_23/lux: " + JSON.stringify(clima));
      assert(canalClima("sensor/Luz clima_bh1750_23", "°C")?.contradictorio === true, "con °C el descubrimiento no se contradice");
    } finally {
      card.remove();
    }
  });

  await test("roles admitidos: la salida muestra la lista del master y el rol histórico queda como antes", async () => {
    const d = w4Pot(["switch/Salida 6"], [
      {entity: "switch/Salida 6", key: "potencia1/salida_6", role: "legado", label: "", apagar_sin_dueno: true},
    ]);
    d.firmware = {project: "canopilot.potencia", version: "1", esphome: "2026.8.2", built: 1};
    d.admitted_roles = {"switch/Salida 6": {potencia: ["luz", "deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador", "co2_valvula", "otro"]}};
    const {card} = await v10Abrir(d, v10Contexto());
    try {
      const sel = v10Sel(card, "switch/Salida 6");
      const valores = v10Opciones(sel);
      assert(valores.includes("co2_valvula"), "el master ofrece co2_valvula y el selector no: " + valores.join(","));
      assert(!valores.includes("bomba") && !valores.includes("co2"), "la lista del master se mezcló con otra: " + valores.join(","));
      assert(sel.value === "", "un rol histórico se reabrió como si la fila lo admitiera: " + sel.value);
      assert(/Antes tenía: Legado/.test($("[data-editor-fila='switch/Salida 6']", card).textContent), "no muestra el rol histórico: " + $("[data-editor-fila='switch/Salida 6']", card).textContent);
    } finally {
      card.remove();
    }
  });

  await test("roles admitidos: una salida que aparece después usa la lista nueva del master", async () => {
    const d = w4Pot(["switch/Salida 6"], []);
    d.firmware = {project: "canopilot.potencia", version: "1", esphome: "2026.8.2", built: 1};
    const {card} = await v10Abrir(d, v10Contexto());
    try {
      card._capacidades({
        seen: ["switch/Salida 6", "switch/Salida 7"],
        settings: [],
        admitted_roles: {"switch/Salida 7": {potencia: ["extractor", "co2_valvula"]}},
      });
      const sel = v10Sel(card, "switch/Salida 7");
      assert(sel && sel.value === "", "la salida tardía no arranca en Elegí…");
      const valores = v10Opciones(sel);
      assert(valores.includes("co2_valvula") && valores.includes("extractor") && !valores.includes("luz"), "la fila tardía no usó la lista del master: " + valores.join(","));
    } finally {
      card.remove();
    }
  });

  await test("roles admitidos: una salida ya abierta toma co2_valvula cuando el master lo publica", async () => {
    const d = w4Pot(["switch/Salida 6"], []);
    d.firmware = {project: "canopilot.potencia", version: "1", esphome: "2026.8.2", built: 1};
    d.admitted_roles = {"switch/Salida 6": {potencia: ["luz", "extractor", "otro"]}};
    const {card} = await v10Abrir(d, v10Contexto());
    try {
      const sel = v10Sel(card, "switch/Salida 6");
      assert(!v10Opciones(sel).includes("co2_valvula"), "antes del tope ya ofrecía co2_valvula: " + v10Opciones(sel).join(","));
      await elegir(sel, "extractor");
      card._capacidades({
        seen: ["switch/Salida 6"],
        settings: [{entity: "number/Salida 6 max prendido", name: "Salida 6 max prendido", kind: "number", value: 30}],
        admitted_roles: {"switch/Salida 6": {potencia: ["luz", "extractor", "co2_valvula", "otro"]}},
      });
      assert(v10Sel(card, "switch/Salida 6") === sel, "el sondeo reconstruyó el select");
      assert(sel.value === "extractor", "el sondeo pisó lo elegido: " + sel.value);
      const valores = v10Opciones(sel);
      assert(valores.includes("co2_valvula") && !valores.includes("humidificador"), "la fila abierta no tomó la lista nueva: " + valores.join(","));
      card._capacidades({
        seen: ["switch/Salida 6"],
        settings: [{entity: "number/Salida 6 max prendido", name: "Salida 6 max prendido", kind: "number", value: 0}],
        admitted_roles: {"switch/Salida 6": {potencia: ["luz", "extractor", "otro"]}},
      });
      assert(v10Sel(card, "switch/Salida 6") === sel && sel.value === "extractor", "sacar el tope pisó lo elegido: " + sel.value);
      assert(!v10Opciones(sel).includes("co2_valvula"), "con el tope fuera de rango la opción sigue: " + v10Opciones(sel).join(","));
    } finally {
      card.remove();
    }
  });

  await test("roles admitidos: el relé state de un enchufe Zigbee se elige en el alta", async () => {
    const potencia = ["luz", "deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador", "otro"];
    const riego = ["bomba", "zona1", "zona2", "zona3", "zona4", "zona5", "zona6", "zona7", "zona8", "otro"];
    const enchufe = (extra) => ({
      id: "enchufe", name: "enchufe", label: "", host: "zb", port: 80, driver: "zigbee2mqtt",
      status: "new", kind: "", user: "", auth: false, cp_node: false, silent: false, last_seen_age_s: 1,
      seen: ["state", "contact"], units: {}, settings: [], links: [],
      admitted_roles: {state: {potencia, riego}, contact: {"": ["puerta", "falla", "flujo"]}},
      ...extra,
    });
    const filaDe = (card, entidad) => $('[data-entidad="' + entidad + '"]', $(".editar-equipo", card));
    const valores = (card, entidad) => {
      const fila = filaDe(card, entidad);
      assert(fila, entidad + " no está en el formulario de señales");
      return [...campo(fila, "Función").options].map((o) => o.value);
    };
    const alta = deviceCard(enchufe(), {id: "Sala", prime_s: []}, () => {}, v10Contexto());
    document.body.append(alta);
    const espia = w4Espiar();
    try {
      const ops = valores(alta, "state");
      assert(ops.includes("extractor"), "en el alta el relé no ofrece extractor: " + ops.join(","));
      assert(ops.includes("bomba"), "sin familia el alta no ofrece bomba, que confirmar acepta: " + ops.join(","));
      assert(!ops.includes("co2_valvula") && !ops.includes("luz_sensor"), "el relé ofrece un rol que confirmar rechaza: " + ops.join(","));
      const senal = valores(alta, "contact");
      assert(senal.includes("puerta") && senal.includes("flujo") && !senal.includes("extractor"), "la señal del mismo enchufe tomó roles de salida: " + senal.join(","));
      const rol = campo(filaDe(alta, "state"), "Función");
      await elegir(rol, "extractor");
      assert(rol.value === "extractor" && !/no corresponde/.test(rol.selectedOptions[0].textContent), "extractor no quedó elegido: " + rol.selectedOptions[0].textContent);
      await clic($$("button", $(".editar-equipo", alta)).find((b) => b.textContent === T.confirmar));
      const {por} = await w4Enviado(espia);
      assert(por.state?.role === "extractor", "el alta no mandó extractor para state: " + JSON.stringify(por.state));
    } finally {
      w4Limpiar(espia, [alta]);
    }
    const confirmado = deviceCard(enchufe({
      status: "confirmed", kind: "potencia",
      links: [{entity: "state", key: "enchufe/state", role: "extractor", label: ""}],
      admitted_roles: {state: {potencia}, contact: {"": ["puerta", "falla", "flujo"]}},
    }), {id: "Sala", prime_s: []}, () => {}, v10Contexto());
    document.body.append(confirmado);
    try {
      const ops = valores(confirmado, "state");
      assert(ops.includes("extractor") && !ops.includes("bomba"), "un Potencia confirmado mezcló riego o perdió extractor: " + ops.join(","));
      const rol = campo(filaDe(confirmado, "state"), "Función");
      assert(rol.value === "extractor" && !/no corresponde/.test(rol.selectedOptions[0].textContent), "el extractor guardado se marca como que no corresponde: " + rol.selectedOptions[0].textContent);
    } finally {
      confirmado.remove();
    }
  });

  await test("roles admitidos: Salida N con pulso deja elegir co2_valvula sin el tope de la válvula", async () => {
    const d = w4Pot(["switch/Salida 6", "switch/Valvula CO2"], []);
    d.firmware = {project: "canopilot.potencia", version: "1", esphome: "2026.8.2", built: 1};
    d.settings = [{entity: "number/Salida 6 max prendido", name: "Salida 6 max prendido", kind: "number", value: 30}];
    d.admitted_roles = {
      "switch/Salida 6": {potencia: ["luz", "extractor", "co2_valvula", "otro"]},
      "switch/Valvula CO2": {potencia: ["co2_valvula"]},
    };
    const {card} = await v10Abrir(d, v10Contexto(v10Sensor("confirmed")));
    const espia = w4Espiar();
    try {
      const sel = v10Sel(card, "switch/Salida 6");
      const op = [...sel.options].find((o) => o.value === "co2_valvula");
      assert(op && !op.disabled, "Salida N deja co2_valvula deshabilitada sin el tope horario");
      await elegir(sel, "co2_valvula");
      assert(sel.value === "co2_valvula", "no se puede elegir co2_valvula en Salida N: " + sel.value);
      const valvula = v10Sel(card, "switch/Valvula CO2");
      const opV = [...valvula.options].find((o) => o.value === "co2_valvula");
      assert(opV && opV.disabled, "la válvula dedicada quedó elegible sin el tope horario");
      assert(/Esperando los ajustes de protección del equipo/.test($('[data-editor-fila="switch/Valvula CO2"]', card).textContent), "la válvula ya no explica que falta el tope");
      await elegir(valvula, "@no_uso");
      await clic($("[data-revisar]", card));
      const confirma = $('[data-revisar-salida="switch/Salida 6"] [data-confirma-conexion]', card);
      assert(confirma && $("[data-guardar-salidas]", card).disabled, "Salida N perdió la confirmación de conexión");
      await clic(confirma);
      await clic($("[data-guardar-salidas]", card));
      const {por} = await w4Enviado(espia);
      const link = por["switch/Salida 6"];
      assert(link?.role === "co2_valvula" && link.apagar_sin_dueno === true, "no guardó el rol con apagado sin dueño: " + JSON.stringify(link));
    } finally {
      w4Limpiar(espia, [card]);
    }
    const sinSensor = w4Pot(["switch/Salida 6"], []);
    sinSensor.firmware = d.firmware;
    sinSensor.settings = d.settings;
    sinSensor.admitted_roles = {"switch/Salida 6": {potencia: ["luz", "extractor", "co2_valvula", "otro"]}};
    sinSensor.role_reasons = {"switch/Salida 6": {co2_valvula: "co2_sensor"}};  // lo publica el master
    const abierto = await v10Abrir(sinSensor, v10Contexto());
    try {
      const op = [...v10Sel(abierto.card, "switch/Salida 6").options].find((o) => o.value === "co2_valvula");
      assert(op && op.disabled, "sin sensor de CO₂ Salida N deja elegir co2_valvula");
    } finally {
      abierto.card.remove();
    }
  });

  await test("roles admitidos: escribir una clave /lux en el alta ofrece luz_sensor", async () => {
    const armar = (extra) => deviceCard(v10Potencia({
      id: "lux", status: "new", kind: "", seen: ["sensor/Luz lateral"], links: [], units: {},
      admitted_roles: {"sensor/Luz lateral": {"": [], "/lux": ["luz_sensor"]}},
      ...extra,
    }), {id: "Sala", prime_s: []}, () => {}, v10Contexto());
    const card = armar();
    document.body.append(card);
    const espia = w4Espiar();
    try {
      const fila = $('[data-entidad="sensor/Luz lateral"]', $(".editar-equipo", card));
      const rol = campo(fila, "Función");
      const valores = () => [...rol.options].map((o) => o.value);
      assert(!valores().includes("luz_sensor"), "sin clave el nombre Luz ya ofrece luz_sensor: " + valores().join(","));
      const clave = campo($('[data-key-entity="sensor/Luz lateral"]', card), "Nombre de la señal");
      assert(clave, "no hay campo de clave en Técnico");
      await escribir(clave, "entrada/lux");
      assert(valores().includes("luz_sensor"), "la clave entrada/lux no ofrece luz_sensor: " + valores().join(","));
      await elegir(rol, "luz_sensor");
      assert(rol.value === "luz_sensor" && !/no corresponde/.test(rol.selectedOptions[0].textContent), "no se puede elegir luz_sensor: " + rol.selectedOptions[0].textContent);
      await escribir(clave, "entrada/temp");
      assert(!valores().includes("luz_sensor"), "una clave que no es lux sigue ofreciendo luz_sensor: " + valores().join(","));
      assert(rol.value === "", "quedó elegido luz_sensor con una clave incompatible");
      await escribir(clave, "lux");
      assert(valores().includes("luz_sensor"), "el sufijo lux sin subpunto no admite luz_sensor");
      await escribir(clave, "entrada/lux");
      await elegir(rol, "luz_sensor");
      await clic($$("button", $(".editar-equipo", card)).find((b) => b.textContent === T.confirmar));
      const {por} = await w4Enviado(espia);
      const link = por["sensor/Luz lateral"];
      assert(link?.role === "luz_sensor" && link.key === "lux/entrada/lux", "no mandó el rol y la clave juntos: " + JSON.stringify(link));
    } finally {
      w4Limpiar(espia, [card]);
    }
    const grados = armar({units: {"sensor/Luz lateral": "°C"}, admitted_roles: {"sensor/Luz lateral": {"": []}}});
    document.body.append(grados);
    try {
      const clave = campo($('[data-key-entity="sensor/Luz lateral"]', grados), "Nombre de la señal");
      await escribir(clave, "entrada/lux");
      const valores = [...campo($('[data-entidad="sensor/Luz lateral"]', $(".editar-equipo", grados)), "Función").options].map((o) => o.value);
      assert(!valores.includes("luz_sensor"), "con °C la clave /lux ofrece luz_sensor: " + valores.join(","));
    } finally {
      grados.remove();
    }
    const disc = deviceCard(v10Potencia({
      id: "clima", status: "new", kind: "", seen: ["sensor/Luz clima_bh1750_23"], links: [], units: {},
      admitted_roles: {"sensor/Luz clima_bh1750_23": {"": ["luz_sensor"], "/lux": ["luz_sensor"]}},
    }), {id: "Sala", prime_s: []}, () => {}, v10Contexto());
    document.body.append(disc);
    try {
      const rol = campo($('[data-entidad="sensor/Luz clima_bh1750_23"]', $(".editar-equipo", disc)), "Función");
      assert([...rol.options].some((o) => o.value === "luz_sensor"), "el descubrimiento no ofrece luz_sensor");
      const clave = campo($('[data-key-entity="sensor/Luz clima_bh1750_23"]', disc), "Nombre de la señal");
      assert(clave && clave.value === "bh1750_23/lux", "la clave sugerida no es bh1750_23/lux: " + (clave && clave.value));
      await escribir(clave, "otra");
      assert(![...rol.options].some((o) => o.value === "luz_sensor"), "al cambiar la clave el descubrimiento sigue ofreciendo luz_sensor");
    } finally {
      disc.remove();
    }
  });

  await test("Otro: salidas comunes y de luz exigen título y conservan clave al guardar", async () => {
    const espia = w4Espiar(), tarjetas = [];
    try {
      const {card, editor} = await v10Abrir(v10Potencia({seen: ["switch/Salida 6", "light/Luces dim"]}), v10Contexto());
      tarjetas.push(card);
      for (const entity of ["switch/Salida 6", "light/Luces dim"]) {
        const sel = v10Sel(card, entity);
        assert(v10Opciones(sel).includes("otro"), "falta Otro en " + entity);
        assert([...sel.options].find((o) => o.value === "otro").textContent === "Otro", "Otro no tiene nombre humano");
        await elegir(sel, "otro");
        const nombre = $(`[data-salida-label="${entity}"]`, editor);
        assert(nombre.required && nombre.getAttribute("aria-invalid") === "true", "Otro no exige título");
        assert($("[data-revisar]", editor).disabled, "Revisar permite Otro sin título");
        await escribir(nombre, "   ");
        assert($("[data-revisar]", editor).disabled, "acepta título en blanco");
        await escribir(nombre, "Far Red");
      }
      assert(!$("[data-revisar]", editor).disabled, "dos Otro con el mismo título bloquean Revisar");
      await clic($("[data-revisar]", editor));
      await clic($("[data-guardar-salidas]", editor));
      const {por} = await w4Enviado(espia);
      for (const e of ["switch/Salida 6", "light/Luces dim"])
        assert(por[e]?.role === "otro" && por[e].label === "Far Red" && por[e].key === "potencia1/" + slugEntidad(e), "enlace: " + JSON.stringify(por[e]));
    } finally { w4Limpiar(espia, tarjetas); }
  });

  await test("equipos: «Protección del compresor» viene puesta en una salida compresora; sacarla pregunta y cancelar no cambia nada", async () => {
    const espia = w4Espiar(), tarjetas = [], confirmar0 = window.confirm;
    let usoConfirm = 0;
    window.confirm = () => { usoConfirm++; return true; };
    try {
      const {card, editor} = await v10Abrir(v10Potencia({seen: ["switch/Salida 1", "switch/Salida 2"]}), v10Contexto());
      tarjetas.push(card);
      const tilde = (e) => $(`[data-editor-fila="${e}"] [data-proteccion]`, editor);
      assert(tilde("switch/Salida 1").parentElement.hidden && tilde("switch/Salida 2").parentElement.hidden, "la tilde se ve sin una función de compresor");
      await elegir(v10Sel(card, "switch/Salida 1"), "deshumidificador");
      await elegir(v10Sel(card, "switch/Salida 2"), "extractor");
      assert(!tilde("switch/Salida 1").parentElement.hidden && tilde("switch/Salida 1").checked, "el deshumidificador no trae la protección puesta");
      assert(tilde("switch/Salida 2").parentElement.hidden, "un extractor muestra la protección del compresor");
      // La pregunta va en el lugar, debajo de la tilde: mientras está abierta la tilde sigue puesta.
      const pregunta = () => $('[data-editor-fila="switch/Salida 1"] [data-proteccion-pregunta]', editor);
      const visible = () => pregunta() && !pregunta().hidden && pregunta().getClientRects().length > 0;
      await clic(tilde("switch/Salida 1"));
      assert(visible() && /sacarle la protección al deshumidificador\?/.test(pregunta().textContent), "la pregunta no sale o no nombra la salida: " + pregunta()?.textContent);
      assert(tilde("switch/Salida 1").checked, "con la pregunta abierta la protección ya salió");
      // Cancelar: la pregunta se va y la tilde sigue puesta.
      await clic($("[data-proteccion-cancelar]", pregunta()));
      assert(!visible() && tilde("switch/Salida 1").checked, "cancelar sacó la protección o dejó la pregunta");
      // «Sacar la protección» la saca; volver a ponerla no pregunta; sacarla de nuevo vuelve a preguntar.
      await clic(tilde("switch/Salida 1"));
      await clic($("[data-proteccion-sacar]", pregunta()));
      assert(!visible() && !tilde("switch/Salida 1").checked, "aceptar no sacó la protección");
      await clic(tilde("switch/Salida 1"));
      assert(!visible() && tilde("switch/Salida 1").checked, "volver a poner la protección preguntó o no la puso");
      await clic(tilde("switch/Salida 1"));
      assert(visible() && tilde("switch/Salida 1").checked, "sacarla de nuevo no preguntó");
      await clic($("[data-proteccion-sacar]", pregunta()));
      assert(!tilde("switch/Salida 1").checked && usoConfirm === 0, "no la sacó, o usó window.confirm");
      await clic($("[data-revisar]", editor));
      await clic($("[data-guardar-salidas]", editor));
      const {por} = await w4Enviado(espia);
      assert(por["switch/Salida 1"]?.role === "deshumidificador" && por["switch/Salida 1"].protection === false, "no mandó protection false: " + JSON.stringify(por["switch/Salida 1"]));
      assert(por["switch/Salida 2"] && !("protection" in por["switch/Salida 2"]), "un extractor manda protection: " + JSON.stringify(por["switch/Salida 2"]));
    } finally { window.confirm = confirmar0; w4Limpiar(espia, tarjetas); }
    // Un compresor guardado sin protección la muestra sacada.
    const guardada = await v10Abrir(v10Potencia({id: "potencia-sin-proteccion", seen: ["switch/Salida 1"], links: [{entity: "switch/Salida 1",
      key: "potencia-sin-proteccion/salida_1", role: "deshumidificador", label: "", apagar_sin_dueno: true, dimmable: true, protection: false}]}), v10Contexto());
    try {
      const tildeGuardada = $('[data-editor-fila="switch/Salida 1"] [data-proteccion]', guardada.editor);
      assert(tildeGuardada && !tildeGuardada.checked && !tildeGuardada.parentElement.hidden, "un compresor sin protección no la muestra sacada");
    } finally { guardada.card.remove(); }
    // El enlace puro conserva la protección sacada sólo con rol de compresor.
    const previa = enlaceSalida("p", "switch/Salida 1", "aire", {key: "p/salida_1", role: "aire", protection: false}, undefined, "aire");
    assert(previa.protection === false, "el enlace perdió la protección sacada");
    assert(!("protection" in enlaceSalida("p", "switch/Salida 1", "extractor", {key: "p/salida_1", role: "aire", protection: false}, undefined, "potencia")), "un rol que no es compresor la lleva");
  });
